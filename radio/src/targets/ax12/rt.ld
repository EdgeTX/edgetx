/*
 * RT firmware of the AX12, started by the bootloader. The section list
 * is that of boards/generic_stm32/linker.
 *
 * APP          vectors, image header at +RT_IMAGE_HEADER_OFFSET, code,
 *              constants, .data load copy
 * RAM          .data, .bss, heap, main stack, .rebootdata (the last 8 bytes)
 * RTIF_NOINIT  rt_diag.h at its start, never touched by the start-up code
 */

INCLUDE layout.ld

_min_stack = 0x1000;

ENTRY(Reset_Handler)

SECTIONS
{
  .isr_vector :
  {
    _isr_vector = .;
    KEEP(*(.isr_vector))
  } > APP
  ASSERT(ADDR(.isr_vector) == ORIGIN(APP), "rt: vectors not at the app start")
  ASSERT(SIZEOF(.isr_vector) <= RT_IMAGE_HEADER_OFFSET,
         "rt: vector table overlaps the image header")

  .rt_image_header ORIGIN(APP) + RT_IMAGE_HEADER_OFFSET :
  {
    KEEP(*(.rt_image_header))
  } > APP

  .text :
  {
    *(.text .text* .gnu.linkonce.t.*)
    *(.rodata .rodata* .gnu.linkonce.r.*)
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)
    *(.data.__global_locale)

    . = ALIGN(4);
    __init_hook_array_start = .;
    KEEP(*(.init_hook))
    __init_hook_array_end = .;

    . = ALIGN(4);
    KEEP(*(.init))
    . = ALIGN(4);
    __preinit_array_start = .;
    KEEP(*(.preinit_array))
    __preinit_array_end = .;

    . = ALIGN(4);
    __init_array_start = .;
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array))
    __init_array_end = .;

    . = ALIGN(4);
    KEEP(*(.fini))
    . = ALIGN(4);
    __fini_array_start = .;
    KEEP(*(.fini_array))
    KEEP(*(SORT(.fini_array.*)))
    __fini_array_end = .;

    . = ALIGN(4);
    KEEP(*crtbegin.o(.ctors))
    KEEP(*(EXCLUDE_FILE (*crtend.o) .ctors))
    KEEP(*(SORT(.ctors.*)))
    KEEP(*crtend.o(.ctors))
    . = ALIGN(4);
  } > APP

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > APP

  .ARM.exidx :
  {
    PROVIDE(__exidx_start = .);
    *(.ARM.exidx* .gnu.linkonce.armexidx.*)
    PROVIDE(__exidx_end = .);
  } > APP

  .flash :
  {
    . = ALIGN(4);
    *(.flash)
    . = ALIGN(4);
  } > APP

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data .data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > APP
  _sidata = LOADADDR(.data);

  .ram (NOLOAD) :
  {
    . = ALIGN(4);
    *(.ram)
    . = ALIGN(4);
  } > RAM

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss .bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  /* RtDiag is before it, see rt_diag.h */
  rtDiag = ORIGIN(RTIF_NOINIT);
  .rtif_noinit ORIGIN(RTIF_NOINIT) + 256 (NOLOAD) :
  {
    *(.rtif_noinit)
  } > RTIF_NOINIT

  /* the abnormal_reboot command word, last 8 bytes below RTIF_NOINIT */
  .rebootdata ORIGIN(RTIF_NOINIT) - 8 (NOLOAD) :
  {
    KEEP(*(.rebootdata))
  } > RAM

  _estack = ADDR(.rebootdata);
  _heap_start = _ebss;
  _heap_end = _estack - _min_stack;

  ASSERT(_estack <= ORIGIN(RTIF_NOINIT), "rt: stack top above RTIF_NOINIT")
  ASSERT(_ebss + _min_stack <= _estack, "rt: no room for the stack")

  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
