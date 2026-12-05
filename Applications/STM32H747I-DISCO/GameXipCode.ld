  .ioq3_code : ALIGN(4)
  {
    __ioq3_xip_magic = .;
    LONG(0x33514F49);
    *libioq3-engine.a:*(.text .text.* .rodata .rodata.*)
    *libbaseq3-*.a:*(.text .text.* .rodata .rodata.*)
    . = ALIGN(4);
  } >GAME_FLASH
