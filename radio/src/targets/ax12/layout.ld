/*
 * AX12 MCU flash and RAM layout. The same values: targets/ax12/CMakeLists.txt
 * (AX12_APP_START, AX12_FLASH_WRITE_MIN, AX12_FLASH_WRITE_END; asserted at the
 * end of this file) and radio/util/rt_image_header.py
 * (tests/test_rt_image_header.py).
 *
 * 0x08000000 - 0x08003FFF  16 KB  bootloader
 * 0x08004000 - 0x080387FF 210 KB  app, image header at +0x200
 * 0x08038800 - 0x0803D7FF  20 KB  RT flash store (FLASH_WRITE_MIN)
 * 0x0803D800 - 0x0803FFFF  10 KB  data pages of the original firmware: never
 *                                 written by our code (FLASH_WRITE_END), no
 *                                 region here
 * 0x20000000 - 0x200157FF  86 KB  RAM
 * 0x20015800 - 0x20017FFF  10 KB  RTIF_NOINIT, top of SRAM: the
 *                                 bootloader works in low SRAM. It enters the
 *                                 app with MSP = 0x20018000, inside this
 *                                 block, so the app reset handler loads
 *                                 SP = _estack before any push.
 */

/* The bootloader must not write into this block. RAM ends where it begins. */
RTIF_NOINIT_START = 0x20015800;

MEMORY
{
  BOOT (rx)        : ORIGIN = 0x08000000, LENGTH = 16K
  APP (rx)         : ORIGIN = 0x08004000, LENGTH = 210K
  RT_STORE (r)     : ORIGIN = 0x08038800, LENGTH = 20K
  RAM (rwx)        : ORIGIN = 0x20000000, LENGTH = RTIF_NOINIT_START - 0x20000000
  RTIF_NOINIT (rw) : ORIGIN = RTIF_NOINIT_START, LENGTH = 10K
}

/* image header (rt_image_header.h) offset from ORIGIN(APP); the vector table
   must end at or before it (rt.ld asserts it). The AT32F403A has
   16 system + 84 IRQ vectors (0x190 bytes); vectors_at32f403a.c ends at
   UART8 (95 entries, 0x17C bytes). The parking page (rt_image_header.py)
   fills all 100 vectors (more than that table, harmless) and puts its stub
   at +0x190, past both. */
RT_IMAGE_HEADER_OFFSET = 0x200;

/* AX12_* from targets/ax12/CMakeLists.txt, defined by rt_firmware_image()
   (--defsym) */
ASSERT(ORIGIN(APP) == AX12_APP_START &&
       ORIGIN(RT_STORE) == AX12_FLASH_WRITE_MIN &&
       ORIGIN(RT_STORE) + LENGTH(RT_STORE) == AX12_FLASH_WRITE_END,
       "layout.ld and CMakeLists.txt AX12_* values differ")
