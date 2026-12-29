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

#include "edgetx.h"
#include "multi.h"
#include "os/async.h"
#include "os/task.h"
#include "os/timer.h"
#include "pulses/afhds3.h"
#include "pulses/flysky.h"
#include "mixer_scheduler.h"
#include "io/multi_protolist.h"
#include "hal/module_port.h"
#include "sensor_names.h"

#include <list>

#if !defined(SIMU)
  #include <FreeRTOS/include/FreeRTOS.h>
  #include <FreeRTOS/include/timers.h>
#endif

#include "spektrum.h"
#include "fifo.h"

#if defined(CROSSFIRE)
  #include "crossfire.h"
#endif

#if defined(GHOST)
  #include "ghost.h"
#endif

#if defined(MULTIMODULE)
  #include "hitec.h"
  #include "hott.h"
  #include "multi.h"
#endif

#if  defined(MULTIMODULE) || defined(PPM)
  #include "mlink.h"
#endif

#if defined(MULTIMODULE) || defined(AFHDS2) || defined(AFHDS3)
  #include "flysky_ibus.h"
#endif

struct telemetry_buffer {
  uint8_t buffer[TELEMETRY_RX_PACKET_SIZE];
  uint8_t length;
};

uint8_t telemetryStreaming = 0;
uint8_t telemetryState = TELEMETRY_INIT;

TelemetryData telemetryData;
static rxStatStruct rxStat;

telemetry_buffer _telemetry_rx_buffer[NUM_MODULES];

static void clearTelemetryRxBuffers()
{
  memset(_telemetry_rx_buffer, 0, sizeof(_telemetry_rx_buffer));
}

uint8_t* getTelemetryRxBuffer(uint8_t moduleIdx)
{
  return _telemetry_rx_buffer[moduleIdx].buffer;
}

uint8_t &getTelemetryRxBufferCount(uint8_t moduleIdx)
{
  return _telemetry_rx_buffer[moduleIdx].length;
}

rxStatStruct *getRxStatLabels() {
  // default to RSSI/db notation
  rxStat.label = STR_RXSTAT_LABEL_RSSI;
  rxStat.unit  = STR_RXSTAT_UNIT_DBM;
  rxStat.max   = 99;

  // Currently we can only display a single rx stat in settings/telemetry.
  // If both modules are used we choose the internal one
  // TODO: have to rx stat sections in settings/telemetry
  uint8_t moduleToUse = INTERNAL_MODULE;

  if(g_model.moduleData[INTERNAL_MODULE].type == MODULE_TYPE_NONE &&
     g_model.moduleData[EXTERNAL_MODULE].type != MODULE_TYPE_NONE) {
    moduleToUse = EXTERNAL_MODULE;
  }

  uint8_t moduleType = g_model.moduleData[moduleToUse].type;

  switch (moduleType) {
#if defined(MULTIMODULE)
    case MODULE_TYPE_MULTIMODULE: {
      uint8_t multiProtocol = g_model.moduleData[moduleToUse].multi.rfProtocol;

      if (multiProtocol == MODULE_SUBTYPE_MULTI_FS_AFHDS2A ||
          multiProtocol == MODULE_SUBTYPE_MULTI_HOTT ||
          multiProtocol == MODULE_SUBTYPE_MULTI_MLINK) {
        rxStat.label = STR_RXSTAT_LABEL_RQLY;
        rxStat.unit = STR_RXSTAT_UNIT_PERCENT;
        rxStat.max = 100;
      }
    } break;
#endif
    case MODULE_TYPE_PPM:
      if (g_model.moduleData[moduleToUse].subType == PPM_PROTO_TLM_MLINK) {
        rxStat.label = STR_RXSTAT_LABEL_RQLY;
        rxStat.unit = STR_RXSTAT_UNIT_PERCENT;
        rxStat.max = 100;
      }
      break;

    case MODULE_TYPE_CROSSFIRE:
    case MODULE_TYPE_GHOST:
      rxStat.label = STR_RXSTAT_LABEL_RQLY;
      rxStat.unit = STR_RXSTAT_UNIT_PERCENT;
      rxStat.max = 100;
      break;

#if defined(RADIO_NV14_FAMILY) && defined(AFHDS2)
    case MODULE_TYPE_FLYSKY_AFHDS2A:
      extern uint32_t NV14internalModuleFwVersion;

      if (moduleToUse == INTERNAL_MODULE) {
        if (NV14internalModuleFwVersion >= 0x1000E) {
          rxStat.label = STR_RXSTAT_LABEL_SIGNAL;
          rxStat.unit = STR_RXSTAT_UNIT_NOUNIT;
          rxStat.max = 99;
        }
      }
      break;
#endif
  }

  return &rxStat;
}

// This can only be changed when the mixer is not
// running as the priority of the timer task is
// lower.
volatile uint8_t _telemetryIsPolling = false;

static void (*telemetryMirrorSendByte)(void*, uint8_t) = nullptr;
static void* telemetryMirrorSendByteCtx = nullptr;

void telemetrySetMirrorCb(void* ctx, void (*fct)(void*, uint8_t))
{
  telemetryMirrorSendByte = nullptr;
  telemetryMirrorSendByteCtx = ctx;
  telemetryMirrorSendByte = fct;
}

void telemetryMirrorSend(uint8_t data)
{
  auto _sendByte = telemetryMirrorSendByte;
  auto _ctx = telemetryMirrorSendByteCtx;

  if (_sendByte) {
    _sendByte(_ctx, data);
  }
}

//
// Telemetry mirror input (host -> module)
//
// Bytes received on the mirror serial port are forwarded to the
// telemetry port of the module (radio -> module direction).
//
// Two input flavours, same as the Lua serial input:
// - ports with a receive callback (USB-VCP): the callback pushes
//   bytes into a FIFO from ISR context
// - ports polled via getByte (AUX serial)
//
// The FIFO is drained by telemetryMirrorInputFlush(), called from the
// mixer task: that task is the only writer of the module serial port
// (it feeds the channels frames), so no locking is needed on the
// module port. Data is sent in small chunks to not delay the channels
// frames; if the module port is still busy sending, forwarding is
// retried at the next call. When the FIFO overflows, or when no module
// port is available, bytes are dropped and counted.
//

#define TELEMETRY_MIRROR_INPUT_FIFO_SIZE  256
#define TELEMETRY_MIRROR_INPUT_MAX_CHUNK  16

static Fifo<uint8_t, TELEMETRY_MIRROR_INPUT_FIFO_SIZE> _mirrorRxFifo;
static volatile bool _mirrorRxFifoActive = false;
static uint32_t _mirrorRxDropped = 0;

static int (*_mirrorGetByte)(void*, uint8_t*) = nullptr;
static void* _mirrorGetByteCtx = nullptr;

void telemetryMirrorSetGetByte(void* ctx, int (*fct)(void*, uint8_t*))
{
  _mirrorGetByte = nullptr;
  _mirrorGetByteCtx = ctx;
  _mirrorGetByte = fct;
}

void telemetryMirrorAllocRxFifo()
{
  _mirrorRxFifo.clear();
  _mirrorRxFifoActive = true;
}

void telemetryMirrorFreeRxFifo()
{
  // do not free: the receive callback can still be running in ISR
  // context; with the FIFO inactive it only counts dropped bytes
  _mirrorRxFifoActive = false;
}

void telemetryMirrorReceiveData(uint8_t* buf, uint32_t len)
{
  if (!_mirrorRxFifoActive) {
    _mirrorRxDropped += len;
    return;
  }

  while (len--) {
    if (_mirrorRxFifo.hasSpace(1)) {
      _mirrorRxFifo.push(*buf);
    } else {
      _mirrorRxDropped++;
    }
    buf++;
  }
}

uint32_t telemetryMirrorInputDropped()
{
  return _mirrorRxDropped;
}

// fill chunk from the input source, up to 'size' bytes
static uint32_t _mirrorInputFill(uint8_t* buf, uint32_t size)
{
  uint32_t count = 0;

  if (_mirrorGetByte) {
    while (count < size) {
      if (_mirrorGetByte(_mirrorGetByteCtx, &buf[count]) <= 0) break;
      count++;
    }
  } else if (_mirrorRxFifoActive) {
    while (count < size && _mirrorRxFifo.pop(buf[count])) count++;
  }

  return count;
}

void telemetryMirrorInputFlush()
{
  if (!_mirrorGetByte && !_mirrorRxFifoActive) return;

  // find the serial TX port of the active module (telemetry port,
  // radio -> module direction)
  const etx_serial_driver_t* drv = nullptr;
  void* ctx = nullptr;
  for (uint8_t i = 0; i < MAX_MODULES; i++) {
    auto mod = pulsesGetModuleDriver(i);
    if (!mod || !mod->drv || !mod->ctx) continue;

    auto mod_st = (etx_module_state_t*)mod->ctx;
    auto _drv = modulePortGetSerialDrv(mod_st->tx);
    if (!_drv) continue;

    // (modulePortGetType() does not check for a NULL port)
    if (modulePortGetType(mod_st->tx) != ETX_MOD_TYPE_SERIAL) continue;

    auto _ctx = modulePortGetCtx(mod_st->tx);
    if (!_ctx || !_drv->sendByte) continue;

    drv = _drv;
    ctx = _ctx;
    break;
  }

  if (!drv) {
    // nowhere to send: drop pending input so it does not go stale
    uint8_t byte;
    while (_mirrorInputFill(&byte, 1) > 0) _mirrorRxDropped++;
    return;
  }

  // module port busy (e.g. channels frame still being sent): retry later
  if (drv->txCompleted && !drv->txCompleted(ctx)) return;

  // keep chunks small: the chunk is sent after the channels frame and
  // occupies the module UART until done
  // keep the chunk aligned: the serial driver can use it directly for DMA
  alignas(4) static uint8_t chunk[TELEMETRY_MIRROR_INPUT_MAX_CHUNK] __DMA_NO_CACHE;
  uint32_t count = _mirrorInputFill(chunk, TELEMETRY_MIRROR_INPUT_MAX_CHUNK);
  if (count == 0) return;

  if (drv->sendBuffer) {
    drv->sendBuffer(ctx, chunk, count);
  } else {
    for (uint32_t i = 0; i < count; i++) drv->sendByte(ctx, chunk[i]);
  }
}

static timer_handle_t telemetryTimer = TIMER_INITIALIZER;

static void telemetryTimerCb(timer_handle_t* h)
{
  PERF_MARK(TELEMETRY_PERIOD);
  PERF_START(TELEMETRY);
  telemetryWakeup();
  PERF_STOP(TELEMETRY);
}

void telemetryStart()
{
  if (!timer_is_created(&telemetryTimer)) {
    timer_create(&telemetryTimer, telemetryTimerCb, "Telem", 2, true);
  }

  clearTelemetryRxBuffers();
  timer_start(&telemetryTimer);
}

void telemetryStop()
{
  if (!timer_is_created(&telemetryTimer)) {
    timer_stop(&telemetryTimer);
  }
}

static volatile bool _poll_frame_queued[NUM_MODULES] = {false};
#if PERF_ENABLED
static volatile uint32_t _poll_frame_trigger_time[NUM_MODULES];
#endif

static void _poll_frame(void *pvParameter1, uint32_t ulParameter2)
{
  _telemetryIsPolling = true;

  auto drv = (const etx_proto_driver_t*)pvParameter1;
  auto module = (uint8_t)ulParameter2;
#if PERF_ENABLED
  perfRecord(PERF_TELEMETRY_FRAME_DELAY,
             ticksNow() - _poll_frame_trigger_time[module]);
#endif
  _poll_frame_queued[module] = false;

  auto mod = pulsesGetModuleDriver(module);
  if (!mod || !mod->drv || !mod->ctx || (drv != mod->drv))
    return;

  auto ctx = mod->ctx;
  auto mod_st = (etx_module_state_t*)ctx;
  auto serial_drv = modulePortGetSerialDrv(mod_st->rx);
  auto serial_ctx = modulePortGetCtx(mod_st->rx);

  if (!serial_drv || !serial_ctx || !serial_drv->copyRxBuffer)
    return;

  uint8_t frame[TELEMETRY_RX_PACKET_SIZE];

  int frame_len = serial_drv->copyRxBuffer(serial_ctx, frame, TELEMETRY_RX_PACKET_SIZE);
  if (frame_len > 0) {

    LOG_TELEMETRY_WRITE_START();
    for (int i = 0; i < frame_len; i++) {
      telemetryMirrorSend(frame[i]);
      LOG_TELEMETRY_WRITE_BYTE(frame[i]);
    }

    uint8_t* rxBuffer = getTelemetryRxBuffer(module);
    uint8_t& rxBufferCount = getTelemetryRxBufferCount(module);
    PERF_START(TELEMETRY_FRAME);
    drv->processFrame(ctx, frame, frame_len, rxBuffer, &rxBufferCount);
    PERF_STOP(TELEMETRY_FRAME);
    PERF_ADD(TELEMETRY_BYTES, frame_len);
  }

  _telemetryIsPolling = false;
}

void telemetryFrameTrigger_ISR(uint8_t module, const etx_proto_driver_t* drv)
{
#if PERF_ENABLED
  if (_poll_frame_queued[module]) {
    PERF_COUNT(TELEMETRY_FRAME_MERGED);
    return;
  }
  _poll_frame_trigger_time[module] = ticksNow();
  // a full timer queue also leaves the data to a later interrupt
  if (!async_call_isr(_poll_frame, &_poll_frame_queued[module], (void*)drv,
                      module))
    PERF_COUNT(TELEMETRY_FRAME_MERGED);
#else
  async_call_isr(_poll_frame, &_poll_frame_queued[module], (void*)drv, module);
#endif
}

inline bool isBadAntennaDetected()
{
  if (!isRasValueValid())
    return false;

  if (telemetryData.swrInternal.isFresh() &&
      telemetryData.swrInternal.value() > FRSKY_BAD_ANTENNA_THRESHOLD)
    return true;

  if (telemetryData.swrExternal.isFresh() &&
      telemetryData.swrExternal.value() > FRSKY_BAD_ANTENNA_THRESHOLD)
    return true;

  return false;
}

static inline void pollTelemetry(uint8_t module, const etx_proto_driver_t* drv, void* ctx)
{
  if (!drv || !drv->processData) return;

  auto mod_st = (etx_module_state_t*)ctx;
  auto serial_drv = modulePortGetSerialDrv(mod_st->rx);
  auto serial_ctx = modulePortGetCtx(mod_st->rx);

  if (!serial_drv  || !serial_ctx || !serial_drv->getByte)
    return;

  uint8_t* rxBuffer = getTelemetryRxBuffer(module);
  uint8_t& rxBufferCount = getTelemetryRxBufferCount(module);

  uint8_t data;
  if (serial_drv->getByte(serial_ctx, &data) > 0) {
    uint32_t bytes = 0;
    LOG_TELEMETRY_WRITE_START();
    do {
      telemetryMirrorSend(data);
      drv->processData(ctx, data, rxBuffer, &rxBufferCount);
      LOG_TELEMETRY_WRITE_BYTE(data);
      bytes++;
    } while (serial_drv->getByte(serial_ctx, &data) > 0);
    PERF_ADD(TELEMETRY_BYTES, bytes);
  }
}

void telemetryWakeup()
{
  _telemetryIsPolling = true;
  for (uint8_t i = 0; i < MAX_MODULES; i++) {
    auto mod = pulsesGetModuleDriver(i);
    if (!mod) continue;
    pollTelemetry(i, mod->drv, mod->ctx);
  }
  _telemetryIsPolling = false;

  for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
    const TelemetrySensor& sensor = g_model.telemetrySensors[i];
    if (sensor.type == TELEM_TYPE_CALCULATED) {
      telemetryItems[i].eval(sensor);
    }
  }

#if defined(VARIO)
  if (TELEMETRY_STREAMING() && !IS_FAI_ENABLED()) {
    varioWakeup();
  }
#endif

  static tmr10ms_t alarmsCheckTime = 0;
#define SCHEDULE_NEXT_ALARMS_CHECK(seconds) \
  alarmsCheckTime = get_tmr10ms() + (100 * (seconds))
  if (int32_t(get_tmr10ms() - alarmsCheckTime) > 0) {
    SCHEDULE_NEXT_ALARMS_CHECK(1 /*second*/);

    bool sensorLost = false;
    for (int i = 0; i < MAX_TELEMETRY_SENSORS; i++) {
      if (isTelemetryFieldAvailable(i)) {
        TelemetryItem& item = telemetryItems[i];
        if (item.timeout == 0) {
          TelemetrySensor* sensor = &g_model.telemetrySensors[i];
          if (sensor->unit != UNIT_DATETIME) {
            item.setOld();
            sensorLost = true;
          }
        }
      }
    }

    if (sensorLost && TELEMETRY_STREAMING() &&
        !g_model.disableTelemetryWarning) {
      audioEvent(AU_SENSOR_LOST);
    }

#if defined(PXX1) || defined(PXX2)
    if (isBadAntennaDetected()) {
      AUDIO_RAS_RED();
      if (POPUP_WARNING_ON_UI_TASK(STR_WARNING, STR_ANTENNAPROBLEM))
        SCHEDULE_NEXT_ALARMS_CHECK(10 /*seconds*/);
    }
#endif

    if (!g_model.disableTelemetryWarning) {
      if (TELEMETRY_STREAMING()) {
        if (TELEMETRY_RSSI() < g_model.rfAlarms.critical) {
          AUDIO_RSSI_RED();
          SCHEDULE_NEXT_ALARMS_CHECK(10 /*seconds*/);
        } else if (TELEMETRY_RSSI() < g_model.rfAlarms.warning) {
          AUDIO_RSSI_ORANGE();
          SCHEDULE_NEXT_ALARMS_CHECK(10 /*seconds*/);
        }
      }

      if (TELEMETRY_STREAMING()) {
        if (telemetryState == TELEMETRY_INIT) {
          AUDIO_TELEMETRY_CONNECTED();
        } else if (telemetryState == TELEMETRY_KO) {
          AUDIO_TELEMETRY_BACK();

#if defined(CROSSFIRE)
          // TODO: move to crossfire code
#if defined(HARDWARE_EXTERNAL_MODULE)
          if (isModuleCrossfire(EXTERNAL_MODULE)) {
            moduleState[EXTERNAL_MODULE].counter = CRSF_FRAME_MODELID;
          }
#endif

#if defined(HARDWARE_INTERNAL_MODULE)
          if (isModuleCrossfire(INTERNAL_MODULE)) {
            moduleState[INTERNAL_MODULE].counter = CRSF_FRAME_MODELID;
          }
#endif
#endif
        }
        telemetryState = TELEMETRY_OK;
      } else if (telemetryState == TELEMETRY_OK) {
        telemetryState = TELEMETRY_KO;
        if (!isModuleInBeepMode()) {
          AUDIO_TELEMETRY_LOST();
        }
      }
    }
  }
}

void telemetryInterrupt10ms()
{
  if (telemetryStreaming > 0) {
    bool tick160ms = (telemetryStreaming & 0x0F) == 0;
    for (int i=0; i<MAX_TELEMETRY_SENSORS; i++) {
      const TelemetrySensor & sensor = g_model.telemetrySensors[i];
      if (sensor.type == TELEM_TYPE_CALCULATED) {
        telemetryItems[i].per10ms(sensor);
      }
      if (tick160ms && telemetryItems[i].timeout > 0) {
        telemetryItems[i].timeout--;
      }
    }
    telemetryStreaming--;
  }
  else {
#if !defined(SIMU)
    telemetryData.rssi.reset();
#endif
    for (int i=0; i<MAX_TELEMETRY_SENSORS; i++) {
      const TelemetrySensor & sensor = g_model.telemetrySensors[i];
      TelemetryItem & telemetryItem = telemetryItems[i];
      if (telemetryItem.isAvailable() && !sensor.isOfflineFresh()) {
        telemetryItem.setOld();
      }
    }
  }
}

void telemetryReset()
{
  telemetryData.clear();

  for (auto & telemetryItem : telemetryItems) {
    telemetryItem.clear();
  }

  telemetryStreaming = 0; // reset counter only if valid telemetry packets are being detected
  telemetryState = TELEMETRY_INIT;
}

#if defined(LOG_TELEMETRY) && !defined(SIMU)
extern FIL g_telemetryFile;
void logTelemetryWriteStart()
{
  static tmr10ms_t lastTime = 0;
  tmr10ms_t newTime = get_tmr10ms();
  if (lastTime != newTime) {
    struct gtm utm;
    gettime(&utm);
    f_printf(&g_telemetryFile, "\r\n%4d-%02d-%02d,%02d:%02d:%02d.%02d0:",
             utm.tm_year + TM_YEAR_BASE, utm.tm_mon + 1, utm.tm_mday,
             utm.tm_hour, utm.tm_min, utm.tm_sec, g_ms100);
    lastTime = newTime;
  }
}

void logTelemetryWriteByte(uint8_t data)
{
  f_printf(&g_telemetryFile, " %02X", data);
}
#endif

OutputTelemetryBuffer outputTelemetryBuffer __DMA_NO_CACHE;

#if defined(LUA)
TelemetryQueue* luaInputTelemetryFifo = nullptr;
#if defined(COLORLCD)
std::list<TelemetryQueue*> telemetryQueues;

// Scripts register / destroy their queue from the menus task, while frames are
// pushed into them from the timer task (telemetry RX runs there, at a higher
// priority). Both the list and the queue lifetime need to be serialised.
static mutex_handle_t telemetryQueueMutex;

void telemetryQueuesInit()
{
  mutex_create(&telemetryQueueMutex);
}

void registerTelemetryQueue(TelemetryQueue* queue)
{
  MutexLock lock = MutexLock::MakeInstance(&telemetryQueueMutex);
  telemetryQueues.emplace_back(queue);
}

void destroyTelemetryQueue(TelemetryQueue* queue)
{
  MutexLock lock = MutexLock::MakeInstance(&telemetryQueueMutex);
  telemetryQueues.remove(queue);
  delete queue;
}
#else
void telemetryQueuesInit() {}
#endif

static void pushDataToQueue(TelemetryQueue* queue, uint8_t* data, int length)
{
  if (queue && queue->hasSpace(length)) {
    for (uint8_t i = 0; i < length; i += 1) {
      queue->push(data[i]);
    }
  }
}

void pushTelemetryDataToQueues(uint8_t* data, int length)
{
#if defined(COLORLCD)
  {
    MutexLock lock = MutexLock::MakeInstance(&telemetryQueueMutex);
    for (auto it = telemetryQueues.cbegin(); it != telemetryQueues.cend(); ++it)
      pushDataToQueue(*it, data, length);
  }
#endif
  pushDataToQueue(luaInputTelemetryFifo, data, length);
}
#endif

#if defined(HARDWARE_INTERNAL_MODULE)
static ModuleSyncStatus moduleSyncStatus[NUM_MODULES];

ModuleSyncStatus &getModuleSyncStatus(uint8_t moduleIdx)
{
  return moduleSyncStatus[moduleIdx];
}
#else
static ModuleSyncStatus moduleSyncStatus;

ModuleSyncStatus &getModuleSyncStatus(uint8_t moduleIdx)
{
  return moduleSyncStatus;
}
#endif

ModuleSyncStatus::ModuleSyncStatus()
{
  memset(this, 0, sizeof(ModuleSyncStatus));
}

void ModuleSyncStatus::update(uint16_t newRefreshRate, int16_t newInputLag)
{
  if (!newRefreshRate)
    return;

  if (newRefreshRate < MIN_REFRESH_RATE)
    newRefreshRate = newRefreshRate * (MIN_REFRESH_RATE / (newRefreshRate + 1));
  else if (newRefreshRate > MAX_REFRESH_RATE)
    newRefreshRate = MAX_REFRESH_RATE;

  refreshRate = newRefreshRate;
  inputLag    = newInputLag;
  currentLag  = newInputLag;
  lastUpdate  = get_tmr10ms();

#if 0
  TRACE("[SYNC] update rate = %dus; lag = %dus",refreshRate,currentLag);
#endif
}

void ModuleSyncStatus::invalidate() {
  //make invalid after use
  currentLag = 0;
}

uint16_t ModuleSyncStatus::getAdjustedRefreshRate()
{
  // While the mixer overruns its period (and drops triggers), the module
  // reports frames as late: correcting that lag shortens the next period and
  // makes the next overrun certain. Keep the plain rate until the mixer fits.
  if (mixerSchedulerIsOverloaded()) {
    currentLag = 0;
    return refreshRate;
  }

  int16_t lag = currentLag;
  int32_t newRefreshRate = refreshRate;

  if (lag == 0) {
    return refreshRate;
  }

  newRefreshRate += lag;

  if (newRefreshRate < MIN_REFRESH_RATE) {
      newRefreshRate = MIN_REFRESH_RATE;
  }
  else if (newRefreshRate > MAX_REFRESH_RATE) {
    newRefreshRate = MAX_REFRESH_RATE;
  }

  currentLag -= newRefreshRate - refreshRate;
#if 0
  TRACE("[SYNC] mod rate = %dus; lag = %dus",newRefreshRate,currentLag);
#endif

  return (uint16_t)newRefreshRate;
}

void ModuleSyncStatus::getRefreshString(char * statusText)
{
  if (!isValid()) {
    return;
  }

  char * tmp = statusText;
#if defined(DEBUG)
  *tmp++ = 'L';
  tmp = strAppendSigned(tmp, inputLag, 5);
  tmp = strAppend(tmp, "R");
  tmp = strAppendUnsigned(tmp, refreshRate, 5);
#else
  tmp = strAppend(tmp, "Sync ");
  tmp = strAppendUnsigned(tmp, refreshRate);
#endif
  tmp = strAppend(tmp, "us");
}
