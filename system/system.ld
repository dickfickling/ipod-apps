SECTIONS {
  . = 0x346400;
  .low (NOLOAD) : { low_start = .; *(.low) low_end = .; }
  ASSERT(low_end <= 0x346ff0, "too much below the system")
  . = 0x347000;
  .image : { KEEP(*(.header)) KEEP(*(.header.extras)) KEEP(*(.header.library)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
  file_size = . - 0x347000;
  .bss (NOLOAD) : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); bss_end = .; }
  ASSERT(bss_end <= 0x34cfc0, "the system no longer fits below the apps")
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
