#!/usr/bin/env bash
# Compila el simulador: el mismo codigo de lib/monito, en WebAssembly. Uno por tipo de pantalla.
set -euo pipefail
cd "$(dirname "$0")/.."
build() {
  clang++ --target=wasm32 -std=c++17 -O2 -mbulk-memory -nostdlib -ffreestanding -fno-exceptions -fno-rtti \
    -fno-math-errno -fno-threadsafe-statics -fvisibility=hidden -Wall -Wextra -Ilib/monito/src "${@:2}" \
    -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o "$1" \
    simulador/wasm.cpp lib/monito/src/*.cpp
}
build web/monito.wasm
build web/monito-redondo.wasm -DMONITO_REDONDO
