
/* Highest address of the user mode stack */
STACK_ADDRESS = ORIGIN(RAM_TOP) + LENGTH(RAM_TOP); /* end of RAM */

/* Required amount of stack for interrupt stack (Main stack) */
MAIN_STACK_SIZE = 1024;

/* Maximum bootloader code size */
BOOTLOADER_SIZE = 0x10000;

/* Minimum Heap Size (indicative) */
MIN_HEAP_SIZE = 0;

/* Highest heap address */
HEAP_ADDRESS = ORIGIN(PERSIST);

/* PERSIST: live data kept across a watchdog reset (storage/persistent_ram.h).
   Below the top 8K of RAM (stack and reboot command word), so that the
   stack of bootloaders built before this region existed stays above it. */
/* Specify the memory areas */
MEMORY
{
  FLASH (rx)      : ORIGIN = 0x08000000, LENGTH = 2048K
  RAM (xrw)       : ORIGIN = 0x20000000, LENGTH = 640K - 8K - 40K
  PERSIST (rw)    : ORIGIN = 0x20000000 + 640K - 8K - 40K, LENGTH = 40K
  RAM_TOP (xrw)   : ORIGIN = 0x20000000 + 640K - 8K, LENGTH = 8K
}

REGION_ALIAS("REGION_BOOTLOADER",   FLASH);
REGION_ALIAS("REGION_ISR_VECT",     FLASH);
REGION_ALIAS("REGION_TEXT",         FLASH);
REGION_ALIAS("REGION_TEXT_STORAGE", FLASH);

REGION_ALIAS("REGION_DATA", RAM);
REGION_ALIAS("REGION_BSS", RAM);
REGION_ALIAS("REGION_RAM", RAM);
REGION_ALIAS("REGION_PERSIST", PERSIST);
REGION_ALIAS("REGION_REBOOT", RAM_TOP);
