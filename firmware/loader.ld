/* 0xd6cac to 0xd72c8 held what the Notes screen did when an item was opened or left.
 * The OS can still reach two addresses in there, which now return at once. */
MEMORY {
  HOLE1 : ORIGIN = 0x0d6cac, LENGTH = 0x294
  HOLE2 : ORIGIN = 0x0d6f44, LENGTH = 0x250
  HOLE3 : ORIGIN = 0x0d7198, LENGTH = 0x130
}
SECTIONS {
  .p : { *(.b) } > HOLE1
  .q : { *(.c) *(.rodata*) } > HOLE2
  .r : { *(.a) } > HOLE3
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
