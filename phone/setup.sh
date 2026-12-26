#!/bin/bash
# Build the phone page: fetches emupod, patches it for the 3G, compiles it for the browser.
#   phone/setup.sh [Extra.app:/Apps/Games/Extra.app ...]     extra apps to include
# Needs Rust with the wasm32-unknown-unknown target (rustup target add wasm32-unknown-unknown).
set -e
cd "$(dirname "$0")"
if [ ! -d emupod ]; then
  git clone -q https://github.com/davidbarnhart/emupod.com emupod
  git -C emupod checkout -q 3212db98
  git -C emupod apply ../emupod-ipod3g.patch
fi
(cd emupod/rust && cargo build --release -q --target wasm32-unknown-unknown -p emupod-wasm)
cd .. && python3 phone/build.py phone/emupod/rust/target/wasm32-unknown-unknown/release/emupod_wasm.wasm "$@"
