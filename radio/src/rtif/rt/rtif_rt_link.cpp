/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

// The link task of the RT. Only this task uses `link`. Data that other tasks
// use as well is copied while the scheduler is suspended. This task has the
// lowest priority, so every evaluation of the other tasks is complete when it
// runs.

#include "rtif/rt/rtif_rt_link.h"
#include "rtif/rt/rtif_rt_store.h"

#include <string.h>

#include "edgetx.h"
#include "hal/adc_driver.h"
#include "inactivity_timer.h"
#if defined(MULTI_PROTOLIST)
#include "io/multi_protolist.h"
#endif
#include "os/sleep.h"
#include "os/task.h"
#include "os/time.h"
#include "rtif/rt/rtif_rt.h"
#include "rtif/rtif_link.h"
#include "rtif_build_id.h"
#include "tasks.h"

using namespace rtif;

#define LINK_STACK_SIZE 512

// Limits for one call of rtifPoll()
#define MAX_RX_BYTES 1024
#define MAX_RX_FRAMES 16

static Link link;
static RelEntry fifo[8];
static RelEntry replies[10];
static Assembler assembler;
static void* port;
static bool started;  // link.init() was called

static uint8_t subscription;  // what the UI has subscribed to
volatile uint8_t rtifSession;
volatile uint32_t rtMsgsDropped;

// ---- UI monitor

static UiMonitor monitor;
static volatile bool uiScriptsLoading;  // counts only together with uiLink
static volatile bool uiWasConnected;

void rtifEvalUi()
{
  const bool wasConnected = uiLink;
  scheduler_suspend();
  uiLink = monitor.eval(time_get_ms());
  scheduler_resume();
  if (wasConnected && !uiLink) rtDropStart();
  if (uiLink) uiWasConnected = true;
}

bool rtifUiStarting()
{
  return !uiWasConnected || (uiLink && uiScriptsLoading);
}

// ---- Messages from the UI

template <class T>
static bool reply(uint8_t type, const T& payload)
{
  return link.reply(type, &payload, sizeof(payload));
}

static bool isTelemValueOk(const Msg& m)
{
  CmdTelemValue c;
  memcpy(&c, m.p, sizeof(c));
  return c.unit <= UNIT_TEXT && c.prec <= 4 &&
         (c.unit != UNIT_CELLS || (uint32_t)c.value >> 24 <= MAX_CELLS);
}

static bool onCmd(const Msg& m)
{
  const uint8_t cmdId = m.p[offsetof(Cmd, cmdId)];
  if (cmdId == CMD_SUBSCRIBE) {
    CmdOneArg cmd;
    memcpy(&cmd, m.p, sizeof(cmd));
    if (!reply(MSG_CMD_RESULT, CmdResult{cmd.token, STATUS_OK})) return false;
    subscription = cmd.arg;
    rtifTunnelSubscribe(cmd.arg & SUB_TUN_TELEM_RX);
    return true;
  }
  if (cmdId == CMD_TELEM_VALUE && !isTelemValueOk(m)) {
    rtMsgsDropped = rtMsgsDropped + 1;
    return true;
  }
  // The cancel ends another command as well
  return link.replyRoom() > (cmdId == CMD_CONFIRM_CANCEL) &&
         rtifQueueCmd(m.p, m.len);
}

// Any task may call it: one word
uint32_t rtifLinkResets() { return link.counters().resets; }

bool rtifUiInformed() { return uiLink && link.up() && link.buildMatch(); }

// The end of a bind of a Multi module
static void reportBindEnds()
{
#if defined(MULTIMODULE)
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    // Without an internal Multi module there is only one status
    if (!isModuleMultimodule(i) || getMultiBindStatus(i) != MULTI_BIND_FINISHED)
      continue;
    setMultiBindStatus(i, MULTI_BIND_NONE);
    const EvModule e = {i};
    rtifEvent(MSG_EV_MODULE, &e, sizeof(e));
  }
#endif
}

static void sendResults()
{
  CmdResult result;
  while (link.replyRoom() && rtifTakeResult(result))
    reply(MSG_CMD_RESULT, result);
}

__attribute__((weak)) void boardUiHeartbeat(uint32_t) {}

// False: a queue is full, the message counts as not received
static bool onMsg(void*, const Msg& m)
{
  switch (m.type) {
    case MSG_UI_HEARTBEAT: {
      UiHeartbeat h;
      memcpy(&h, m.p, sizeof(h));
      scheduler_suspend();
      monitor.heartbeat(h.uiState, h.uiLoopCounter, time_get_ms());
      scheduler_resume();
      uiScriptsLoading = h.luaState & 2;  // reloading
      rtifOwnedHeartbeat(h.uiLoopCounter);
      boardUiHeartbeat(h.uiLoopCounter);
      return true;
    }
    case MSG_UI_ACTIVITY:
      inactivityTimerReset(ActivitySource::Keys);
      return true;
    case MSG_LUAMIX_OUT:
      rtifLuaTable(m.p);
      return true;
  }
  if (rtifRestartingModule || rtifCommitPending()) return false;
  if (rtifRebooting) return true;
  switch (m.type) {
    case MSG_CMD:
      return onCmd(m);
    case MSG_TUN_TELEM_TX:
      rtifTunnelTx(m.p, m.len);
      return true;
    case MSG_PASSTHRU_OPEN: {
      // Waits as the commands do: the type, then the token as the first byte
      uint8_t cmd[1 + sizeof(PassthruOpen)] = {m.type};
      memcpy(cmd + 1, m.p, sizeof(PassthruOpen));
      return link.replyRoom() && rtifQueueCmd(cmd, sizeof(cmd));
    }
    case MSG_PASSTHRU_DATA:
      return rtifPortWrite(m.p, m.len);
    case MSG_PASSTHRU_CLOSE:
      rtifPortClose();
      return true;
    case MSG_OWNED_DUMP_REQ:
      rtifOwnedDump();
      return true;
    case MSG_OWNED_WRITE:
      return rtifOwnedWrite(m);
    case MSG_SYNC_BEGIN:
    case MSG_SYNC_DATA:
    case MSG_SYNC_COMMIT:
      return rtifSyncMessage(link, m);
    case MSG_FW_BEGIN:
      return reply(MSG_FW_STATUS, FwStatus{FW_USE_LOADER});
    default:
      return true;
  }
}

// ---- Events. The other tasks put them into the queue, the link task moves
// them into the FIFO of the link.

struct Event {
  uint8_t type;
  uint8_t len;
  uint8_t payload[12];
};
static Event events[16];
static uint8_t firstEvent;
static uint8_t eventCount;
volatile uint32_t rtEventsDropped;

// One bit for each message and each trim
static uint8_t popups;
static uint8_t movedTrims;
static_assert(RTIF_POPUP_COUNT <= 8 && MAX_TRIMS <= 8, "masks");

void rtifEvent(uint8_t type, const void* payload, uint8_t len)
{
  scheduler_suspend();
  if (eventCount == DIM(events) || len > sizeof(events[0].payload)) {
    rtEventsDropped = rtEventsDropped + 1;
  } else {
    Event& e = events[(firstEvent + eventCount++) % DIM(events)];
    e.type = type;
    e.len = len;
    memcpy(e.payload, payload, len);
  }
  scheduler_resume();
}

bool rtifPopup(RtifPopupMsgId msgId)
{
  scheduler_suspend();
  popups |= 1 << msgId;
  scheduler_resume();
  return true;
}

void rtifTrimMoved(uint8_t idx)
{
  scheduler_suspend();
  movedTrims |= 1 << idx;
  scheduler_resume();
}

// While there is no connection: a sound from before would be wrong later.
// Popups wait.
static void dropEvents()
{
  scheduler_suspend();
  rtEventsDropped = rtEventsDropped + eventCount;
  eventCount = 0;
  movedTrims = 0;
  scheduler_resume();
}

static void sendMask(uint8_t& mask, uint8_t bits, uint8_t type, uint8_t payload)
{
  if (!link.send(type, &payload, sizeof(payload))) return;
  scheduler_suspend();
  mask &= ~bits;
  scheduler_resume();
}

#if defined(MULTI_PROTOLIST)
// The lists of protocols of the Multi modules. Half of the FIFO stays free for
// the other messages.
static void sendMultiLists()
{
  if (!link.buildMatch()) return;
  static uint8_t payload[sizeof(EvMultiList) + PROTO_MULTI_LIST];
  for (uint8_t i = 0; i < NUM_MODULES; i++) {
    payload[offsetof(EvMultiList, module)] = i;
    while (link.room() > DIM(fifo) / 2) {
      const uint8_t len = MultiRfProtocols::nextListPart(
          i, payload + sizeof(EvMultiList));
      if (!len) break;
      link.send(MSG_EV_MULTI_LIST, payload, sizeof(EvMultiList) + len);
    }
  }
}
#endif

volatile bool rtifRebootReady;

static void sendEvents()
{
  const bool rebooting = rtifRebooting;  // its result is already there
  const bool sent = rtifSendConfirm(link);
  if (rebooting) {
    rtifRebootReady = sent && link.idle();
    return;
  }
  if (!link.up()) {
    dropEvents();
    return;
  }
  // When the UI has ended, the link can stay up for a while. Its reset would
  // then drop the popups.
  for (uint8_t id = 0; uiLink && id < RTIF_POPUP_COUNT; id++)
    if (popups & 1 << id) sendMask(popups, 1 << id, MSG_EV_POPUP, id);
  const uint8_t trims = movedTrims;
  if (trims) sendMask(movedTrims, trims, MSG_EV_DISPLAY, trims);

  while (eventCount && link.room()) {
    scheduler_suspend();
    const Event e = events[firstEvent];
    firstEvent = (firstEvent + 1) % DIM(events);
    eventCount--;
    scheduler_resume();
    // A refusal is not repeated, it would block the queue
    if (!link.send(e.type, e.payload, e.len)) {
      scheduler_suspend();
      rtEventsDropped = rtEventsDropped + 1;
      scheduler_resume();
    }
  }
#if defined(MULTI_PROTOLIST)
  sendMultiLists();
#endif
}

static void onLink(void*, LinkEvent event)
{
  if (event == LINK_DOWN) {
    subscription = 0;
    rtifTunnelSubscribe(false);
    rtifOwnedLinkDown();
    rtifSession = rtifSession + 1;
  }
  if (event != PEER_RESTART)
    rtifSyncLink(event == LINK_UP && link.buildMatch());
#if defined(MULTI_PROTOLIST)
  if (event == LINK_UP) MultiRfProtocols::resendLists();
#endif
  if (event == PEER_RESTART) {
    scheduler_suspend();
    monitor.newBootId();
    scheduler_resume();
  }
}

static void startLink()
{
  LinkConfig cfg = {};
  cfg.role = RT;
  memcpy(cfg.buildId, RTIF_BUILD_ID, sizeof(cfg.buildId));
#if defined(DEBUG)
  cfg.debugBuild = 1;
#endif
  if (!rtStartCounter) {
    // The arrival of the first byte and the noise of the inputs are the random
    // part. All bits go into the low 24.
    uint32_t seed = boardLinkSeed() ^ time_get_ms();
    for (uint8_t i = 0; i < adcGetMaxCalibratedInputs(); i++)
      seed = seed * 31 + getAnalogValue(i);
    rtStartCounter = seed ^ seed >> 24;
  }
  // The low byte counts the sessions
  cfg.bootId = rtStartCounter << 8;
  cfg.resetCause = rtResetCause();
  cfg.boardId = RTIF_BOARD_ID;
  cfg.fifo = fifo;
  cfg.fifoSize = DIM(fifo);
  cfg.reply = replies;
  cfg.replySize = DIM(replies);
  cfg.onMsg = onMsg;
  cfg.onLink = onLink;
  cfg.onSent = [](void*, const Msg& m, uint8_t seq) { rtifOwnedSent(m, seq); };
  link.init(cfg, time_get_ms());
  started = true;
}

static void receive()
{
  int frames = 0;
  for (int n = 0; n < MAX_RX_BYTES && frames < MAX_RX_FRAMES; n++) {
    uint8_t byte;
    if (rtifLinkPort.uart->getByte(port, &byte) <= 0) return;
    if (!started) startLink();
    size_t len;
    const uint8_t* msg = assembler.push(byte, len);
    if (!msg) continue;
    link.rx(msg, len, time_get_ms());
    rtifOwnedAcked(link.peerAck());
    frames++;
  }
}

// ---- Task

static void rtifPoll()
{
  static uint8_t msg[MAX_MSG];
  static uint8_t wire[MAX_WIRE] __DMA __ALIGNED(4);

  receive();
  if (!started) return;
  sendResults();
  rtifSyncPoll(link);
  rtifOwnedPoll(link);
  reportBindEnds();
  sendEvents();
  rtifPortPoll(link, link.room() == DIM(fifo));
  if (!rtifLinkPort.uart->txCompleted(port)) return;
  const uint32_t now = time_get_ms();
  size_t len = link.tx(msg, now);
  if (!len) len = rtifStateMessage(link, subscription, msg, now);
  if (!len) len = rtifTunnelMessage(link, msg);
  if (len)
    rtifLinkPort.uart->sendBuffer(port, wire, encodeFrame(msg, len, wire));
}

static task_handle_t linkTaskId;
TASK_DEFINE_STACK(linkStack, LINK_STACK_SIZE);

static void linkTask()
{
  static const etx_serial_init params = {
      .baudrate = RTIF_LINK_BAUDRATE,
      .encoding = ETX_Encoding_8N1,
      .direction = ETX_Dir_TX_RX,
      .polarity = ETX_Pol_Normal,
  };
  port = rtifLinkPort.uart->init(rtifLinkPort.hw_def, &params);

  time_point_t next = time_point_now();
  while (task_running()) {
    rtifPoll();
    sleep_until(&next, 1);
  }
}

void rtifLinkStart()
{
  task_create(&linkTaskId, linkTask, "link", linkStack, LINK_STACK_SIZE,
              LINK_TASK_PRIO);
}
