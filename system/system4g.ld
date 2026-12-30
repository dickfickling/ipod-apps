SECTIONS {
  . = 0x10357000;
  .low (NOLOAD) : { low_start = .; *(.low) low_end = .; }
  ASSERT(low_end <= 0x10357ff0, "too much below the system")
  . = 0x10358000;
  .image : { KEEP(*(.header)) KEEP(*(.header.extras)) KEEP(*(.header.library)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
  file_size = . - 0x10358000;
  .bss (NOLOAD) : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); bss_end = .; }
  ASSERT(bss_end <= 0x10360000, "the system no longer fits below the apps")
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
