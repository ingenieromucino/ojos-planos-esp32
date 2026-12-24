#!/usr/bin/env bash
# Pruebas sin placa. Requiere haber corrido antes `pio run` (baja las librerias).
set -euo pipefail
cd "$(dirname "$0")/.."
L=.pio/libdeps/monito; mkdir -p .cache
IMPROV=3.1.1
TGZ=".cache/improv-$IMPROV.tgz"
[ -f "$TGZ" ] || curl -fsSL --retry 4 -o "$TGZ" "https://registry.npmjs.org/@improv-wifi/serial-sdk/-/serial-sdk-$IMPROV.tgz"
rm -rf .cache/improv && mkdir .cache/improv && tar xzf "$TGZ" -C .cache/improv --strip-components=1
# El paquete viene para empaquetadores; Node necesita modulos con extension
sed -i -E 's#(from "\./[a-z/-]+)"#\1.js"#' .cache/improv/dist/util/*.js .cache/improv/dist/serial.js; sed -i 's/\.js\.js/.js/' .cache/improv/dist/serial.js
echo '{"type":"module"}' > .cache/improv/dist/package.json
g++ -std=gnu++17 -O1 -w -DFW_VERSION='"1.2.3"' -Ipruebas/falsos -Ilib/monito/src -I"$L/Improv/src" -I"$L/ArduinoJson/src" \
  -o .cache/red_falsa pruebas/red_falsa.cpp src/comun/red.cpp "$L/Improv/src/improv.cpp" -pthread &
RED=$!
ld -r -b binary -o .cache/celular_html.o src/comun/celular.html
g++ -std=gnu++17 -O1 -w -Ipruebas/falsos -Ilib/monito/src -I"$L/ArduinoJson/src" -z noexecstack \
  -o .cache/celular_falsa pruebas/celular_falsa.cpp src/comun/celular.cpp lib/monito/src/*.cpp .cache/celular_html.o -pthread &
CELULAR=$!
{ [ -f web/monito.wasm ] && [ -f web/monito-redondo.wasm ]; } || scripts/build_wasm.sh
node pruebas/monito.mjs
node pruebas/touch.mjs
g++ -std=gnu++17 -O2 -Wall -Wextra -DMONITO_REDONDO -Ilib/monito/src -o .cache/giro pruebas/giro.cpp
.cache/giro
wait $RED; wait $CELULAR
node pruebas/improv.mjs .cache/red_falsa "$PWD/.cache/improv/dist/serial.js"
node pruebas/celular.mjs .cache/celular_falsa
