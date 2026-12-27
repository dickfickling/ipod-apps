/* 0xd6cac to 0xd72c8 held what the Notes screen did when an item was opened or left.
 * The OS can still reach two addresses in there, which now return at once.
 * HOLE4 and 5 were the text of Notes' Instructions, in English and Dutch. */
MEMORY {
  HOLE1 : ORIGIN = 0x0d6cac, LENGTH = 0x294
  HOLE2 : ORIGIN = 0x0d6f44, LENGTH = 0x250
  HOLE3 : ORIGIN = 0x0d7198, LENGTH = 0x130
  HOLE4 : ORIGIN = 0x190dbc, LENGTH = 0x94
  HOLE5 : ORIGIN = 0x172fd8, LENGTH = 0x100
}
SECTIONS {
  .p : { *(.b) } > HOLE1
  .q : { *(.c) *(.rodata*) } > HOLE2
  .r : { *(.a) } > HOLE3
  .s : { *(.e) } > HOLE4
  .t : { *(.f) } > HOLE5
  /* nothing here can change: writing below 0x200000 crashes a real iPod */
  .x : { *(.data*) *(.bss*) } > HOLE4
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
ASSERT(SIZEOF(.x) == 0, "the loader can't have variables: that memory is write-protected")
