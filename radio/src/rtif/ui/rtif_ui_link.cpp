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

#include "rtif/ui/rtif_ui_link.h"

#include <string.h>

#include <algorithm>

namespace rtif
{

void UiLink::Buttons::set(uint32_t pressed)
{
  blocked &= pressed;
  word = pressed & ~blocked;
}

void UiLink::Buttons::release()
{
  blocked = ~0u;
  word = 0;
}

// ---- Link thread. The callbacks of link_ run with the mutex.

void UiLink::start(const UiLinkConfig& cfg, uint32_t bootId, uint32_t nowMs)
{
  std::lock_guard<std::mutex> lock(mutex_);
  cfg_ = cfg;
  nowMs_ = nowMs;
  heartbeatMs_ = nowMs;
  assembler_ = {};
  // init() does not report the end of the old session
  onLink(this, LINK_DOWN);

  LinkConfig link = {};
  link.role = UI;
  memcpy(link.buildId, cfg.buildId, sizeof(link.buildId));
  link.debugBuild = cfg.debugBuild;
  link.bootId = bootId;
  link.fifo = fifo_;
  link.fifoSize = sizeof(fifo_) / sizeof(fifo_[0]);
  link.ctx = this;
  link.onMsg = onMsg;
  link.onLink = onLink;
  link.onSent = onSent;
  link_.init(link, nowMs);
}

void UiLink::rxByte(uint8_t byte, uint32_t nowMs)
{
  size_t len;
  const uint8_t* msg = assembler_.push(byte, len);
  if (!msg) return;
  std::lock_guard<std::mutex> lock(mutex_);
  nowMs_ = nowMs;
  link_.rx(msg, len, nowMs);
}

void UiLink::update(uint32_t nowMs)
{
  std::lock_guard<std::mutex> lock(mutex_);
  nowMs_ = nowMs;
  if (!lost_ && nowMs - fastMs_ >= RT_ALIVE_MS) {
    lost_ = true;
    keys_.release();
    trims_.release();
  }
  peer_ = !link_.up()           ? PEER_NONE
          : !link_.buildMatch() ? PEER_OTHER_BUILD
                                : PEER_UP;

  for (Open& open : open_) {
    if (open.sent && nowMs - open.sentMs >= REQUEST_TIMEOUT_MS)
      close(open, Result::NO_ANSWER);
  }
  // Without a place for the entry, this happens later
  if (push_.begun && nowMs - beginMs_ >= PUSH_TIMEOUT_MS)
    endPush({push_.begin.txn, PUSH_TIMEOUT, 0, 0});
  if (tunnelSent_ && nowMs - tunnelMs_ >= TUNNEL_MS) tunnelSent_ = false;
  if (peer_ != PEER_UP) return;
  sendPush();
  sendRequests();
  // Leaves the places for the open requests
  if (tunnelLen_ && tunnelCredit_ && !tunnelSent_ &&
      link_.room() > OPEN_REQUESTS) {
    link_.send(MSG_TUN_TELEM_TX, tunnel_, tunnelLen_);
    tunnelLen_ = 0;
  }
}

size_t UiLink::tx(uint8_t* wire, uint32_t nowMs)
{
  std::lock_guard<std::mutex> lock(mutex_);
  nowMs_ = nowMs;
  uint8_t msg[MAX_MSG];
  size_t len = 0;
  if (nowMs - heartbeatMs_ >= HEARTBEAT_MS) {
    heartbeatMs_ = nowMs;
    len = link_.unreliable(MSG_UI_HEARTBEAT, &heartbeat_, sizeof(heartbeat_),
                           msg);
    luamixDue_ = true;
  }
  if (!len && luamixDue_) {
    luamixDue_ = false;
    if (luamixLen_ && nowMs - loopMs_ < LOOP_ALIVE_MS)
      len = link_.unreliable(MSG_LUAMIX_OUT, luamix_, luamixLen_, msg);
  }
  if (!len && activity_ && peer_ == PEER_UP &&
      nowMs - activityMs_ >= ACTIVITY_MS) {
    activity_ = false;
    activityMs_ = nowMs;
    len = link_.unreliable(MSG_UI_ACTIVITY, nullptr, 0, msg);
  }
  if (!len) len = link_.tx(msg, nowMs);
  return len ? encodeFrame(msg, len, wire) : 0;
}

bool UiLink::onMsg(void* ctx, const Msg& m)
{
  UiLink& self = *(UiLink*)ctx;
  switch (m.type) {
    case MSG_CMD_RESULT: {
      const CmdResult& result = *(const CmdResult*)m.p;
      self.endRequest(result.token, result.status);
      return true;
    }

    case MSG_EV_AUDIO:
      self.cfg_.playEvent(((const EvAudio*)m.p)->event);
      return true;

    case MSG_SYNC_ACK: {
      const SyncAck& ack = *(const SyncAck*)m.p;
      // A late one of a push that has ended is dropped
      return self.push_.state != Push::OPEN ||
             ack.txn != self.push_.begin.txn || self.endPush(ack);
    }

    case MSG_STATE_MIN:
      memcpy(&self.stateMin_, m.p, sizeof(self.stateMin_));
      self.hasStateMin_ = true;
      self.stateMinMs_ = self.nowMs_;
      return true;

    case MSG_ST_FAST:
      self.fastMs_ = self.nowMs_;
      self.lost_ = false;
      break;

    case MSG_ST_INPUTS: {
      StInputsTail tail;
      memcpy(&tail, m.p + m.len - sizeof(tail), sizeof(tail));
      self.keys_.set(tail.keys);
      self.trims_.set(tail.trims);
      break;
    }
  }
  return self.add(m);
}

void UiLink::onLink(void* ctx, LinkEvent event)
{
  UiLink& self = *(UiLink*)ctx;
  switch (event) {
    case LINK_UP:
      self.subscribeDue_ = self.subscription_;
      break;

    case LINK_DOWN:
      self.session_++;
      self.peer_ = PEER_NONE;  // no request() from now on
      self.hasStateMin_ = false;
      self.luamixLen_ = 0;
      self.tunnelLen_ = 0;
      self.tunnelBusy_ = false;
      // tunnelSent_ stays: the distance to the last frame counts on
      self.clearPush();
      self.endAll();
      self.resetDue_ = true;
      self.addLinkReset();
      break;

    case PEER_RESTART:
      break;
  }
}

// The timeout of a request counts from here
void UiLink::onSent(void* ctx, const Msg& m, uint8_t)
{
  UiLink& self = *(UiLink*)ctx;
  if (m.type == MSG_TUN_TELEM_TX) {
    self.tunnelBusy_ = false;
    self.tunnelSent_ = true;
    self.tunnelMs_ = self.nowMs_;
  }
  if (m.type >= MSG_SYNC_BEGIN && m.type <= MSG_SYNC_COMMIT)
    self.push_.queued = false;
  if (m.type == MSG_SYNC_BEGIN) {
    self.push_.begun = self.pushed_ = true;
    self.beginMs_ = self.nowMs_;
  }
  if (m.type != MSG_CMD) return;
  for (Open& open : self.open_) {
    if (!open.used || open.token != ((const Cmd*)m.p)->token) continue;
    open.sent = true;
    open.sentMs = self.nowMs_;
  }
}

UiLink::Entry& UiLink::at(int i)
{
  return entries_[(first_ + i) % (RELIABLE_ENTRIES + STATE_ENTRIES)];
}

bool UiLink::add(const Msg& m)
{
  // No message may pass the link reset before it
  if (m.type != LINK_RESET) addLinkReset();
  const bool reliable = m.type == MSG_STATE_SUMMARY ||
                        m.type >= MSG_EV_AUDIO;  // of the types from the RT
  // The packets of a module must not take all places while nobody reads
  const int limit =
      m.type == MSG_TUN_TELEM_RX ? STATE_ENTRIES / 2 : STATE_ENTRIES;
  if ((resetDue_ && m.type != LINK_RESET) ||
      (reliable ? reliable_ == RELIABLE_ENTRIES
                : count_ - reliable_ >= limit)) {
    reliable ? counters_.refused++ : counters_.dropped++;
    return false;
  }
  Entry& entry = at(count_++);
  reliable_ += reliable;
  queued_++;
  entry.session = session_;
  entry.ms = nowMs_;
  entry.reliable = reliable;
  entry.type = m.type;
  entry.len = m.len;
  if (m.len) memcpy(entry.payload, m.p, m.len);
  return true;
}

void UiLink::addLinkReset()
{
  if (resetDue_ && reliable_ < RELIABLE_ENTRIES) {
    resetDue_ = false;
    add({LINK_RESET, nullptr, 0});
  }
}

// ---- Push

// False: no place for the entry
bool UiLink::endPush(const SyncAck& ack)
{
  if (!add({MSG_SYNC_ACK, (const uint8_t*)&ack, sizeof(ack)})) return false;
  clearPush();
  return true;
}

void UiLink::clearPush()
{
  if (push_.queued) {
    link_.dropQueued([](const Msg& m) {
      return m.type >= MSG_SYNC_BEGIN && m.type <= MSG_SYNC_COMMIT;
    });
  }
  push_.state = Push::NONE;
  push_.begun = push_.queued = push_.complete = false;
}

// Queues its next frame
void UiLink::sendPush()
{
  if (push_.state == Push::HELD) {
    if (openCount() == OPEN_REQUESTS ||
        (pushed_ && nowMs_ - beginMs_ < PUSH_MS))
      return;
    push_.state = Push::OPEN;
    push_.offset = 0;
    push_.begin.txn = ++txn_;
    push_.queued =
        link_.send(MSG_SYNC_BEGIN, &push_.begin, sizeof(push_.begin));
    return;
  }
  if (push_.state != Push::OPEN || push_.queued || push_.complete) return;

  if (push_.offset == push_.begin.len) {
    const SyncCommit commit = {push_.begin.txn};
    push_.queued = push_.complete =
        link_.send(MSG_SYNC_COMMIT, &commit, sizeof(commit));
    return;
  }
  uint8_t frame[sizeof(SyncData) + PROTO_SYNC_DATA];
  const SyncData head = {push_.begin.txn, push_.offset};
  const uint8_t len =
      std::min<int>(PROTO_SYNC_DATA, push_.begin.len - push_.offset);
  memcpy(frame, &head, sizeof(head));
  memcpy(frame + sizeof(head), push_.image + push_.offset, len);
  push_.queued = link_.send(MSG_SYNC_DATA, frame, sizeof(head) + len);
  push_.offset += len;
}

int UiLink::openCount() const
{
  int count = push_.state == Push::OPEN;
  for (const Open& open : open_) count += open.used;
  return count;
}

// ---- Requests

void UiLink::sendRequests()
{
  if (subscribeDue_) {
    const CmdOneArg cmd = {CMD_SUBSCRIBE, 0, subscription_};
    Request request = {sizeof(cmd), {}};
    memcpy(request.cmd, &cmd, sizeof(cmd));
    if (!sendRequest(request)) return;
    subscribeDue_ = false;
  }
  while (heldCount_ && sendRequest(held_[firstHeld_])) {
    firstHeld_ = (firstHeld_ + 1) % HELD_REQUESTS;
    heldCount_--;
  }
}

uint8_t UiLink::Request::arg() const
{
  const uint8_t offset = offsetof(CmdOneArg, arg);
  return len > offset ? cmd[offset] : 0;
}

// False: it has to wait
bool UiLink::sendRequest(Request request)
{
  if (openCount() == OPEN_REQUESTS) return false;
  for (Open& open : open_) {
    if (open.used) continue;
    Cmd* cmd = (Cmd*)request.cmd;
    cmd->token = ++token_;
    open = {true, false, cmd->token, cmd->cmdId, request.arg(), 0};
    // The FIFO has a place for each open request, so this fails only for a
    // message that the RT would drop
    if (!link_.send(MSG_CMD, request.cmd, request.len))
      close(open, STATUS_EINVAL);
    return true;
  }
  return false;
}

void UiLink::endRequest(uint8_t token, uint8_t status)
{
  for (Open& open : open_)
    if (open.used && open.token == token) close(open, status);
}

void UiLink::close(Open& open, uint8_t status)
{
  open.used = open.sent = false;
  addResult(open.cmdId, open.arg, status);
}

void UiLink::endAll()
{
  for (Open& open : open_)
    if (open.used) close(open, Result::NO_ANSWER);
  for (; heldCount_; heldCount_--) {
    const Request& request = held_[firstHeld_];
    addResult(((Cmd*)request.cmd)->cmdId, request.arg(), Result::NO_ANSWER);
    firstHeld_ = (firstHeld_ + 1) % HELD_REQUESTS;
  }
}

void UiLink::addResult(uint8_t cmdId, uint8_t arg, uint8_t status)
{
  if (cmdId == CMD_SUBSCRIBE) {  // not from request()
    if (status == Result::NO_ANSWER) subscribeDue_ = true;
    return;
  }
  results_[(firstResult_ + resultCount_++) % REQUESTS] = {cmdId, arg, status,
                                                          queued_};
}

bool UiLink::stateMin(StateMin& state)
{
  std::lock_guard<std::mutex> lock(mutex_);
  state = stateMin_;
  return hasStateMin_ && nowMs_ - stateMinMs_ < STATE_MIN_MS;
}

// ---- Main loop

void UiLink::setHeartbeat(const UiHeartbeat& heartbeat)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (heartbeat.uiLoopCounter != heartbeat_.uiLoopCounter) loopMs_ = nowMs_;
  heartbeat_ = heartbeat;
}

void UiLink::setLuamix(const uint8_t* payload, uint8_t len)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (!mayRequest()) len = 0;
  if (len == luamixLen_ && (!len || !memcmp(luamix_, payload, len))) return;
  if (len) memcpy(luamix_, payload, len);
  luamixLen_ = len;
  luamixDue_ = true;
}

// They belong to the settings of the UI, which do not exist during a load
static bool waitsForTheLoad(uint8_t type)
{
  switch (type) {
    case MSG_STATE_SUMMARY:
    case MSG_EV_POPUP:
    case MSG_EV_OWNED:
    case MSG_EV_CONFIG_PATCH:
    case MSG_OWNED_DUMP:
    case UiLink::LINK_RESET:
      return true;
    default:
      return false;
  }
}

bool UiLink::take(Entry& entry, bool loading)
{
  std::lock_guard<std::mutex> lock(mutex_);
  int i = 0;
  while (loading && i < count_ && waitsForTheLoad(at(i).type)) i++;
  if (i == count_) return false;
  entry = at(i);
  for (; i; i--) at(i) = at(i - 1);
  first_ = (first_ + 1) % (RELIABLE_ENTRIES + STATE_ENTRIES);
  count_--;
  reliable_ -= entry.reliable;
  if (entry.type == LINK_RESET) takenSession_ = entry.session;
  addLinkReset();
  return true;
}

bool UiLink::mayRequest() const
{
  return peer_ == PEER_UP && takenSession_ == session_;
}

bool UiLink::accept(const void* cmd, uint8_t len)
{
  if (!mayRequest() || heldCount_ == HELD_REQUESTS || unfinished_ == REQUESTS)
    return false;
  Request& request = held_[(firstHeld_ + heldCount_++) % HELD_REQUESTS];
  request.len = len;
  memcpy(request.cmd, cmd, len);
  unfinished_++;
  return true;
}

// A script can write a sensor faster than the RT takes the values. It keeps the
// place: if the later value went to the end, the last ones of many sensors
// would never be sent. But a value must not pass a command that clears it.
bool UiLink::requestLatest(const CmdTelemValue& cmd)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (!mayRequest()) return false;
  for (int i = heldCount_ - 1; i >= 0; i--) {
    uint8_t* held = held_[(firstHeld_ + i) % HELD_REQUESTS].cmd;
    const uint8_t cmdId = held[offsetof(Cmd, cmdId)];
    if (cmdId == CMD_TELEM || cmdId == CMD_FLIGHT_RESET) break;
    if (cmdId == CMD_TELEM_VALUE &&
        held[offsetof(CmdTelemValue, idx)] == cmd.idx &&
        held[offsetof(CmdTelemValue, unit)] == cmd.unit) {
      memcpy(held, &cmd, sizeof(cmd));
      return true;
    }
  }
  return accept(&cmd, sizeof(cmd));
}

// Also counts the results that the main loop has not taken yet, because they
// take places too
bool UiLink::luaMayRequest()
{
  std::lock_guard<std::mutex> lock(mutex_);
  return mayRequest() && unfinished_ < LUA_REQUESTS;
}

bool UiLink::takeResult(Result& result)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (!resultCount_) return false;
  const uint32_t taken = queued_ - count_;
  if ((int32_t)(results_[firstResult_].after - taken) > 0) return false;
  result = results_[firstResult_];
  firstResult_ = (firstResult_ + 1) % REQUESTS;
  resultCount_--;
  unfinished_--;
  return true;
}

// Leaves the places for the open requests
bool UiLink::send(uint8_t type, const void* payload, uint8_t len)
{
  std::lock_guard<std::mutex> lock(mutex_);
  return mayRequest() && link_.room() > OPEN_REQUESTS &&
         link_.send(type, payload, len);
}

bool UiLink::push(const SyncBegin& begin, const void* image)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (!mayRequest() || push_.state != Push::NONE || begin.len > IMAGE_SIZE)
    return false;
  push_.begin = begin;
  memcpy(push_.image, image, begin.len);
  push_.state = Push::HELD;
  return true;
}

bool UiLink::endForOldModel(bool (*pred)(const uint8_t* cmd))
{
  std::lock_guard<std::mutex> lock(mutex_);
  for (int i = heldCount_; i > 0; i--) {
    const Request request = held_[firstHeld_];
    firstHeld_ = (firstHeld_ + 1) % HELD_REQUESTS;
    heldCount_--;
    if (pred(request.cmd))
      addResult(((const Cmd*)request.cmd)->cmdId, request.arg(),
                Result::NO_ANSWER);
    else
      held_[(firstHeld_ + heldCount_++) % HELD_REQUESTS] = request;
  }
  if (push_.state == Push::NONE || push_.begun) return false;
  clearPush();
  return true;
}

void UiLink::subscribe(uint8_t mask)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (subscription_ == mask) return;
  subscription_ = mask;
  subscribeDue_ = true;
}

bool UiLink::tunnelReady()
{
  std::lock_guard<std::mutex> lock(mutex_);
  return peer_ == PEER_UP && !tunnelBusy_;
}

bool UiLink::sendTunnel(uint8_t module, const uint8_t* frame, uint8_t len)
{
  if (!len || len > PROTO_TUNNEL_TX) return false;
  // One lock for both, a link reset in between would not drop the frame
  std::lock_guard<std::mutex> lock(mutex_);
  if (peer_ != PEER_UP || tunnelBusy_) return false;
  tunnel_[offsetof(TunTelem, module)] = module;
  memcpy(tunnel_ + sizeof(TunTelem), frame, len);
  tunnelLen_ = sizeof(TunTelem) + len;
  tunnelBusy_ = true;
  return true;
}

void UiLink::setTunnelCredit(bool credit)
{
  std::lock_guard<std::mutex> lock(mutex_);
  tunnelCredit_ = credit;
}

void UiLink::resetTunnel()
{
  std::lock_guard<std::mutex> lock(mutex_);
  tunnelCredit_ = false;
  if (!tunnelLen_) return;
  tunnelLen_ = 0;
  tunnelBusy_ = false;
}

uint32_t UiLink::session()
{
  std::lock_guard<std::mutex> lock(mutex_);
  return session_;
}

UiLink::Counters UiLink::counters()
{
  std::lock_guard<std::mutex> lock(mutex_);
  return counters_;
}

}  // namespace rtif
