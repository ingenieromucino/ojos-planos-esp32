#!/usr/bin/env bash
# Compila el simulador: el mismo codigo de lib/monito, en WebAssembly.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${1:-web/monito.wasm}"
clang++ --target=wasm32 -std=c++17 -O2 -mbulk-memory -nostdlib -ffreestanding -fno-exceptions -fno-rtti \
  -fno-math-errno -fno-threadsafe-statics -fvisibility=hidden -Wall -Wextra -Ilib/monito/src \
  -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o "$OUT" \
  simulador/wasm.cpp lib/monito/src/*.cpp
