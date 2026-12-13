#pragma once
#include <stdint.h>
constexpr uint32_t G11P_PROGRESS_TICKS = 50;
constexpr uint32_t G11P_OFF_TICKS = 200;
struct PowerBack {
  bool armed=false, last=true, active=false;
  uint32_t edge=0, start=0, prev=0;
  bool sample(uint32_t now,bool down,bool allowed) {
    if (!allowed || now-prev>10) { armed=false; active=false; last=true; }
    prev=now;
    if (!allowed) return false;
    if (down!=last) { last=down; edge=now; }
    if (now-edge<3) return false;
    if (!down) {
      uint32_t duration=edge-start;
      bool back=armed && active && duration>=3 && duration<G11P_PROGRESS_TICKS;
      armed=true; active=false; return back;
    }
    if (armed && !active) { start=edge; active=true; }
    if (active && now-start>=G11P_PROGRESS_TICKS) { active=false; armed=false; }
    return false;
  }
};
extern unsigned g11pShutdownEpoch;
