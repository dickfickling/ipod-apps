/* As loader4g.ld, for the other places in the second generation mini's OS. */
MEMORY {
  HOLE1 : ORIGIN = 0x0c00b0, LENGTH = 0x1dc
  HOLE2 : ORIGIN = 0x0c0290, LENGTH = 0x164
  HOLE3 : ORIGIN = 0x0c03f8, LENGTH = 0x0b8
  HOLE4 : ORIGIN = 0x1853fc, LENGTH = 0x100
  HOLE5 : ORIGIN = 0x174dc8, LENGTH = 0x094
  HOLE6 : ORIGIN = 0x16efd8, LENGTH = 0xd0
  HOLE7 : ORIGIN = 0x171f08, LENGTH = 0xe0
  HOLE8 : ORIGIN = 0x1787f4, LENGTH = 0xe0
  HOLE9 : ORIGIN = 0x17b6fc, LENGTH = 0xcc
  HOLE10 : ORIGIN = 0x16bb84, LENGTH = 0xb4
}
SECTIONS {
  .p : { *(.b) *(.c) } > HOLE1
  .q : { *(.d) *(.a) *(.rodata*) } > HOLE2
  .r : { *(.g) } > HOLE3
  .s : { *(.e) } > HOLE4
  .t : { *(.f) } > HOLE5
  .u : { *(.h) } > HOLE6
  .v : { *(.i) } > HOLE7
  .w : { *(.j) } > HOLE8
  .y : { *(.k) } > HOLE9
  .z : { *(.l) } > HOLE10
  /* nothing here can change: the first megabyte is write-protected */
  .x : { *(.data*) *(.bss*) } > HOLE3
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
ASSERT(SIZEOF(.x) == 0, "the loader can't have variables: that memory is write-protected")
