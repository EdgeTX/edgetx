/* PSRAM definitions */
EXTRAM_START = DEFINED(__EXTRAM_START__) ? __EXTRAM_START__ : 0x90000000;
EXTRAM_SIZE = DEFINED(__EXTRAM_SIZE__) ? __EXTRAM_SIZE__ : 32678K;

NORFLASH_START = 0x70000000;
NORFLASH_SIZE = 128M;

/* Highest heap address */
HEAP_ADDRESS = EXTRAM_START + EXTRAM_SIZE;

/* Highest address of the user mode stack */
STACK_ADDRESS = ORIGIN(DTCMRAM) + LENGTH(DTCMRAM);

/* Maximum bootloader code size */
BOOTLOADER_SIZE = 0x10000;

/* Required amount of stack for interrupt stack (Main stack) */
MAIN_STACK_SIZE = 8192;

/* Generate a link error if heap and stack don't fit into RAM */
MIN_HEAP_SIZE = 1024k;      /* minimum size of heap - all unused SDRAM will be used regardless of this setting */

/* PERSIST: live data kept across a watchdog reset (storage/persistent_ram.h).
   Below the top 8K of RAM (stack and reboot command word), so that the
   stack of bootloaders built before this region existed stays above it. */
/* Specify the memory areas */
MEMORY
{
  FLASH (rx)     : ORIGIN = 0x08000000, LENGTH = 64K
  ITCMRAM (xrw)  : ORIGIN = 0x00000000, LENGTH = 64K  /* SRAM1 = 128K */
  DTCMRAM (xrw)  : ORIGIN = 0x20000000, LENGTH = 64K  /* SRAM3 = 128K */
  RAM (xrw)      : ORIGIN = 0x24000000, LENGTH = 384K - 1K - 40K /* SRAM1 + SRAM2 + SRAM3 */
  PERSIST (rw)   : ORIGIN = 0x24000000 + 384K - 1K - 40K, LENGTH = 40K
  RAM_TOP (xrw)  : ORIGIN = 0x24000000 + 384K - 1K, LENGTH = 1K
  DMA (xrw)      : ORIGIN = 0x24060000, LENGTH = 72K  /* SRAM4 */
  PSRAM (rwx)    : ORIGIN = EXTRAM_START, LENGTH = EXTRAM_SIZE
  NORFLASH (rx)  : ORIGIN = NORFLASH_START, LENGTH = NORFLASH_SIZE 
}

REGION_ALIAS("REGION_BOOTLOADER",   FLASH);
REGION_ALIAS("REGION_TEXT_STORAGE", NORFLASH);
REGION_ALIAS("REGION_TEXT",         PSRAM);
REGION_ALIAS("REGION_ISR_VECT",     DTCMRAM);
REGION_ALIAS("REGION_DATA",         RAM);
REGION_ALIAS("REGION_BSS",          RAM);
REGION_ALIAS("REGION_RAM",          RAM);
REGION_ALIAS("REGION_PERSIST", PERSIST);
REGION_ALIAS("REGION_REBOOT", RAM_TOP);
