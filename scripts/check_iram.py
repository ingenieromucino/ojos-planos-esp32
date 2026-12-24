"""Comprueba que la interrupcion de reloj del USB no llame codigo en flash.

Si lo hace, la placa se reinicia sin parar con "Cache disabled but cached memory
region accessed". El emulador no lo detecta, por eso se revisa el binario.
Uso: check_iram.py firmware.elf objdump
"""
import re
import struct
import subprocess
import sys

HOOK = "usb_serial_jtag_sof_tick_hook()"
elf, objdump = sys.argv[1:3]
data = open(elf, "rb").read()
shoff, shsize, shnum = struct.unpack("<I", data[32:36])[0], *struct.unpack("<HH", data[46:50])
sections = [struct.unpack("<10I", data[shoff + i * shsize :][:40]) for i in range(shnum)]


def word(addr):
    for _, kind, flags, base, off, size, *_ in sections:
        if kind == 1 and flags & 2 and base <= addr < base + size:
            return struct.unpack("<I", data[off + addr - base :][:4])[0]
    return 0


asm = subprocess.run([objdump, "-d", "-C", "-j", ".iram0.text", elf], capture_output=True, text=True, check=True).stdout
body = re.search(r"^[0-9a-f]+ <" + re.escape(HOOK) + r">:\n(.*?)(?=^[0-9a-f]+ <|\Z)", asm, re.S | re.M)
if not body:
    sys.exit(f"MAL  no encontre {HOOK}; revisar esta comprobacion")
targets = [int(a, 16) for a in re.findall(r"\bcall\d+\s+(?:0x)?([0-9a-f]{8})", body[1])]
targets += [word(int(a, 16)) for a in re.findall(r"\bl32r\s+a\d+, ([0-9a-f]{8})", body[1])]
bad = [hex(t) for t in targets if 0x42000000 <= t < 0x44000000]
if bad:
    sys.exit(f"MAL  la interrupcion del USB llama codigo en flash: {bad}")
print("ok   la interrupcion del USB no llama codigo en flash")
