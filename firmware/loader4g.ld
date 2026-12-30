/* 0xc6cb8 to 0xc70b8 held what the Notes screen did when an item was opened or left.
 * The OS can still reach two addresses in there, which now return at once.
 * HOLE4 and up were the text of Notes' Instructions, in Dutch, English, German, Spanish, French,
 * Italian and Danish. */
MEMORY {
  HOLE1 : ORIGIN = 0x0c6cb8, LENGTH = 0x1dc
  HOLE2 : ORIGIN = 0x0c6e98, LENGTH = 0x164
  HOLE3 : ORIGIN = 0x0c7000, LENGTH = 0x0b8
  HOLE4 : ORIGIN = 0x195c1c, LENGTH = 0x100
  HOLE5 : ORIGIN = 0x1b4620, LENGTH = 0x094
  HOLE6 : ORIGIN = 0x17b8f8, LENGTH = 0xd0
  HOLE7 : ORIGIN = 0x17f0cc, LENGTH = 0xe0
  HOLE8 : ORIGIN = 0x186aec, LENGTH = 0xe0
  HOLE9 : ORIGIN = 0x18a2ec, LENGTH = 0xcc
  HOLE10 : ORIGIN = 0x177cc4, LENGTH = 0xb4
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
