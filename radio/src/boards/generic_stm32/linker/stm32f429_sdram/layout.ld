
/* Highest address of the user mode stack */
/* end of 64K CCM, minus a gap keeping the reboot command word (last word of
   CCM, see abnormal_reboot.cpp) out of the stack. The ST ROM bootloader does
   not touch the stack once it has loaded our initial SP (unlike the H7RS
   one), so no larger gap is needed here. */
STACK_ADDRESS = 0x10010000 - 16;

/* Required amount of stack for interrupt stack (Main stack) */
MAIN_STACK_SIZE = 8192;

/* Maximum bootloader code size */
BOOTLOADER_SIZE = 0x20000;

/* Minimum Heap Size (indicative) */
MIN_HEAP_SIZE = 0;

/* SDRAM definitions */
EXTRAM_START = DEFINED(__EXTRAM_START__) ? __EXTRAM_START__ : 0xD0000000;
EXTRAM_SIZE = DEFINED(__EXTRAM_SIZE__) ? __EXTRAM_SIZE__ : 8192K;

/* Highest heap address */
HEAP_ADDRESS = EXTRAM_START + EXTRAM_SIZE;

/* PERSIST: live data kept across a watchdog reset (storage/persistent_ram.h).
   Top of the RAM holding .bss: no bootloader writes there. */
/* Specify the memory areas */
MEMORY
{
  FLASH (rx)      : ORIGIN = 0x08000000, LENGTH = 2048K
  RAM (xrw)       : ORIGIN = 0x20000000, LENGTH = 192K - 14K
  PERSIST (rw)    : ORIGIN = 0x20000000 + 192K - 14K, LENGTH = 14K
  CCM (xrw)       : ORIGIN = 0x10000000, LENGTH = 64K
  SDRAM(xrw)      : ORIGIN = EXTRAM_START, LENGTH = EXTRAM_SIZE
}

REGION_ALIAS("REGION_BOOTLOADER",   FLASH);
REGION_ALIAS("REGION_ISR_VECT",     FLASH);
REGION_ALIAS("REGION_TEXT",         FLASH);
REGION_ALIAS("REGION_TEXT_STORAGE", FLASH);

REGION_ALIAS("REGION_DATA", CCM);
REGION_ALIAS("REGION_BSS", RAM);
REGION_ALIAS("REGION_RAM", RAM);
REGION_ALIAS("REGION_PERSIST", PERSIST);
REGION_ALIAS("REGION_REBOOT", CCM);
