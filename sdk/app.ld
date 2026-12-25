SECTIONS {
  . = 0;
  .image : { *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); }
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
