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

// Link engine of the RT/UI wire protocol: handshake, sessions, the
// reliable stream, and the monitor that tells the RT whether the UI is alive.
//
// The engine has no locks, no clock and no output callback. One task calls
// all functions of a Link and passes the time in milliseconds. Whenever its
// transmitter is idle, and at least every 1 ms, that task sends a state
// message that is due (unreliable()) or the result of tx().

#include <stddef.h>
#include <stdint.h>

#include "rtif/rtif_frame.h"
#include "rtif/rtif_proto.h"

namespace rtif
{

enum LinkEvent : uint8_t {
  LINK_UP,
  LINK_DOWN,     // link reset
  PEER_RESTART,  // the peer has restarted: the upper 24 bits of its boot ID are
                 // new. Comes after LINK_DOWN if the link was up
};

// One queued reliable message
struct RelEntry {
  uint8_t type;
  uint8_t len;
  uint8_t payload[MAX_PAYLOAD];
};

struct LinkConfig {
  Role role;
  uint8_t buildId[8];
  uint8_t debugBuild;

  // The upper 24 bits must be new at every start of this side. The Link counts
  // its sessions in the low byte. 0 is changed to 1.
  uint32_t bootId;

  // Reported by RT and RT_BOOT only
  uint16_t boardId;
  uint8_t resetCause;
  uint8_t imageValid;
  uint8_t entry;  // BootEntry

  // Queues of reliable messages, storage of the caller. Replies are sent
  // before the FIFO. The UI has no reply queue: null and 0.
  RelEntry* fifo;
  uint8_t fifoSize;
  RelEntry* reply;
  uint8_t replySize;

  // The callbacks get ctx. They may queue messages, but must not call rx(),
  // tx() or init() of the same Link. Msg::p is valid only during the call.
  void* ctx;
  // A valid message, except HELLO, ACK and PING, which the Link handles.
  // False: a reliable message counts as not received, so the peer repeats it.
  // The RT does this if replyRoom() is too small for its replies, the UI if
  // its receive queue is full.
  bool (*onMsg)(void* ctx, const Msg& m);
  void (*onLink)(void* ctx, LinkEvent event);
  // A reliable message is sent for the first time, with this sequence number.
  // May be null.
  void (*onSent)(void* ctx, const Msg& m, uint8_t seq);
};

// Before init(), only send(), reply() and up() may be called, and only if the
// object is all 0 (static storage): it is down and refuses every message.
class Link
{
 public:
  struct Counters {
    uint32_t drops;  // messages that a decoder check dropped
    uint32_t retransmits;
    uint32_t resets;  // sessions that ended
  };

  void init(const LinkConfig& cfg, uint32_t nowMs);

  // A message from the peer: from Assembler::push(), or directly from a
  // transport that does not lose bytes
  void rx(const uint8_t* msg, size_t len, uint32_t nowMs);

  // Builds the next link or reliable message to send, returns its length, 0 =
  // none. msg holds MAX_MSG bytes.
  size_t tx(uint8_t* msg, uint32_t nowMs);

  // Builds a message for channel 0 or 1. Returns 0 if it cannot be sent now,
  // or if the peer would drop it as invalid.
  size_t unreliable(uint8_t type, const void* payload, uint8_t len,
                    uint8_t* msg);

  // Queue a reliable message. False if the queue is full, the link is not up,
  // or the peer would drop the message as invalid. A link reset drops all
  // messages that are queued or not acknowledged.
  // A loader as the peer is checked like the RT, but takes only the FW_*
  // messages, so the caller must not send it any other.
  bool send(uint8_t type, const void* payload, uint8_t len);
  bool reply(uint8_t type, const void* payload, uint8_t len);

  // Free entries of the FIFO
  uint8_t room() const { return fifo_.size - fifo_.count; }

  // Free entries of the reply queue
  uint8_t replyRoom() const { return replies_.size - replies_.count; }

  // Nothing is queued and nothing waits for an acknowledgement
  bool idle() const
  {
    return !fifo_.count && !replies_.count && !inFlight_;
  }

  // Removes the FIFO messages for which pred is true. Messages that already
  // have a sequence number stay.
  void dropQueued(bool (*pred)(const Msg& m));

  // Last sequence number that the peer has acknowledged, 0xFF at the start of
  // a session. Up to date in onMsg() for the message that carried it.
  uint8_t peerAck() const { return acked_; }

  // Last valid HELLO of the peer, all 0 before the first. The fields after
  // peerBootId are 0 if the peer is a UI.
  const Hello& peer() const { return peer_; }

  bool up() const { return up_; }

  // False: only frozen messages are sent and accepted
  bool buildMatch() const { return buildMatch_; }

  const Counters& counters() const { return counters_; }

 private:
  static constexpr uint8_t WINDOW = 4;

  struct Queue {
    RelEntry* entries;
    uint8_t size;
    uint8_t head;
    uint8_t count;

    RelEntry& at(uint8_t i) { return entries[(head + i) % size]; }
  };

  // A sent message that is not acknowledged yet
  struct Slot {
    RelEntry entry;
    uint8_t tries;
    uint32_t sentMs;
  };

  size_t build(uint8_t* msg, uint8_t ch, uint8_t seq, uint8_t type,
               const void* payload, uint8_t len);
  size_t buildHello(uint8_t* msg, uint32_t nowMs);
  void onHello(const Msg& m, uint32_t nowMs);
  void onPing(const Msg& m, uint32_t nowMs);
  void onAck(uint8_t ack);
  void onRel(uint8_t seq, const Msg& m, bool valid, uint32_t nowMs);
  bool push(Queue& q, uint8_t type, const void* payload, uint8_t len);
  Slot& slot(uint8_t seq) { return window_[seq % WINDOW]; }
  bool findDue(uint32_t nowMs, uint8_t& seq);
  size_t buildRel(uint8_t* msg, uint8_t seq, uint32_t nowMs);
  size_t buildNew(uint8_t* msg, Queue& q, uint32_t nowMs);
  void reset();
  bool frozenOnly() const { return !up_ || !buildMatch_; }
  bool peerAccepts(uint8_t ch, const Msg& m) const;

  LinkConfig cfg_;
  Counters counters_;

  Hello peer_;
  uint32_t helloMs_;  // time of our last HELLO
  bool helloDue_;
  bool up_;
  bool buildMatch_;

  bool pongDue_;
  uint32_t pongT_;
  uint32_t pingMs_;  // time of the last PING that got an answer

  // Reliable stream to the peer
  Queue fifo_;
  Queue replies_;
  Slot window_[WINDOW];  // sequence numbers acked_ + 1 to acked_ + inFlight_
  uint8_t inFlight_;
  uint8_t acked_;

  // Reliable stream from the peer
  uint8_t rxNext_;   // next sequence number in order
  uint8_t ackOwed_;  // received messages since our last ack
  uint32_t ackMs_;   // arrival of the last of them
};

// Targets are 32 bit. The window needs most of it.
static_assert(sizeof(void*) != 4 || sizeof(Link) <= 1200, "RAM of Link");

// Decides on the RT whether the UI is alive. The link task records with
// heartbeat() and newBootId(), another task evaluates. The caller locks,
// and reads the clock inside the lock: nowMs must never go back.
class UiMonitor
{
 public:
  // A valid UI_HEARTBEAT arrived
  void heartbeat(uint8_t uiState, uint32_t loopCounter, uint32_t nowMs);

  // The UI has restarted (PEER_RESTART)
  void newBootId();

  // Returns true while the UI is alive
  bool eval(uint32_t nowMs);

 private:
  bool isLost(uint32_t nowMs) const;

  uint32_t heartbeatMs_ = 0;  // last heartbeat
  uint32_t counter_ = 0;      // last loop counter
  uint32_t advanceMs_ = 0;    // last change of the loop counter
  uint32_t steadyMs_ = 0;     // the counter advances without a gap since then
  bool steady_ = false;       // steadyMs_ is valid
  bool running_ = false;      // UI_RUNNING was seen since the UI started
  bool lost_ = false;         // UI loss since the last eval()
  bool alive_ = false;
};

}  // namespace rtif
