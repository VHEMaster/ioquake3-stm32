  /* The first sector of bank 2 holds the CM4 image at its factory boot address. */
  .ioq3_code : ALIGN(4)
  {
    *libbaseq3-*.a:*(.text .text.* .rodata .rodata.*)
    *libswgl-portable.a:OpenGL.cpp.*(.text .text.* .rodata .rodata.*)
    . = ALIGN(4);
  } >GAME_FLASH
