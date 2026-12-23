// Lienzo RGB565 de 320x240 con bordes suavizados. Sin dependencias: se compila
// igual para el ESP32 y para WebAssembly (simulador de la pagina).
#pragma once
#include <stdint.h>
#include "fuentes.h"

namespace monito {

constexpr int W = 320;
constexpr int H = 240;

struct Color {
  float r, g, b;  // 0..255
};
constexpr Color hex(uint32_t c) {
  return {float((c >> 16) & 255), float((c >> 8) & 255), float(c & 255)};
}
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline Color mix(Color a, Color b, float t) {
  return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)};
}
inline uint16_t rgb565(Color c) {
  int r = int(c.r + 0.5f), g = int(c.g + 0.5f), b = int(c.b + 0.5f);
  return uint16_t((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}
template <class T>
inline T minv(T a, T b) { return a < b ? a : b; }
template <class T>
inline T maxv(T a, T b) { return a > b ? a : b; }
template <class T>
inline T clampv(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float absf(float v) { return v < 0 ? -v : v; }
inline float root(float v) { return v > 0 ? __builtin_sqrtf(v) : 0; }
float sine(float turns);  // seno aproximado; el angulo va en vueltas (0..1)

struct Rect {
  int x0 = W, y0 = H, x1 = 0, y1 = 0;  // x1,y1 exclusivos
  bool empty() const { return x0 >= x1 || y0 >= y1; }
  void add(int ax0, int ay0, int ax1, int ay1) {
    x0 = minv(x0, maxv(ax0, 0));
    y0 = minv(y0, maxv(ay0, 0));
    x1 = maxv(x1, minv(ax1, W));
    y1 = maxv(y1, minv(ay1, H));
  }
  void add(const Rect& r) {
    if (!r.empty()) add(r.x0, r.y0, r.x1, r.y1);
  }
};

struct Span {
  float top, bottom;
};

class Lienzo {
 public:
  uint16_t* px = nullptr;
  Rect touched;  // zona dibujada desde el ultimo reinicio

  void fill(const Rect& r, Color c);

  // Rellena una figura descrita por columnas: f(x) da su tramo vertical.
  // Toma 4 muestras por columna y cubre los extremos con fracciones de pixel.
  template <class F>
  void columns(float left, float right, Color color, float alpha, F f) {
    const int x0 = clampv(int(left) - 1, 0, W), x1 = clampv(int(right) + 2, 0, W);
    const int a = int(clampv(alpha, 0.0f, 1.0f) * 256);
    if (a == 0) return;
    const uint16_t c = rgb565(color);
    for (int x = x0; x < x1; x++) {
      Span s[4];
      int n = 0;
      float lo = H, hi = 0;
      for (int k = 0; k < 4; k++) {
        const float sx = x + 0.125f + 0.25f * k;
        if (sx < left || sx > right) continue;
        Span v = f(sx);
        v.top = maxv(v.top, 0.0f);
        v.bottom = minv(v.bottom, float(H));
        if (v.bottom <= v.top) continue;
        lo = minv(lo, v.top);
        hi = maxv(hi, v.bottom);
        s[n++] = v;
      }
      if (n) column(x, lo, hi, s, n, c, a);
    }
  }

  void ellipse(float cx, float cy, float rx, float ry, Color c, float alpha = 1);
  void roundRect(float x, float y, float w, float h, float r, Color c, float alpha = 1);
  void triangle(float x0, float y0, float x1, float y1, float x2, float y2, Color c);

  static int textWidth(const Font& f, const char* s);
  // x: borde izquierdo; y: linea base. Devuelve la x final.
  int text(const Font& f, int x, int y, const char* s, Color c, float alpha = 1);

 private:
  void column(int x, float lo, float hi, const Span* s, int n, uint16_t c, int alpha);
};

}  // namespace monito
