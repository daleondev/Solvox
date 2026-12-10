ENTRY(Reset_Handler)

MEMORY
{
  /*
   * SRAM1 (16 KiB) and SRAM2 (6 KiB) are contiguous and DMA-capable.
   * CCM SRAM is a separate 10 KiB bank at 0x10000000.
   */
  FLASH  (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
  RAM    (rwx) : ORIGIN = 0x20000000, LENGTH = 22K
  CCMRAM (rw)  : ORIGIN = 0x10000000, LENGTH = 10K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);
_Min_Stack_Size = 0x800;

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    KEEP(*(.isr_vector.*))
    . = ALIGN(4);
  } > FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text.*)
    *(.glue_7)
    *(.glue_7t)
    KEEP(*(.init))
    KEEP(*(.fini))
    . = ALIGN(4);
  } > FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata.*)
    . = ALIGN(4);
  } > FLASH

  .ARM.extab :
  {
    *(.ARM.extab* .gnu.linkonce.armextab.*)
  } > FLASH

  .ARM.exidx :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } > FLASH

  .preinit_array :
  {
    PROVIDE_HIDDEN(__preinit_array_start = .);
    KEEP(*(.preinit_array*))
    PROVIDE_HIDDEN(__preinit_array_end = .);
  } > FLASH

  .init_array :
  {
    PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array*))
    PROVIDE_HIDDEN(__init_array_end = .);
  } > FLASH

  .fini_array :
  {
    PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(SORT(.fini_array.*)))
    KEEP(*(.fini_array*))
    PROVIDE_HIDDEN(__fini_array_end = .);
  } > FLASH

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data.*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH
  _sidata = LOADADDR(.data);

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss)
    *(.bss.*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  .ccmram (NOLOAD) :
  {
    . = ALIGN(4);
    *(.ccmram)
    *(.ccmram.*)
    . = ALIGN(4);
  } > CCMRAM

  ._stack (NOLOAD) :
  {
    . = ALIGN(8);
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } > RAM

  /DISCARD/ :
  {
    *(.eh_frame)
    *(.heap)
    *(.sysmem)
  }

  ASSERT(SIZEOF(.data) + SIZEOF(.bss) + SIZEOF(._stack) <= LENGTH(RAM),
         "DMA-capable RAM budget exceeded")
  ASSERT(SIZEOF(.data) + SIZEOF(.bss) + SIZEOF(._stack) + SIZEOF(.ccmram)
           <= LENGTH(RAM) + LENGTH(CCMRAM),
         "Total static RAM budget exceeded")
  ASSERT((_estack & 7) == 0, "Initial MSP must be 8-byte aligned")
  ASSERT(LOADADDR(.data) + SIZEOF(.data) <= ORIGIN(FLASH) + LENGTH(FLASH),
         "Flash budget exceeded")
}
