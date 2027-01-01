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

// The UI with a Multi module at the RT: status, list of protocols, scripts

#include "gui/colorlcd/setup_menus/quick_menu.h"
#include "io/multi_protolist.h"
#include "pulses/pulses.h"
#include "telemetry/multi.h"
#include "telemetry/multi_buffer.h"
#include "telemetry/telemetry_sensors.h"
#include "tests/rt_host/os_stepped.h"
#include "tests/rtif/multi_module.h"
#include "tests/rtif_ui/ui_sync.h"

using namespace rtif;

constexpr uint8_t BAY = EXTERNAL_MODULE;
constexpr int LOOP = 60;  // ms in which the main loop runs at least once

static void setModule(int type, int protocol = MODULE_SUBTYPE_MULTI_CONFIG)
{
  g_model.moduleData[BAY].type = type;
  g_model.moduleData[BAY].multi.rfProtocol = protocol;
  storageDirty(EE_MODEL);
}

// Runs statements in Lua
static void lua(const std::string& code)
{
  luaValue(("(function() " + code + " return 0 end)()").c_str());
}

// Writes the tag of a script and the bytes from address on
static void writeBuffer(const char* tag, int address, const Bytes& bytes)
{
  for (int i = 0; tag[i]; i++)
    lua("multiBuffer(" + std::to_string(i) + ", " + std::to_string(tag[i]) +
        ")");
  for (uint8_t byte : bytes)
    lua("multiBuffer(" + std::to_string(address++) + ", " +
        std::to_string(byte) + ")");
}

static Bytes readBuffer(int address, int n)
{
  Bytes result;
  for (; n; n--)
    result.push_back(
        luaValue(("multiBuffer(" + std::to_string(address++) + ")").c_str()));
  return result;
}

static std::string statusText()
{
  char text[64];
  getModuleStatusString(BAY, text);
  return text;
}

struct UiMulti : public UiSync {
  const Bytes STATUS = {0x07, 1, 3, 4, 0, 0xE4};

  void SetUp() override
  {
    UiSync::SetUp();
    setModule(MODULE_TYPE_MULTIMODULE);
    ui.run(1000);
    pushes();
    reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);
    rt.end.msgs.clear();
  }

  void reportProtocol(uint8_t protocol)
  {
    StSlow slow = {};
    slow.modules[BAY].protocol = protocol;
    slow.telemCredit = 1;
    rt.send(MSG_ST_SLOW, slow);
    ui.run(LOOP);
  }

  void packet(uint8_t type, const Bytes& data)
  {
    rt.send(MSG_TUN_TELEM_RX, Bytes{BAY, type, (uint8_t)data.size()} + data);
    ui.run(LOOP);
  }

  // The bytes for the module since the last call
  std::vector<Bytes> sent()
  {
    std::vector<Bytes> result;
    for (auto& msg : rt.end.msgs) {
      if (msg.first != MSG_TUN_TELEM_TX) continue;
      EXPECT_EQ(msg.second[0], BAY);
      result.emplace_back(msg.second.begin() + 1, msg.second.end());
    }
    rt.end.msgs.clear();
    return result;
  }

  void sendList(const std::vector<Bytes>& parts)
  {
    for (const Bytes& part : parts) {
      rt.send(MSG_EV_MULTI_LIST, Bytes{BAY} + part);
      ui.run(LOOP);
    }
  }
};

// ---- Status

TEST_F(UiMulti, Status)
{
  EXPECT_EQ(statusText(), STR_MODULE_NO_TELEMETRY);
  EXPECT_EQ(luaValue("model.getModule(1).channelsOrder"), -1);
  packet(1, STATUS);
  EXPECT_TRUE(getMultiModuleStatus(BAY).isValid());
  EXPECT_NE(statusText(), STR_MODULE_NO_TELEMETRY);
  EXPECT_EQ(luaValue("model.getModule(1).channelsOrder"), 0xE4);
  ui.run(1900);
  EXPECT_TRUE(getMultiModuleStatus(BAY).isValid());
  ui.run(200);
  EXPECT_EQ(statusText(), STR_MODULE_NO_TELEMETRY);
  EXPECT_EQ(luaValue("model.getModule(1).channelsOrder"), -1);
  // Too short
  packet(1, {0x07, 1, 3, 4});
  EXPECT_FALSE(getMultiModuleStatus(BAY).isValid());
}

// Only the event of the RT ends a bind
TEST_F(UiMulti, StatusDoesNotEndABind)
{
  setMultiBindStatus(BAY, MULTI_BIND_INITIATED);
  packet(1, {0x0F, 1, 3, 4, 0, 0});
  packet(1, STATUS);
  EXPECT_EQ(getMultiBindStatus(BAY), MULTI_BIND_INITIATED);
  rt.send(MSG_EV_MODULE, EvModule{BAY});
  ui.run(LOOP);
  EXPECT_EQ(getMultiBindStatus(BAY), MULTI_BIND_FINISHED);
}

// ---- Packets for scripts

TEST_F(UiMulti, PacketsForScripts)
{
  allowNewSensors = true;
  const int sensors = availableTelemetryIndex();
  Bytes data(21);
  for (int i = 0; i < 21; i++) data[i] = i;

  writeBuffer("Conf", 4, {0xFF});
  data[0] = 0x12;  // page 1, line 2
  packet(16, Bytes(data.begin(), data.end() - 1));
  EXPECT_EQ(readBuffer(4, 1), Bytes{0xFF});  // too short
  packet(16, data);
  EXPECT_EQ(readBuffer(12, 1), Bytes{1});
  EXPECT_EQ(readBuffer(13 + 2 * 20, 20), Bytes(data.begin() + 1, data.end()));
  const Bytes rest = readBuffer(13 + 8 * 20, 4);
  for (uint8_t line : {8, 15}) {  // there are 8 lines
    data[0] = 0x10 | line;
    packet(16, data);
    EXPECT_EQ(readBuffer(13 + 8 * 20, 4), rest);
  }

  for (const char* tag : {"Pipe", "RLnk"}) {
    writeBuffer(tag, 14, {0});
    packet(18, {5, 6, 7});
    EXPECT_NE(readBuffer(14, 1), Bytes{0});
    EXPECT_EQ(readBuffer(15, 3), (Bytes{5, 6, 7}));
  }

  data[1] = 9;  // forward programming
  writeBuffer("DSM", 10, {0});
  packet(4, Bytes(data.begin(), data.begin() + 16));
  EXPECT_EQ(readBuffer(10, 1), Bytes{0});  // too short
  packet(4, Bytes(data.begin(), data.begin() + 17));
  EXPECT_EQ(readBuffer(10, 16),
            Bytes{9} + Bytes(data.begin() + 2, data.begin() + 17));

  data[1] = 0x0C;  // text
  writeBuffer("STR", 3, {0x0C, 0});
  packet(4, data);
  EXPECT_EQ(readBuffer(4, 16),
            Bytes{0x0C} + Bytes(data.begin() + 2, data.begin() + 17));

  writeBuffer("HoTT", 4, {0xFF, 0x8F});
  const Bytes text = {0,   0,   0x80, 2,   0x55, 'a', 'b',
                      'c', 'd', 'e',  'f', 'g',  'h', 'i'};  // page 2
  packet(14, Bytes(text.begin(), text.end() - 1));
  EXPECT_EQ(readBuffer(4, 1), Bytes{0xFF});  // too short
  packet(14, text);
  EXPECT_EQ(readBuffer(4, 1), Bytes{0x55});
  EXPECT_EQ(readBuffer(6 + 2 * 9, 9), Bytes(text.begin() + 5, text.end()));

  EXPECT_EQ(availableTelemetryIndex(), sensors);
}

static Bytes sportPacket(uint8_t primId, uint16_t dataId)
{
  Bytes data = {0xBB, primId, (uint8_t)dataId, (uint8_t)(dataId >> 8), 4, 3,
                2,    1};
  uint16_t crc = 0;
  for (int i = 1; i < 8; i++) {
    crc += data[i];
    crc += crc >> 8;
    crc &= 0xFF;
  }
  data.push_back(0xFF - crc);
  return data;
}

TEST_F(UiMulti, SportPacketsForScripts)
{
  allowNewSensors = true;
  const int sensors = availableTelemetryIndex();
  // Numbers of Lua have 24 bits. 0: no packet
  const auto pop = [] {
    return luaValue(
        "(function() local s, p, d, v = sportTelemetryPop() "
        "return s == 0x1B and v == 0x01020304 and p * 0x10000 + d or s or 0 "
        "end)()");
  };
  pop();
  packet(2, sportPacket(0x10, 0x0110));  // a sensor
  EXPECT_EQ(pop(), 0);
  Bytes wrong = sportPacket(0x32, 0x0C30);
  wrong.back()++;
  packet(2, wrong);
  packet(2, Bytes(3));
  EXPECT_EQ(pop(), 0);
  packet(2, sportPacket(0x32, 0x0C30));
  EXPECT_EQ(pop(), 0x320C30);
  packet(2, sportPacket(0x10, 0x5010));
  EXPECT_EQ(pop(), 0x105010);
  EXPECT_EQ(pop(), 0);
  EXPECT_EQ(availableTelemetryIndex(), sensors);
}

TEST_F(UiMulti, PacketsOfAnUnknownModule)
{
  luaValue("crossfireTelemetryPop()");
  for (uint8_t module : {NUM_MODULES, 200})
    rt.send(MSG_TUN_TELEM_RX, Bytes{module, 5, 0x29, 0xEA, 0xEE, 7});
  ui.run(LOOP);
  EXPECT_EQ(luaValue("crossfireTelemetryPop() and 1 or 0"), 0);
}

// The type of the module in the UI and that in the RT differ for a moment
TEST_F(UiMulti, PacketsDuringAChangeOfTheType)
{
  luaValue("crossfireTelemetryPop()");
  const char* const pop = "crossfireTelemetryPop() and 1 or 0";
  reportProtocol(PROTOCOL_CHANNELS_CROSSFIRE);
  packet(1, STATUS);
  EXPECT_FALSE(getMultiModuleStatus(BAY).isValid());
  setModule(MODULE_TYPE_CROSSFIRE);
  reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);
  packet(1, STATUS);
  EXPECT_FALSE(getMultiModuleStatus(BAY).isValid());
  EXPECT_EQ(luaValue(pop), 0);
  reportProtocol(PROTOCOL_CHANNELS_CROSSFIRE);
  rt.send(MSG_TUN_TELEM_RX, Bytes{BAY, 5, 0x29, 0xEA, 0xEE, 7});
  ui.run(LOOP);
  EXPECT_EQ(luaValue(pop), 1);
}

// ---- Bytes of scripts

TEST_F(UiMulti, BytesOfScripts)
{
  struct {
    const char* tag;
    int protocol, address;
    Bytes written;
    Bytes sent;
  } const scripts[] = {
      {"Conf",
       MODULE_SUBTYPE_MULTI_CONFIG,
       4,
       {1, 2, 3, 4, 5, 6, 7, 8},
       {2, 3, 4, 5, 6, 7, 8}},
      {"DSM",
       MODULE_SUBTYPE_MULTI_DSM2,
       3,
       {0x76, 1, 2, 3, 4, 5, 6},
       {0x76, 1, 2, 3, 4, 5, 6}},
      {"Pipe",
       MODULE_SUBTYPE_MULTI_FRSKYA,
       4,
       {8, 1, 2, 3, 4, 5, 6, 7, 8},
       {1, 2, 3, 4, 5, 6, 7, 8}},
      {"RLnk", MODULE_SUBTYPE_MULTI_FLYSKY, 4, {1, 9}, {9}},
  };
  for (const auto& script : scripts) {
    SCOPED_TRACE(script.tag);
    setModule(MODULE_TYPE_MULTIMODULE, script.protocol);
    ui.run(1000);
    reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);
    packet(1, STATUS);
    writeBuffer(script.tag, script.address, script.written);
    ui.run(200);
    EXPECT_EQ(sent(), std::vector<Bytes>{script.sent});
    EXPECT_EQ(readBuffer(script.address, 1), Bytes{0});  // the script goes on
  }
}

TEST_F(UiMulti, ModuleThatTakesNoBytes)
{
  writeBuffer("Conf", 4, {1, 2, 3, 4, 5, 6, 7, 8});
  ui.run(200);  // no status
  packet(1, {0x87, 1, 3, 4, 0, 0});
  ui.run(200);  // its buffer is full
  packet(1, {0x07, 1, 2, 4, 0, 0});
  ui.run(200);  // too old
  EXPECT_TRUE(sent().empty());
  EXPECT_EQ(readBuffer(4, 1), Bytes{1});
  packet(1, STATUS);
  ui.run(100);
  EXPECT_EQ(sent().size(), 1u);
}

TEST_F(UiMulti, HottByteAsLongAsTheScriptRuns)
{
  setModule(MODULE_TYPE_MULTIMODULE, MODULE_SUBTYPE_MULTI_HOTT);
  ui.run(1000);
  reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);
  packet(1, STATUS);
  writeBuffer("HoTT", 5, {0x8F});
  ui.run(100);
  sent();
  ui.run(1000);
  const auto bytes = sent();
  EXPECT_GE(bytes.size(), 15u);
  EXPECT_LE(bytes.size(), 21u);
  EXPECT_EQ(bytes[0], Bytes{0x8F});
  writeBuffer("", 0, {0});
  ui.run(100);
  sent();
  ui.run(200);
  EXPECT_TRUE(sent().empty());
}

// As the configuration tool does it
TEST_F(UiMulti, BytesWaitForTheProtocol)
{
  packet(1, STATUS);
  lua("local m = model.getModule(1) m.protocol = " +
      std::to_string(MODULE_SUBTYPE_MULTI_FRSKYA + 1) +
      " model.setModule(1, m)");
  EXPECT_EQ(g_model.moduleData[BAY].multi.rfProtocol,
            MODULE_SUBTYPE_MULTI_FRSKYA);
  writeBuffer("Pipe", 4, {1, 9});
  size_t before = 0;
  ASSERT_TRUE(ui.runUntil(1900, [&] {
    if (std::none_of(rt.end.msgs.begin(), rt.end.msgs.end(),
                     [](auto& msg) { return msg.first == MSG_TUN_TELEM_TX; })) {
      before = pushes() + before;
      // The RT reports the credit again
      static int ms;
      if (++ms % 100 == 0) reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);
      return false;
    }
    return true;
  }));
  EXPECT_EQ(before, 1u);
  EXPECT_EQ(sent(), std::vector<Bytes>{{9}});
}

// They wait for the RT when the protocol changes
TEST_F(UiMulti, BytesForThePreviousProtocol)
{
  packet(1, STATUS);
  rt.send(MSG_ST_SLOW, [] {
    StSlow slow = {};
    slow.modules[BAY].protocol = PROTOCOL_CHANNELS_MULTIMODULE;
    return slow;
  }());
  ui.run(LOOP);
  writeBuffer("Conf", 4, {1, 2, 3, 4, 5, 6, 7, 8});
  ui.run(100);
  EXPECT_EQ(readBuffer(4, 1), Bytes{0});  // taken
  EXPECT_TRUE(sent().empty());
  setModule(MODULE_TYPE_MULTIMODULE, MODULE_SUBTYPE_MULTI_FRSKYA);
  ui.run(1000);
  reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);  // with credit
  ui.run(200);
  EXPECT_TRUE(sent().empty());
}

TEST_F(UiMulti, SportPacketsOfScripts)
{
  const auto push = [](const char* args) {
    return luaValue(("(function() local r = sportTelemetryPush(" +
                     std::string(args) +
                     ") return r and 1 or r == nil and -1 or 0 end)()")
                        .c_str());
  };
  EXPECT_EQ(push(""), -1);  // another protocol
  setModule(MODULE_TYPE_MULTIMODULE, MODULE_SUBTYPE_MULTI_FRSKYX);
  ui.run(1000);
  reportProtocol(PROTOCOL_CHANNELS_MULTIMODULE);
  packet(1, STATUS);
  EXPECT_EQ(push(""), 1);
  EXPECT_EQ(push("0x17, 0x30, 0x0C30, 0x7E7D"), 1);
  EXPECT_EQ(push("0x17, 0x30, 0x0C30, 1"), 0);
  ui.run(100);
  EXPECT_EQ(sent(),
            (std::vector<Bytes>{{0xB7, 0x30, 0x30, 0x0C, 0x7D, 0x7E, 0, 0}}));
  EXPECT_EQ(push(""), 1);
  // Dropped after 2 s
  packet(1, {0x87, 1, 3, 4, 0, 0});
  EXPECT_EQ(push("0x17, 0x30, 0x0C30, 1"), 1);
  ui.run(1900);
  EXPECT_EQ(push(""), 0);
  ui.run(200);
  EXPECT_EQ(push(""), 1);
  EXPECT_TRUE(sent().empty());
}

// ---- List of protocols

static MultiRfProtocols& protocols()
{
  return *MultiRfProtocols::instance(BAY);
}

static const std::vector<Bytes> LIST = {
    {2},
    {MODULE_SUBTYPE_MULTI_FRSKYX + 1, 'N', 'e', 'w', 0, 0x01, 1, 2, 'x', 'y'},
    {MODULE_SUBTYPE_MULTI_HOTT + 1, 'H', 0, 0, 0},
    {0xFF}};

static const char* newLabel()
{
  static std::string label;
  label = protocols().getProtoLabel(MODULE_SUBTYPE_MULTI_FRSKYX);
  return label.c_str();
}

TEST_F(UiMulti, ListOfTheRt)
{
  const int builtIn = protocols().getNProtos();
  const std::string label = newLabel();
  EXPECT_GT(builtIn, 50);
  EXPECT_FALSE(protocols().triggerScan());
  EXPECT_FALSE(protocols().isScanning());
  // Interrupted
  sendList({LIST[0], LIST[1]});
  EXPECT_EQ(protocols().getNProtos(), builtIn);
  sendList(LIST);
  EXPECT_EQ(protocols().getNProtos(), 2);
  EXPECT_STREQ(newLabel(), "New");
  const auto* proto = protocols().getProto(MODULE_SUBTYPE_MULTI_FRSKYX);
  ASSERT_TRUE(proto);
  EXPECT_TRUE(proto->supportsFailsafe());
  EXPECT_EQ(proto->subProtos, std::vector<std::string>{"xy"});
  // Interrupted, then none
  sendList({LIST[0], LIST[1], {0}, {0xFF}});
  EXPECT_EQ(protocols().getNProtos(), builtIn);
  EXPECT_EQ(newLabel(), label);
}

TEST_F(UiMulti, ListDuringTheLoadOfAModel)
{
  const MultiRfProtocols* before = &protocols();
  sendList({LIST[0], LIST[1]});
  ui.call([] { rtifUiModelUnload(); });
  sendList(LIST);
  EXPECT_STREQ(newLabel(), "New");
  ui.call([] { rtifUiModelLoaded(); });
  ui.selectModel(SECOND);
  EXPECT_EQ(&protocols(), before);
  EXPECT_STREQ(newLabel(), "New");
}

TEST_F(UiMulti, ListAcrossALinkReset)
{
  sendList({LIST[0], LIST[1]});
  newSession();
  EXPECT_STRNE(newLabel(), "New");
  sendList(LIST);
  EXPECT_STREQ(newLabel(), "New");
  EXPECT_EQ(protocols().getNProtos(), 2);
}

// ---- Tools

TEST_F(UiMulti, NoSpectrumAnalyser)
{
  g_eeGeneral.internalModule = MODULE_TYPE_MULTIMODULE;
  lv_async_call([](void*) { QuickMenu::openPage(QM_TOOLS_APPS); }, nullptr);
  ui.run(500);
  ASSERT_TRUE(uiShows(STR_MAIN_MENU_APPS));
  EXPECT_FALSE(uiShows(STR_SPECTRUM_ANALYSER_INT));
  EXPECT_FALSE(uiShows(STR_SPECTRUM_ANALYSER_EXT));
}

// ---- With the RT program

struct UiRtMulti : public UiRtSync {
  MultiModule module{rtHostModuleTx[BAY], rtHostModuleRx[BAY]};

  void SetUp() override
  {
    rtHostStep = [this](const Bytes& rx, Bytes& tx) {
      rtHostProcessStep(rx, tx);
      module.step();
    };
    start();
    // The period of this module, otherwise two long frames have no pause
    rtHostCalls.push_back(testCall(TestCall::MIXER_PERIOD, 0, 0, 7));
    ui.call([] { setModule(MODULE_TYPE_MULTIMODULE); });
    ASSERT_TRUE(
        ui.runUntil(5000, [] { return getMultiModuleStatus(BAY).isValid(); }));
    ui.run(1000);
  }
  ~UiRtMulti() { rtHostStep = rtHostProcessStep; }
};

TEST_F(UiRtMulti, StatusAndList)
{
  EXPECT_NE(statusText(), STR_MODULE_NO_TELEMETRY);
  EXPECT_EQ(protocols().getNProtos(), 3);
  EXPECT_EQ(protocols().getProtoLabel(1), "BB");
}

TEST_F(UiRtMulti, AScriptAndItsProtocol)
{
  module.frames.clear();
  writeBuffer("Conf", 4, {1, 2, 3, 4, 5, 6, 7, 8});
  ui.run(500);
  EXPECT_EQ(module.additional(), (std::vector<Bytes>{{2, 3, 4, 5, 6, 7, 8}}));
  module.send(16, Bytes{0} + Bytes(20, 'a'));
  ui.run(100);
  EXPECT_EQ(readBuffer(13, 20), Bytes(20, 'a'));

  // Not to the protocol before
  module.frames.clear();
  lua("local m = model.getModule(1) m.protocol = " +
      std::to_string(MODULE_SUBTYPE_MULTI_HOTT + 1) + " model.setModule(1, m)");
  writeBuffer("HoTT", 5, {0x8F});
  ui.run(2000);
  int before = 0, after = 0;
  for (const Bytes& frame : module.frames) {
    if ((frame[1] & 0x1F) != ((MODULE_SUBTYPE_MULTI_HOTT + 1) & 0x1F)) {
      before++;
      EXPECT_EQ(frame.size(), 0u + MultiModule::FRAME);
    } else {
      after += frame.size() == MultiModule::FRAME + 1;
    }
  }
  EXPECT_GT(before, 0);
  EXPECT_GT(after, 50);
}

// A script writes in each main loop and does not check whether the UI has taken
// the last message
TEST_F(UiRtMulti, MessagesInEachDelayedMainLoop)
{
  ui.call([] {
    setModule(MODULE_TYPE_MULTIMODULE, MODULE_SUBTYPE_MULTI_DSM2);
  });
  rtHostCalls.push_back(testCall(TestCall::MIXER_PERIOD, 0, 0, 22));
  ui.run(1000);
  writeBuffer("DSM", 3, {0});
  module.frames.clear();
  static uint8_t count;
  lv_timer_t* script = lv_timer_create(
      [](lv_timer_t*) {
        const uint8_t message[] = {0x76, ++count, 2, 3, 4, 5, 6};
        memcpy(Multi_Buffer + 3, message, sizeof(message));
      },
      0, nullptr);
  for (int i = 0; i < 100; i++) {
    steppedBlock("menus", i % 30);
    ui.run(40);
  }
  lv_timer_del(script);
  ui.run(200);
  EXPECT_GT(count, 60);
  Bytes written, received;
  for (uint8_t i = 1; i <= count; i++) written.push_back(i);
  for (const Bytes& message : module.additional())
    received.push_back(message[1]);
  EXPECT_EQ(received, written);
}
