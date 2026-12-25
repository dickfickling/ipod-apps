#!/bin/bash
# needs: pip install ziglang pyelftools
set -e
cd "$(dirname "$0")"
for f in simon snake; do
  python3 -m ziglang cc -target arm-freestanding-eabi -mcpu=arm7tdmi -Os -marm -ffreestanding -fno-builtin -fomit-frame-pointer -fno-sanitize=all -fno-unwind-tables -c $f.c -o $f.o
done
python3 -m ziglang ld.lld -T games.ld --no-gc-sections -e simon_draw simon.o snake.o -o games.elf
python3 mkpatch.py
