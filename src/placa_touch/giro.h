// La pantalla redonda viene con el conector USB a la izquierda. Momo se dibuja girado un cuarto
// de vuelta para que, parado, el conector quede abajo. Sin dependencias, para probarlo sin placa.
#pragma once
#include <monito.h>

namespace giro {
using monito::PH;
using monito::PW;
static_assert(PW == PH, "el cuarto de vuelta necesita una pantalla cuadrada");
constexpr int STRIP = 16;  // renglones por franja

// De la pantalla fisica al dibujo
inline void point(int& x, int& y) {
  const int px = x;
  x = y, y = PW - 1 - px;
}
inline void vector(float& x, float& y) {
  const float px = x;
  x = y, y = -px;
}

// Entrega la zona ya girada: area(x, y, ancho, alto) y luego pixels(datos, cuantos) por franjas.
// Cada franja lee pocos pixeles seguidos de cada renglon: leer por columnas seria muy lento en PSRAM.
template <class Area, class Pixels>
void send(const uint16_t* image, const monito::Rect& r, bool flipped, Area area, Pixels pixels) {
  static uint16_t strip[STRIP * PW];
  // Esta pantalla solo acepta zonas que empiezan en par y miden par
  const int x0 = r.x0 & ~1, y0 = r.y0 & ~1, x1 = (r.x1 + 1) & ~1, y1 = (r.y1 + 1) & ~1;
  const int wide = y1 - y0, tall = x1 - x0;  // en la pantalla fisica
  area(flipped ? y0 : PW - y1, flipped ? PW - x1 : x0, wide, tall);
  for (int done = 0; done < tall; done += STRIP) {
    const int rows = tall - done < STRIP ? tall - done : STRIP;
    for (int i = 0; i < wide; i++) {
      const uint16_t* p = image + (flipped ? y0 + i : y1 - 1 - i) * PW;
      if (flipped) {
        p += x1 - 1 - done;
        for (int k = 0; k < rows; k++) strip[k * wide + i] = *p--;
      } else {
        p += x0 + done;
        for (int k = 0; k < rows; k++) strip[k * wide + i] = *p++;
      }
    }
    pixels(strip, rows * wide);
  }
}
}  // namespace giro
