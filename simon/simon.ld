/* The holes left by Parachute; the first word of the last three becomes a branch */
MEMORY {
  TICK  : ORIGIN = 0x03931c, LENGTH = 0x744
  DRAW  : ORIGIN = 0x062414, LENGTH = 0x2ac
  EVENT : ORIGIN = 0x08b270, LENGTH = 0x20c
  RESET : ORIGIN = 0x0ce310, LENGTH = 0x104
}
SECTIONS {
  .a : { *(.draw2) *(.reset) *(.rodata*) } > TICK
  .b : { *(.draw) } > DRAW
  .c : { *(.ev) } > EVENT
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
