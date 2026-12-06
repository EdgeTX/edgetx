
INCLUDE section_ccm.ld

/* Reserve stack space in CCM */
.stack(NOLOAD) :
{
  . = ALIGN(4);
  . = . + MAIN_STACK_SIZE;
  . = ALIGN(4);
} > CCM

.sdram(NOLOAD) :
{
  . = ALIGN(4);
  *(.sdram)
  *(.sdram*)
  *(.sdram_rodata)
  *(.sdram_rodata*)

  . = ALIGN(4);
  _esdram = .;

  /* Reserve heap space in RAM */
  . = . + MIN_HEAP_SIZE;
  . = ALIGN(4);
} > SDRAM

PROVIDE(_heap_start = _esdram);

/* Diagnostic record kept across software resets (STALL_DIAG builds): top
   4 KB of the main SRAM, not cleared at boot and above everything the
   firmware and the bootloader use (the linker refuses an overlap) */
.stall_diag (ORIGIN(RAM) + LENGTH(RAM) - 4096) (NOLOAD) : AT (ADDR(.stall_diag))
{
  KEEP(*(.stall_diag))
} > RAM
