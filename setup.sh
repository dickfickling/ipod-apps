#!/bin/bash
# usage: ./setup.sh ~/Downloads/iPod_2.2.3.ipsw      needs git, python3 and Rust (rustup.rs)
set -e
IPSW="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
cd "$(dirname "$0")"
[ -d clicky ] || git clone https://github.com/daniel5151/clicky
if [ ! -d clicky/clicky-core/src/sys/ipod3g ]; then
  git -C clicky checkout -q c2bb076fcee8cc045e04a9b06e47e22e8540252d
  git -C clicky apply ../clicky-ipod3g.patch
fi
python3 firmware/patch.py "$IPSW"
python3 mkdisk.py Firmware-2.2.3-apps.bin ipod.img ipod/Apps
[ -n "$NO_BUILD" ] || (cd clicky && cargo build --release -p clicky-desktop)
echo "Ready. Start it with ./run.sh"
