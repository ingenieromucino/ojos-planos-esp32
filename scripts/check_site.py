"""Revisa que el binario unido y el manifest sean coherentes antes de publicar."""
import json
import pathlib
import sys

site = pathlib.Path("_site")
img = (site / "firmware/monito.bin").read_bytes()
errors = []


def check(ok, msg):
    print(("ok   " if ok else "MAL  ") + msg)
    if not ok:
        errors.append(msg)


check(img[0] == 0xE9, "bootloader en 0x0")
check(img[3] >> 4 == 4, "cabecera de flash de 16 MB")
check(img[0x8000:0x8002] == b"\xaa\x50", "tabla de particiones en 0x8000")
check(img[0x10000] == 0xE9, "aplicacion en 0x10000")
nvs = None
for i in range(0x8000, 0x8C00, 32):
    e = img[i : i + 32]
    if e[:2] == b"\xaa\x50" and e[2] == 1 and e[3] == 2:
        nvs = int.from_bytes(e[4:8], "little")
check(nvs is not None and nvs >= len(img), "el binario no pisa la memoria del WiFi (NVS)")

m = json.loads((site / "manifest.json").read_text())
part = m["builds"][0]["parts"][0]
check(m["builds"][0]["chipFamily"] == "ESP32-S3" and part["offset"] == 0, "manifest ESP32-S3 en 0x0")
check((site / part["path"].split("?")[0]).is_file(), "el manifest apunta a un archivo que existe")
for name in ("index.html", "simulador.js", "monito.wasm"):
    check((site / name).is_file(), f"incluye {name}")
check((site / "esp-web-tools/install-button.js").is_file(), "ESP Web Tools incluido")
sys.exit(bool(errors))
