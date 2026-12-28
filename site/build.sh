#!/bin/bash
# Build the whole site into site/out: this page, and the phone page in phone/.
#   site/build.sh             then: cd site/out && python3 -m http.server
#   site/build.sh --no-phone  without the phone page, which needs Rust
# Needs: pip install ziglang
set -e
cd "$(dirname "$0")"
python3 build.py
[ -f files/freedoom.bin ] || python3 freedoom.py
python3 sample_wiki.py > /dev/null
rm -rf out && mkdir out
cp -r index.html player.js sw.js icon-180.png freedoom-license.txt apps files notes fonts shots out/
if [ "$1" != --no-phone ]; then
  ../phone/setup.sh
  mkdir out/phone
  cp ../phone/{index.html,player.js,disk.js,assets.js,sw.js,app.webmanifest,icon-180.png,icon-512.png,LICENSE-emupod} out/phone/
fi
