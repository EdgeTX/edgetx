// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

namespace g11p_ant {
struct Request {
  uint8_t seq, type, cmd, len, data[77];
};

// Options for the explicit Bind transaction only.
struct BindOptions {
  enum : uint8_t { Standard, Esc, Unknown };
  uint8_t system, way, receiver, output;
  uint16_t hz;

  bool valid() const {
    return system <= 1 && way <= 1 && output <= 3 && hz >= 50 && hz <= 400 &&
           (receiver == Standard || (receiver == Esc && way && !output && hz == 60));
  }
  void apply(uint8_t* p) const {
    if (receiver == Esc) p[1] = 8;
    p[3] = way;
    p[4] = system;
    p[73] = uint8_t(hz);
    p[74] = (p[74] & 0x80) | (hz >> 8);
    p[75] = output >> 1;
    p[76] = (output & 1) << 1;
  }
};

struct BindDraft {
  uint8_t slot, original[77];
  BindOptions options;
  bool stockSlot=false;
  bool normalBind() const {
    return stockSlot && options.receiver==BindOptions::Standard && options.way==1;
  }
};

struct Runtime {
  enum Command : uint8_t { Ready=1, State=2, Mode=3, SetConfig=4, Config=6, Channels=7,
                           Version=0x20, Slot=0x2f };
  uint8_t phase=Ready, pending=0, seq=0, expected=0, slot=0xff;
  uint8_t count=0, state=0;
  uint16_t sent=0, lastState=0;
  bool polled=false, profileRefused=false;
  uint8_t readback[77];
  // Read-only selected-slot replies, never defaults. Version keeps its first
  // 26 bytes; valid longer replies retain the existing len>=26 acceptance.
  uint8_t configCache[77]{}, versionCache[26]{};
  bool configValid=false, versionValid=false;
  enum SetupStatus { SetupNoState, SetupRefreshing, SetupReadOnly, SetupAmbiguous,
                     SetupLegacy, SetupUnknown, SetupTimeout, SetupStopped };
  SetupStatus setup=SetupNoState;
  uint8_t setupStage=0, setupPending=0, setupExpected=0;
  uint16_t setupSent=0;
  bool setupActive() const { return setupStage!=0; }
  const char* setupStatus() const {
    switch (setup) {
      case SetupRefreshing: return "Reading slot; no RX writes";
      case SetupReadOnly: return "Slot read; RX writes held";
      case SetupAmbiguous: return "8ch/ESC unclear; no RX writes";
      case SetupLegacy: return "16ch FS unknown; no RX writes";
      case SetupUnknown: return "Unknown slot; no RX writes";
      case SetupTimeout: return "Read timeout; no RX writes";
      case SetupStopped: return "Read cancelled; no RX writes";
      default: return "RX settings not auto-applied";
    }
  }
  bool cachedConfig(uint8_t* out, unsigned capacity) const {
    if (!configValid || !out || capacity<sizeof(configCache)) return false;
    for (unsigned i=0;i<sizeof(configCache);++i) out[i]=configCache[i];
    return true;
  }
  bool cachedVersion(uint8_t* out, unsigned capacity) const {
    if (!versionValid || !out || capacity<sizeof(versionCache)) return false;
    for (unsigned i=0;i<sizeof(versionCache);++i) out[i]=versionCache[i];
    return true;
  }
  void readCachedInfo(bool& cv,uint8_t* c,bool& vv,uint8_t* v) const {
    cv=cachedConfig(c,77); vv=cachedVersion(v,26);
  }
  void cacheConfig(const uint8_t* p) {
    for (unsigned i=0;i<sizeof(configCache);++i) configCache[i]=p[i];
    configValid=true;
  }
  uint32_t moduleVersion() const {
    const auto* p=versionCache;
    return uint32_t(p[22])|(uint32_t(p[23])<<8)|
           (uint32_t(p[24])<<16)|(uint32_t(p[25])<<24);
  }
  void cacheVersion(const uint8_t* p) {
    for (unsigned i=0;i<sizeof(versionCache);++i) versionCache[i]=p[i];
    versionValid=true;
    const uint32_t v=moduleVersion();
    count=(v && v<=0x10008)?16:(slotCount>16?16:slotCount);
  }
  // Validate a fresh Set04 profile before any write.
  // Bytes 73/74 carry a flag in bit 15; frequency alone is limited to 50..400.
  static bool writableProfile(const uint8_t* p) {
    const unsigned hz=(unsigned(p[73]) | (unsigned(p[74])<<8)) & 0x7fff;
    return p[0]==0 && p[1]>=1 && p[1]<=16 && (p[2]==1 || p[2]==2) &&
           p[3]<=1 && p[4]<=4 && (p[5]<=17 || p[5]==255) && hz>=50 && hz<=400 &&
           p[75]<=1 && (p[76]==0 || p[76]==2);
  }
  bool sameProfile(const uint8_t* p) const {
    if (!configValid) return false;
    for (unsigned i=0; i<sizeof(configCache); ++i)
      if (configCache[i]!=p[i]) return false;
    return true;
  }
  // Only field encodings are recognized, not physical RX compatibility.
  static bool supportedProfile(const uint8_t* p) {
    return writableProfile(p) && p[1]<=11 && p[1]!=8 && p[2]==1 && p[4]<=1;
  }
  // Fixed Normal only; not a power readback.
  // Routine and Fast both use Normal. C2 is not a power readback: request
  // Normal for both known encodings after qualifying the active 11ch slot.
  bool normalTarget() const {
    return slot<40 && versionValid && moduleVersion()==0x00010011 &&
           configValid && count==11 && slotCount==11 && writableProfile(configCache) &&
           configCache[1]==11 && configCache[3]==1 && configCache[4]<=1;
  }
  bool needsNormalBindChange() const {
    return normalTarget() && configCache[2]==2;
  }
  enum NormalStatus : uint8_t { NotSent, Submitted, Answered, NoReply, Previous };
  NormalStatus normal=NotSent;
  uint16_t normalAt=0;
  uint8_t normalSeq=0;
  bool normalGuard=false, sentChannels=false;
  void clearPort(uint16_t now) {
    // RF off is immediate; a quick reopen must not let a different Slot
    // through during an outstanding module save. No reply survives close.
    const bool waiting=normalBusy(now);
    const uint16_t at=normalAt;
    *this=Runtime{};
    normalGuard=waiting;
    normalAt=at;
  }
  bool normalBusy(uint16_t now) const {
    return normalGuard && uint16_t(now-normalAt)<200;
  }
  bool sendNormal(uint16_t now, Request& out) {
    if (normal!=NotSent || !sentChannels || !live(now) || phase!=State || pending || fsAck ||
        setupActive() || setupPending || uint16_t(now-lastState)>=20 || !normalTarget())
      return false;
    // No pending request or retry: even a reply of 1 can follow a change.
    out.type=2; out.cmd=0x0c; out.seq=allocSeq(out.cmd); out.len=5;
    out.data[0]=0x13; out.data[1]=0x20; out.data[2]=2;
    out.data[3]=0x44; out.data[4]=0;
    normalSeq=out.seq; normalAt=now; normal=Submitted; normalGuard=true;
    return true;
  }
  void stopSetup(SetupStatus reason) {
    setupStage=setupPending=0; setup=reason;
  }
  void startSetup() {
    setupStage=Config; setupPending=0; setup=SetupRefreshing;
    configValid=versionValid=false;
  }
  void finishSetup() {
    stopSetup(count>11 ? SetupLegacy : slotCount==8 ? SetupAmbiguous :
              !supportedProfile(configCache) || configCache[3]!=1 ? SetupUnknown :
              SetupReadOnly);
  }
  void resetReadings() {
    configValid=versionValid=false; stopSetup(SetupNoState);
  }
  bool fsAck=false;
  uint8_t fsAckSeq=0;
  // Module retries a result up to five times: permit a bounded immediate
  // burst, not an artificial 20ms ACK delay. Refill one token per 100ms.
  // Slot changes, bind, timeout and setup do NOT reset this budget.
  uint16_t ackRefill=0, ackQueued=0;
  uint8_t ackTokens=8;
  bool ackRefillValid=false, ackNeedsChannel=false;
  uint8_t slotCount=0;
  // One internal port. Per-command counters and the last acknowledged identity
  // survive a UART reopen, but neither is evidence of a module power cycle.
  struct History { uint8_t issued[48]{}, accepted[48]{}; };
  static History& history() { static History h; return h; }
  uint8_t allocSeq(uint8_t cmd) {
    if (cmd==Channels) { if (!++seq) ++seq; return seq; }
    auto& h=history();
    auto& s=h.issued[cmd];
    do { if (!++s) ++s; } while (s==h.accepted[cmd]);
    return s;
  }

  // The first reply can be cached for an unrelated slot. Prime each cache,
  // then require a second, distinct identity before using any of the data.
  // A Slot ACK only establishes the RAM target. In the ANT 4/5 table Mode 1
  // enters standby; a transition from standby to Mode 3 loads
  // that target before reporting RUN. Repeating RUN
  // without leaving it can skip this load. Neither ACK alone opens channels.
  // VerifySlot is a fresh, single Slot after RUN. A different RAM target
  // causes the module to defer its ACK until the requested slot loads. A
  // retransmit could return cached success early, so never retry THIS Slot.
  enum Activation : uint8_t { Select, Standby, Run, Inspect, VerifySlot, Recheck, Active };
  Activation activation=Select;
  uint16_t modeStart=0;
  bool primed=false, standbyRetried=false;
  uint8_t retries=0, setupRetries=0;
  static constexpr uint16_t SlotWait=50; // 10ms ticks, not a blocking sleep
  static constexpr uint16_t TransitionWait=600;
  uint16_t slotDeadline() const {
    return activation==VerifySlot ? TransitionWait : SlotWait;
  }
  bool settling=false;
  uint16_t settleStart=0;
  void settle(uint16_t now) { settling=true; settleStart=now; }
  void restart(uint16_t now, uint8_t model) {
    // Do not race a previously requested asynchronous selection. A duplicate
    // Slot ACK by itself is not evidence that the slot has finished loading.
    sentChannels=false;
    // A new selection must qualify again. A timeout on the same slot must
    // never turn a possibly persisted request into a write loop.
    if (slot!=model) normal=NotSent;
    else if (normal!=NotSent) normal=Previous;
    if (pending==Slot) settle(now);
    if (bindActive()) bind=Hold;
    slot=model<40 ? model : 0xff;
    phase=Ready; pending=0; count=state=0; polled=false;
    activation=Select; primed=false; standbyRetried=false; profileRefused=false;
    fsAck=false; ackNeedsChannel=false;
    resetReadings();
  }
  void observeModel(uint16_t now, uint8_t model) {
    if (slot!=model) restart(now,model);
  }
  static bool retryReadBeforeDeadline(uint8_t cmd) {
    // Ready is a poll, not a queued retransmission.
    // Keep its SEQ valid for 200 ms, then let the ordinary timeout issue a
    // fresh poll. Retain State retries: losing one reply must not shut down
    // a verified live link or force another standby / RUN transition.
    return cmd==Config || cmd==Version || cmd==State;
  }
  static void repeatRead(Request& q, uint8_t cmd, uint8_t id) {
    q.cmd=cmd; q.seq=id; q.type=1; q.len=0;
  }
  const char* linkStatus(uint16_t now) const {
    if (bind==Hold) return "Check bind / RF off";
    if (profileRefused) return "Check slot type";
    if (lowBind && (bind==Exit || bind==VerifyExit)) return "Leaving bind";
    if (lowBind && bindActive()) return "Low bind requested";
    if (bindActive()) return "Bind in progress";
    if (slot>=40) return "No RF slot";
    if (activation==VerifySlot) return "Confirming slot";
    if (activation==Recheck) return "Checking profile";
    if (settling || phase==Slot) return "Selecting slot";
    if (phase==Ready) return "Waiting for ANT";
    if (activation==Standby) return standbyRetried ? "Standby timeout" : "Entering standby";
    if (activation==Run) return "Starting ANT";
    if (activation==Inspect) return "Reading RF slot";
    if (!polled || uint16_t(now-lastState)>=40) return "ANT timeout";
    return state==4 ? "Linked" : state==3 ? "Waiting for RX" :
           state==5 ? "Standby" : "Not running";
  }
  // GET06 cannot attest either staging or RX storage, and 0d lacks a host
  // transaction ID. Keep the public capability checks, but no FS write path.
  bool failsafeActive() const { return false; }
  bool canSetNeutralFailsafe(uint16_t, uint8_t) const { return false; }
  bool requestNeutralFailsafe(uint16_t, uint8_t) { return false; }
  const char* failsafeStatus() const { return "RX not verified"; }
  static bool knownResult(const uint8_t* b, uint8_t size) {
    // Module record: ID16, status, data length, data.
    // Stock ACKs the known transport command before interpreting any sub-ID.
    if (!b || size<11 || b[0]!=0xc0 || b[size-1]!=0xc0 || b[1]!=0x14 ||
        b[3]!=3 || b[4]!=0x0d) return false;
    return unsigned(size)==11u+b[8];
  }
  void queueAck(uint8_t resultSeq,uint16_t now) {
    if (!ackRefillValid) {ackRefill=now; ackRefillValid=true;}
    unsigned refill=uint16_t(now-ackRefill)/10;
    if (refill) {
      unsigned tokens=ackTokens+refill;
      ackTokens=tokens>8?8:tokens; ackRefill=uint16_t(ackRefill+10*refill);
    }
    if (!ackTokens || fsAck) return;
    fsAck=true; fsAckSeq=resultSeq; ackQueued=now;
  }
  bool nextAck(uint16_t now,Request& out) {
    if (!fsAck) return false;
    if (uint16_t(now-ackQueued)>=20) {fsAck=false; return false;}
    // A live ACK flood must yield a channel opportunity after every ACK.
    if (ackNeedsChannel && live(now)) return false;
    out.seq=fsAckSeq; out.type=0x20; out.cmd=0x0d; out.len=0;
    fsAck=false; ackNeedsChannel=true; --ackTokens; return true;
  }
  enum Bind { Idle, ReadConfig, StageConfig, WriteConfig, Requested, Monitoring, Exit, VerifyExit, Hold };
  Bind bind=Idle;
  bool lowBind=false; // Meaningful only for the current Bind request.
  BindOptions edits{};
  bool useEdits=false, recheckEdits=false;
  uint16_t bindStart=0;
  uint8_t direction=0xff, confirmations=0;
  bool canFinishBind() const { return bind==Monitoring && readback[3]==0; }
  void finishBind() { if (canFinishBind()) cancelBind(); }
  bool bindActive() const { return bind!=Idle && bind!=Hold; }
  bool canBind(uint16_t now, uint8_t model) const {
    return !normalBusy(now) && live(now) && !pending && model<40 && slot==model &&
           count && state==3 && uint16_t(now-lastState)<20 && phase==State;
  }
  // Only the reviewed JP module implements the alternate Bind selector here.
  // Match its version, not a generic AFHDS3 capability or a saved model flag.
  bool canBindLow(uint16_t now, uint8_t model) const {
    return canBind(now,model) && versionValid && moduleVersion()==0x00010011 &&
           configValid && writableProfile(configCache) && count<=11 && count!=8;
  }
  bool requestBind(uint16_t now, uint8_t model, uint8_t dir=0xff, bool lowPower=false) {
    if (dir!=0xff && dir>1) return false;
    if (!(lowPower ? canBindLow(now,model) : canBind(now,model))) return false;
    stopSetup(SetupStopped);
    useEdits=recheckEdits=false;
    lowBind=lowPower; // One transaction only. Never fall back to another power.
    direction=dir; confirmations=0; profileRefused=false;
    bind=ReadConfig; bindStart=now; pending=0; phase=Config; polled=false; return true;
  }
  bool readBind(uint16_t now, uint8_t model, BindDraft& draft) const {
    const auto* p = configCache;
    if (model >= 40 || slot != model || !live(now) || !configValid || !versionValid ||
        !writableProfile(p) || p[4] > 1 || count > 11 || count != p[1]) return false;
    draft.slot = slot;
    draft.stockSlot = needsNormalBindChange();
    cachedConfig(draft.original, sizeof(draft.original));
    // Eight channels alone cannot distinguish a standard RX from an ESC.
    draft.options = {p[4], p[3], uint8_t(p[1] == 8 && p[3] ? BindOptions::Unknown : BindOptions::Standard),
                     uint8_t(2 * p[75] + p[76] / 2), uint16_t((p[73] | (p[74] << 8)) & 0x7fff)};
    return true;
  }
  bool startBind(uint16_t now, const BindDraft& draft) {
    const auto& opt = draft.options;
    if (draft.stockSlot!=needsNormalBindChange() || !opt.valid() || !versionValid || count > 11 || count != configCache[1] ||
        !sameProfile(draft.original) || !writableProfile(configCache) || configCache[4] > 1 ||
        (configCache[1] == 8 && configCache[3] && !opt.way) ||
        !requestBind(now, draft.slot, opt.way)) return false;
    edits = opt;
    useEdits = true;
    return true;
  }
  void cancelBind() {
    if (!bindActive() || bind==Exit || bind==VerifyExit) return;
    if (pending==SetConfig || (bind==Requested && pending==Mode)) {
      bind=Hold; pending=0; polled=false; return;
    }
    bind=Exit; pending=0; phase=Mode; polled=false;
  }

  // A delayed poll can still have a valid request age after the previous
  // active State expired. State has no slot identity. Requalify the slot
  // before resuming channels, regardless of which task observes expiry first.
  bool activeExpired(uint16_t now) const {
    return activation==Active && bind==Idle && polled && uint16_t(now-lastState)>=40;
  }

  bool next(uint16_t now, uint8_t model, Request& out) {
    observeModel(now,model);
    if (normal==Submitted && uint16_t(now-normalAt)>=20) normal=NoReply;
    if (!normalBusy(now)) normalGuard=false;
    // Save mask 8 is deferred and uses the then-current slot. Keep
    // selection out of the settling interval, not polls or live channels.
    if (normalGuard && activation!=Active) return false;
    if (model>=40 || bind==Hold) return false;
    if (activeExpired(now)) {
      const bool ack = nextAck(now,out); // preserve an already budgeted result
      restart(now,model);
      if (ack) return true;
    }
    if (settling) {
      if (uint16_t(now-settleStart)<SlotWait) return false;
      settling=false;
    }
    if (setupActive() && (!live(now) || state!=4)) stopSetup(SetupStopped);
    if (setupPending) {
      const uint16_t age=uint16_t(now-setupSent);
      if (age>=10) stopSetup(SetupTimeout);
      else if (setupRetries<2 && age>=3u*(setupRetries+1u)) {
        ++setupRetries;
        repeatRead(out,setupPending,setupExpected);
        return true;
      }
    }
    if (pending==Slot) {
      if (uint16_t(now-sent)<slotDeadline()) return nextAck(now,out);
      if (activation==VerifySlot) {restart(now,model); return false;}
      // A restarted module may require Ready again before answering Slot.
      // Abandon an entire exchange after six seconds, never promote a timeout.
      if (retries>=11) {restart(now,model); return false;}
      // A retransmission within this exchange must not change target or SEQ.
      out.type=2; out.cmd=Slot; out.len=1; out.data[0]=slot; out.seq=expected;
      ++retries; sent=now; return true;
    }
    // Mode 1 and 3 set a level, never retransmit Bind (2) or SetConfig.
    const bool starting = activation==Standby || activation==Run;
    if (retryReadBeforeDeadline(pending) || (pending==Mode && starting)) {
      const uint16_t age=uint16_t(now-sent);
      if (age<20 && retries<2 && age>=6u*(retries+1u)) {
        ++retries;
        repeatRead(out,pending,expected);
        if (pending==Mode) {
          out.type=2; out.len=1; out.data[0]=activation==Standby ? 1 : 3;
        }
        return true;
      }
    }
    // A due State poll has precedence over unsolicited transport ACKs.
    bool pollDue=bind==Idle && phase==State && !pending &&
                 (!polled || uint16_t(now-lastState)>=20);
    if (!pollDue && model==slot && model<40 && nextAck(now,out)) return true;
    if (bind!=Idle) {
      if (model!=slot || model>=40) bind=Hold;
      if (bind==Hold) return false; // power OFF/ON before resuming after uncertain exit
      if (pending && uint16_t(now-sent)>=20) {
        if (bind==Exit || bind==VerifyExit) {bind=Hold; return false;}
        cancelBind();
      }
      if (uint16_t(now-bindStart)>=3000 && bind!=Exit && bind!=VerifyExit) cancelBind();
      if (bind==VerifyExit && uint16_t(now-bindStart)>=100) {bind=Hold; return false;}
    }
    if ((pending && uint16_t(now-sent)>=20) ||
        (starting && uint16_t(now-modeStart)>=TransitionWait)) restart(now,model);
    if (bind==Hold) return false;
    if (pending || (phase==State && polled && uint16_t(now-lastState)<20)) {
      if (!pending && bind==Idle && setupActive() && !setupPending && live(now) && state==4) {
        out.type=1; out.cmd=setupStage; out.seq=allocSeq(setupStage); out.len=0;
        setupPending=out.cmd; setupExpected=out.seq; setupSent=now; setupRetries=0;
        return true;
      }
      return sendNormal(now,out);
    }
    // A cached Mode ACK may need one fresh identity. Thereafter observe the
    // published state instead of constantly re-requesting the same transition.
    if (activation==Standby && phase==State && polled && !primed && !standbyRetried) {
      standbyRetried=true; phase=Mode;
    }
    out.type=(phase==Mode || phase==Slot || phase==SetConfig)?2:1;
    out.cmd=phase; out.seq=allocSeq(phase); out.len=0;
    if (phase==Slot || phase==Mode) {
      out.len=1;
      // Selector in the single Mode payload byte,
      // NOT a persistent power write. Leave, restart and RUN never use it.
      if (phase==Slot) out.data[0]=slot;
      else if (activation==Standby) out.data[0]=1;
      else if (bind==Requested) {
        // Staging is not a readback. A changed channel count or format must
        // be requalified after Bind before sending another channel frame.
        recheckEdits = useEdits && !sameProfile(readback);
        if (recheckEdits || readback[3]!=configCache[3]) configValid=false;
        out.data[0]=lowBind ? 0x12 : 2;
      }
      else out.data[0]=3;
    }
    if (phase==SetConfig) {
      out.len=sizeof(readback);
      for (unsigned i=0;i<sizeof(readback);++i) out.data[i]=readback[i];
    }
    pending=phase; expected=out.seq; sent=now; retries=0;
    return true;
  }

  // Adapter supplies a complete unescaped, checksum-verified frame including C0s.
  bool receive(const uint8_t* b, uint8_t size, uint16_t now) {
    if (!b || size<8 || b[0]!=0xc0 || b[size-1]!=0xc0) return false;
    // Reply carries sub-ID, status and length. It cannot certify RF output.
    if (size==11 && normal==Submitted && uint16_t(now-normalAt)<20 &&
        b[1]==0x14 && b[2]==normalSeq && b[3]==0x10 && b[4]==0x0c &&
        b[5]==0x13 && b[6]==0x20 && (b[7]==1 || b[7]==2) && b[8]==0) {
      normal=Answered; history().accepted[0x0c]=normalSeq;
      return true;
    }
    if (knownResult(b,size)) {
      if (slot>=40) return false;
      queueAck(b[2],now);
      // 0d has no originating host TXID. Even a first result after OFF/ON may
      // belong to the previous lifetime: ACK only, never confirm an RX write.
      return true;
    }
    if (setupPending && b[1]==0x14 && b[2]==setupExpected && b[3]==0x10 && b[4]==setupPending) {
      if (uint16_t(now-setupSent)>=10) {stopSetup(SetupTimeout); return false;}
      if (!live(now) || state!=4 || bind!=Idle) {
        stopSetup(SetupStopped); return false;
      }
      const uint8_t* p=b+5;
      unsigned len=size-7;
      const uint8_t command=setupPending;
      if (command==Config) {
        // A refresh is not a new selection. Never change the live format
        // from an impossible count, or silently adopt another slot's N.
        if (len!=sizeof(configCache) || !p[1] || p[1]>16) return false;
        if (p[1]!=slotCount || p[0]!=configCache[0] || p[2]!=configCache[2] ||
            p[4]!=configCache[4]) {
          restart(now,slot); return false;
        }
        cacheConfig(p); setupStage=Version;
      } else {
        if (len<sizeof(versionCache)) return false;
        cacheVersion(p); finishSetup();
      }
      history().accepted[command]=setupExpected;
      setupPending=0; return true;
    }
    if (!pending || b[1]!=0x14 || b[2]!=expected ||
        b[3]!=0x10 || b[4]!=pending) return false;
    if (bind==Hold || uint16_t(now-sent)>=(pending==Slot ? slotDeadline() : 20)) return false;
    const auto* p=b+5;
    const unsigned len=size-7;
    if (activation!=Active && pending!=Ready && pending!=Mode) {
      if (pending==Slot && len==1 && p[0]!=2) {
        // Negative responses can themselves be cached. Start a new pair.
        restart(now,slot); return false;
      }
      if (!primed && activation!=VerifySlot) {
        if ((pending==Slot && len!=1) || (pending==Config && len!=77) ||
            (pending==Version && len<26) || (pending==State && len!=1)) return false;
        // A matched response anchors the peer's single-entry cache, not the
        // selection. Keep the same phase: next() allocates another identity.
        history().accepted[pending]=expected;
        primed=true; pending=0; return true;
      }
    }
    switch (pending) {
      case Ready: if (len!=1 || p[0]!=2) return false; phase=Slot; break;
      case Slot:
        if (len!=1 || p[0]!=2) return false;
        if (activation==VerifySlot) {
          activation=Recheck; phase=Config;
        } else {
          activation=Standby; modeStart=now; phase=Mode;
        }
        break;
      case Config:
        if (len!=sizeof(configCache)) return false;
        if (bind==ReadConfig) {
          // Stock model +0xe60 maps to config[3] (8e054..8e07e).
          // Stock clears ESC type when selecting one-way. ESC slots force
          // count=8, which cannot be distinguished from standard 8-channel
          // slots here. Refuse that ambiguous change instead of inventing N.
          if (!writableProfile(p) || (direction==0 && p[3]==1 && p[1]==8)) {
            profileRefused=true; bind=Idle; pending=0; polled=false;
            phase=State; return false; // no config or mode write
          }
          // Never stage a valid but unexpectedly different profile for Bind.
          if (!sameProfile(p)) {bind=Idle; restart(now,slot); return false;}
          for (unsigned i=0;i<sizeof(readback);++i) readback[i]=p[i];
          if (useEdits) {
            edits.apply(readback);
            // Explicit confirmed standard 2W Bind only. Set C2=1;
            // the module copies it to the selector only during Bind, not RUN.
            if (needsNormalBindChange() && edits.receiver==BindOptions::Standard && edits.way==1)
              readback[2]=1;
          }
          else if (direction!=0xff) readback[3]=direction;
          if (readback[3]>1) return false;
          bind=StageConfig; phase=SetConfig;
        } else if (activation==Recheck) {
          if (!sameProfile(p)) {restart(now,slot); return false;}
          phase=State;
        } else {
          if (!p[1] || p[1]>16) return false;
          cacheConfig(p); slotCount=count=p[1]; phase=Version;
        }
        break;
      case SetConfig:
        if ((bind!=StageConfig && bind!=WriteConfig) || len!=1 || p[0]!=2) return false;
        // Explicit Bind only: the first ACK may describe unrelated staging.
        // Confirm the identical profile with a distinct ID before Mode 2 can
        // consume staging. Never repeat either write after a missing ACK.
        if (bind==StageConfig) bind=WriteConfig;
        else {bind=Requested; phase=Mode;}
        break;
      case Version: {
        if (len<26) return false;
        cacheVersion(p);
        activation=VerifySlot; phase=Slot; break;
      }
      case State: {
        if (len!=1 || activeExpired(now)) return false;
        const uint8_t previous=state;
        if (activation==Standby || activation==Run) {
          // Ignore the pre-transition sample when deciding whether to emit
          // channels or how many. A cached Mode ACK is not sufficient.
          if (activation==Standby && p[0]==5) {
            activation=Run; modeStart=now; phase=Mode; polled=false;
          } else if (activation==Run && (p[0]==3 || p[0]==4)) {
            activation=Inspect; phase=Config; polled=false;
          } else {
            // Keep the poll interval anchored to transmission, not the reply.
            phase=State; polled=true; lastState=sent;
          }
          break;
        }
        state=p[0]; lastState=sent; polled=true;
        if (activation==Recheck) {
          if (state!=3 && state!=4) {restart(now,slot); return false;}
          activation=Active;
        }
        if (state!=4 && setupActive()) stopSetup(SetupStopped);
        if (bind!=Idle) {
          if (bind==Monitoring && readback[3]==1) {
            confirmations=state==4 ? confirmations+1 : 0;
            if (confirmations>=2) {
              bind=Idle;
              // New pairing: wait for a fresh profile and channel frame.
              normal=NotSent;
              sentChannels=false;
            }
          } else if (bind==VerifyExit && (state==3 || state==4)) bind=Idle;
          if (bind==Idle && recheckEdits) {
            recheckEdits=false;
            resetReadings();
            activation=Inspect; phase=Config; primed=polled=false;
            state=count=0;
            break;
          }
          if (bind==Idle && state==4) startSetup();
          phase=State; break;
        }
        if (previous!=4 && state==4) startSetup();
        // A single non-running sample may be the only indication that the
        // module restarted and lost its slot. A subsequent 3/4 is NOT a
        // selection ACK. Bind and startup have their own transitions above.
        if (state!=3 && state!=4) {restart(now,slot); return true;}
        phase=State; break;
      }
      case Mode:
        if (len!=1 || p[0]!=2) return false;
        if (activation!=Active) polled=false;
        if (bind==Requested) bind=Monitoring;
        else if (bind==Exit) {bind=VerifyExit; bindStart=now;}
        phase=State; break;
      default: return false;
    }
    history().accepted[pending]=expected;
    primed=false; pending=0; return true;
  }

  bool channels(uint16_t now, const int16_t* values, unsigned available, Request& out) {
    if (!live(now) || !values || count==0 || count>16) return false;
    sentChannels=true;
    ackNeedsChannel=false;
    out.cmd=Channels; out.seq=allocSeq(Channels); out.type=5; out.len=2+2*count;
    out.data[0]=1; out.data[1]=count;
    for (unsigned i=0;i<count;++i) {
      int v=(i<available && i<11)?int(values[i])*10000/1024:0;
      if (v>15000) v=15000;
      if (v< -15000) v=-15000;
      out.data[2+2*i]=uint8_t(v); out.data[3+2*i]=uint16_t(v)>>8;
    }
    return true;
  }

  bool live(uint16_t now) const {
    return activation==Active && !settling && bind==Idle && polled &&
           (state==3 || state==4) && uint16_t(now-lastState)<40;
  }
};
} // namespace g11p_ant
