/* 0xd6cac to 0xd72c8 held what the Notes screen did when an item was opened or left.
 * The OS can still reach two addresses in there, which now return at once.
 * HOLE4 was the text of the Notes screen's Instructions, in English. */
MEMORY {
  HOLE1 : ORIGIN = 0x0d6cac, LENGTH = 0x294
  HOLE2 : ORIGIN = 0x0d6f44, LENGTH = 0x250
  HOLE3 : ORIGIN = 0x0d7198, LENGTH = 0x130
  HOLE4 : ORIGIN = 0x190dbc, LENGTH = 0x94
}
SECTIONS {
  .p : { *(.b) } > HOLE1
  .q : { *(.c) *(.rodata*) } > HOLE2
  .r : { *(.a) } > HOLE3
  .s : { *(.e) } > HOLE4
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
