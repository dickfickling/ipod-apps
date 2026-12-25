#!/bin/bash
cd "$(dirname "$0")"
exec clicky/target/release/clicky-desktop --model ipod3g --hle Firmware-2.2.3-simon.bin --hdd mem:file=ipod.img
