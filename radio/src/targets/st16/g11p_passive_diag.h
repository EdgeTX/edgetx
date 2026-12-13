#pragma once
#include "g11p_charge_feedback.h"

// Standby input qualification. No pin type, output callback, register or HAL.
namespace g11p_passive {
enum class Reason { none, clock, vbus, gap, duplicate, id, adc, kind, pd4, power, shutdown };
enum class Adc { ok, notReady, noPairs, stale, rail };
struct Sample {
  bool clock, vbus;
  int id, kind, pd4; // -1 means unknown/invalid
  Adc adc;
};
struct Trace {
  bool active=false, qualified=false, sampled=false, sawHigh=false;
  unsigned start=0, last=0, highMs=0, stopMs=0, delta=0;
  Reason stop=Reason::none;
  Sample sample{false,false,-1,-1,-1,Adc::notReady}; // frozen at first inhibition
  g11p_dev::Feedback seq{};

  void enter(unsigned now) { *this = Trace{}; active=true; start=last=seq.stamp=now; }
  void leave(unsigned now, Reason why) {
    if (!active) return;
    active=false; stop=why; stopMs=now-start;
  }
  void poll(unsigned now, Sample s) {
    if (!active) return;
    sample=s; delta=now-last;
    if (!s.clock) return leave(now,Reason::clock);
    if (!s.vbus) return leave(now,Reason::vbus);
    if (delta>250) return leave(now,Reason::gap);
    if (sampled && !delta) return leave(now,Reason::duplicate);
    sampled=true; last=now;
    if (s.id!=1 || s.kind!=0 || s.pd4<0) {
      if (!qualified && s.id<0 && s.kind<0) return; // wait for identification
      return leave(now,s.id!=1 ? Reason::id : s.kind!=0 ?
                   (s.kind<0 && s.adc!=Adc::ok ? Reason::adc : Reason::kind) : Reason::pd4);
    }
    if (!qualified) { qualified=true; seq.stamp=now; }
    const auto event=seq.step(now,true,s.pd4!=0,false);
    if (!sawHigh && event==g11p_dev::Event::high_observed_in_stock) {
      sawHigh=true; highMs=now-start;
    }
  }
};
}
