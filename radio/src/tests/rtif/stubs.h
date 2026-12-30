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

#pragma once

// Simple ends for the link: a UI, an RT and a loader. They have no hardware
// access and store data only in memory. They use neither the heap nor the
// C++ standard library, so they also run on a target for a test of a real link.
//
// The caller passes received bytes to rxByte(). Whenever its transmitter is
// idle, and at least every 1 ms, it calls poll() and sends the result.

#include <string.h>

#include "rtif/rtif_link.h"

namespace rtif
{

struct Buffer {
  uint8_t* data;
  uint32_t size;
};

// CRC-32 as in zip
inline uint32_t stubCrc32(const uint8_t* p, uint32_t len)
{
  uint32_t crc = 0xFFFFFFFF;
  while (len--) {
    crc ^= *p++;
    for (int i = 0; i < 8; i++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
  }
  return ~crc;
}

// Contents of ST_INPUTS
struct Inputs {
  static constexpr uint8_t MAX_LEN =
      1 + PROTO_MAX_INPUTS * sizeof(InputValue) + sizeof(StInputsTail);

  uint8_t n;  // number of values
  InputValue values[PROTO_MAX_INPUTS];
  uint64_t switches;  // 2 bits each: 0 up, 1 mid, 2 down
  uint32_t keys;
  uint32_t trims;

  uint8_t write(uint8_t* p) const
  {
    const uint8_t size = n * sizeof(InputValue);
    const StInputsTail tail = {switches, keys, trims};
    p[0] = n;
    memcpy(p + 1, values, size);
    memcpy(p + 1 + size, &tail, sizeof(tail));
    return 1 + size + sizeof(tail);
  }

  // p is a checked message
  void read(const uint8_t* p)
  {
    const uint8_t size = p[0] * sizeof(InputValue);
    StInputsTail tail;
    n = p[0];
    memcpy(values, p + 1, size);
    memcpy(&tail, p + 1 + size, sizeof(tail));
    switches = tail.switches;
    keys = tail.keys;
    trims = tail.trims;
  }
};

// True once per interval
class StubTimer
{
 public:
  void start(uint32_t nowMs, uint32_t intervalMs)
  {
    lastMs_ = nowMs;
    intervalMs_ = intervalMs;
  }

  bool due(uint32_t nowMs)
  {
    if (nowMs - lastMs_ < intervalMs_) return false;
    lastMs_ += intervalMs_;
    if (nowMs - lastMs_ >= intervalMs_) lastMs_ = nowMs;  // fell behind
    return true;
  }

 private:
  uint32_t lastMs_ = 0;
  uint32_t intervalMs_ = 0;
};

// What all three have in common
class Stub
{
 public:
  Link link = {};
  Assembler assembler;
  // Set role, buildId, bootId and the HELLO fields before start()
  LinkConfig cfg = {};

  // Sees every accepted message and every link event. May be null.
  void* observerCtx = nullptr;
  void (*onAccepted)(void* ctx, const Msg& m) = nullptr;
  void (*onEvent)(void* ctx, LinkEvent event) = nullptr;
  // Sees every reliable message that is sent for the first time. May be null.
  void (*onSent)(void* ctx, const Msg& m, uint8_t seq) = nullptr;

  explicit Stub(Role role)
  {
    cfg.role = role;
    cfg.bootId = role << 8;
    cfg.fifo = fifo_;
    cfg.fifoSize = sizeof(fifo_) / sizeof(fifo_[0]);
    if (role != UI) {
      cfg.reply = replies_;
      cfg.replySize = sizeof(replies_) / sizeof(replies_[0]);
    }
    cfg.ctx = this;
    cfg.onMsg = [](void* ctx, const Msg& m) {
      Stub& stub = *(Stub*)ctx;
      if (!stub.handle(m)) return false;
      if (stub.onAccepted) stub.onAccepted(stub.observerCtx, m);
      return true;
    };
    cfg.onLink = [](void* ctx, LinkEvent event) {
      Stub& stub = *(Stub*)ctx;
      stub.linkEvent(event);
      if (stub.onEvent) stub.onEvent(stub.observerCtx, event);
    };
    cfg.onSent = [](void* ctx, const Msg& m, uint8_t seq) {
      Stub& stub = *(Stub*)ctx;
      stub.sent(m);
      if (stub.onSent) stub.onSent(stub.observerCtx, m, seq);
    };
  }
  Stub(const Stub&) = delete;  // cfg points into this object

  void rxByte(uint8_t byte, uint32_t nowMs)
  {
    nowMs_ = nowMs;
    size_t len;
    const uint8_t* msg = assembler.push(byte, len);
    if (msg) link.rx(msg, len, nowMs);
  }

  size_t poll(uint8_t wire[MAX_WIRE], uint32_t nowMs)
  {
    nowMs_ = nowMs;
    uint8_t msg[MAX_MSG];
    size_t len = stateMessage(msg);
    if (len == 0) len = link.tx(msg, nowMs);
    return len ? encodeFrame(msg, len, wire) : 0;
  }

 protected:
  uint32_t nowMs_ = 0;

  void startLink(uint32_t nowMs)
  {
    nowMs_ = nowMs;
    link.init(cfg, nowMs);
  }

  // False: not received
  virtual bool handle(const Msg& m) = 0;
  virtual void linkEvent(LinkEvent) {}
  // A reliable message is sent for the first time
  virtual void sent(const Msg&) {}
  // Builds a state message that is due, 0 = none
  virtual size_t stateMessage(uint8_t* msg) = 0;

  template <class T>
  static T read(const Msg& m)
  {
    T value;
    memcpy(&value, m.p, sizeof(T));
    return value;
  }

  // The only way in which a stub writes data from the link
  static bool store(const Buffer& to, uint32_t size, uint32_t offset,
                    const uint8_t* data, uint32_t n)
  {
    if (size > to.size || !rangeOk(size, offset, n)) return false;
    if (n) memcpy(to.data + offset, data, n);
    return true;
  }

  RelEntry fifo_[8];
  RelEntry replies_[10];
};

class RtStub final : public Stub
{
 public:
  Inputs inputs = {};  // set by the caller, sent at 50 Hz
  StateMin state = {};
  uint32_t rangeErrors = 0;  // SYNC_DATA outside of the image

  // image receives the pushes of the UI
  explicit RtStub(Buffer image) : Stub(RT), image_(image) {}

  void start(uint32_t nowMs)
  {
    startLink(nowMs);
    stateTimer_.start(nowMs, 500);
    inputsTimer_.start(nowMs, 20);
    syncOpen_ = false;
    monitor_ = UiMonitor();
  }

  bool uiAlive(uint32_t nowMs) { return monitor_.eval(nowMs); }

 protected:
  bool handle(const Msg& m) override
  {
    switch (m.type) {
      case MSG_UI_HEARTBEAT: {
        const UiHeartbeat h = read<UiHeartbeat>(m);
        monitor_.heartbeat(h.uiState, h.uiLoopCounter, nowMs_);
        return true;
      }
      case MSG_CMD: {
        if (link.replyRoom() == 0) return false;
        const Cmd cmd = read<Cmd>(m);
        // Nothing is ever pending here, so there is nothing to cancel
        const CmdResult r = {cmd.token, cmd.cmdId == CMD_CONFIRM_CANCEL
                                            ? (uint8_t)STATUS_OK
                                            : (uint8_t)STATUS_UNSUPPORTED};
        return link.reply(MSG_CMD_RESULT, &r, sizeof(r));
      }
      case MSG_OWNED_DUMP_REQ: {
        const OwnedDump empty = {0, 0, 1, 0};
        return link.reply(MSG_OWNED_DUMP, &empty, sizeof(empty));
      }
      case MSG_FW_BEGIN: {
        const FwStatus s = {FW_USE_LOADER};
        return link.reply(MSG_FW_STATUS, &s, sizeof(s));
      }
      case MSG_SYNC_BEGIN:
        sync_ = read<SyncBegin>(m);
        syncOpen_ = sync_.len <= image_.size;
        return true;
      case MSG_SYNC_DATA: {
        const SyncData d = read<SyncData>(m);
        if (syncOpen_ && d.txn == sync_.txn &&
            !store(image_, sync_.len, d.offset, m.p + sizeof(d),
                   m.len - sizeof(d)))
          rangeErrors++;
        return true;
      }
      case MSG_SYNC_COMMIT:
        return commit(read<SyncCommit>(m).txn);
      default:
        return true;
    }
  }

  void linkEvent(LinkEvent event) override
  {
    if (event == LINK_DOWN) syncOpen_ = false;
    if (event == PEER_RESTART) monitor_.newBootId();
  }

  size_t stateMessage(uint8_t* msg) override
  {
    if (stateTimer_.due(nowMs_))
      return link.unreliable(MSG_STATE_MIN, &state, sizeof(state), msg);
    if (inputsTimer_.due(nowMs_)) {
      uint8_t p[Inputs::MAX_LEN];
      return link.unreliable(MSG_ST_INPUTS, p, inputs.write(p), msg);
    }
    return 0;
  }

 private:
  Buffer image_;
  UiMonitor monitor_;
  StubTimer stateTimer_;
  StubTimer inputsTimer_;
  SyncBegin sync_;
  bool syncOpen_ = false;

  bool commit(uint16_t txn)
  {
    if (!syncOpen_ || txn != sync_.txn) return true;  // no reply
    if (link.replyRoom() == 0) return false;
    syncOpen_ = false;
    const uint32_t crc = stubCrc32(image_.data, sync_.len);
    const uint8_t result = crc == sync_.crc32 ? SYNC_OK : SYNC_CRC;
    const SyncAck ack = {txn, result, crc, 0};
    return link.reply(MSG_SYNC_ACK, &ack, sizeof(ack));
  }
};

class LoaderStub final : public Stub
{
 public:
  // image receives the firmware
  explicit LoaderStub(Buffer image) : Stub(RT_BOOT), image_(image)
  {
    cfg.entry = ENTRY_UPDATE_CMD;
  }

  void start(uint32_t nowMs)
  {
    startLink(nowMs);
    open_ = false;
  }

 protected:
  bool handle(const Msg& m) override
  {
    // Each of the three can produce one reply
    if (link.replyRoom() == 0) return false;
    switch (m.type) {
      case MSG_FW_BEGIN:
        begin_ = read<FwBegin>(m);
        next_ = 0;
        open_ = begin_.size <= image_.size;
        status(open_ ? FW_OK : FW_BOUNDS);
        break;
      case MSG_FW_DATA: {
        if (!open_) break;  // after an error, until the next FW_BEGIN
        const uint32_t n = m.len - sizeof(FwData);
        const uint32_t offset = read<FwData>(m).offset;
        if (offset == next_ &&
            store(image_, begin_.size, offset, m.p + sizeof(FwData), n)) {
          next_ += n;
        } else {
          open_ = false;
          status(FW_BOUNDS);
        }
        break;
      }
      case MSG_FW_END:
        if (!open_) break;
        open_ = false;
        if (next_ != begin_.size)
          status(FW_BOUNDS);
        else
          status(stubCrc32(image_.data, next_) == begin_.crc32 ? FW_OK
                                                               : FW_CRC);
        break;
    }
    return true;
  }

  void linkEvent(LinkEvent event) override
  {
    if (event == LINK_DOWN) open_ = false;
  }

  size_t stateMessage(uint8_t*) override { return 0; }

 private:
  Buffer image_;
  FwBegin begin_;
  uint32_t next_ = 0;
  bool open_ = false;

  void status(FwCode code)
  {
    const FwStatus s = {code};
    link.reply(MSG_FW_STATUS, &s, sizeof(s));
  }
};

// Contents of LUAMIX_OUT
struct LuamixTable {
  uint8_t data[sizeof(LuamixOut) +
               PROTO_SCRIPTS * (sizeof(LuamixScript) +
                                PROTO_SCRIPT_OUTPUTS * sizeof(int16_t))] = {};
  uint8_t len = sizeof(LuamixOut);

  // In the order of the scripts. False: too many outputs, nothing is added
  bool add(uint8_t script, uint8_t state, const int16_t* outputs, uint8_t n)
  {
    if (n > PROTO_SCRIPT_OUTPUTS) return false;
    LuamixOut head;
    memcpy(&head, data, sizeof(head));
    head.mask |= 1 << script;
    memcpy(data, &head, sizeof(head));
    const LuamixScript entry = {state, n};
    memcpy(data + len, &entry, sizeof(entry));
    len += sizeof(entry);
    memcpy(data + len, outputs, n * sizeof(int16_t));
    len += n * sizeof(int16_t);
    return true;
  }
};

// Keeps what it receives and the state of its requests, but decides nothing:
// the caller sends the requests and reacts to their end.
class UiStub final : public Stub
{
 public:
  static constexpr uint8_t MAX_REQUESTS = 4;
  static constexpr uint8_t MAX_EVENTS = 8;
  static constexpr uint8_t MAX_SYNC_DATA = 224;  // bytes in one SYNC_DATA
  static constexpr uint16_t MAX_OWNED =
      PROTO_FLIGHT_MODES * (PROTO_TRIMS + PROTO_GVARS) +
      PROTO_LOGICAL_SWITCHES + PROTO_CHANNELS;

  struct Telem {
    TelemItem item;
    uint8_t n;  // number of cells or characters
    uint8_t tail[PROTO_SENSOR_TEXT];
  };

  // Last state messages
  Inputs inputs = {};
  uint32_t inputsMs = 0;
  uint32_t inputsCount = 0;
  StateMin state = {};
  uint32_t stateCount = 0;
  StateSummary summary = {};
  StFast fast = {};
  StTimers timers = {};
  StSlow slow = {};
  RelEntry sub = {};  // ST_SUB as received
  Telem telem[PROTO_SENSORS] = {};
  uint32_t telemCount = 0;  // received items

  uint32_t pingCount = 0;
  uint32_t pongCount = 0;
  uint32_t roundTripMs = 0;  // of the last PONG

  // The last EV_* messages, number i is in events[i % MAX_EVENTS]
  RelEntry events[MAX_EVENTS] = {};
  uint32_t eventCount = 0;
  uint32_t rangeErrors = 0;   // EV_CONFIG_PATCH outside of the buffer
  // Of the last EV_CONFIG_PATCH or STATE_SUMMARY
  uint16_t patchSeqSeen = 0;

  // Collected OWNED_DUMP, valid if dumpComplete
  OwnedValue dump[MAX_OWNED] = {};
  uint16_t dumpCount = 0;
  uint32_t dumpModelId = 0;
  bool dumpComplete = false;

  RelEntry answer = {};   // to the last request that ended with one
  uint32_t timeouts = 0;  // requests that ended without an answer

  // Set by the caller, sent in the heartbeats
  uint8_t uiState = UI_RUNNING;
  uint8_t luaState = 0;
  bool loopRuns = true;   // false: the main loop hangs, the link does not
  bool activity = false;  // the next message reports it

  // patches receives EV_CONFIG_PATCH
  explicit UiStub(Buffer patches) : Stub(UI), patches_(patches) {}

  void setLoopCounter(uint32_t value) { loopCounter_ = value; }

  void start(uint32_t nowMs)
  {
    startLink(nowMs);
    heartbeatTimer_.start(nowMs, 50);
    pingTimer_.start(nowMs, 1000);
    endAll();
  }

  // Sends a message that gets an answer: CMD, PASSTHRU_OPEN, OWNED_DUMP_REQ,
  // SYNC_BEGIN, SYNC_COMMIT, FW_BEGIN or FW_END. False: not sent, because the
  // link refuses it, too many requests are open or the answer to an open one
  // would look the same. An OWNED_DUMP_REQ can be repeated.
  // Send CMD_CONFIRM_CANCEL with link.send(), it is always allowed.
  bool request(uint8_t type, const void* payload, uint8_t len)
  {
    const Msg m = {type, (const uint8_t*)payload, len};
    const uint8_t expected = answerType(type);
    if (!expected || !checkMsg(RT, false, CH_REL, m)) return false;
    Request* r = find(expected, idOf(m));
    if (r && type != MSG_OWNED_DUMP_REQ) return false;
    if (!r) r = find(0, 0);
    if (!r || !link.send(type, payload, len)) return false;
    *r = {type, expected, idOf(m), confirmOp(m), false, 0, timeoutOf(type)};
    return true;
  }

  // Number of requests without an answer. A timeout and a link reset end them,
  // too.
  uint8_t waiting() const
  {
    uint8_t n = 0;
    for (const Request& r : requests_) n += r.answer != 0;
    return n;
  }

  // Sends an image, one at a time. poll() queues the data as there is room, so
  // the image must not change until the request ends.
  bool push(uint8_t target, uint32_t modelId, const Buffer& image)
  {
    if (pushing_ || image.size > UINT16_MAX) return false;
    const SyncBegin begin = {(uint16_t)(txn_ + 1),
                             target,
                             modelId,
                             patchSeqSeen,
                             (uint16_t)image.size,
                             stubCrc32(image.data, image.size)};
    if (!request(MSG_SYNC_BEGIN, &begin, sizeof(begin))) return false;
    txn_++;
    image_ = image;
    pushed_ = 0;
    pushing_ = true;
    return true;
  }

  bool ownedWrite(uint32_t modelId, const OwnedValue* values, uint8_t n)
  {
    uint8_t p[MAX_PAYLOAD];
    const OwnedList list = {modelId, n};
    const uint32_t len = sizeof(list) + n * sizeof(OwnedValue);
    if (len > sizeof(p)) return false;
    memcpy(p, &list, sizeof(list));
    memcpy(p + sizeof(list), values, n * sizeof(OwnedValue));
    return link.send(MSG_OWNED_WRITE, p, len);
  }

  bool subscribe(uint8_t token, uint8_t mask)
  {
    const CmdOneArg cmd = {CMD_SUBSCRIBE, token, mask};
    return request(MSG_CMD, &cmd, sizeof(cmd));
  }

  bool passthruOpen(uint8_t token, uint8_t port, uint32_t baud)
  {
    const PassthruOpen open = {token, port, baud};
    return request(MSG_PASSTHRU_OPEN, &open, sizeof(open));
  }

  // Sends the outputs of one script with the next poll(). Not acknowledged; a
  // later call replaces one that was not sent.
  void luamixOut(uint8_t script, uint8_t scriptState, const int16_t* outputs,
                 uint8_t n)
  {
    LuamixTable table;
    if (table.add(script, scriptState, outputs, n)) luamixOut(table);
  }

  // The same with several scripts
  void luamixOut(const LuamixTable& table) { luamix_ = table; }

 protected:
  bool handle(const Msg& m) override
  {
    if (m.type >= MSG_EV_AUDIO && m.type <= MSG_EV_MULTI_LIST)
      copy(events[eventCount++ % MAX_EVENTS], m);
    switch (m.type) {
      case MSG_ST_INPUTS:
        inputs.read(m.p);
        inputsMs = nowMs_;
        inputsCount++;
        break;
      case MSG_STATE_MIN:
        state = read<StateMin>(m);
        stateCount++;
        break;
      case MSG_STATE_SUMMARY:
        summary = read<StateSummary>(m);
        patchSeqSeen = summary.patchSeq;
        break;
      case MSG_ST_FAST:
        fast = read<StFast>(m);
        break;
      case MSG_ST_TIMERS:
        timers = read<StTimers>(m);
        break;
      case MSG_ST_SLOW:
        slow = read<StSlow>(m);
        break;
      case MSG_ST_SUB:
        copy(sub, m);
        break;
      case MSG_ST_TELEM:
        readTelem(m);
        break;
      case MSG_PONG:
        roundTripMs = nowMs_ - read<Ping>(m).t;
        pongCount++;
        break;
      case MSG_EV_CONFIG_PATCH: {
        const EvConfigPatch patch = read<EvConfigPatch>(m);
        patchSeqSeen = patch.patchSeq;
        if (!store(patches_, patches_.size, patch.offset, m.p + sizeof(patch),
                   patch.len))
          rangeErrors++;
        break;
      }
      case MSG_EV_CONFIRM_REQ: {
        const EvConfirmReq req = read<EvConfirmReq>(m);
        for (Request& r : requests_) {
          if (!r.answer || r.op != req.op) continue;
          r.startMs = nowMs_;
          r.timeoutMs = req.timeoutS * 1000 + 2000;
        }
        break;
      }
      case MSG_OWNED_DUMP:
        if (collectDump(m)) answered(m);
        break;
      case MSG_FW_STATUS:
        // Another one follows after the key press
        if (read<FwStatus>(m).code != FW_NEED_PRESS) answered(m);
        break;
      case MSG_CMD_RESULT:
      case MSG_SYNC_ACK:
        answered(m);
        break;
    }
    return true;
  }

  void linkEvent(LinkEvent event) override
  {
    if (event == LINK_DOWN) endAll();
  }

  void sent(const Msg& m) override
  {
    for (Request& r : requests_) {
      if (!r.answer || r.sent || r.type != m.type || r.id != idOf(m)) continue;
      r.sent = true;
      r.startMs = nowMs_;
    }
  }

  size_t stateMessage(uint8_t* msg) override
  {
    if (loopRuns) loopCounter_++;
    checkTimeouts();
    if (pushing_) continuePush();
    if (heartbeatTimer_.due(nowMs_)) {
      const UiHeartbeat h = {uiState, luaState, loopCounter_};
      return link.unreliable(MSG_UI_HEARTBEAT, &h, sizeof(h), msg);
    }
    if (pingTimer_.due(nowMs_)) {
      const Ping ping = {nowMs_};
      const size_t len = link.unreliable(MSG_PING, &ping, sizeof(ping), msg);
      if (len) pingCount++;
      return len;
    }
    if (luamix_.len) {
      const uint8_t len = luamix_.len;
      luamix_.len = 0;
      return link.unreliable(MSG_LUAMIX_OUT, luamix_.data, len, msg);
    }
    if (activity) {
      activity = false;
      return link.unreliable(MSG_UI_ACTIVITY, nullptr, 0, msg);
    }
    return 0;
  }

 private:
  struct Request {
    uint8_t type;
    uint8_t answer;  // type of the answer, 0: the entry is free
    uint16_t id;     // token or txn
    uint8_t op;      // ConfirmOp, 0: needs no confirmation
    bool sent;       // the timeout starts when the message is sent
    uint32_t startMs;
    uint32_t timeoutMs;  // 0: none
  };

  Buffer patches_;
  StubTimer heartbeatTimer_;
  StubTimer pingTimer_;
  uint32_t loopCounter_ = 0;
  Request requests_[MAX_REQUESTS] = {};

  // Push in progress
  Buffer image_ = {};
  uint32_t pushed_ = 0;  // queued bytes
  uint16_t txn_ = 0;
  bool pushing_ = false;
  bool collecting_ = false;  // a dump has begun
  uint8_t nextPart_ = 0;

  LuamixTable luamix_ = {{}, 0};  // len 0: nothing to send

  static void copy(RelEntry& to, const Msg& m)
  {
    to.type = m.type;
    to.len = m.len;
    if (m.len) memcpy(to.payload, m.p, m.len);
  }

  static uint8_t answerType(uint8_t request)
  {
    switch (request) {
      case MSG_CMD:
      case MSG_PASSTHRU_OPEN:
        return MSG_CMD_RESULT;
      case MSG_OWNED_DUMP_REQ:
        return MSG_OWNED_DUMP;
      case MSG_SYNC_BEGIN:
      case MSG_SYNC_COMMIT:
        return MSG_SYNC_ACK;
      case MSG_FW_BEGIN:
      case MSG_FW_END:
        return MSG_FW_STATUS;
      default:
        return 0;
    }
  }

  static uint32_t timeoutOf(uint8_t request)
  {
    switch (request) {
      case MSG_OWNED_DUMP_REQ:
        return 0;
      case MSG_FW_BEGIN:
        return 35000;
      case MSG_FW_END:
        return 5000;
      default:
        return 2000;
    }
  }

  // The token or txn that a request and its answer have in common
  static uint16_t idOf(const Msg& m)
  {
    switch (m.type) {
      case MSG_CMD:
        return read<Cmd>(m).token;
      case MSG_PASSTHRU_OPEN:
        return read<PassthruOpen>(m).token;
      case MSG_CMD_RESULT:
        return read<CmdResult>(m).token;
      case MSG_SYNC_BEGIN:
        return read<SyncBegin>(m).txn;
      case MSG_SYNC_COMMIT:
        return read<SyncCommit>(m).txn;
      case MSG_SYNC_ACK:
        return read<SyncAck>(m).txn;
      default:
        return 0;
    }
  }

  static uint8_t confirmOp(const Msg& m)
  {
    if (m.type == MSG_PASSTHRU_OPEN) return OP_PASSTHROUGH;
    if (m.type != MSG_CMD) return 0;
    switch (read<Cmd>(m).cmdId) {
      case CMD_REBOOT:
        return read<CmdReboot>(m).target == REBOOT_LOADER ? OP_UPDATE
                                                          : OP_REBOOT;
      case CMD_BRIDGE:
        return OP_BRIDGE;
      case CMD_MODULE_BOOT:
        return OP_MODULE_BOOT;
      default:
        return 0;
    }
  }

  // find(0, 0) returns a free entry
  Request* find(uint8_t answerType, uint16_t id)
  {
    for (Request& r : requests_)
      if (r.answer == answerType && r.id == id) return &r;
    return nullptr;
  }

  void answered(const Msg& m)
  {
    Request* r = find(m.type, idOf(m));
    if (!r) return;
    end(*r);
    copy(answer, m);
  }

  void end(Request& r)
  {
    if (pushing_ && r.type == MSG_SYNC_BEGIN && r.id == txn_) {
      pushing_ = false;
      link.dropQueued([](const Msg& m) {
        return m.type == MSG_SYNC_BEGIN || m.type == MSG_SYNC_DATA ||
               m.type == MSG_SYNC_COMMIT;
      });
    }
    r = {};
  }

  void endAll()
  {
    for (Request& r : requests_) r = {};
    pushing_ = false;
    collecting_ = false;
  }

  void checkTimeouts()
  {
    for (Request& r : requests_) {
      if (!r.answer || !r.sent || !r.timeoutMs) continue;
      if (nowMs_ - r.startMs < r.timeoutMs) continue;
      end(r);
      timeouts++;
    }
  }

  // Queues data until the FIFO is full, the commit comes last
  void continuePush()
  {
    while (pushed_ < image_.size) {
      uint8_t p[MAX_PAYLOAD];
      const SyncData head = {txn_, (uint16_t)pushed_};
      uint32_t n = image_.size - pushed_;
      if (n > MAX_SYNC_DATA) n = MAX_SYNC_DATA;
      memcpy(p, &head, sizeof(head));
      memcpy(p + sizeof(head), image_.data + pushed_, n);
      if (!link.send(MSG_SYNC_DATA, p, sizeof(head) + n)) return;
      pushed_ += n;
    }
    const SyncCommit commit = {txn_};
    if (pushed_ == image_.size &&
        link.send(MSG_SYNC_COMMIT, &commit, sizeof(commit)))
      pushed_++;  // nothing left to queue
  }

  // m is a checked message
  void readTelem(const Msg& m)
  {
    for (uint32_t pos = 0; pos < m.len;) {
      Telem t = {};
      memcpy(&t.item, m.p + pos, sizeof(t.item));
      pos += sizeof(t.item);
      uint8_t size = 0;
      switch (t.item.kind) {
        case TELEM_CELLS:
          t.n = m.p[pos++];
          size = t.n * sizeof(uint16_t);
          break;
        case TELEM_GPS:
          size = TELEM_GPS_SIZE;
          break;
        case TELEM_DATETIME:
          size = TELEM_DATETIME_SIZE;
          break;
        case TELEM_TEXT:
          t.n = m.p[pos++];
          size = t.n;
          break;
      }
      memcpy(t.tail, m.p + pos, size);
      pos += size;
      telem[t.item.idx] = t;
      telemCount++;
    }
  }

  // True at the last part of a complete dump
  bool collectDump(const Msg& m)
  {
    const OwnedDump d = read<OwnedDump>(m);
    if (d.part == 0) {
      collecting_ = true;
      dumpComplete = false;
      dumpModelId = d.modelId;
      dumpCount = 0;
      nextPart_ = 0;
    }
    if (!collecting_ || d.part != nextPart_ || d.modelId != dumpModelId ||
        d.n > MAX_OWNED - dumpCount) {
      collecting_ = false;
      return false;
    }
    memcpy(dump + dumpCount, m.p + sizeof(d), d.n * sizeof(OwnedValue));
    dumpCount += d.n;
    nextPart_++;
    if (!d.last) return false;
    collecting_ = false;
    dumpComplete = true;
    return true;
  }
};

}  // namespace rtif
