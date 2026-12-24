#!/usr/bin/env bash
# Arma _site/: pagina + ESP Web Tools + firmware unido (0x0) + un manifest por placa
# Requiere haber corrido antes `pio run`.
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="${FW_VERSION:-dev}"
EWT=10.5.2
EWT_SHA512="i5qsHv1bnrb/9gmKEN7qIaDTMOMy6OctrgFVXStrU2s79erY2Z7IKydveNk0eDhQTarfwyR4eXspOUIF6kYawg=="
CORE="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
PY="${PIO_PYTHON:-python3}"

PLACAS="monito monito-touch"
for p in $PLACAS; do
  python3 scripts/check_iram.py ".pio/build/$p/firmware.elf" "$CORE/packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-objdump"
done

rm -rf _site && mkdir -p _site/firmware .cache
{ [ -f web/monito.wasm ] && [ -f web/monito-redondo.wasm ]; } || scripts/build_wasm.sh
cp -r web/. _site/

TGZ=".cache/esp-web-tools-$EWT.tgz"
[ -f "$TGZ" ] || curl -fsSL --retry 4 -o "$TGZ" "https://registry.npmjs.org/esp-web-tools/-/esp-web-tools-$EWT.tgz"
[ "$(openssl dgst -sha512 -binary "$TGZ" | openssl base64 -A)" = "$EWT_SHA512" ] || { echo "ESP Web Tools: hash incorrecto" >&2; exit 1; }
mkdir -p _site/esp-web-tools
tar xzf "$TGZ" -C _site/esp-web-tools --strip-components=3 package/dist/web
tar xzf "$TGZ" -C _site/esp-web-tools --strip-components=1 package/LICENSE

for p in $PLACAS; do
  BUILD=".pio/build/$p"
  "$PY" "$CORE/packages/tool-esptoolpy/esptool.py" --chip esp32s3 merge_bin \
  -o "_site/firmware/$p.bin" --flash_mode dio --flash_freq 80m --flash_size 16MB \
  0x0 "$BUILD/bootloader.bin" 0x8000 "$BUILD/partitions.bin" \
  0xe000 "$CORE/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" \
  0x10000 "$BUILD/firmware.bin"
done

for p in $PLACAS; do md5sum "_site/firmware/$p.bin" | cut -d' ' -f1 > "_site/firmware/$p.md5"; done

VERSION="$VERSION" python3 - <<'P'
import json, os
v = os.environ["VERSION"]
for archivo, nombre, firmware in (("manifest", "Monito", "monito"), ("manifest-touch", "Monito redondo", "monito-touch")):
  json.dump({
    "name": nombre,
    "version": v,
    "new_install_prompt_erase": True,
    "new_install_improv_wait_time": 15,
    "builds": [{
        "chipFamily": "ESP32-S3",
        "parts": [{"path": f"firmware/{firmware}.bin?v={v}", "offset": 0}],
    }],
}, open(f"_site/{archivo}.json", "w"), indent=2)
P
python3 scripts/check_site.py
