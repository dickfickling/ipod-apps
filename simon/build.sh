set -e
cd "$(dirname "$0")"
python3 -m ziglang cc -target arm-freestanding-eabi -mcpu=arm7tdmi -Os -marm -ffreestanding -fno-builtin -fomit-frame-pointer -fno-sanitize=all -fno-unwind-tables -c simon.c -o simon.o
python3 -m ziglang ld.lld -T simon.ld --no-gc-sections -e simon_draw simon.o -o simon.elf
python3 mkpatch.py
