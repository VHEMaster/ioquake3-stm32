  .eth_dma (NOLOAD) : ALIGN(32)
  {
    *(.eth_dma)
    . = ALIGN(32);
  } >ETH_DMA_RAM

  INCLUDE static-baseq3-vm-data.ld
  .ioq3_data : ALIGN(32)
  {
    __ioq3_data_start = .;
    *libioq3-engine.a:*(.data .data.* .sdata .sdata.*)
    __ioq3_data_end = .;
  } >VM_RAM AT>FLASH
  __ioq3_data_load = LOADADDR(.ioq3_data);

  INCLUDE static-baseq3-vm-bss.ld
  .ioq3_bss (NOLOAD) : ALIGN(32)
  {
    __ioq3_bss_start = .;
    *libioq3-engine.a:*(.bss .bss.* .sbss .sbss.* COMMON)
    __ioq3_bss_end = .;
    . = ALIGN(32);
    __ioq3_heap_start = .;
  } >VM_RAM
  __ioq3_heap_end = ORIGIN(VM_RAM) + LENGTH(VM_RAM);

  .touch_overlay (NOLOAD) : ALIGN(32)
  {
    __touch_overlay_start = .;
    *(.touch_overlay)
  } >TOUCH_RAM

  .ioq3_stack (NOLOAD) :
  {
    . += LENGTH(STACK_RAM);
  } >STACK_RAM
