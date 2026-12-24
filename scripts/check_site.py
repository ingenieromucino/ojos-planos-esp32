"""Revisa que el binario unido y el manifest sean coherentes antes de publicar."""
import json
import pathlib
import re
import sys

site = pathlib.Path("_site")
errors = []


def check(ok, msg):
    print(("ok   " if ok else "MAL  ") + msg)
    if not ok:
        errors.append(msg)


js = re.search(r"LUGAR = (0x[0-9a-f]+)", (site / "nombre.js").read_text())
for placa in ("monito", "monito-touch"):
    print(placa)
    img = (site / f"firmware/{placa}.bin").read_bytes()
    check(img[0] == 0xE9, "bootloader en 0x0")
    check(img[3] >> 4 == 4, "cabecera de flash de 16 MB")
    check(img[0x8000:0x8002] == b"\xaa\x50", "tabla de particiones en 0x8000")
    check(img[0x10000] == 0xE9, "aplicacion en 0x10000")
    nvs = name = None
    for i in range(0x8000, 0x8C00, 32):
        e = img[i : i + 32]
        if e[:2] == b"\xaa\x50" and e[2] == 1 and e[3] == 2:
            nvs = int.from_bytes(e[4:8], "little")
        if e[:2] == b"\xaa\x50" and e[2] == 1 and e[3] == 0x40:
            name = int.from_bytes(e[4:8], "little")
    check(nvs is not None and nvs >= len(img), "el binario no pisa la memoria del WiFi (NVS)")
    check(name is not None and name >= len(img) and int(js[1], 16) == name, "la pagina escribe el nombre en su lugar de la memoria")

for archivo, placa in (("manifest", "monito"), ("manifest-touch", "monito-touch")):
    m = json.loads((site / f"{archivo}.json").read_text())
    part = m["builds"][0]["parts"][0]
    path = part["path"].split("?")[0]
    check(m["builds"][0]["chipFamily"] == "ESP32-S3" and part["offset"] == 0, f"{archivo} ESP32-S3 en 0x0")
    check(path == f"firmware/{placa}.bin" and (site / path).is_file(), f"{archivo} instala {placa}")
for name in ("index.html", "simulador.js", "wifi.js", "placa.js", "monito.wasm", "monito-redondo.wasm"):
    check((site / name).is_file(), f"incluye {name}")
check((site / "esp-web-tools/install-button.js").is_file(), "ESP Web Tools incluido")
sys.exit(bool(errors))
