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

#include <FreeRTOS/include/FreeRTOS.h>
#include <FreeRTOS/include/stream_buffer.h>

#include "hal/abnormal_reboot.h"
#include "hal/adc_driver.h"
#include "hal/audio_driver.h"
#include "hal/fatfs_diskio.h"
#include "hal/module_port.h"
#include "hal/serial_driver.h"
#include "hal/storage.h"
#include "hal/usb_driver.h"
#include "hal/watchdog_driver.h"

#include "edgetx.h"
#if defined(INTERNAL_GPS)
#include "gps_ubx.h"
#endif
#include "os/sleep.h"
#include "os/time.h"
#include "os/task.h"
#include "timers_driver.h"

#if defined(BLUETOOTH)
#include "bluetooth_driver.h"
#endif

#include "tasks.h"
#include "tasks/mixer_task.h"

#include "cli.h"

#if defined(CLI_INPUT_INJECT) && defined(COLORLCD)
#include "storage/modelslist.h"
// gui/colorlcd/model/model_select.cpp
const char* modelSelectLoad(ModelCell* model, bool alarms);
#endif

#include <ctype.h>
#include <malloc.h>
#include <new>
#include <stdarg.h>
#include <string.h>

#include "lua/lua_states.h"
#include "pdm_wav_recorder.h"

#define CLI_COMMAND_MAX_ARGS           8
#define CLI_COMMAND_MAX_LEN            256

// CLI receive buffer size
#if defined(CLI_FILE_ACCESS)
// Holds one fput block (CLI_FPUT_MAX) while the SD card is busy
#define CLI_FPUT_MAX 4096
#define CLI_RX_BUFFER_SIZE (CLI_FPUT_MAX + 64)
#else
#define CLI_RX_BUFFER_SIZE 256
#endif

#define CLI_PRINT_BUFFER_SIZE 128

task_handle_t cliTaskId;
TASK_DEFINE_STACK(cliStack, CLI_STACK_SIZE);

static uint8_t cliRxBufferStorage[CLI_RX_BUFFER_SIZE];
static StaticStreamBuffer_t cliRxBufferStatic;

// CLI receive stream buffer
static StreamBufferHandle_t cliRxBuffer;

// CLI receive call back
void (*cliReceiveCallBack)(uint8_t* buf, uint32_t len) = nullptr;

// CLI send call back
static void (*cliSendCb)(void*, uint8_t) = nullptr;
static void* cliSendCtx = nullptr;

static const etx_serial_driver_t* cliSerialDriver = nullptr;
static void* cliSerialDriverCtx = nullptr;

static uint8_t cliTracesEnabled = false;
static void (*cliTracesOldCb)(void*, uint8_t);
static void* cliTracesOldCbCtx;

void cliSetSendCb(void* ctx, void (*cb)(void*, uint8_t))
{
  cliSendCb = nullptr;
  cliSendCtx = ctx;
  cliSendCb = cb;
}

// Called from receive ISR (either USB or UART)
static void cliReceiveData(uint8_t* buf, uint32_t len)
{
  if (cliReceiveCallBack)
    cliReceiveCallBack(buf, len);
}

// Assumes it is called from ISR...
static void cliDefaultRx(uint8_t *buf, uint32_t len)
{
  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
  xStreamBufferSendFromISR(cliRxBuffer, buf, len, &xHigherPriorityTaskWoken);
  portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

static void cliEnableDbg()
{
  if (dbgSerialGetSendCb() != cliSendCb) {
    cliTracesOldCb = dbgSerialGetSendCb();
    cliTracesOldCbCtx = dbgSerialGetSendCbCtx();
    dbgSerialSetSendCb(nullptr, nullptr);
    dbgSerialSetSendCb(cliSendCtx, cliSendCb);
  }
}

static void cliDisableDbg()
{
  if (dbgSerialGetSendCb() == cliSendCb) {
    dbgSerialSetSendCb(nullptr, nullptr);
    dbgSerialSetSendCb(cliTracesOldCbCtx, cliTracesOldCb);
  }
}

void cliSetSerialDriver(void* ctx, const etx_serial_driver_t* drv)
{
  cliSerialDriver = nullptr;
  cliSerialDriverCtx = ctx;
  cliSerialDriver = drv;

  if (drv) {
    if (drv->setReceiveCb) drv->setReceiveCb(ctx, cliReceiveData);
    cliSetSendCb(ctx, drv->sendByte);
    if (cliTracesEnabled) {
      cliEnableDbg();
    }
  } else {
    cliSetSendCb(nullptr, nullptr);
    cliDisableDbg();
  }
}

#if defined(USB_SERIAL)
void usbSerialPutc(void*, uint8_t);

// The USB TX ring drops bytes when full, and the CLI is the one writer
// allowed to wait for room. If the host stops reading (port closed), give
// up after a while and drop until it reads again, instead of stalling on
// every byte.
#define CLI_USB_TX_TIMEOUT_MS 200

static void cliUsbWaitTx()
{
  static bool stalled = false;

  if (usbSerialFreeSpace() > 0) {
    stalled = false;
    return;
  }
  if (stalled) return;

  for (int i = 0; i < CLI_USB_TX_TIMEOUT_MS; i++) {
    sleep_ms(1);
    if (usbSerialFreeSpace() > 0) return;
  }
  stalled = true;
}
#endif

static void cliPutc(uint8_t c)
{
  auto send = cliSendCb;
  if (!send) return;
#if defined(USB_SERIAL)
  if (send == usbSerialPutc) cliUsbWaitTx();
#endif
  send(cliSendCtx, c);
}

static void cliSerialPrintf(const char * format, ...)
{
  va_list arglist;
  char tmp[CLI_PRINT_BUFFER_SIZE];

  // no need to do anything if we don't have an output
  if (!cliSendCb) return;
  
  va_start(arglist, format);
  vsnprintf(tmp, CLI_PRINT_BUFFER_SIZE-1, format, arglist);
  tmp[CLI_PRINT_BUFFER_SIZE-1] = '\0';
  va_end(arglist);

  for (const char* t = tmp; *t; t++) cliPutc(*t);
}

#define cliSerialPrint(...) \
  do { cliSerialPrintf(__VA_ARGS__); cliSerialCrlf(); } while(0)

static void cliSerialPutc(uint8_t c) { cliPutc(c); }

static void cliSerialCrlf()
{
  cliSerialPutc('\r');
  cliSerialPutc('\n');
}

static uint32_t cliGetBaudRate()
{
  auto drv = cliSerialDriver;
  auto ctx = cliSerialDriverCtx;

  if (drv && drv->getBaudrate) {
    return drv->getBaudrate(ctx);
  }

  return 0;
}


char cliLastLine[CLI_COMMAND_MAX_LEN+1];

typedef int (* CliFunction) (const char ** args);
static int cliExecLine(char * line);
static int cliExecCommand(const char ** argv);
static int cliHelp(const char ** argv);

struct CliCommand
{
  const char * name;
  CliFunction func;
  const char * args;
};

struct MemArea
{
  const char * name;
  void * start;
  int size;
};

void cliPrompt()
{
  cliSerialPutc('>');
  cliSerialPutc(' ');
}

// argv[] slots past the last argument are null: read them as ""
static const char * cliArg(const char ** argv, int index)
{
  return argv[index] ? argv[index] : "";
}

int toLongLongInt(const char ** argv, int index, long long int * val)
{
  const char * s = cliArg(argv, index);
  if (*s == '\0') {
    return 0;
  }
  else {
    int base = 10;
    if (strlen(s) > 2 && s[0] == '0' && s[1] == 'x') {
      base = 16;
      s += 2;
    }
    char * endptr = nullptr;
    *val = strtoll(s, &endptr, base);
    if (*endptr == '\0')
      return 1;
    else {
      cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], cliArg(argv, index));
      return -1;
    }
  }
}

int toInt(const char ** argv, int index, int * val)
{
  long long int lval = 0;
  int result = toLongLongInt(argv, index, &lval);
  *val = (int)lval;
  return result;
}

// "30" -> 30 s, "30.52" -> 30 s 520 ms
static int toSeconds(const char ** argv, int index, int * sec, int * ms)
{
  const char * s = argv[index];
  if (s == nullptr || *s == '\0') return 0;

  char * endptr = nullptr;
  long v = strtol(s, &endptr, 10);
  if (endptr == s || v < 0 || v > 59) {
    cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], s);
    return -1;
  }
  *sec = (int)v;
  *ms = 0;
  if (*endptr == '\0') return 1;
  if (*endptr != '.') {
    cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], s);
    return -1;
  }

  int scale = 100;
  for (const char * p = endptr + 1; *p; p++) {
    if (*p < '0' || *p > '9') {
      cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], s);
      return -1;
    }
    if (scale) {
      *ms += (*p - '0') * scale;
      scale /= 10;
    }
  }
  return 2;
}

int cliBeep(const char ** argv)
{
  int freq = BEEP_DEFAULT_FREQ;
  int duration = 100;
  if (toInt(argv, 1, &freq) >= 0 && toInt(argv, 2, &duration) >= 0) {
    audioQueue.playTone(freq, duration, 20, PLAY_NOW | PLAY_PURE);
  }
  return 0;
}

int cliPlay(const char ** argv)
{
  audioQueue.playFile(cliArg(argv, 1), PLAY_NOW);
  return 0;
}

#if defined(PDM_CLOCK)
// Record from the PDM microphone to a 16-bit mono WAV file. The actual
// capture + resampling + WAV I/O lives in PdmWavRecorder so the same
// pipeline is reused by the GUI recorder tool.
int cliRecord(const char ** argv)
{
  if (!argv[1] || !argv[1][0]) {
    cliSerialPrint("%s: missing filename", argv[0]);
    return 0;
  }

  int seconds = 5;
  if (cliArg(argv, 2)[0]) {
    if (toInt(argv, 2, &seconds) == 0 || seconds <= 0 || seconds > 600) {
      cliSerialPrint("%s: Invalid duration \"%s\"", argv[0], cliArg(argv, 2));
      return 0;
    }
  }

  char pathBuf[64];
  const char* path = argv[1];
  const size_t nameLen = strlen(argv[1]);
  const bool hasExt =
      nameLen >= 4 && strcasecmp(argv[1] + nameLen - 4, ".wav") == 0;
  if (!hasExt) {
    if (nameLen + 5 > sizeof(pathBuf)) {
      cliSerialPrint("%s: path too long", argv[0]);
      return 0;
    }
    memcpy(pathBuf, argv[1], nameLen);
    memcpy(pathBuf + nameLen, ".wav", 5);
    path = pathBuf;
  }

  const uint32_t totalSamples = PdmWavRecorder::DST_RATE * (uint32_t)seconds;
  // Capture only runs while needed — bring the hardware up for this command.
  pdmStart();
  PdmWavRecorder rec;
  FRESULT res = rec.start(path, (uint32_t)seconds);
  if (res != FR_OK) {
    pdmStop();
    cliSerialPrint("%s: cannot open \"%s\" (err %u)", argv[0], path,
                   (unsigned)res);
    return 0;
  }

  cliSerialPrint("Recording %d s (%u samples @ %u Hz) to %s",
                 seconds, (unsigned)totalSamples,
                 (unsigned)PdmWavRecorder::DST_RATE, path);

  while (rec.isRecording() && rec.getSamplesWritten() < totalSamples) {
    sleep_ms(50);
  }

  rec.stop();
  pdmStop();
  cliSerialPrint("Recorded %u samples (%u bytes)",
                 (unsigned)rec.getSamplesWritten(),
                 (unsigned)rec.getBytesWritten());
  return 0;
}
#endif // PDM_CLOCK

int cliLs(const char ** argv)
{
  FILINFO fno;
  DIR dir;

  FRESULT res = f_opendir(&dir, cliArg(argv, 1));        /* Open the directory */
  if (res == FR_OK) {
    for (;;) {
      res = f_readdir(&dir, &fno);                   /* Read a directory item */
      if (res != FR_OK || fno.fname[0] == 0) break;  /* Break on error or end of dir */
      cliSerialPrint(fno.fname);
    }
    f_closedir(&dir);
  }
  else {
    cliSerialPrint("%s: Invalid directory \"%s\"", argv[0], cliArg(argv, 1));
  }
  return 0;
}

#if defined(CLI_FILE_ACCESS)

static bool cliUInt(const char ** argv, int index, uint32_t * val)
{
  const char * s = cliArg(argv, index);
  char * end = nullptr;
  *val = strtoul(s, &end, 0);
  if (end == s || *end != '\0') {
    cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], s);
    return false;
  }
  return true;
}

// lsl <dir>: "<d|f> <size> <name>" per entry
int cliLsl(const char ** argv)
{
  FILINFO fno;
  DIR dir;
  FRESULT res = f_opendir(&dir, cliArg(argv, 1));
  if (res != FR_OK) {
    cliSerialPrint("%s: Invalid directory \"%s\"", argv[0], cliArg(argv, 1));
    return 0;
  }
  for (;;) {
    res = f_readdir(&dir, &fno);
    if (res != FR_OK || fno.fname[0] == 0) break;
    cliSerialPrint("%c %lu %s", (fno.fattrib & AM_DIR) ? 'd' : 'f',
                   (unsigned long)fno.fsize, fno.fname);
  }
  f_closedir(&dir);
  return 0;
}

// fread <path> <offset> <len>: one line of hex, len <= CLI_FPUT_MAX
int cliFRead(const char ** argv)
{
  uint32_t offset, len;
  if (!cliUInt(argv, 2, &offset) || !cliUInt(argv, 3, &len)) return 0;
  if (len > CLI_FPUT_MAX) {
    cliSerialPrint("%s: len > %d", argv[0], CLI_FPUT_MAX);
    return 0;
  }
  FIL file;
  if (f_open(&file, cliArg(argv, 1), FA_OPEN_EXISTING | FA_READ) != FR_OK) {
    cliSerialPrint("%s: File not found \"%s\"", argv[0], cliArg(argv, 1));
    return 0;
  }
  uint8_t buf[256];
  static const char hex[] = "0123456789abcdef";
  bool ok = f_lseek(&file, offset) == FR_OK;
  cliSerialPrintf("OK ");
  while (ok && len) {
    UINT n = 0;
    if (f_read(&file, buf, len < sizeof(buf) ? len : sizeof(buf), &n) != FR_OK || n == 0) break;
    for (UINT i = 0; i < n; i++) {
      cliSerialPutc(hex[buf[i] >> 4]);
      cliSerialPutc(hex[buf[i] & 15]);
    }
    len -= n;
  }
  f_close(&file);
  cliSerialCrlf();
  return 0;
}

// fwrite <path> <offset> [<hex>]: offset 0 truncates the file first
int cliFWrite(const char ** argv)
{
  uint32_t offset;
  if (!cliUInt(argv, 2, &offset)) return 0;
  const char * h = cliArg(argv, 3);
  size_t hl = strlen(h);
  if (hl & 1) {
    cliSerialPrint("%s: odd hex length", argv[0]);
    return 0;
  }
  uint8_t buf[CLI_COMMAND_MAX_LEN / 2];
  size_t n = hl / 2;
  if (n > sizeof(buf)) n = sizeof(buf);
  for (size_t i = 0; i < n; i++) {
    unsigned v;
    char pair[3] = { h[2 * i], h[2 * i + 1], 0 };
    char * end = nullptr;
    v = strtoul(pair, &end, 16);
    if (*end != '\0') {
      cliSerialPrint("%s: bad hex", argv[0]);
      return 0;
    }
    buf[i] = v;
  }
  FIL file;
  BYTE mode = FA_WRITE | (offset == 0 ? FA_CREATE_ALWAYS : FA_OPEN_EXISTING);
  FRESULT res = f_open(&file, cliArg(argv, 1), mode);
  if (res == FR_OK) res = f_lseek(&file, offset);
  UINT written = 0;
  if (res == FR_OK && n) res = f_write(&file, buf, n, &written);
  if (res == FR_OK) res = f_close(&file); else f_close(&file);
  if (res != FR_OK || written != n)
    cliSerialPrint("ERR %d", (int)res);
  else
    cliSerialPrint("OK %u", (unsigned)written);
  return 0;
}

// fput <path> <offset> <len>: <len> raw bytes follow the command line; offset 0 truncates
int cliFPut(const char ** argv)
{
  uint32_t offset, len;
  if (!cliUInt(argv, 2, &offset) || !cliUInt(argv, 3, &len)) return 0;
  if (len > CLI_FPUT_MAX) {
    cliSerialPrint("ERR len > %d", CLI_FPUT_MAX);
    return 0;
  }
  FIL file;
  BYTE mode = FA_WRITE | (offset == 0 ? FA_CREATE_ALWAYS : FA_OPEN_EXISTING);
  FRESULT res = f_open(&file, cliArg(argv, 1), mode);
  bool open = res == FR_OK;
  if (open) res = f_lseek(&file, offset);
  uint32_t got = 0;
  uint8_t buf[256];
  // Always consume the whole block so a failed write does not leave data in the line parser
  while (got < len) {
    size_t n = xStreamBufferReceive(cliRxBuffer, buf, len - got < sizeof(buf) ? len - got : sizeof(buf),
                                    1000 / portTICK_PERIOD_MS);
    if (!n) break;
    if (res == FR_OK) {
      UINT w = 0;
      res = f_write(&file, buf, n, &w);
      if (res == FR_OK && w != n) res = FR_DENIED;
    }
    got += n;
  }
  if (open) {
    FRESULT cr = f_close(&file);
    if (res == FR_OK) res = cr;
  }
  if (res != FR_OK || got != len)
    cliSerialPrint("ERR %d got %u of %u", (int)res, (unsigned)got, (unsigned)len);
  else
    cliSerialPrint("OK %u", (unsigned)got);
  return 0;
}

int cliRm(const char ** argv)
{
  FRESULT res = f_unlink(cliArg(argv, 1));
  if (res == FR_OK) cliSerialPrint("OK"); else cliSerialPrint("ERR %d", (int)res);
  return 0;
}

int cliMkdir(const char ** argv)
{
  FRESULT res = f_mkdir(cliArg(argv, 1));
  if (res == FR_OK) cliSerialPrint("OK"); else cliSerialPrint("ERR %d", (int)res);
  return 0;
}
#endif // CLI_FILE_ACCESS

int cliRead(const char ** argv)
{
  FIL file;
  uint32_t bytesRead = 0;
  int bufferSize;
  if (toInt(argv, 2, &bufferSize) == 0 || bufferSize < 0 ) {
    cliSerialPrint("%s: Invalid buffer size \"%s\"", argv[0], cliArg(argv, 2));
    return 0;
  }

  uint8_t * buffer = (uint8_t*) malloc(bufferSize);
  if (!buffer) {
    cliSerialPrint("Not enough memory");
    return 0;
  }

  FRESULT result = f_open(&file, cliArg(argv, 1), FA_OPEN_EXISTING | FA_READ);
  if (result != FR_OK) {
    free(buffer);
    cliSerialPrint("%s: File not found \"%s\"", argv[0], cliArg(argv, 1));
    return 0;
  }

  tmr10ms_t start = get_tmr10ms();

  while (true) {
    UINT read;
    result = f_read(&file, buffer, sizeof(buffer), &read);
    if (result == FR_OK) {
      if (read == 0) {
        // end of file
        f_close(&file);
        break;
      }
      bytesRead += read;
    }
  }
  uint32_t elapsedTime = (get_tmr10ms() - start) * 10;
  if (elapsedTime == 0) elapsedTime = 1;
  uint32_t speed = bytesRead / elapsedTime;
  cliSerialPrint("Read %d bytes in %d ms, speed %d kB/s", bytesRead, elapsedTime, speed);
  free(buffer);
  return 0;
}

int cliReadSD(const char ** argv)
{
  int startSector;
  int numberOfSectors;
  int bufferSectors;
  if (toInt(argv, 1, &startSector) == 0 || startSector < 0 ) {
    cliSerialPrint("%s: Invalid start sector \"%s\"", argv[0], cliArg(argv, 1));
    return 0;
  }
  if (toInt(argv, 2, &numberOfSectors) == 0 || numberOfSectors < 0 ) {
    cliSerialPrint("%s: Invalid number of sectors \"%s\"", argv[0], cliArg(argv, 2));
    return 0;
  }

  if (toInt(argv, 3, &bufferSectors) == 0 || bufferSectors < 0 ) {
    cliSerialPrint("%s: Invalid number of buffer sectors \"%s\"", argv[0], cliArg(argv, 3));
    return 0;
  }

  uint8_t * buffer = (uint8_t*) malloc(512*bufferSectors);
  if (!buffer) {
    cliSerialPrint("Not enough memory");
    return 0;
  }

  uint32_t bytesRead = numberOfSectors * 512;
  tmr10ms_t start = get_tmr10ms();

  auto drv = storageGetDefaultDriver();
  while (numberOfSectors > 0) {
    DRESULT res = drv->read(0, buffer, startSector, bufferSectors);
    if (res != RES_OK) {
      cliSerialPrint("disk_read error: %d, sector: %d(%d)", res, startSector, numberOfSectors);
    }
#if 0
    for(uint32_t n=0; n<bufferSectors; ++n) {
      dump(buffer + n*512, 32);
    }
#endif
#if 0
    // calc checksumm
    uint32_t summ = 0;
    for(int n=0; n<(bufferSectors*512); ++n) {
      summ += buffer[n];
    }
    cliSerialPrint("sector %d(%d) checksumm: %u", startSector, numberOfSectors, summ);
#endif
    if (numberOfSectors >= bufferSectors) {
      numberOfSectors -= bufferSectors;
      startSector += bufferSectors;
    }
    else {
      numberOfSectors = 0;
    }
  }

  uint32_t elapsedTime = (get_tmr10ms() - start) * 10;
  if (elapsedTime == 0) elapsedTime = 1;
  uint32_t speed = bytesRead / elapsedTime;
  cliSerialPrint("Read %d bytes in %d ms, speed %d kB/s", bytesRead, elapsedTime, speed);
  free(buffer);
  return 0;
}

#if defined(DEBUG)
FIL sdtest_File __DMA;

int cliTestFatFsSD(const char ** argv)
{
  constexpr char filename[] = "cliTestFile";
  constexpr int bufferSize = 512;
  uint8_t buffer[bufferSize];

  // Create a file
  auto result = f_open(&sdtest_File, filename, FA_OPEN_ALWAYS | FA_WRITE | FA_OPEN_APPEND);
  if (result != FR_OK) {
    cliSerialPrint("Cannot create file");
  } else {
	cliSerialPrint("Test file created");
  }

  // Write to file
  unsigned int written;
  memset(buffer, 0xFF, bufferSize);

  if (f_write(&sdtest_File, buffer, bufferSize, &written) == FR_OK) {
    cliSerialPrint("%d bytes written", bufferSize);
  } else {
    cliSerialPrint("Cannot write to file");
  }

  // Close file
  if (f_close(&sdtest_File) != FR_OK) {
    // close failed, forget file
	cliSerialPrint("Cannot close file");
  } else {
	cliSerialPrint("Test file closed successfully");
  }

  // Open for append
  result = f_open(&sdtest_File, filename, FA_WRITE | FA_OPEN_APPEND);
  if (result != FR_OK) {
    cliSerialPrint("Cannot open file for append");
  } else {
	cliSerialPrint("Test file opened for append");
  }

  // Write to file
  if (f_write(&sdtest_File, buffer, bufferSize, &written) == FR_OK) {
    cliSerialPrint("%d bytes appended", bufferSize);
  } else {
    cliSerialPrint("Cannot write to file");
  }

  // Close file
  if (f_close(&sdtest_File) != FR_OK) {
	cliSerialPrint("Cannot close file");
  } else {
	cliSerialPrint("Test file closed successfully");
  }

  // Open for read
  result = f_open(&sdtest_File, filename, FA_READ);
  if (result != FR_OK) {
     cliSerialPrint("Cannot open file for read");
  } else {
	 cliSerialPrint("Test file opened for read");
  }

  // Check file content
  uint8_t data = 0;
  for(int n=0; n<bufferSize*2; n++) {
    if(f_read(&sdtest_File, &data, 1, &written) != FR_OK) {
      cliSerialPrint("Cannot read from file");
    } else {
	  if(data != 0xFF) {
		cliSerialPrint("File contains data errors");
	  }
	}
  }
  cliSerialPrint("File read completed");

  // Close file
  if (f_close(&sdtest_File) != FR_OK) {
    // close failed, forget file
	cliSerialPrint("Cannot close file");
  } else {
	cliSerialPrint("Test file closed successfully");
  }

  // Delete file
  if (f_unlink(filename) != FR_OK) {
    // close failed, forget file
	cliSerialPrint("Cannot delete file");
  } else {
	cliSerialPrint("Test file deleted successfully");
  }
  cliSerialCrlf();
  return 0;
}
#endif

int cliTestSD(const char ** argv)
{
  // Do the read test on the SD card and report back the result
  auto drv = storageGetDefaultDriver();

  // get sector count
  uint32_t sectorCount;
  if (drv->ioctl(0, GET_SECTOR_COUNT, &sectorCount) != RES_OK) {
    cliSerialPrint("Error: can't read sector count");
    return 0;
  }
  cliSerialPrint("SD card has %u sectors", sectorCount);

  // read last 16 sectors one sector at the time
  cliSerialPrint("Starting single sector read test, reading 16 sectors one by one");
  uint8_t * buffer = (uint8_t*) malloc(512);
  if (!buffer) {
    cliSerialPrint("Not enough memory");
    return 0;
  }

  for (uint32_t s = sectorCount - 16; s<sectorCount; ++s) {
    DRESULT res = drv->read(0, buffer, s, 1);
    if (res != RES_OK) {
      cliSerialPrint("sector %d read FAILED, err: %d", s, res);
    }
    else {
      cliSerialPrint("sector %d read OK", s);
    }
  }
  free(buffer);
  cliSerialCrlf();

  // read last 16 sectors, two sectors at the time with a multi-block read
  buffer = (uint8_t *) malloc(512*2);
  if (!buffer) {
    cliSerialPrint("Not enough memory");
    return 0;
  }

  cliSerialPrint("Starting multiple sector read test, reading two sectors at the time");
  for (uint32_t s = sectorCount - 16; s < sectorCount; s += 2) {
    DRESULT res = drv->read(0, buffer, s, 2);
    if (res != RES_OK) {
      cliSerialPrint("sector %d-%d read FAILED, err: %d", s, s+1, res);
    }
    else {
      cliSerialPrint("sector %d-%d read OK", s, s+1);
    }
  }
  free(buffer);
  cliSerialCrlf();

  // read last 16 sectors, all sectors with single multi-block read
  buffer = (uint8_t*) malloc(512*16);
  if (!buffer) {
    cliSerialPrint("Not enough memory");
    return 0;
  }

  cliSerialPrint("Starting multiple sector read test, reading 16 sectors at the time");
  DRESULT res = drv->read(0, buffer, sectorCount - 16, 16);
  if (res != RES_OK) {
    cliSerialPrint("sector %d-%d read FAILED, err: %d", sectorCount-16, sectorCount-1, res);
  }
  else {
    cliSerialPrint("sector %d-%d read OK", sectorCount-16, sectorCount-1);
  }
  free(buffer);
  cliSerialCrlf();

  return 0;
}

int cliTestNew()
{
  char * tmp = nullptr;
  cliSerialPrint("Allocating 1kB with new()");
  sleep_ms(200);
  tmp = new char[1024];
  if (tmp) {
    cliSerialPrint("\tsuccess");
    delete[] tmp;
    tmp = nullptr;
  }
  else {
    cliSerialPrint("\tFAILURE");
  }

  cliSerialPrint("Allocating 10MB with (std::nothrow) new()");
  sleep_ms(200);
  tmp = new (std::nothrow) char[1024*1024*10];
  if (tmp) {
    cliSerialPrint("\tFAILURE, tmp = %p", tmp);
    delete[] tmp;
    tmp = nullptr;
  }
  else {
    cliSerialPrint("\tsuccess, allocaton failed, tmp = 0");
  }

  cliSerialPrint("Allocating 10MB with new()");
  sleep_ms(200);
  tmp = new char[1024*1024*10];
  if (tmp) {
    cliSerialPrint("\tFAILURE, tmp = %p", tmp);
    delete[] tmp;
    tmp = nullptr;
  }
  else {
    cliSerialPrint("\tsuccess, allocaton failed, tmp = 0");
  }
  cliSerialPrint("Test finished");
  return 0;
}

#if defined(COLORLCD)

extern bool perMainEnabled;
typedef void (*timedTestFunc_t)(void);

#if defined(DEBUG_LCD)
void testDrawSolidFilledRectangle()
{
  lcdDrawFilledRect(0, 0, LCD_W, LCD_H, SOLID, COLOR_THEME_SECONDARY3);
}

void testDrawFilledRectangle()
{
  lcdDrawFilledRect(0, 0, LCD_W, LCD_H, DOTTED, COLOR_THEME_SECONDARY3);
}

void testDrawSolidFilledRoundedRectangle()
{
  lcdDrawFilledRect(0, 0, LCD_W / 2, LCD_H / 2, SOLID,
                    ROUND | COLOR_THEME_SECONDARY3);
}

void testDrawSolidHorizontalLine1() { lcdDrawSolidHorizontalLine(0, 0, 1, 0); }

void testDrawSolidHorizontalLine2()
{
  lcdDrawSolidHorizontalLine(0, 0, LCD_W, 0);
}

void testDrawSolidVerticalLine1() { lcdDrawSolidVerticalLine(0, 0, 1, 0); }

void testDrawSolidVerticalLine2() { lcdDrawSolidVerticalLine(0, 0, LCD_H, 0); }

void testDrawDiagonalLine()
{
  lcdDrawLine(0, 0, LCD_W, LCD_H, SOLID, COLOR_THEME_SECONDARY1);
}

void testEmpty() {}

void testDrawRect()
{
  lcdDrawRect(0, 0, LCD_W, LCD_H, 2, SOLID, COLOR_THEME_SECONDARY1);
}

void testDrawText()
{
  lcdDrawText(0, LCD_H / 2, "The quick brown fox jumps over the lazy dog",
              COLOR_THEME_SECONDARY1);
}

void testDrawTextVertical()
{
  lcdDrawText(30, LCD_H, "The quick brown fox ",
              COLOR_THEME_SECONDARY1 | VERTICAL);
}

void testClear() { lcdClear(); }

#define RUN_GRAPHICS_TEST(name, runtime) \
  runTimedFunctionTest(name, #name, runtime, 100)

float runTimedFunctionTest(timedTestFunc_t func, const char *name,
                           uint32_t runtime, uint16_t step)
{
  const uint32_t start = time_get_ms();
  uint32_t noRuns = 0;
  uint32_t actualRuntime = 0;
  while ((actualRuntime = time_get_ms() - start) < runtime) {
    for (uint16_t n = 0; n < step; n++) {
      func();
    }
    lcdRefresh();
    noRuns += step;
  }
  const float result = (noRuns * 500.0f) / (float)actualRuntime;  // runs/second
  cliSerialPrint("Test %s speed: %lu.%02u, (%lu runs in %lu ms)", name,
              uint32_t(result), uint16_t((result - uint32_t(result)) * 100.0f),
              noRuns, actualRuntime);
  sleep_ms(200);
  return result;
}

int cliTestGraphics()
{
  cliSerialPrint("Starting graphics performance test...");
  sleep_ms(200);

  watchdogSuspend(6000 /*60s*/);
  if (pulsesStarted()) {
    pausePulses();
  }
  mixerTaskStop();
  perMainEnabled = false;

  float result = 0;
  RUN_GRAPHICS_TEST(testEmpty, 1000);
  // result += RUN_GRAPHICS_TEST(testDrawSolidHorizontalLine1, 1000);
  result += RUN_GRAPHICS_TEST(testDrawSolidHorizontalLine2, 1000);
  // result += RUN_GRAPHICS_TEST(testDrawSolidVerticalLine1, 1000);
  result += RUN_GRAPHICS_TEST(testDrawSolidVerticalLine2, 1000);
  result += RUN_GRAPHICS_TEST(testDrawDiagonalLine, 1000);
  result += RUN_GRAPHICS_TEST(testDrawSolidFilledRectangle, 1000);
  result += RUN_GRAPHICS_TEST(testDrawSolidFilledRoundedRectangle, 1000);
  result += RUN_GRAPHICS_TEST(testDrawRect, 1000);
  result += RUN_GRAPHICS_TEST(testDrawFilledRectangle, 1000);
  result += RUN_GRAPHICS_TEST(testDrawBlackOverlay, 1000);
  result += RUN_GRAPHICS_TEST(testDrawText, 1000);
  result += RUN_GRAPHICS_TEST(testDrawTextVertical, 1000);
  result += RUN_GRAPHICS_TEST(testClear, 1000);

  cliSerialPrint("Total speed: %lu.%02u", uint32_t(result),
              uint16_t((result - uint32_t(result)) * 100.0f));

  perMainEnabled = true;
  if (pulsesStarted()) {
    resumePulses();
  }
  mixerTaskStart();
  watchdogSuspend(0);

  return 0;
}
#endif

#if defined(DEBUG_RAM)
void memoryRead(const uint8_t *src, uint32_t size)
{
  // uint8_t data;
  while (size--) {
    /*data =*/*(const uint8_t volatile *)src;
    ++src;
  }
}

void memoryRead(const uint32_t *src, uint32_t size)
{
  while (size--) {
    *(const uint32_t volatile *)src;
    ++src;
  }
}

uint32_t *testbuff[100];

void memoryCopy(uint8_t *dest, const uint8_t *src, uint32_t size)
{
  while (size--) {
    *dest = *src;
    ++src;
    ++dest;
  }
}

void memoryCopy(uint32_t *dest, const uint32_t *src, uint32_t size)
{
  while (size--) {
    *dest = *src;
    ++src;
    ++dest;
  }
}

#define MEMORY_SPEED_BLOCK_SIZE (4 * 1024)

void testMemoryReadFrom_RAM_8bit()
{
  memoryRead((const uint8_t *)cliLastLine, MEMORY_SPEED_BLOCK_SIZE);
}

void testMemoryReadFrom_RAM_32bit()
{
  memoryRead((const uint32_t *)0x20000000, MEMORY_SPEED_BLOCK_SIZE / 4);
}

void testMemoryReadFrom_SDRAM_8bit()
{
  memoryRead((const uint8_t *)0xD0000000, MEMORY_SPEED_BLOCK_SIZE);
}

void testMemoryReadFrom_SDRAM_32bit()
{
  memoryRead((const uint32_t *)0xD0000000, MEMORY_SPEED_BLOCK_SIZE / 4);
}

extern uint8_t *LCD_FIRST_FRAME_BUFFER;
extern uint8_t *LCD_SECOND_FRAME_BUFFER;

void testMemoryCopyFrom_RAM_to_SDRAM_32bit()
{
  memoryCopy((uint32_t *)LCD_FIRST_FRAME_BUFFER, (const uint32_t *)cliLastLine,
             MEMORY_SPEED_BLOCK_SIZE / 4);
}

void testMemoryCopyFrom_RAM_to_SDRAM_8bit()
{
  memoryCopy((uint8_t *)LCD_FIRST_FRAME_BUFFER, (const uint8_t *)cliLastLine,
             MEMORY_SPEED_BLOCK_SIZE);
}

void testMemoryCopyFrom_SDRAM_to_SDRAM_32bit()
{
  memoryCopy((uint32_t *)LCD_FIRST_FRAME_BUFFER,
             (const uint32_t *)LCD_SECOND_FRAME_BUFFER,
             MEMORY_SPEED_BLOCK_SIZE / 4);
}

void testMemoryCopyFrom_SDRAM_to_SDRAM_8bit()
{
  memoryCopy((uint8_t *)LCD_FIRST_FRAME_BUFFER,
             (const uint8_t *)LCD_SECOND_FRAME_BUFFER, MEMORY_SPEED_BLOCK_SIZE);
}

#define RUN_MEMORY_TEST(name, runtime) \
  runTimedFunctionTest(name, #name, runtime, 100)

int cliTestMemorySpeed()
{
  cliSerialPrint("Starting memory speed test...");
  sleep_ms(200);

  watchdogSuspend(6000 /*60s*/);
  if (pulsesStarted()) {
    pausePulses();
  }
  mixerTaskStop();
  perMainEnabled = false;

  float result = 0;
  result += RUN_MEMORY_TEST(testMemoryReadFrom_RAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryReadFrom_RAM_32bit, 200);
  result += RUN_MEMORY_TEST(testMemoryReadFrom_SDRAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryReadFrom_SDRAM_32bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_RAM_to_SDRAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_RAM_to_SDRAM_32bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_SDRAM_to_SDRAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_SDRAM_to_SDRAM_32bit, 200);

  LTDC_Cmd(DISABLE);
  cliSerialPrint("Disabling LCD...");
  sleep_ms(200);

  result += RUN_MEMORY_TEST(testMemoryReadFrom_RAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryReadFrom_RAM_32bit, 200);
  result += RUN_MEMORY_TEST(testMemoryReadFrom_SDRAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryReadFrom_SDRAM_32bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_RAM_to_SDRAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_RAM_to_SDRAM_32bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_SDRAM_to_SDRAM_8bit, 200);
  result += RUN_MEMORY_TEST(testMemoryCopyFrom_SDRAM_to_SDRAM_32bit, 200);

  cliSerialPrint("Total speed: %lu.%02u", uint32_t(result),
              uint16_t((result - uint32_t(result)) * 100.0f));

  LTDC_Cmd(ENABLE);

  perMainEnabled = true;
  if (pulsesStarted()) {
    resumePulses();
  }
  mixerTaskStart();
  watchdogSuspend(0);

  return 0;
}
#endif

#endif  // #if defined(COLORLCD)

#if defined(DEBUG)
int cliTest(const char ** argv)
{
  if (!strcmp(cliArg(argv, 1), "new")) {
    return cliTestNew();
  }
#if defined(COLORLCD)
#if defined(DEBUG_LCD)
  else if (!strcmp(cliArg(argv, 1), "graphics")) {
    return cliTestGraphics();
  }
#endif
#if defined(DEBUG_RAM)
  else if (!strcmp(cliArg(argv, 1), "memspd")) {
    return cliTestMemorySpeed();
  }
#endif
#endif
  else {
    cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], cliArg(argv, 1));
  }
  return 0;
}

int cliTrace(const char ** argv)
{
  if (!strcmp(cliArg(argv, 1), "on")) {
    cliEnableDbg();
    cliTracesEnabled = true;
  }
  else if (!strcmp(cliArg(argv, 1), "off")) {
    cliTracesEnabled = false;
    cliDisableDbg();
  }
  else {
    cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], cliArg(argv, 1));
  }
  return 0;
}

int cliStackInfo(const char ** argv)
{
  cliSerialPrint("[MENUS] %d available / %d bytes",
                 task_get_stack_usage(&menusTaskId),
                 task_get_stack_size(&menusTaskId));
  cliSerialPrint("[MIXER] %d available / %d bytes",
                 task_get_stack_usage(&mixerTaskId),
                 task_get_stack_size(&mixerTaskId));
#if defined(AUDIO)
  cliSerialPrint("[AUDIO] %d available / %d bytes",
                 task_get_stack_usage(&audioTaskId),
                 task_get_stack_size(&audioTaskId));
#endif
#if defined(CLI)
  cliSerialPrint("[CLI] %d available / %d bytes",
                 task_get_stack_usage(&cliTaskId),
                 task_get_stack_size(&cliTaskId));
#endif
  return 0;
}

extern int _heap_start;
extern int _heap_end;
extern unsigned char *heap;

int cliMemoryInfo(const char ** argv)
{
  // struct mallinfo {
  //   int arena;    /* total space allocated from system */
  //   int ordblks;  /* number of non-inuse chunks */
  //   int smblks;   /* unused -- always zero */
  //   int hblks;    /* number of mmapped regions */
  //   int hblkhd;   /* total space in mmapped regions */
  //   int usmblks;  /* unused -- always zero */
  //   int fsmblks;  /* unused -- always zero */
  //   int uordblks; /* total allocated space */
  //   int fordblks; /* total non-inuse space */
  //   int keepcost; /* top-most, releasable (via malloc_trim) space */
  // };
  struct mallinfo info = mallinfo();
  cliSerialPrint("mallinfo:");
  cliSerialPrint("\tarena    %d bytes", info.arena);
  cliSerialPrint("\tordblks  %d bytes", info.ordblks);
  cliSerialPrint("\tuordblks %d bytes", info.uordblks);
  cliSerialPrint("\tfordblks %d bytes", info.fordblks);
  cliSerialPrint("\tkeepcost %d bytes", info.keepcost);

  cliSerialPrint("\nHeap:");
  cliSerialPrint("\tstart %p", (unsigned char *)&_heap_start);
  cliSerialPrint("\tend   %p", (unsigned char *)&_heap_end);
  cliSerialPrint("\tcurr  %p", heap);
  cliSerialPrint("\tused  %d bytes", (int)(heap - (unsigned char *)&_heap_start));
  cliSerialPrint("\tfree  %d bytes", (int)((unsigned char *)&_heap_end - heap));

#if defined(LUA)
  cliSerialPrint("\nLua:");
  uint32_t s = luaGetMemUsed(lsScripts);
  cliSerialPrint("\tScripts %u", s);
#if defined(COLORLCD)
  uint32_t w = luaGetMemUsed(lsWidgets);
  uint32_t e = luaExtraMemoryUsage;
  cliSerialPrint("\tWidgets %u", w);
  cliSerialPrint("\tExtra   %u", e);
  cliSerialPrint("------------");
  cliSerialPrint("\tTotal   %u", s + w + e);
#endif
#endif
  return 0;
}
#endif

int cliReboot(const char ** argv)
{
#if !defined(SIMU)
  if (!strcmp(cliArg(argv, 1), "wdt")) {
    // do a user requested watchdog test by pausing mixer thread
    pulsesStop();
  }
#if defined(FIRMWARE_QSPI) || defined(BOOTLOADER_DFU)
  else if (!strcmp(cliArg(argv, 1), "dfu")) {
    // start the bootloader in DFU mode
    abnormalRebootSetCmd(REBOOT_CMD_DFU);
#if defined(BOOTLOADER_DFU)
    abnormalRebootQuiesce();
    abnormalRebootResetClocks();
    abnormalRebootJump(FIRMWARE_ADDRESS);
#else
    NVIC_SystemReset();
#endif
  }
#endif
  else {
    NVIC_SystemReset();
  }
#endif
  return 0;
}

const MemArea memAreas[] = {
  { "RCC", RCC, sizeof(RCC_TypeDef) },
  { "GPIOA", GPIOA, sizeof(GPIO_TypeDef) },
  { "GPIOB", GPIOB, sizeof(GPIO_TypeDef) },
  { "GPIOC", GPIOC, sizeof(GPIO_TypeDef) },
  { "GPIOD", GPIOD, sizeof(GPIO_TypeDef) },
  { "GPIOE", GPIOE, sizeof(GPIO_TypeDef) },
  { "GPIOF", GPIOF, sizeof(GPIO_TypeDef) },
  { "GPIOG", GPIOG, sizeof(GPIO_TypeDef) },
  { "USART1", USART1, sizeof(USART_TypeDef) },
  { "USART2", USART2, sizeof(USART_TypeDef) },
  { "USART3", USART3, sizeof(USART_TypeDef) },
  { nullptr, nullptr, 0 },
};

int cliSet(const char **argv)
{
  if (!strcmp(cliArg(argv, 1), "rtc")) {
    struct gtm t;
    int year, month, day, hour, minute, second, ms = 0;
    int secOk = toSeconds(argv, 7, &second, &ms);
    if (toInt(argv, 2, &year) > 0 && toInt(argv, 3, &month) > 0 &&
        toInt(argv, 4, &day) > 0 && toInt(argv, 5, &hour) > 0 &&
        toInt(argv, 6, &minute) > 0 && secOk > 0) {
      t.tm_year = year - TM_YEAR_BASE;
      t.tm_mon = month - 1;
      t.tm_mday = day;
      t.tm_hour = hour;
      t.tm_min = minute;
      t.tm_sec = second;
      // update local timestamp and get wday calculated
      g_rtcTime = gmktime(&t);
      // the CLI is driven by a host, the menu is where someone sets it by hand
      rtcSetTimeAt(&t, (uint16_t)ms);
#if defined(DEBUG)
      const struct RtcCalibReport * rep = rtcGetCalibrationReport();
      if (rep->elapsed != 0) {
        int32_t ppm10 = 0;
        if (rep->elapsed > 0)
          ppm10 = (int32_t)(((int64_t)rep->errorMs * 10000) / rep->elapsed);
        cliSerialPrint("rtc drift = %d ms over %d s (%d ppm x10)", (int)rep->errorMs,
                    (int)rep->elapsed, (int)ppm10);
      }
      int32_t units = rtcGetCalibration();
      cliSerialPrint("rtc calibration: %s (now %d units, %d ppm x10)",
                  rtcCalibrationResultText(rep->result), (int)units,
                  (int)rtcCalibrationPpm10(units));
#endif
    } else {
      cliSerialPrint("%s: Invalid arguments \"%s\" \"%s\"", argv[0], cliArg(argv, 1),
                  cliArg(argv, 2));
      return -1;
    }
  }
#if defined(DEBUG)
  else if (!strcmp(cliArg(argv, 1), "rtccal")) {
    int ppm = 0;
    if (!strcmp(cliArg(argv, 2), "reset")) {
      rtcResetCalibration();
    } else if (toInt(argv, 2, &ppm) > 0) {
      rtcSetCalibration(rtcCalibrationUnits(ppm));
    } else {
      cliSerialPrint("%s: expected \"reset\" or a ppm value", argv[0]);
      return -1;
    }
    int32_t units = rtcGetCalibration();
    cliSerialPrint("rtc calibration = %d units (%d ppm x10), reference = %u",
                   (int)units, (int)rtcCalibrationPpm10(units),
                   (unsigned)rtcGetCalibrationRef());
  }
#endif
#if !defined(SOFTWARE_VOLUME) && defined(AUDIO)
  else if (!strcmp(cliArg(argv, 1), "volume")) {
    int level = 0;
    if (toInt(argv, 2, &level) > 0) {
      audioSetVolume(level);
    } else {
      cliSerialPrint("%s: Invalid argument \"%s\" \"%s\"", argv[0], cliArg(argv, 1),
                  cliArg(argv, 2));
      return -1;
    }
  }
#endif
  else if (!strcmp(cliArg(argv, 1), "rfmod")) {
    int module = 0;
    if (toInt(argv, 2, &module) < 0) {
      cliSerialPrint("%s: invalid module argument '%s'", argv[0], cliArg(argv, 2));
      return -1;
    }
    if (!strcmp(cliArg(argv, 3), "power")) {
      if (!strcmp("on", cliArg(argv, 4))) {
        modulePortSetPower(module, true);
      } else if (!strcmp("off", cliArg(argv, 4))) {
        modulePortSetPower(module, false);
      } else {
        cliSerialPrint("%s: invalid power argument '%s'", argv[0], cliArg(argv, 4));
        return -1;
      }
      cliSerialPrint("%s: rfmod %d power %s", argv[0], module, cliArg(argv, 4));
    }
    else if (!strcmp(cliArg(argv, 3), "bootpin")) {
      int level = 0;
      if (toInt(argv, 4, &level) < 0) {
        cliSerialPrint("%s: invalid bootpin argument '%s'", argv[0], cliArg(argv, 4));
        return -1;
      }
      const auto* mod = modulePortGetModuleDescription(INTERNAL_MODULE);
      if (!mod || !mod->set_bootcmd) {
        cliSerialPrint("%s: invalid module or has no bootcmd pin", argv[0]);
        return -1;
      }
      mod->set_bootcmd(level);
      if (level) {
        cliSerialPrint("%s: bootcmd set", argv[0]);
      } else {
        cliSerialPrint("%s: bootcmd reset", argv[0]);
      }
    }
    else {
      if (strlen(cliArg(argv, 2)) == 0) {
        cliSerialPrint("%s: missing rfmod arguments", argv[0]);
      } else {
        cliSerialPrint("%s: invalid rfmod argument '%s'", argv[0], cliArg(argv, 3));
        return -1;
      }
    }
  }
  else if (!strcmp(cliArg(argv, 1), "pulses")) {
    int level = 0;
    if (toInt(argv, 2, &level) < 0) {
      cliSerialPrint("%s: invalid level argument '%s'", argv[0], cliArg(argv, 2));
      return -1;
    }

    if (level) {
      cliSerialPrint("%s: pulses start", argv[0]);
      pulsesStart();
    } else {
      cliSerialPrint("%s: pulses stop", argv[0]);
      pulsesStop();
    }
  }

  return 0;
}

#if defined(ENABLE_SERIAL_PASSTHROUGH)

static const etx_serial_driver_t* _sp_drv = nullptr;
static void* _sp_ctx = nullptr;

// TX side, if not the same as RX (external module)
static const etx_serial_driver_t* _sp_tx_drv = nullptr;
static void* _sp_tx_ctx = nullptr;

static void _sp_Tx(uint8_t* buf, uint32_t len)
{
  auto drv = _sp_tx_drv ? _sp_tx_drv : _sp_drv;
  auto ctx = _sp_tx_drv ? _sp_tx_ctx : _sp_ctx;
  while (len > 0) {
    drv->sendByte(ctx, *(buf++));
    len--;
  }
}

#if defined(HARDWARE_INTERNAL_MODULE)
static etx_module_state_t *spModuleState = nullptr;

static void spModuleInit(int port_n, int baudrate)
{
  etx_serial_init params = {
      .baudrate = (uint32_t)baudrate,
      .encoding = ETX_Encoding_8N1,
      .direction = ETX_Dir_TX_RX,
      .polarity = ETX_Pol_Normal,
  };

  spModuleState =
      modulePortInitSerial(port_n, ETX_MOD_PORT_UART, &params, false);
  _sp_drv = modulePortGetSerialDrv(spModuleState->rx);
  _sp_ctx = modulePortGetCtx(spModuleState->rx);
}

static void spModuleDeInit(int port_n)
{
  // and stop module
  modulePortDeInit(spModuleState);
  spModuleState = nullptr;

  // power off the module and wait for a bit
  modulePortSetPower(port_n, false);
  delay_ms(200);
}

#endif // HARDWARE_INTERNAL_MODULE

#if defined(HARDWARE_EXTERNAL_MODULE)
static etx_module_state_t *spExtModuleState = nullptr;

// Power cycle: the module's boot loader listens right after power on,
// the ports are opened while the module is off.
static void spExtModulePowerOff(int port_n)
{
  modulePortSetPower(port_n, false);
  delay_ms(500);
}

static void spExtModulePowerOn(int port_n)
{
  _sp_drv = modulePortGetSerialDrv(spExtModuleState->rx);
  _sp_ctx = modulePortGetCtx(spExtModuleState->rx);
  modulePortSetPower(port_n, true);
}

// Half-duplex on S.PORT, as the FrSky firmware update
// (frsky_firmware_update.cpp): the driver switches direction
static void spExtModuleSportInit(int port_n, int baudrate)
{
  etx_serial_init params = {
      .baudrate = (uint32_t)baudrate,
      .encoding = ETX_Encoding_8N1,
      .direction = ETX_Dir_TX_RX,
      .polarity = ETX_Pol_Normal,
  };

  spExtModulePowerOff(port_n);
  spExtModuleState =
      modulePortInitSerial(port_n, ETX_MOD_PORT_SPORT, &params, false);
  if (spExtModuleState) spExtModulePowerOn(port_n);
}

// As the MULTI firmware update (multi_firmware_update.cpp): TX on PPM,
// RX on S.PORT
static void spExtModulePpmInit(int port_n, int baudrate)
{
  etx_serial_init params = {
      .baudrate = (uint32_t)baudrate,
      .encoding = ETX_Encoding_8N1,
      .direction = ETX_Dir_TX,
      .polarity = ETX_Pol_Inverted,
  };

  spExtModulePowerOff(port_n);
  spExtModuleState =
      modulePortInitSerial(port_n, ETX_MOD_PORT_UART, &params, true);
  if (!spExtModuleState) return;

  params.direction = ETX_Dir_RX;
  if (!modulePortInitSerial(port_n, ETX_MOD_PORT_SPORT, &params, true)) {
    modulePortDeInit(spExtModuleState);
    spExtModuleState = nullptr;
    return;
  }

  _sp_tx_drv = modulePortGetSerialDrv(spExtModuleState->tx);
  _sp_tx_ctx = modulePortGetCtx(spExtModuleState->tx);
  spExtModulePowerOn(port_n);
}

static void spExtModuleDeInit(int port_n)
{
  modulePortSetPower(port_n, false);
  modulePortDeInit(spExtModuleState);
  spExtModuleState = nullptr;
  _sp_drv = nullptr;
  _sp_tx_drv = nullptr;
  _sp_tx_ctx = nullptr;
  delay_ms(200);
}
#endif // HARDWARE_EXTERNAL_MODULE

#if defined(FLYSKY_GIMBAL)
#include "flysky_gimbal_driver.h"

static void spGimbalInit(int port_n, int baudrate)
{
  etx_serial_init params = {
      .baudrate = (uint32_t)baudrate,
      .encoding = ETX_Encoding_8N1,
      .direction = ETX_Dir_TX_RX,
      .polarity = ETX_Pol_Normal,
  };

  (void)port_n;
  flysky_gimbal_deinit();

  auto port = flysky_gimbal_get_port();
  _sp_drv = port->uart;
  _sp_ctx = _sp_drv->init(port->hw_def, &params);
}

static void spGimbalDeInit(int port_n)
{
  (void)port_n;
  _sp_drv->deinit(_sp_ctx);
  flysky_gimbal_force_init();
}
#endif

// TODO: use proper method instead
extern bool cdcConnected;
extern uint32_t usbSerialBaudRate(void*);

int cliSerialPassthrough(const char **argv)
{
  const char* port_type = argv[1];

  if (!port_type) {
    cliSerialPrint("%s: missing argument", argv[0]);
    return -1;
  }

  // optional last argument: also end when the host closes the port (DTR
  // drop); off by default, tools close the port after starting passthrough
  bool hangup = false;
  int last = 1;
  while (last + 1 < CLI_COMMAND_MAX_ARGS && argv[last + 1]) last++;
  if (last > 1 && !strcmp(argv[last], "hangup")) {
    hangup = true;
    argv[last] = nullptr;
  }

  int baudrate = 0;
  void (*initCB)(int, int) = nullptr;
  void (*deinitCB)(int) = nullptr;

  int port_n = 0;
  if (!strcmp("rfmod", port_type)) {
    // parse port number
    if (toInt(argv, 2, &port_n) <= 0) {
      cliSerialPrint("%s: invalid or missing port number", argv[0]);
      return -1;
    }
    // optional: baudrate, then mode (external module only)
    int arg = 3;
    if (argv[arg] && isdigit(argv[arg][0])) {
      if (toInt(argv, arg++, &baudrate) <= 0) {
        baudrate = 0;
      }
    }
    const char* mode = (argv[arg] && argv[arg][0]) ? argv[arg] : nullptr;

    switch(port_n) {
#if defined(HARDWARE_INTERNAL_MODULE)
    case INTERNAL_MODULE:
      if (mode) {
        cliSerialPrint("%s: invalid argument '%s'", argv[0], mode);
        return -1;
      }
      initCB = spModuleInit;
      deinitCB = spModuleDeInit;
      break;
#endif
#if defined(HARDWARE_EXTERNAL_MODULE)
    case EXTERNAL_MODULE:
      if (!mode || !strcmp(mode, "sport")) {
        initCB = spExtModuleSportInit;
      } else if (!strcmp(mode, "ppm")) {
        initCB = spExtModulePpmInit;
      } else {
        cliSerialPrint("%s: invalid mode '%s' (sport or ppm)", argv[0], mode);
        return -1;
      }
      deinitCB = spExtModuleDeInit;
      break;
#endif
    default:
      cliSerialPrint("%s: invalid port # '%i'", argv[0], port_n);
      return -1;
    }
  } else if (!strcmp("gimbals", port_type)) {
#if defined(FLYSKY_GIMBAL)
    // 2nd argument (baudrate is optional)
    if (toInt(argv, 2, &baudrate) <= 0) {
      baudrate = 0;
    }

    initCB = spGimbalInit;
    deinitCB = spGimbalDeInit;
#else
    cliSerialPrint("%s: serial gimbals not supported", argv[0]);
    return -1;
#endif
  } else {
    cliSerialPrint("%s: invalid port type '%s'", argv[0], port_type);
    return -1;
  }

  // host events from now on end the passthrough, also those during the
  // module power cycle below
  uint32_t breaks = usbSerialBreakCount();
  uint32_t hangups = usbSerialHangupCount();

  //  stop pulses
  watchdogSuspend(200/*2s*/);
  pulsesStop();

  // suspend RTOS scheduler
  vTaskSuspendAll();

  if (baudrate <= 0) {
    // use current baudrate
    baudrate = cliGetBaudRate();
    if (!baudrate) {
      baudrate = 115200;
      cliSerialPrint("%s: baudrate is 0, default to 115200", argv[0]);
    }
  }

  if (initCB) initCB(port_n, baudrate);

  if (_sp_drv != nullptr) {
    auto backupCB = cliReceiveCallBack;
    cliReceiveCallBack = _sp_Tx;

    // drop what the host sent before the switch, not for the CLI
    xStreamBufferReset(cliRxBuffer);

    // flashing protocols wait for each reply: don't batch USB IN data
    usbSerialSetLowLatency(true);

    // loop until cable disconnected, a break, or the port closed (hangup)
    while (usbPlugged() && usbSerialBreakCount() == breaks &&
           (!hangup || usbSerialHangupCount() == hangups)) {

      uint32_t cli_br = cliGetBaudRate();
      if (cli_br && (cli_br != (uint32_t)baudrate)) {
        baudrate = cli_br;
        // not supported by softserial
        if (_sp_drv->setBaudrate) _sp_drv->setBaudrate(_sp_ctx, baudrate);
        if (_sp_tx_drv && _sp_tx_drv->setBaudrate)
          _sp_tx_drv->setBaudrate(_sp_tx_ctx, baudrate);
      }

      uint8_t data;
      if (_sp_drv->getByte(_sp_ctx, &data) > 0) {
        uint8_t timeout = 10; // 10 ms
        while(!usbSerialFreeSpace() && (timeout > 0)) {
          delay_ms(1);
          timeout--;
        }

        cliSerialPutc(data);
      }

      // keep us up & running
      WDG_RESET();
    }

    // restore callsbacks
    cliReceiveCallBack = backupCB;
    usbSerialSetLowLatency(false);
    if (deinitCB != nullptr) deinitCB(port_n);
  }

  watchdogSuspend(200/*2s*/);
  pulsesStart();

  // suspend RTOS scheduler
  xTaskResumeAll();

  return 0;
}
#endif

#if defined(DEBUG_INTERRUPTS)
void printInterrupts()
{
  __disable_irq();
  struct InterruptCounters ic = interruptCounters;
  memset(&interruptCounters, 0, sizeof(interruptCounters));
  interruptCounters.resetTime = get_tmr10ms();
  __enable_irq();
  cliSerialPrint("Interrupts count in the last %u ms:", (get_tmr10ms() - ic.resetTime) * 10);
  for(int n = 0; n < INT_LAST; n++) {
    cliSerialPrint("%s: %u", interruptNames[n], ic.cnt[n]);
  }
}
#endif //#if defined(DEBUG_INTERRUPTS)

#if PERF_ENABLED
// cycles -> tenths of a microsecond
static uint32_t perfTenthsUs(uint64_t cycles, uint32_t cpu)
{
  return (uint32_t)(cycles * 10 / cpu);
}

static void perfPrintUs(uint64_t cycles, uint32_t cpu)
{
  uint32_t t = perfTenthsUs(cycles, cpu);
  cliSerialPrintf(" %7u.%u", t / 10, t % 10);
}

static void perfPrintProbe(PerfProbe probe, uint32_t cpu)
{
  PerfStats s;
  if (!perfGetStats(probe, s)) return;

  cliSerialPrintf("%-22s %8u", perfProbeName(probe), s.count);
  perfPrintUs(s.min, cpu);
  perfPrintUs(s.sum / s.count, cpu);
  perfPrintUs(s.max, cpu);

  // histogram: first non-empty bucket, then counts up to the last one
  int first = 0, last = PERF_HIST_BUCKETS - 1;
  while (first < last && !s.hist[first]) first++;
  while (last > first && !s.hist[last]) last--;
  cliSerialPrintf("  %d:", first);
  for (int b = first; b <= last; b++) {
    cliSerialPrintf(b == first ? "%u" : ",%u", s.hist[b]);
  }
  cliSerialCrlf();
}

static int cliPerf(const char ** argv)
{
  if (!strcmp(cliArg(argv, 1), "reset")) {
    perfReset();
    return 0;
  }
  if (*cliArg(argv, 1)) {
    cliSerialPrint("%s: Invalid argument \"%s\"", argv[0], cliArg(argv, 1));
    return -1;
  }

  uint32_t cpu = perfCyclesPerUs();
  uint32_t ms = perfMsSinceReset();
  cliSerialPrint("perf: %u MHz, %u.%03u s since reset, cpu load %d%%", cpu,
                 ms / 1000, ms % 1000, task_get_cpu_load());
  if (!perfCounterRunning()) {
    cliSerialPrint("perf: cycle counter stopped (debugger?), run 'perf reset'");
  }
  cliSerialPrint("%-22s %8s %9s %9s %9s  %s", "probe", "count", "min us",
                 "avg us", "max us", "hist");
  for (int p = 0; p < PERF_PROBE_COUNT; p++) {
    perfPrintProbe((PerfProbe)p, cpu);
  }
  cliSerialPrint("hist: <first bucket>:<counts>, bucket b = [2^(b-1), 2^b) us");
  cliSerialPrint("%-22s %8s", "counter", "count");
  for (int c = 0; c < PERF_COUNTER_COUNT; c++) {
    cliSerialPrint("%-22s %8u", perfCounterName((PerfCounter)c),
                   perfGetCount((PerfCounter)c));
  }
  return 0;
}
#endif

#if defined(DEBUG_AUDIO)
void printAudioVars()
{
  for (int n = 0; n < AUDIO_BUFFER_COUNT; n++) {
    cliSerialPrint("Audio Buffer %d: size: %u, ", n,
                (uint32_t)audioBuffers[n].size);
    dump((uint8_t *)audioBuffers[n].data, 32);
  }
  cliSerialPrint("fragments:");
  for (int n = 0; n < AUDIO_QUEUE_LENGTH; n++) {
    cliSerialPrint("%d: type %u: id: %u, repeat: %u, ", n,
                (uint32_t)audioQueue.fragmentsFifo.fragments[n].type,
                (uint32_t)audioQueue.fragmentsFifo.fragments[n].id,
                (uint32_t)audioQueue.fragmentsFifo.fragments[n].repeat);
    if (audioQueue.fragmentsFifo.fragments[n].type == FRAGMENT_FILE) {
      cliSerialPrint(" file: %s", audioQueue.fragmentsFifo.fragments[n].file);
    }
  }

  cliSerialPrint("FragmentFifo:  ridx: %d (slot %d), widx: %d (slot %d)",
              audioQueue.fragmentsFifo.ridx,
              audioQueue.fragmentsFifo.slot(audioQueue.fragmentsFifo.ridx),
              audioQueue.fragmentsFifo.widx,
              audioQueue.fragmentsFifo.slot(audioQueue.fragmentsFifo.widx));
  cliSerialPrint("audioQueue:  readIdx: %d (slot %d), writeIdx: %d (slot %d), full: %d",
              audioQueue.buffersFifo.readIdx,
              audioQueue.buffersFifo.slot(audioQueue.buffersFifo.readIdx),
              audioQueue.buffersFifo.writeIdx,
              audioQueue.buffersFifo.slot(audioQueue.buffersFifo.writeIdx),
              audioQueue.buffersFifo.full());

  cliSerialPrint("normalContext: %u",
              (uint32_t)audioQueue.normalContext.fragment.type);
}
#endif

#include "hal/switch_driver.h"

#if defined(CLI_INPUT_INJECT)
static uint32_t injKeys, injKeysUntil;

// toInt() for optional arguments, which are null when omitted
static int toIntOpt(const char ** argv, int index, int * val)
{
  if (!argv[index]) return 0;
  return toInt(argv, index, val);
}

uint32_t cliInjectedKeys()
{
  return (injKeys && (int32_t)(time_get_ms() - injKeysUntil) < 0) ? injKeys : 0;
}

static int cliKey(const char ** argv)
{
  int ms = 100;
  if (!argv[1] || toIntOpt(argv, 2, &ms) < 0) {
    cliSerialPrint("%s: usage: key <key label> [<ms>]", argv[0]);
    return -1;
  }
  for (int i = 0; i <= MAX_KEYS; i++) {
    if (keyIsSupported((EnumKeys)i) && !strcasecmp(keysGetLabel((EnumKeys)i), argv[1])) {
      injKeysUntil = time_get_ms() + ms;
      injKeys = 1u << i;
      return 0;
    }
  }
  cliSerialPrint("%s: unknown key \"%s\", available:", argv[0], argv[1]);
  for (int i = 0; i <= MAX_KEYS; i++) {
    if (keyIsSupported((EnumKeys)i)) cliSerialPrint("  %s", keysGetLabel((EnumKeys)i));
  }
  return -1;
}

static uint32_t injTrims, injTrimsUntil;

uint32_t cliInjectedTrims()
{
  return (injTrims && (int32_t)(time_get_ms() - injTrimsUntil) < 0) ? injTrims : 0;
}

// trim <label><+|-> [<ms>], e.g. "trim T1- 100"
static int cliTrim(const char ** argv)
{
  int ms = 100;
  if (!argv[1] || toIntOpt(argv, 2, &ms) < 0) {
    cliSerialPrint("%s: usage: trim <label><+|-> [<ms>]", argv[0]);
    return -1;
  }
  for (int i = 0; i < keysGetMaxTrims() * 2; i++) {
    const char * label = getTrimLabel(i / 2);
    size_t len = strlen(label);
    if (!strncasecmp(label, argv[1], len) && argv[1][len] == ((i & 1) ? '+' : '-') &&
        argv[1][len + 1] == '\0') {
      injTrimsUntil = time_get_ms() + ms;
      injTrims = 1u << i;
      return 0;
    }
  }
  cliSerialPrint("%s: unknown trim \"%s\", available:", argv[0], argv[1]);
  for (int i = 0; i < keysGetMaxTrims() * 2; i++) {
    cliSerialPrint("  %s%c", getTrimLabel(i / 2), (i & 1) ? '+' : '-');
  }
  return -1;
}

// Held switch positions: SwitchHwPos + 1, 0 when not held
static volatile uint8_t injSwitches[32];

bool cliInjectedSwitch(uint8_t idx, SwitchHwPos* pos)
{
  if (idx >= DIM(injSwitches) || !injSwitches[idx]) return false;
  *pos = (SwitchHwPos)(injSwitches[idx] - 1);
  return true;
}

static volatile uint32_t injAnalogMask;
static volatile int16_t injAnalogs[32];

bool cliInjectedAnalog(uint8_t idx, int16_t* value)
{
  if (idx >= DIM(injAnalogs) || !(injAnalogMask & (1u << idx))) return false;
  *value = injAnalogs[idx];
  return true;
}

// stick <name> <-100..100|off>: name is a hardware input (LH, P1, SL1...) or
// a main control label (Rud, Ele, Thr, Ail) as model sources name them
static int cliStick(const char ** argv)
{
  if (!argv[1] || !argv[2]) {
    cliSerialPrint("%s: usage: stick <name> <-100..100|off>", argv[0]);
    return -1;
  }

  int idx = -1;
  auto max_inputs = adcGetMaxInputs(ADC_INPUT_ALL);
  for (int i = 0; i < max_inputs && i < (int)DIM(injAnalogs); i++) {
    const char* name = adcGetInputName(i);
    if (name && !strcasecmp(name, argv[1])) idx = i;
  }
  for (int i = 0; idx < 0 && i < adcGetMaxInputs(ADC_INPUT_MAIN); i++) {
    if (!strcasecmp(getMainControlLabel(i), argv[1]))
      idx = inputMappingConvertMode(i);
  }
  if (idx < 0 || idx >= (int)DIM(injAnalogs)) {
    cliSerialPrint("%s: unknown input \"%s\", available:", argv[0], argv[1]);
    for (int i = 0; i < adcGetMaxInputs(ADC_INPUT_MAIN); i++)
      cliSerialPrint("  %s", getMainControlLabel(i));
    for (int i = 0; i < max_inputs && i < (int)DIM(injAnalogs); i++) {
      const char* name = adcGetInputName(i);
      if (name) cliSerialPrint("  %s", name);
    }
    return -1;
  }

  if (!strcasecmp(argv[2], "off")) {
    injAnalogMask &= ~(1u << idx);
    return 0;
  }

  int pct;
  if (toInt(argv, 2, &pct) <= 0 || pct < -100 || pct > 100) {
    cliSerialPrint("%s: invalid value \"%s\"", argv[0], argv[2]);
    return -1;
  }
  injAnalogs[idx] = pct * RESX / 100;
  injAnalogMask |= 1u << idx;
  return 0;
}

// fm: prints the active flight mode
static int cliFlightMode(const char ** argv)
{
  uint8_t fm = getFlightMode();
  char name[LEN_FLIGHT_MODE_NAME + 1];
  strAppend(name, g_model.flightModeData[fm].name, LEN_FLIGHT_MODE_NAME);
  cliSerialPrint("%u %s", fm, name);
  return 0;
}

// switch <name> <up|mid|down|off>: holds a switch position until "off"
static int cliSwitch(const char ** argv)
{
  static const char * const positions[] = {"up", "mid", "down"};
  if (!argv[1] || !argv[2]) {
    cliSerialPrint("%s: usage: switch <name> <up|mid|down|off>", argv[0]);
    return -1;
  }
  for (int i = 0; i < switchGetMaxAllSwitches() && i < (int)DIM(injSwitches); i++) {
    if (!SWITCH_EXISTS(i) || strcasecmp(switchGetDefaultName(i), argv[1])) continue;
    if (!strcasecmp(argv[2], "off")) {
      injSwitches[i] = 0;
      return 0;
    }
    for (int pos = 0; pos < (int)DIM(positions); pos++) {
      if (strcasecmp(argv[2], positions[pos])) continue;
      if (pos == SWITCH_HW_MID && switchGetHwType(i) == SWITCH_HW_2POS) break;
      injSwitches[i] = pos + 1;
      return 0;
    }
    cliSerialPrint("%s: invalid position \"%s\"", argv[0], argv[2]);
    return -1;
  }
  cliSerialPrint("%s: unknown switch \"%s\", available:", argv[0], argv[1]);
  for (int i = 0; i < switchGetMaxAllSwitches() && i < (int)DIM(injSwitches); i++) {
    if (SWITCH_EXISTS(i)) cliSerialPrint("  %s", switchGetDefaultName(i));
  }
  return -1;
}

// "model" request, run by the UI task (cliCheckModelRequest())
enum { MODEL_REQ_IDLE, MODEL_REQ_PENDING, MODEL_REQ_DONE };
static char modelReqFilename[LEN_MODEL_FILENAME + 1];
static const char * modelReqError;
static volatile uint8_t modelReqState = MODEL_REQ_IDLE;

void cliCheckModelRequest()
{
  if (modelReqState != MODEL_REQ_PENDING) return;
#if defined(COLORLCD)
  ModelCell * model = modelCellManager.getModel(modelReqFilename);
  if (!model) {
    // uploaded after the models list was read
    modelCellManager.load();
    model = modelCellManager.getModel(modelReqFilename);
  }
  modelReqError = model ? modelSelectLoad(model, false) : "not found";
#else
  modelReqError = "not supported";
#endif
  modelReqState = MODEL_REQ_DONE;
}

// model <file>: loads /MODELS/<file> (model<digits>.yml) without the
// startup checks, even if it is the current model (to reload it)
static int cliModel(const char ** argv)
{
  if (!argv[1] || !argv[1][0]) {
    // current model file
    char name[LEN_MODEL_FILENAME + 1];
    strAppend(name, g_eeGeneral.currModelFilename, LEN_MODEL_FILENAME);
    cliSerialPrint("%s", name);
    return 0;
  }
  if (strlen(argv[1]) > LEN_MODEL_FILENAME) {
    cliSerialPrint("%s: usage: model [<model file>]", argv[0]);
    return -1;
  }
  strcpy(modelReqFilename, argv[1]);
  modelReqState = MODEL_REQ_PENDING;
  for (int i = 0; i < 1000 && modelReqState == MODEL_REQ_PENDING; i++) {
    sleep_ms(10);
  }
  if (modelReqState != MODEL_REQ_DONE) {
    // let a late UI task finish it, but report the timeout
    cliSerialPrint("ERR timeout");
    return -1;
  }
  modelReqState = MODEL_REQ_IDLE;
  if (modelReqError) {
    cliSerialPrint("ERR %s", modelReqError);
    return -1;
  }
  cliSerialPrint("OK");
  return 0;
}

#if defined(COLORLCD) && (defined(ROTARY_ENCODER_NAVIGATION) || defined(USE_HATS_AS_KEYS))
void lvglInjectRotary(int steps);

static int cliRotary(const char ** argv)
{
  int steps = 0;
  if (!argv[1] || toInt(argv, 1, &steps) <= 0) {
    cliSerialPrint("%s: usage: rotary <steps> (negative = counter-clockwise)", argv[0]);
    return -1;
  }
  lvglInjectRotary(steps);
  return 0;
}
#endif

#if defined(HARDWARE_TOUCH)
void lvglInjectTouch(int x1, int y1, int x2, int y2, uint32_t ms);

static int cliTouch(const char ** argv)
{
  int x1 = 0, y1 = 0, ms = 100, x2 = 0, y2 = 0;
  if (!argv[1] || !argv[2] || toInt(argv, 1, &x1) <= 0 || toInt(argv, 2, &y1) <= 0 ||
      toIntOpt(argv, 3, &ms) < 0) {
    cliSerialPrint("%s: usage: touch <x> <y> [<ms>] [<x2> <y2>]", argv[0]);
    return -1;
  }
  x2 = x1; y2 = y1;
  if (toIntOpt(argv, 4, &x2) < 0 || toIntOpt(argv, 5, &y2) < 0) return -1;
  if (ms <= 0) ms = 100;
  lvglInjectTouch(x1, y1, x2, y2, ms);
  return 0;
}
#endif

#endif // CLI_INPUT_INJECT

#if defined(DEBUG)

#if defined(DISK_CACHE)
#include "disk_cache.h"
#endif

int cliDisplay(const char ** argv)
{
  long long int address = 0;

  for (const MemArea * area = memAreas; area->name != nullptr; area++) {
    if (!strcmp(area->name, cliArg(argv, 1))) {
      dump((uint8_t *)area->start, area->size);
      return 0;
    }
  }

  if (!strcmp(cliArg(argv, 1), "keys")) {
    for (int i = 0; i <= MAX_KEYS; i++) {
      if (keyIsSupported((EnumKeys)i)) {
        cliSerialPrint("[Key %s] = %s",
                       keysGetLabel((EnumKeys)i),
                       keysGetState(i) ? "on" : "off");
      }
    }
    for (int i = 0; i < keysGetMaxTrims(); i++) {
      cliSerialPrint("[Trim %s] = %s", getTrimLabel(i),
                     keysGetTrimState(i) ? "on" : "off");
    }
    for (int i = 0; i < switchGetMaxAllSwitches(); i++) {
      if (SWITCH_EXISTS(i)) {
        static const char * const SWITCH_POSITIONS[] = { "up", "mid", "down" };
        auto pos = switchGetPosition(i);
        cliSerialPrint("[%s] = %s", switchGetDefaultName(i), SWITCH_POSITIONS[pos]);
      }
    }
  }
  else if (!strcmp(cliArg(argv, 1), "adc")) {
    for (int i = 0; i < adcGetMaxInputs(ADC_INPUT_ALL); i++) {
      cliSerialPrint("adc[%d] = %04X", i, getAnalogValue(i));
    }
  }
  else if (!strcmp(cliArg(argv, 1), "outputs")) {
    for (int i = 0; i < MAX_OUTPUT_CHANNELS; i++) {
      cliSerialPrint("outputs[%d] = %04d", i, (int)channelOutputs[i]);
    }
  }
  else if (!strcmp(cliArg(argv, 1), "rtc")) {
    struct gtm utm;
    uint8_t sw100 = g_ms100;
    gettime(&utm);
    cliSerialPrint("rtc = %4d-%02d-%02d %02d:%02d:%02d.%02d0", utm.tm_year+TM_YEAR_BASE, utm.tm_mon+1, utm.tm_mday, utm.tm_hour, utm.tm_min, utm.tm_sec, sw100);

    // gettime() reports the software clock, which free runs on the system tick
    struct gtm htm = {};
    uint16_t hwMs = rtcGetTimeMs(&htm);
    cliSerialPrint("rtc hw = %4d-%02d-%02d %02d:%02d:%02d.%03d", htm.tm_year+TM_YEAR_BASE,
                   htm.tm_mon+1, htm.tm_mday, htm.tm_hour, htm.tm_min, htm.tm_sec, (int)hwMs);
    int32_t skew = (int32_t)(((int64_t)gmktime(&utm) - gmktime(&htm)) * 1000
                             + (int32_t)sw100 * 10 - hwMs);
    cliSerialPrint("rtc software clock offset = %d ms", (int)skew);
    int32_t units = rtcGetCalibration();
    cliSerialPrint("rtc calibration = %d units (%d ppm x10), reference = %u",
                   (int)units, (int)rtcCalibrationPpm10(units),
                   (unsigned)rtcGetCalibrationRef());
  }
#if defined(VOLUME_I2C_ADDRESS)
  else if (!strcmp(cliArg(argv, 1), "volume")) {
    cliSerialPrint("volume = %d", getVolume());
  }
#endif
  else if (!strcmp(cliArg(argv, 1), "uid")) {
    char str[LEN_CPU_UID+1];
    getCPUUniqueID(str);
    cliSerialPrint("uid = %s", str);
  }
  else if (!strcmp(cliArg(argv, 1), "tim")) {
    int timerNumber;
    if (toInt(argv, 2, &timerNumber) > 0) {
      TIM_TypeDef * tim = TIM1;
      switch (timerNumber) {
        case 1:
          tim = TIM1;
          break;
        case 2:
          tim = TIM2;
          break;
#if defined(TIM8)
        case 8:
          tim = TIM8;
          break;
#endif
        case 13:
          tim = TIM13;
          break;
        default:
          return 0;
      }
      cliSerialPrint("TIM%d", timerNumber);
      cliSerialPrint(" CR1    0x%x", tim->CR1);
      cliSerialPrint(" CR2    0x%x", tim->CR2);
      cliSerialPrint(" DIER   0x%x", tim->DIER);
      cliSerialPrint(" SR     0x%x", tim->SR);
      cliSerialPrint(" EGR    0x%x", tim->EGR);
      cliSerialPrint(" CCMR1  0x%x", tim->CCMR1);
      cliSerialPrint(" CCMR2  0x%x", tim->CCMR2);

      cliSerialPrint(" CNT    0x%x", tim->CNT);
      cliSerialPrint(" ARR    0x%x", tim->ARR);
      cliSerialPrint(" PSC    0x%x", tim->PSC);

      cliSerialPrint(" CCER   0x%x", tim->CCER);
      cliSerialPrint(" CCR1   0x%x", tim->CCR1);
      cliSerialPrint(" CCR2   0x%x", tim->CCR2);
      cliSerialPrint(" CCR3   0x%x", tim->CCR3);
      cliSerialPrint(" CCR4   0x%x", tim->CCR4);
    }
  }
#if defined(DMA1_Stream7)
  else if (!strcmp(cliArg(argv, 1), "dma")) {
    cliSerialPrint("DMA1_Stream7");
    cliSerialPrint(" CR    0x%x", DMA1_Stream7->CR);
  }
#endif
#if defined(DEBUG_INTERRUPTS)
  else if (!strcmp(cliArg(argv, 1), "int")) {
    printInterrupts();
  }
#endif
#if defined(DEBUG_AUDIO)
  else if (!strcmp(cliArg(argv, 1), "audio")) {
    printAudioVars();
  }
#endif
#if defined(DISK_CACHE)
  else if (!strcmp(cliArg(argv, 1), "dc")) {
    DiskCacheStats stats = diskCache.getStats();
    uint32_t hitRate = diskCache.getHitRate();
    cliSerialPrint("Disk Cache stats: w:%u r: %u, h: %u(%0.1f%%), m: %u", stats.noWrites, (stats.noHits + stats.noMisses), stats.noHits, hitRate*0.1f, stats.noMisses);
  }
#endif
  else if (toLongLongInt(argv, 1, &address) > 0) {
    int size = 256;
    if (toInt(argv, 2, &size) >= 0) {
      dump((uint8_t *)address, size);
    }
  }
  return 0;
}

int cliDebugVars(const char ** argv)
{
#if defined(INTERNAL_MODULE_PXX2) && defined(ACCESS_DENIED) && !defined(SIMU)
  extern volatile int32_t authenticateFrames;
  cliSerialPrint("authenticateFrames=%d", authenticateFrames);
#elif defined(PCBTARANIS)
  //cliSerialPrint("telemetryErrors=%d", telemetryErrors);
#endif

  return 0;
}
#endif

#if defined(DEBUG)
int cliRepeat(const char ** argv)
{
  int interval = 0;
  int counter = 0;
  if (toInt(argv, 1, &interval) > 0 && argv[2]) {
    counter = interval;

    uint8_t c;
    const TickType_t xTimeout = portTICK_PERIOD_MS;
    while (!xStreamBufferReceive(cliRxBuffer, &c, 1, xTimeout)
           || !(c == '\r' || c == '\n' || c == ' ')) {

      if (++counter >= interval) {
        cliExecCommand(&argv[2]);
        counter = 0;
      }
    }
  }
  else {
    cliSerialPrint("%s: Invalid arguments", argv[0]);
  }
  return 0;
}
#endif

#if defined(JITTER_MEASURE)
int cliShowJitter(const char ** argv)
{
  cliSerialPrint(  "#   anaIn   rawJ   avgJ");
  for (int i = 0; i < MAX_ANALOG_INPUTS; i++) {
    cliSerialPrint("A%02d %04X %04X %3d %3d", i, getAnalogValue(i), anaIn(i),
                   rawJitter[i].get(), avgJitter[i].get());

    if (i >= MAX_STICKS && IS_POT_MULTIPOS(i - MAX_STICKS)) {
      StepsCalibData *calib = (StepsCalibData *)&g_eeGeneral.calib[i];
      for (int j = 0; j < calib->count; j++) {
        cliSerialPrint("    s%d %04X", j, calib->steps[j]);
      }
    }
  }
  return 0;
}
#endif

#if defined(INTERNAL_GPS)
int cliGps(const char ** argv)
{

  if (strcmp(cliArg(argv, 1), "status") == 0) {
    int port = serialGetModePort(UART_MODE_GPS);
    cliSerialPrint("GPS protocol=%u baud=%lu packets=%lu errors=%lu",
                   unsigned(gpsGetProtocol()),
                   (unsigned long)(port >= 0 ? serialGetBaudrate(port) : 0),
                   (unsigned long)gpsData.packetCount,
                   (unsigned long)gpsData.errorCount);
    bool navFresh = gpsGetProtocol() == GPS_PROTOCOL_UBX ?
      (gpsData.lastUbxPvtTick != 0 &&
       uint32_t(get_tmr10ms() - gpsData.lastUbxPvtTick) <= 200) :
      (gpsGetProtocol() == GPS_PROTOCOL_NMEA &&
       gpsData.lastGgaTick != 0 &&
       uint32_t(get_tmr10ms() - gpsData.lastGgaTick) <= 200);
    cliSerialPrint("GPS fix=%s HDOP=%s NMEA_GGA=%lu NMEA_GSV=%lu",
                   !navFresh ? "N/A (stale/missing)" :
                     (gpsData.fix ? "valid" : "no fix"),
                   gpsHdopFresh() ? "available" : "N/A",
                   (unsigned long)gpsData.ggaCount,
                   (unsigned long)gpsData.gsvCount);
    if (gpsNavigationFresh())
      cliSerialPrint("GPS satellites used=%u", unsigned(gpsData.numSat));
    else
      cliSerialPrint("GPS satellites used=N/A");
    if (gpsHdopFresh())
      cliSerialPrint("GPS HDOP=%u (0.01 units)", unsigned(gpsData.hdop));
    cliSerialPrint("UBX PVT=%lu fixType=%u NAV-SAT frames=%lu RF=%s",
                   (unsigned long)gpsData.ubxPvtCount, unsigned(gpsData.ubxFixType),
                   (unsigned long)gpsData.ubxSatCount,
                   gpsRfFresh() ? "fresh" : "unavailable/stale");
    if (gpsGetProtocol() == GPS_PROTOCOL_UBX && gpsRfFresh())
      cliSerialPrint("UBX NAV-SAT visible=%u CN0max=%u used=%u",
                     unsigned(gpsData.ubxSatsVisible), unsigned(gpsData.ubxMaxCn0),
                     unsigned(gpsData.ubxSatsUsed));
    if (gpsUbxQualityFresh()) {
      cliSerialPrint("UBX estimates H=%lu mm V=%lu mm speed=%lu mm/s PDOP=%u (0.01) flags=0x%02x",
                     (unsigned long)gpsData.ubxHAccMm,
                     (unsigned long)gpsData.ubxVAccMm,
                     (unsigned long)gpsData.ubxSAccMms,
                     unsigned(gpsData.ubxPDop), unsigned(gpsData.ubxFixFlags));
    } else {
      cliSerialPrint("UBX accuracy/PDOP=N/A (no current valid UBX fix)");
    }
    if (gpsData.ubxAckCount)
      cliSerialPrint("UBX ACK count=%lu last=%s for %02x/%02x (receipt only; not applied-state proof)",
                     (unsigned long)gpsData.ubxAckCount,
                     gpsData.ubxAckType ? "ACK" : "NAK",
                     unsigned(gpsData.ubxAckClass), unsigned(gpsData.ubxAckId));
    else
      cliSerialPrint("UBX ACK=N/A (none received)");
    cliSerialPrint("UBX version=%s", gpsData.ubxVersion[0] ? gpsData.ubxVersion : "not received");
    if (gpsGetProtocol() == GPS_PROTOCOL_UBX && navFresh)
      cliSerialPrint("UBX NAV-PVT interval=%lu ms", (unsigned long)gpsData.ubxPvtIntervalMs);
#if defined(PCBTX15)
    cliSerialPrint("GPS baud change=%s receiver=%lu", gpsBaudStatus(),
                   (unsigned long)gpsData.ubxUartBaud);
    cliSerialPrint("GPS profile=%s", gpsUbxProfileStatus());
#endif
  }
#if defined(PCBTX15)
  else if (!strcmp(cliArg(argv, 1), "baud")) {
    int baud = 0;
    if (argv[2] && toInt(argv, 2, &baud) > 0 && gpsRequestBaud(baud))
      cliSerialPrint("GPS baud change queued (%d, RAM only); check gps status", baud);
    else
      cliSerialPrint("gps baud: use 115200 or 230400 with a connected, idle UBX GPS");
  }
#endif
  else if (!strcmp(cliArg(argv, 1), "rate")) {
    int hz = 0;
    if (gpsGetProtocol() != GPS_PROTOCOL_UBX ||
        !argv[2] || toInt(argv, 2, &hz) <= 0 || hz < 1 || hz > 10 ||
        !gpsUbxSetRate((uint8_t)hz)) {
      cliSerialPrint("gps rate: use 1, 2, 5, or 10 Hz with UBX GPS");
    } else {
      cliSerialPrint("GPS rate request sent (%d Hz, volatile); NOT VERIFIED; check actual PVT timestamps", hz);
    }
  }
  else if (!strcmp(cliArg(argv, 1), "constellation")) {
    const char * const name = cliArg(argv, 2);
    const char * const state = cliArg(argv, 3);
    uint32_t key = 0;
    if (!strcmp(name, "gps")) key = 0x1031001f;
    else if (!strcmp(name, "sbas")) key = 0x10310020;
    else if (!strcmp(name, "galileo")) key = 0x10310021;
    else if (!strcmp(name, "beidou")) key = 0x10310022;
    else if (!strcmp(name, "qzss")) key = 0x10310024;
    else if (!strcmp(name, "glonass")) key = 0x10310025;
    bool enable = !strcmp(state, "on");
    bool disable = !strcmp(state, "off");
    if (gpsGetProtocol() != GPS_PROTOCOL_UBX || !key ||
        (!enable && !disable) ||
        // Prevent accidental loss of the primary GNSS reference.
        (key == 0x1031001f && disable) ||
        !gpsUbxSetConstellation(key, enable)) {
      cliSerialPrint("gps constellation: <gps|sbas|galileo|beidou|qzss|glonass> <on|off> (GPS off blocked)");
    } else {
      cliSerialPrint("GPS constellation %s %s requested (volatile); NOT VERIFIED; check actual reception", name, state);
    }
  }
  else if (cliArg(argv, 1)[0] == '$') {
    // send command to GPS
    gpsSendFrame(cliArg(argv, 1));
  }
#if defined(DEBUG)
  else if (!strcmp(cliArg(argv, 1), "trace")) {
    gpsTraceEnabled = !gpsTraceEnabled;
  }
#endif
  else {
    cliSerialPrint("%s: Invalid arguments", argv[0]);
  }
  return 0;
}
#endif

#if defined(SPACEMOUSE)
int cliSpaceMouse(const char ** argv)
{
#if defined(DEBUG)
  if (!strcmp(cliArg(argv, 1), "trace")) {
    spacemouseTraceEnabled = !spacemouseTraceEnabled;
  } else
#endif
  if (!strcmp(cliArg(argv, 1), "poll")) {
    spacemousePoll();
  } else if (!strcmp(cliArg(argv, 1), "tare")) {
    spacemouseTare();
  } else if (!strcmp(cliArg(argv, 1), "startstreaming")) {
    spacemouseStartStreaming();
  } else if (!strcmp(cliArg(argv, 1), "stopstreaming")) {
    spacemouseStopStreaming();
  }
  return 0;
}
#endif

#if defined(BLUETOOTH)
int cliBlueTooth(const char ** argv)
{
  int baudrate = 0;
  if (!strncmp(cliArg(argv, 1), "AT", 2) || !strncmp(cliArg(argv, 1), "TTM", 3)) {
    bluetooth.writeString(cliArg(argv, 1));
    char * line = bluetooth.readline();
    cliSerialPrint("<BT %s", line);
  }
  else if (toInt(argv, 1, &baudrate) > 0) {
    if (baudrate > 0) {
      bluetoothInit(baudrate, true);
      char * line = bluetooth.readline();
      cliSerialPrint("<BT %s", line);
    }
    else {
      bluetoothDisable();
      cliSerialPrint("BT turned off");
    }
  }
  else {
    cliSerialPrint("%s: Invalid arguments", argv[0]);
  }
  return 0;
}
#endif

#if defined(ACCESS_DENIED) && defined(DEBUG_CRYPT)

extern "C" {
#include "AccessDenied/access_denied.h"
}

static uint8_t cryptInput[16];
static uint8_t cryptOutput[16];

static void testAccessDenied(uint32_t runs)
{
  while(runs--)
    access_denied(0, cryptInput, cryptOutput);
}

int cliCrypt(const char ** argv)
{
  if (cliArg(argv, 1)[0] == '\0')
    return -1;

  strncpy((char*)cryptInput, cliArg(argv, 1), sizeof(cryptInput));
  cliSerialPrint("Input:");
  dumpBody(cryptInput, sizeof(cryptInput));
  dumpEnd();

  watchdogSuspend(2000/* 20s */);
  if (pulsesStarted()) {
    pausePulses();
  }
  mixerTaskStop();
  perMainEnabled = false;

  uint32_t startMs = time_get_ms();
  testAccessDenied(100000);
  cliSerialPrintf("access_denied: %f us/run\r\n", (time_get_ms() - startMs)*1000.0f / 100000.0f);

  cliSerialPrint("Decrypted (SW):");
  dumpBody(cryptOutput, sizeof(cryptOutput));
  dumpEnd();

  perMainEnabled = true;
  if (pulsesStarted()) {
    resumePulses();
  }
  mixerTaskStart();
  watchdogSuspend(0);

  return 0;
}
#endif

int cliTriggerEM(const char** argv)
{
  // Wait USB unplug since that could interfere
  cliSerialPrint("Please unplug USB");
  while (usbPlugged()) {}
  // Prevent task switching
  vTaskSuspendAll();
  // Trigger watchdog
  while(1);
}

#if defined(TP_GT911)
// from tp_gt911.cpp
extern uint8_t tp_gt911_cfgVer;

int cliResetGT911(const char** argv)
{
    (void)argv;

    if (!touchGT911Flag) {
        cliSerialPrint("GT911 not detected: exit\n");
        return 0;
    }

    // stop pulses & suspend RTOS scheduler
    watchdogSuspend(200/*2s*/);
    pulsesStop();
    vTaskSuspendAll();

    // reset touch controller
    touchPanelDeInit();
    cliSerialPrintf("GT911: old config version is %u\n", tp_gt911_cfgVer);
    tp_gt911_cfgVer = 0;
    touchPanelInit();
    cliSerialPrintf("GT911: new config version is %u\n", tp_gt911_cfgVer);

    // restart pulses & RTOS scheduler
    pulsesStart();
    xTaskResumeAll();

    return 0;
}
#endif

const CliCommand cliCommands[] = {
#if defined(CLI_INPUT_INJECT)
  { "key", cliKey, "<key label> [<ms>]" },
  { "trim", cliTrim, "<label><+|-> [<ms>]" },
  { "switch", cliSwitch, "<name> <up|mid|down|off>" },
  { "stick", cliStick, "<name> <-100..100|off>" },
  { "fm", cliFlightMode, "" },
  { "model", cliModel, "[<model file>]" },
#if defined(COLORLCD) && (defined(ROTARY_ENCODER_NAVIGATION) || defined(USE_HATS_AS_KEYS))
  { "rotary", cliRotary, "<steps>" },
#endif
#if defined(HARDWARE_TOUCH)
  { "touch", cliTouch, "<x> <y> [<ms>] [<x2> <y2>]" },
#endif
#endif // CLI_INPUT_INJECT
  { "beep", cliBeep, "[<frequency>] [<duration>]" },
  { "ls", cliLs, "<directory>" },
#if defined(CLI_FILE_ACCESS)
  { "lsl", cliLsl, "<directory>" },
  { "fread", cliFRead, "<path> <offset> <len>" },
  { "fwrite", cliFWrite, "<path> <offset> [<hex>]" },
  { "fput", cliFPut, "<path> <offset> <len> (then <len> raw bytes)" },
  { "rm", cliRm, "<path>" },
  { "mkdir", cliMkdir, "<path>" },
#endif
  { "read", cliRead, "<filename>" },
  { "readsd", cliReadSD, "<start sector> <sectors count> <read buffer size (sectors)>" },
  { "testsd", cliTestSD, "" },
  { "play", cliPlay, "<filename>" },
#if defined(PDM_CLOCK)
  { "rec", cliRecord, "<filename> [<seconds>]" },
#endif
#if PERF_ENABLED
  { "perf", cliPerf, "[reset]" },
#endif
#if defined(FIRMWARE_QSPI) || defined(BOOTLOADER_DFU)
  { "reboot", cliReboot, "[wdt | dfu]" },
#else
  { "reboot", cliReboot, "[wdt]" },
#endif
  { "set", cliSet, "<what> <value>" },
#if defined(ENABLE_SERIAL_PASSTHROUGH)
  { "serialpassthrough", cliSerialPassthrough, "<port type> [<port number>] [<baudrate>] [sport|ppm] [hangup]"},
#endif
#if defined(DEBUG)
  { "print", cliDisplay, "<address> [<size>] | <what>" },
  { "p", cliDisplay, "<address> [<size>] | <what>" },
  { "stackinfo", cliStackInfo, "" },
  { "meminfo", cliMemoryInfo, "" },
  { "test", cliTest, "new | graphics | memspd" },
  { "trace", cliTrace, "on | off" },
  { "debugvars", cliDebugVars, "" },
  { "repeat", cliRepeat, "<interval in ms> <command>" },
  { "testfatfs", cliTestFatFsSD, "" },
#endif
  { "help", cliHelp, "[<command>]" },
#if defined(JITTER_MEASURE)
  { "jitter", cliShowJitter, "" },
#endif
#if defined(INTERNAL_GPS)
  { "gps", cliGps, "status|rate <1|2|5|10>|constellation <name> <on|off>|$<command>|trace"
#if defined(PCBTX15)
                   "|baud <115200|230400>"
#endif
  },
#endif
#if defined(SPACEMOUSE)
  { "spacemouse", cliSpaceMouse, "poll | tare | startstreaming | stopstreaming | trace" },
#endif
#if defined(BLUETOOTH)
  { "bt", cliBlueTooth, "<baudrate>|<command>" },
#endif
#if defined(ACCESS_DENIED) && defined(DEBUG_CRYPT)
  { "crypt", cliCrypt, "<string to be encrypted>" },
#endif
#if defined(TP_GT911)
  { "reset_gt911", cliResetGT911, ""},
#endif
  { "trigger_watchdog_reset", cliTriggerEM, ""},
  { nullptr, nullptr, nullptr }  /* sentinel */
};

static int cliHelp(const char ** argv)
{
  // argv[1]: the command to describe, none (null) or empty: all commands
  const char * name = cliArg(argv, 1);
  for (const CliCommand * command = cliCommands; command->name != nullptr; command++) {
    if (name[0] == '\0' || !strcmp(command->name, name)) {
      cliSerialPrint("%s %s", command->name, command->args);
      if (name[0] != '\0') {
        return 0;
      }
    }
  }
  if (name[0] != '\0') {
    cliSerialPrint("Invalid command \"%s\"", name);
  }
  return -1;
}

static int cliExecCommand(const char ** argv)
{
  if (argv[0][0] == '\0')
    return 0;

  for (const CliCommand * command = cliCommands; command->name != nullptr; command++) {
    if (!strcmp(command->name, argv[0])) {
      return command->func(argv);
    }
  }
  cliSerialPrint("Invalid command \"%s\"", argv[0]);
  return -1;
}

static int cliExecLine(char * line)
{
  int len = strlen(line);
  const char * argv[CLI_COMMAND_MAX_ARGS];
  memset(argv, 0, sizeof(argv));
  int argc = 1;
  argv[0] = line;
  for (int i=0; i<len; i++) {
    if (line[i] == ' ') {
      line[i] = '\0';
      if (argc < CLI_COMMAND_MAX_ARGS) {
        argv[argc++] = &line[i+1];
      }
    }
  }
  return cliExecCommand(argv);
}

#define CHAR_LF         0x0A
#define CHAR_NEWPAGE    0x0C
#define CHAR_CR         0x0D
#define CHAR_DEL        0x7F

static void cliTask()
{
  char line[CLI_COMMAND_MAX_LEN+1];
  int pos = 0;

  cliPrompt();

  for (;;) {
    uint8_t c;

    // TODO: implement block read instead
    //       of going byte-by-byte.
    
    /* Block for max 100ms. */
    const TickType_t xTimeout = 100 / portTICK_PERIOD_MS;
    size_t xReceivedBytes = xStreamBufferReceive(cliRxBuffer, &c, 1, xTimeout);

    if (!mixerTaskRunning()) {
      WDG_RESET();
    }

    if (!xReceivedBytes) {
      continue;
    }

    switch(c) {
    case CHAR_NEWPAGE:
      // clear screen
      cliSerialPrint("\033[2J\033[1;1H");
      cliPrompt();
      break;

    case CHAR_DEL:
      if (pos) {
        line[--pos] = '\0';
        cliSerialPutc('\010');
        cliSerialPutc(' ');
        cliSerialPutc('\010');
      }
      break;

    case CHAR_CR:
      // ignore
      break;

    case CHAR_LF:
      // enter
      cliSerialCrlf();
      line[pos] = '\0';
      if (pos == 0 && cliLastLine[0]) {
        // execute (repeat) last command
        strcpy(line, cliLastLine);
      } else {
        // save new command
        strcpy(cliLastLine, line);
      }
      // TODO: check return value
      cliExecLine(line);
      pos = 0;
      cliPrompt();
      break;

    default:
      if (isascii(c) && pos < CLI_COMMAND_MAX_LEN) {
        line[pos++] = c;
        cliSerialPutc(c);
      }
      break;
    }
  }
}

void cliStart()
{
  // Init stream buffer
  const size_t xTriggerLevel = 1;
  cliRxBuffer =
      xStreamBufferCreateStatic(sizeof(cliRxBufferStorage), xTriggerLevel,
                                cliRxBufferStorage, &cliRxBufferStatic);

  // Setup consumer callback
  cliReceiveCallBack = cliDefaultRx;

  task_create(&cliTaskId, cliTask, "CLI", cliStack, CLI_STACK_SIZE,
              CLI_TASK_PRIO);
}
