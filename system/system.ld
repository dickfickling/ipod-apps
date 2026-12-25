SECTIONS {
  . = 0x347000;
  .image : { KEEP(*(.header)) KEEP(*(.header.extras)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
  file_size = . - 0x347000;
  .bss (NOLOAD) : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); bss_end = .; }
  ASSERT(bss_end <= 0x34c000, "the system no longer fits below the apps")
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
