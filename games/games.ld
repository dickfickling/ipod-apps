/* The holes left by Parachute and Brick. Where a region starts one word into a
 * function, that first word becomes a branch to the replacement. */
MEMORY {
  P_TICK  : ORIGIN = 0x03931c, LENGTH = 0x744
  P_DRAW  : ORIGIN = 0x062414, LENGTH = 0x2ac
  P_EVENT : ORIGIN = 0x08b270, LENGTH = 0x20c
  P_RESET : ORIGIN = 0x0ce310, LENGTH = 0x104
  P_TROOP : ORIGIN = 0x053bac, LENGTH = 0x14c
  B_BALL  : ORIGIN = 0x033660, LENGTH = 0x0c8
  B_TICK  : ORIGIN = 0x038e4c, LENGTH = 0x4d0
  B_DRAW  : ORIGIN = 0x061a74, LENGTH = 0x148
  B_EVENT : ORIGIN = 0x08af44, LENGTH = 0x224
}
SECTIONS {
  .a : { *(.simon.draw2) *(.simon.reset) simon.o(.rodata*) } > P_TICK
  .b : { *(.simon.draw) } > P_DRAW
  .c : { *(.simon.ev) } > P_EVENT
  .g : { *(.simon.port) } > P_RESET
  .h : { *(.snake.c) } > P_TROOP
  .i : { *(.snake.d) } > B_BALL
  .d : { *(.snake.a) snake.o(.rodata*) } > B_TICK
  .e : { *(.snake.b) } > B_DRAW
  .f : { *(.snake.ev) } > B_EVENT
  /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) }
}
