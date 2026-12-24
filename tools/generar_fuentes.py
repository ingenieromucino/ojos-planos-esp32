"""Convierte Fredoka (licencia OFL) en mapas de 4 bits para la pantalla.
Uso: pip install pillow fonttools brotli && python3 tools/generar_fuentes.py
Solo hace falta si cambias tamanos o letras; el resultado ya esta en el repo."""
import io
import pathlib

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

root = pathlib.Path(__file__).resolve().parent.parent
ASCII = "".join(map(chr, range(32, 127)))
FONTS = [
    ("kFontHora", 600, 112, "0123456789:-"),
    ("kFontTemp", 600, 50, "0123456789-°"),
    ("kFontTexto", 500, 22, ASCII + "áéíóúñüÁÉÍÓÚÑ°·¡¿"),
    ("kFontChica", 500, 17, ASCII + "áéíóúñüÁÉÍÓÚÑ°·¡¿"),
]


def load(weight, size):
    f = TTFont(root / f"web/fuentes/fredoka-latin-{weight}-normal.woff2")
    f.flavor = None
    b = io.BytesIO()
    f.save(b)
    b.seek(0)
    return ImageFont.truetype(b, size)


def generate(path, scale, guard):
    out = ["// Generado por tools/generar_fuentes.py a partir de Fredoka (SIL OFL 1.1). No editar.",
           '#include "fuentes.h"', guard, "namespace monito {"]
    for name, weight, size, chars in FONTS:
        font = load(weight, size * scale)
        asc, desc = font.getmetrics()
        data, glyphs = [], []
        for ch in sorted(set(chars)):
            adv = round(font.getlength(ch))
            x0, y0, x1, y1 = font.getbbox(ch)
            w, h = max(0, x1 - x0), max(0, y1 - y0)
            off = len(data)
            if w and h:
                im = Image.new("L", (w, h))
                ImageDraw.Draw(im).text((-x0, -y0), ch, font=font, fill=255)
                px = [round(p / 17) for p in im.tobytes()]
                for r in range(h):
                    row = px[r * w : (r + 1) * w] + [0] * (w % 2)
                    data += [row[i] << 4 | row[i + 1] for i in range(0, len(row), 2)]
            assert max(w, h, adv) < 256 and -128 <= x0 < 128 and -128 <= y0 - asc < 128, "no cabe en Glyph"
            glyphs.append(f"{{{ord(ch)},{off},{w},{h},{x0},{y0 - asc},{adv}}}")
        out.append(f"static const uint8_t {name}Data[] = {{")
        out += [",".join(map(str, data[i : i + 32])) + "," for i in range(0, len(data), 32)]
        out.append("};")
        out.append(f"static const Glyph {name}Glyphs[] = {{" + ",\n".join(glyphs) + "};")
        out.append(f"const Font {name} = {{{name}Data, {name}Glyphs, {len(glyphs)}}};")
        print(path, name, len(data), "bytes")
    out += ["}  // namespace monito", "#endif"]
    (root / "lib/monito/src" / path).write_text("\n".join(out) + "\n")


generate("fuentes.cpp", 1, "#ifndef MONITO_REDONDO")
generate("fuentes_redonda.cpp", 1.25, "#ifdef MONITO_REDONDO")  # la misma SCALE de lienzo.h
