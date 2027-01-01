/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "dataconstants.h"
#include "edgetx_types.h"

#include "os/timer.h"

#include <functional>
#include <string>
#include <vector>
#include <map>

class MultiRfProtocols
{
  static MultiRfProtocols* _instance[NUM_MODULES];

  unsigned int moduleIdx;

  enum ScanState { ScanStop, ScanBegin, Scanning, ScanInvalid, ScanEnd };

  ScanState scanState = ScanStop;

  uint32_t scanStart = 0;
  uint32_t lastScan = 0;
  uint8_t currentProto = 0;
  uint8_t totalProtos = 0;

  MultiRfProtocols(unsigned int moduleIdx);
  void fillBuiltinProtos();
  void fillIndex();
#if defined(RTIF_ROLE_RT)
  bool keepReply(const uint8_t* packet, uint8_t len);
  void abortScan();
#endif

  static void timerCb(timer_handle_t* h);
  
 public:

  struct RfProto {
    int proto;
    std::string label;

    uint8_t flags = 0;
    std::vector<std::string> subProtos;

    RfProto(int proto) : proto(proto) {}

    bool parse(const uint8_t* data, uint8_t len);

    // array of strings
    void fillSubProtoList(const char *const *str, int n);

    // fixed length strings concatenated
    void fillSubProtoList(const char* str, int n, int len);
    
    bool supportsFailsafe() const { return flags & 0x01; }
    bool supportsDisableMapping() const { return flags & 0x02; }
  };

  static MultiRfProtocols* instance(unsigned int moduleIdx);
  static void removeInstance(unsigned int moduleIdx);

  int getIndex(unsigned int proto) const;
  const RfProto* getProto(unsigned int proto) const;
  std::string getProtoLabel(unsigned int proto) const;

  bool isScanning() const { return scanState != ScanStop && scanState != ScanEnd; }
  int  getNProtos() const { return protoList.size(); }
  int  getTotalProtos() const { return totalProtos; }
  float getProgress() const;

  std::string getLastProtoLabel() const;
  bool triggerScan();
  uint8_t getScanProto() { return currentProto; }

  bool scanReply(const uint8_t * packet = nullptr, uint8_t len = 0);
  void fillList(std::function<void(const RfProto&)> addProto) const;

#if defined(RTIF_ROLE_RT)
  // The RT keeps the answers of a scan for the UI, which evaluates them.
  // Ends a running scan without a list, for housekeeping with the mixer locked
  static void endScan(unsigned int moduleIdx);
  // The same, and the next start of the module scans again, except in a run
  // that began on the fast path. The pulses are off.
  static void forgetScan(unsigned int moduleIdx);
  // For the link task: writes the next part of a list whose scan has ended, at
  // most rtif::PROTO_MULTI_LIST bytes, and returns their number, 0 = none
  static uint8_t nextListPart(unsigned int moduleIdx, uint8_t* data);
  // All lists begin again
  static void resendLists();
#endif
#if defined(RTIF_ROLE_UI)
  // Without a scan: the built-in list is there until the RT has sent all parts
  // of another one, and again after a list without a protocol
  void addListPart(const uint8_t* data, uint8_t len);
#endif

 private:
  std::vector<RfProto> protoList;
  std::map<int,int>    proto2idx;
#if defined(RTIF_ROLE_UI)
  std::vector<RfProto> newList;  // not complete
#endif
};
