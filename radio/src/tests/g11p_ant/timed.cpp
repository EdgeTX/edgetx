// SPDX-License-Identifier: GPL-2.0-or-later
// Standalone host regression. No adapter mocks or test-only reset API.
#include "../../pulses/g11p_ant_runtime.h"
#include <cassert>
#include <cstdio>
using namespace g11p_ant;

struct Peer {
  Runtime runtime;
  uint8_t last[48]{}, ram=1, active=1, state=3;
  unsigned normalRequests = 0;
  unsigned polls=0, selects=0, starts=0, channels=0, reopens=0;
  bool legacy=false, stopSeen=false;

  void deliver(const Request& q, uint16_t now) {
    assert(q.seq && q.cmd<48 && last[q.cmd]!=q.seq);
    last[q.cmd]=q.seq;
    uint8_t b[84]={0xc0,0x14,q.seq,0x10,q.cmd,2};
    unsigned n=1;
    switch (q.cmd) {
      case 1: break;
      case 47: ram=q.data[0]; ++selects; break; // ACK does not load the slot
      case 3:
        if (q.data[0]==1) {state=5; stopSeen=true;}
        else {
          assert(q.data[0]==3 && state==5 && stopSeen);
          stopSeen=false; active=ram; state=3; ++starts;
        }
        break;
      case 2: b[5]=state; ++polls; break;
      case 0x0c:
        // Normal is requested only after the first live 11-channel frame.
        assert(!legacy && runtime.live(now) && runtime.sentChannels);
        assert(q.type == 2 && q.len == 5 && q.data[0] == 0x13 &&
               q.data[1] == 0x20 && q.data[2] == 2 &&
               q.data[3] == 0x44 && q.data[4] == 0);
        ++normalRequests;
        n = 4;
        b[5] = 0x13;
        b[6] = 0x20;
        b[7] = 2;
        break;
      case 6: n=77; b[5]=0; b[6]=11; b[7]=b[8]=b[9]=1; b[78]=60; break;
      case 32: n=30; b[27]=legacy?8:17; b[29]=1; break;
      default: assert(false);
    }
    b[n+6]=0xc0;
    assert(runtime.receive(b,n+7,now));
  }
};

static void bindTwoWay(bool loseMode, bool lowPower=false) {
  Peer f;
  Request q{};
  int16_t values[11]={};
  uint16_t t=0;
  while (!f.runtime.live(t)) {
    assert(++t<100 && f.runtime.next(t,5,q));
    f.deliver(q,t);
  }
  assert(f.runtime.canBindLow(t,5));
  assert(!f.runtime.requestBind(t,6,1,true));
  assert(!f.runtime.requestBind(t,5,2,true));
  assert(!f.runtime.requestBind(t+20,5,1,true));
  assert(f.runtime.requestBind(t,5,1,lowPower));
  assert(!f.runtime.requestBind(t,5,1,!lowPower));
  assert(f.runtime.next(++t,5,q) && q.cmd==6);
  f.deliver(q,t);
  uint8_t expected[77]={0,11,1,1,1};
  expected[73]=60;
  uint8_t old=0;
  for (int i=0; i<2; ++i) {
    assert(f.runtime.next(++t,5,q) && q.cmd==4 && q.seq!=old && q.len==77);
    for (unsigned j=0; j<77; ++j) assert(q.data[j]==expected[j]);
    old=q.seq;
    uint8_t ack[]={0xc0,0x14,q.seq,0x10,4,2,0,0xc0};
    assert(f.runtime.receive(ack,sizeof(ack),t));
  }
  assert(f.runtime.next(++t,5,q) && q.cmd==3 && q.type==2 && q.len==1);
  assert(q.data[0]==(lowPower ? 0x12 : 2));
  uint8_t ack[]={0xc0,0x14,q.seq,0x10,3,2,0,0xc0};
  if (loseMode) {
    for (unsigned i=0; i<60; ++i) {
      assert(!f.runtime.next(++t,5,q));
      assert(!f.runtime.channels(t,values,11,q));
    }
    assert(!f.runtime.receive(ack,sizeof(ack),t));
    assert(f.runtime.bind==Runtime::Hold);
    return;
  }
  assert(f.runtime.receive(ack,sizeof(ack),t));
  // One connected sample followed by a disconnect must not end pairing.
  const uint8_t samples[]={4,3,4,4};
  for (unsigned i=0; i<4; ++i) {
    assert(!f.runtime.channels(t,values,11,q));
    t+=20;
    assert(f.runtime.next(t,5,q) && q.cmd==2);
    f.state=samples[i];
    f.deliver(q,t);
  }
  assert(f.runtime.channels(t,values,11,q));
}

int main() {
  Peer f;
  Request q{};
  uint8_t model=5;
  int16_t values[11]={2048,-2048};
  for (unsigned tick=0; tick<140000; ++tick) {
    const uint16_t now=uint16_t(tick);
    if (tick && tick%200==0) {model=model==5?7:5; f.legacy=!f.legacy;}
    if (tick && tick%5000==0) {f.runtime=Runtime{}; ++f.reopens;}
    if (f.runtime.next(now,model,q)) f.deliver(q,now);
    else if (f.runtime.channels(now,values,11,q)) {
      assert(f.active==model && f.state==3 && !f.stopSeen);
      assert(q.type==5 && q.cmd==7 && q.data[0]==1 && q.data[1]==(f.legacy?16:11));
      assert(q.len==2+2*q.data[1] && q.data[2]==0x98 && q.data[3]==0x3a);
      assert(q.data[4]==0x68 && q.data[5]==0xc5);
      for (unsigned i=24; i<q.len; ++i) assert(!q.data[i]);
      ++f.channels;
    }
    assert(!f.runtime.requestNeutralFailsafe(now,model));
    // A slot change can overlap the 200-tick deferred Normal save.
    if (tick%200>45) assert(f.runtime.live(now));
  }
  assert(f.normalRequests == 350);
  assert(f.selects == 2100 && f.starts == 700 && f.reopens == 27);
  // Includes Normal requests and the guard on switches to a legacy slot.
  assert(f.channels == 114702);
  std::printf("PASS ticks=140000 state=%u slot=%u runs=%u channels=%u reopen=%u\n",
              f.polls,f.selects,f.starts,f.channels,f.reopens);
  const uint16_t first=uint16_t(140020);
  assert(f.runtime.next(first,model,q) && q.cmd==2);
  Request retry{};
  for (unsigned age=6; age<=12; age+=6) {
    assert(f.runtime.next(first+age,model,retry));
    assert(q.seq==retry.seq && q.cmd==retry.cmd && q.len==retry.len && q.type==retry.type);
  }
  f.deliver(retry,first+13);
  assert(f.runtime.live(first+39) && !f.runtime.live(first+40));
  for (unsigned id=40; id<256; ++id) {
    assert(!f.runtime.next(first+41,id,q) && !f.runtime.channels(first+41,values,11,q));
  }
  std::puts("PASS retry freshness, invalid slots, 11/16 outputs, two timer wraps");
  bindTwoWay(false);
  bindTwoWay(true);
  bindTwoWay(false,true);
  bindTwoWay(true,true);
  std::puts("PASS normal and low bind: two consecutive State4, lost Mode ACK never retried");
}
