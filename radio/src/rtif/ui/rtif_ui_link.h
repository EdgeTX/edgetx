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

// The UI end of the link. It keeps what the RT sends until the main loop takes
// it, sends the heartbeat, and sends requests and ends them. It knows no data
// of EdgeTX, no port and no clock.
//
// The link thread owns it and passes the time in milliseconds. The functions
// for the main loop may be called from another thread.

#include <atomic>
#include <mutex>

#include "rtif/rtif_link.h"

namespace rtif
{

// Without ST_FAST for this time, the link is lost
constexpr uint32_t RT_ALIVE_MS = 300;
constexpr uint32_t STATE_MIN_MS = 2000;  // it comes every 500 ms
constexpr uint32_t HEARTBEAT_MS = 50;
constexpr uint32_t REQUEST_TIMEOUT_MS = 2000;
constexpr uint32_t LOOP_ALIVE_MS = 5000;  // as the RT waits for the main loop
constexpr uint32_t ACTIVITY_MS = 500;  // minimum distance of UI_ACTIVITY
constexpr uint32_t TUNNEL_MS = 50;     // minimum distance of TUN_TELEM_TX
constexpr uint32_t PUSH_MS = 250;      // minimum distance of SYNC_BEGIN
constexpr uint32_t PUSH_TIMEOUT_MS = 2000;

struct UiLinkConfig {
  uint8_t buildId[8];
  uint8_t debugBuild;
  // Plays the sound of an EV_AUDIO at once: an alarm must not wait while the
  // main loop is busy. Runs in the link thread.
  void (*playEvent)(uint8_t event);
};

class UiLink
{
 public:
  static constexpr int RELIABLE_ENTRIES = 160;
  static constexpr int STATE_ENTRIES = 96;
  static constexpr int OPEN_REQUESTS = 4;  // the RT accepts more only later
  static constexpr int HELD_REQUESTS = 128;
  static constexpr int REQUESTS = OPEN_REQUESTS + HELD_REQUESTS;
  // Of these, scripts may use so many. The others stay free for the menus.
  static constexpr int LUA_REQUESTS = 112;
  static constexpr int IMAGE_SIZE = 6161;  // of the longest image

  // Type of the entry for a link reset, not a message
  static constexpr uint8_t LINK_RESET = 0xFF;
  // Result of a SYNC_ACK that the RT has not sent
  static constexpr uint8_t PUSH_TIMEOUT = 0xFF;

  struct Entry {
    uint32_t session;  // changes with each link reset
    uint32_t ms;       // time of its arrival
    bool reliable;
    uint8_t type;
    uint8_t len;
    uint8_t payload[MAX_PAYLOAD];
  };

  // The end of a request
  struct Result {
    static constexpr uint8_t NO_ANSWER = 0xFF;
    uint8_t cmdId;
    uint8_t arg;     // the first argument, 0 if there is none
    uint8_t status;  // Status or NO_ANSWER
    uint32_t after;  // number of messages that have arrived before
  };

  enum Peer : uint8_t {
    PEER_NONE,
    PEER_OTHER_BUILD,  // only frozen messages pass
    PEER_UP,
  };

  struct Counters {
    uint32_t dropped;  // state messages without space in the queue
    uint32_t refused;  // reliable messages that the RT has to send again
  };

  // ---- Link thread

  // The upper 24 bits of bootId are random
  void start(const UiLinkConfig& cfg, uint32_t bootId, uint32_t nowMs);
  void rxByte(uint8_t byte, uint32_t nowMs);
  // At least every ms
  void update(uint32_t nowMs);
  // Builds the next frame if there is one, wire holds MAX_WIRE bytes
  size_t tx(uint8_t* wire, uint32_t nowMs);

  // ---- Any thread

  // Keys and trims as the RT reads them, all released while the link is lost. A
  // key that is still pressed when the link returns counts only after it was
  // released, otherwise one press would be two.
  uint32_t keys() const { return keys_.word; }
  uint32_t trims() const { return trims_.word; }
  bool lost() const { return lost_; }
  Peer peer() const { return peer_; }
  // The last STATE_MIN, which comes from every build. False: none for
  // STATE_MIN_MS, so no RT is there. peer() does not tell this: a link stays up
  // until the RT starts again.
  bool stateMin(StateMin& state);

  // ---- Main loop

  // For the heartbeat
  void setHeartbeat(const UiHeartbeat& heartbeat);

  // Outputs of the Lua mixer scripts, a complete LUAMIX_OUT. It is sent at once
  // if it has changed, and with each heartbeat while the main loop runs. len 0:
  // none from now on. A link reset does the same, and none is accepted until
  // the main loop has taken it.
  void setLuamix(const uint8_t* payload, uint8_t len);

  // The oldest message, false: none. LINK_RESET stands between the messages of
  // two sessions. Until it is taken, no request and no push is accepted: the
  // main loop still decides with what it knows of the old session.
  // loading: messages about the settings stay in the queue, with the resets
  // between them.
  bool take(Entry& entry, bool loading = false);

  // cmd is one of the structs of the commands, its token is set here. The
  // function does not wait. False: the RT does not get it. Otherwise it ends
  // with one result, which stays until it is taken.
  template <class T>
  bool request(const T& cmd)
  {
    static_assert(sizeof(T) <= sizeof(Request::cmd), "command is too long");
    std::lock_guard<std::mutex> lock(mutex_);
    return accept(&cmd, sizeof(cmd));
  }
  // Takes the place of a held value of the same sensor and unit if there is
  // one. Then both have only one result.
  bool requestLatest(const CmdTelemValue& cmd);
  bool luaMayRequest();
  // Only after take() has returned all messages that have arrived before it
  bool takeResult(Result& result);

  // A reliable message without an answer that ends it. False: no link, or no
  // place now.
  bool send(uint8_t type, const void* payload, uint8_t len);

  // Sends a copy of an image, without waiting for it. begin.txn is set here.
  // False: no link, or another push is not finished. Otherwise it ends with a
  // SYNC_ACK or a LINK_RESET among the messages, or with endForOldModel().
  bool push(const SyncBegin& begin, const void* image);
  // The main loop loads another model. Ends the held requests for which pred is
  // true, each with a result, and a push that has not begun. True: there was
  // such a push, it ends without a message.
  bool endForOldModel(bool (*pred)(const uint8_t* cmd));

  // Stays valid after a link reset: it is then sent again
  void subscribe(uint8_t mask);

  // The user has used the touch screen, a key or the rotary encoder. Any
  // thread.
  void reportActivity() { activity_ = true; }

  // A frame for the module, len <= PROTO_TUNNEL_TX. It waits here for the
  // distance to the last one and for the credit. False: one is waiting, or no
  // link.
  bool tunnelReady();
  bool sendTunnel(uint8_t module, const uint8_t* frame, uint8_t len);
  void setTunnelCredit(bool credit);
  void resetTunnel();  // without credit, and drops a waiting frame

  // Changes with each link reset
  uint32_t session();

  Counters counters();

 private:
  struct Buttons {
    std::atomic<uint32_t> word{0};
    uint32_t blocked = 0;

    void set(uint32_t pressed);
    void release();
  };

  struct Request {
    uint8_t len;
    uint8_t cmd[sizeof(CmdTelemValue)];  // the longest command
    // The first argument, 0 if there is none
    uint8_t arg() const;
  };

  struct Open {
    bool used;
    bool sent;  // it has its sequence number
    uint8_t token;
    uint8_t cmdId;
    uint8_t arg;
    uint32_t sentMs;
  };

  // An image on its way. From its first frame to its end it counts as an open
  // request, and at most one of its frames is in the FIFO of the link. So this
  // has a place for it, and commands can go in between.
  struct Push {
    enum : uint8_t { NONE, HELD, OPEN } state = NONE;
    bool begun = false;     // SYNC_BEGIN has its sequence number
    bool queued = false;    // a frame is in the FIFO
    bool complete = false;  // SYNC_COMMIT is queued or sent
    uint16_t offset = 0;    // of the next SYNC_DATA
    SyncBegin begin = {};
    uint8_t image[IMAGE_SIZE];
  };

  static bool onMsg(void* ctx, const Msg& m);
  static void onLink(void* ctx, LinkEvent event);
  static void onSent(void* ctx, const Msg& m, uint8_t seq);
  Entry& at(int i);
  bool add(const Msg& m);
  void addLinkReset();
  bool endPush(const SyncAck& ack);
  void clearPush();
  void sendPush();
  int openCount() const;
  void endRequest(uint8_t token, uint8_t status);
  void close(Open& open, uint8_t status);
  void endAll();
  void addResult(uint8_t cmdId, uint8_t arg, uint8_t status);
  bool mayRequest() const;
  bool accept(const void* cmd, uint8_t len);
  void sendRequests();
  bool sendRequest(Request request);

  Assembler assembler_;  // only the link thread uses it

  Buttons keys_;
  Buttons trims_;
  std::atomic<bool> lost_{true};
  std::atomic<Peer> peer_{PEER_NONE};
  std::atomic<bool> activity_{false};

  // Protects all below
  std::mutex mutex_;
  UiLinkConfig cfg_ = {};
  Link link_ = {};
  RelEntry fifo_[OPEN_REQUESTS + 2];  // and for send() and the module
  uint32_t nowMs_ = 0;
  uint32_t session_ = 0;
  uint32_t heartbeatMs_ = 0;
  uint32_t fastMs_ = 0;  // arrival of the last ST_FAST
  bool hasStateMin_ = false;
  uint32_t stateMinMs_ = 0;  // its arrival
  StateMin stateMin_ = {};

  uint32_t activityMs_ = 0;

  UiHeartbeat heartbeat_ = {};
  uint32_t loopMs_ = 0;  // the main loop has run
  uint8_t luamix_[MAX_PAYLOAD];
  uint8_t luamixLen_ = 0;
  bool luamixDue_ = false;
  uint8_t subscription_ = 0;
  bool subscribeDue_ = false;

  Entry entries_[RELIABLE_ENTRIES + STATE_ENTRIES];
  int first_ = 0;
  int count_ = 0;
  int reliable_ = 0;     // of count_
  uint32_t queued_ = 0;  // since the start of the program
  bool resetDue_ = false;      // LINK_RESET has no place yet
  uint32_t takenSession_ = 0;  // of the last LINK_RESET that was taken
  Counters counters_ = {};

  Open open_[OPEN_REQUESTS] = {};
  uint8_t token_ = 0;
  Request held_[HELD_REQUESTS];
  int firstHeld_ = 0;
  int heldCount_ = 0;
  Result results_[REQUESTS];
  int firstResult_ = 0;
  int resultCount_ = 0;
  int unfinished_ = 0;  // accepted requests whose result was not taken yet

  Push push_;
  uint16_t txn_ = 0;
  bool pushed_ = false;   // beginMs_ is valid
  uint32_t beginMs_ = 0;  // sending of the last SYNC_BEGIN

  uint8_t tunnel_[sizeof(TunTelem) + PROTO_TUNNEL_TX];
  uint8_t tunnelLen_ = 0;    // 0: the link has it
  bool tunnelBusy_ = false;  // from a frame until its sequence number
  bool tunnelSent_ = false;  // from then, tunnelMs_, for TUNNEL_MS
  bool tunnelCredit_ = false;
  uint32_t tunnelMs_ = 0;
};

extern UiLink uiLink;

}  // namespace rtif
