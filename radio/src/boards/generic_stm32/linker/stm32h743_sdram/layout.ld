/* SDRAM definitions */
EXTRAM_START = DEFINED(__EXTRAM_START__) ? __EXTRAM_START__ : 0xC0000000;
EXTRAM_SIZE = DEFINED(__EXTRAM_SIZE__) ? __EXTRAM_SIZE__ : 8192K;

NORFLASH_START = 0x90000000;
NORFLASH_SIZE = 8M;

/* Highest heap address */
HEAP_ADDRESS = EXTRAM_START + EXTRAM_SIZE;

/* Highest address of the user mode stack */
STACK_ADDRESS = ORIGIN(DTCMRAM) + LENGTH(DTCMRAM);    /* end of RAM */

/* Maximum bootloader code size */
BOOTLOADER_SIZE = 0x20000;

/* Required amount of stack for interrupt stack (Main stack) */
MAIN_STACK_SIZE = 8192;

/* Generate a link error if heap and stack don't fit into RAM */
MIN_HEAP_SIZE = 1024k;      /* minimum size of heap - all unused SDRAM will be used regardless of this setting */

/* PERSIST: live data kept across a watchdog reset (storage/persistent_ram.h).
   Top of the RAM holding .bss: no bootloader writes there. */
/* Specify the memory areas */
MEMORY
{
  FLASH_BOOT (rx) : ORIGIN = 0x08000000, LENGTH = 128K
  FLASH_FW (rx)   : ORIGIN = 0x08020000, LENGTH = 2048K - 128K
  ITCMRAM (xrw)   : ORIGIN = 0x00000000, LENGTH = 64K
  DTCMRAM (xrw)   : ORIGIN = 0x20000000, LENGTH = 128K
  RAM_D1 (xrw)    : ORIGIN = 0x24000000, LENGTH = 512K - 40K
  PERSIST (rw)    : ORIGIN = 0x24000000 + 512K - 40K, LENGTH = 40K
  RAM_D2 (xrw)    : ORIGIN = 0x30000000, LENGTH = 288K
  RAM_D3 (xrw)    : ORIGIN = 0x38000000, LENGTH = 64K
  SDRAM (rwx)     : ORIGIN = EXTRAM_START, LENGTH = EXTRAM_SIZE
}

REGION_ALIAS("REGION_BOOTLOADER",   FLASH_BOOT);
REGION_ALIAS("REGION_TEXT_STORAGE", FLASH_FW);
REGION_ALIAS("REGION_TEXT",         FLASH_FW);
REGION_ALIAS("REGION_ISR_VECT",     DTCMRAM);
REGION_ALIAS("REGION_DATA",         DTCMRAM);
REGION_ALIAS("REGION_BSS",          RAM_D1);
REGION_ALIAS("REGION_RAM",          RAM_D1);
REGION_ALIAS("REGION_PERSIST", PERSIST);
REGION_ALIAS("REGION_REBOOT", DTCMRAM);
