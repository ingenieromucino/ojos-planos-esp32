#pragma once
#include <stdint.h>
namespace monito {
struct Glyph {
  uint16_t code;
  uint32_t offset;
  uint8_t w, h;
  int8_t x, y;  // y relativa a la linea base
  uint8_t advance;
};
struct Font {
  const uint8_t* data;
  const Glyph* glyphs;
  uint16_t count;
};
extern const Font kFontHora, kFontTemp, kFontTexto, kFontChica;
}  // namespace monito
