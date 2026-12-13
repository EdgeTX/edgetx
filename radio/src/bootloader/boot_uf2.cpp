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

#include "boot.h"

#include "hal/usb_driver.h"
#include "hal/storage.h"
#include "hal/fatfs_diskio.h"

#include "thirdparty/FatFs/diskio.h"
#include "drivers/uf2_ghostfat.h"

#include "board.h"
#include "lcd.h"
#include "timers_driver.h"

#define FRAME_INTERVAL_MS 20

bool suspendI2CTasks = false;

void bootloaderUF2()
{
  BootloaderState state = ST_START;
  int lastState = -1, lastProgress = -1;
#if defined(RADIO_G11P)
  enum class DonePower { WaitRelease, WaitPress, Pressed };
  DonePower donePower = DonePower::WaitRelease;
#endif

  // register SD storage
  storageInit();
  disk_initialize(0);

  uint32_t next_frame = timersGetMsTick();

  for (;;) {

    if (timersGetMsTick() - next_frame >= FRAME_INTERVAL_MS) {
      next_frame += FRAME_INTERVAL_MS;

      keysPollingCycle();
      event_t event = getEvent();

      if (state == ST_START && usbPlugged()) {
        state = ST_USB;
#if !defined(SIMU)
        // MSC initializes LUN 0 (SD), not the virtual UF2 LUN. Reset before
        // enabling USB interrupts, including after an interrupted transfer.
        uf2_msc_begin_session();
        suspendI2CTasks = true;
        usbStart();
#endif
      } else if (state == ST_START && pwrOffPressed()) {
        storageDeInit();
        boardOff();
      }

      int progress = 0;
#if defined(RADIO_G11P) && !defined(SIMU)
      // A conflicting retry can invalidate the displayed success on G11P.
      if (state == ST_FLASH_DONE && uf2_msc_write_failed()) state = ST_FLASH_ERROR;
#endif
      if (state == ST_USB || state == ST_FLASHING) {
        const int pct = uf2_fat_take_progress();
#if !defined(SIMU)
        if (uf2_msc_write_failed()) {
          state = ST_FLASH_ERROR;
        } else
#endif
        if (pct == 100) {
          state = ST_FLASH_DONE;
#if defined(RADIO_G11P)
          donePower = pwrPressed() ? DonePower::WaitRelease : DonePower::WaitPress;
#endif
        } else if (pct >= 0) {
          state = ST_FLASHING;
          progress = pct;
        }
      }

      bool restart = false;
      if (state == ST_FLASH_DONE) {
        progress = 100;
#if defined(RADIO_G11P)
        if (pwrPressed()) {
          if (donePower == DonePower::WaitPress) donePower = DonePower::Pressed;
        } else {
          restart = donePower == DonePower::Pressed;
          donePower = DonePower::WaitPress;
        }
#endif
      }

      const bool exitKey = event == EVT_KEY_LONG(KEY_EXIT);
      if (state != ST_START) {
        const bool finished = state == ST_FLASH_DONE;
        restart |= finished && exitKey;
#if !defined(RADIO_G11P)
        restart |= state == ST_USB && exitKey;
#endif
        const bool plugged = usbPlugged();
        if (restart || !plugged) {
#if !defined(SIMU)
          if (suspendI2CTasks) {
            usbStop();
            suspendI2CTasks = false;
          }
          // USB callbacks can run between the last progress check and stop.
          // Make the final decision only once the writer can no longer run.
          const int finalProgress = uf2_fat_take_progress();
#if defined(RADIO_G11P)
          const bool failed = uf2_msc_write_failed();
#else
          // Once all IDs are recorded, no other page can be programmed.
          // A malformed late frame cannot change the completed image.
          const bool failed = !finished && uf2_msc_write_failed();
#endif
          // On boards that allow EXIT while idle, the first sector may have
          // arrived immediately before stop. Do not boot a partial image.
          const bool idleExit = restart && state == ST_USB && finalProgress < 0;
          restart = !failed && (finished || finalProgress == 100 || idleExit);
          state = plugged && !restart ? ST_FLASH_ERROR : ST_START;
#else
          restart |= finished;
          state = ST_START;
#endif
          progress = 0;
        }
      } else if (exitKey) {
        restart = true;
      }

      if (restart) {
        storageDeInit();
#if !defined(SIMU)
        blExit();
        NVIC_SystemReset();
#else
        exit(1);
#endif
      }

      if (state != lastState || progress != lastProgress) {
        bootloaderDrawScreen(state, progress);
        lcdRefresh();
        lastState = state;
        lastProgress = progress;
      }
    }
  }  
}
