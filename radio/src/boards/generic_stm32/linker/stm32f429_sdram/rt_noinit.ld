/* Only in the RT role, in addition to firmware.ld: the block that keeps its
   content over a reset, in the last 10240 bytes of the RAM (rtif_rt_store.h has
   its size). The address is a number because the linker reads this script before
   the memory regions. It reports an overlap with .bss. */
SECTIONS
{
  .rtif_noinit 0x2002D800 (NOLOAD) :
  {
    *(.rtif_noinit)
  }
}
INSERT AFTER .ram;
