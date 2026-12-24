#include "lienzo.h"

namespace monito {

// a: 0..256
static inline uint16_t blend(uint16_t bg, uint16_t fg, int a) {
  const uint32_t q = uint32_t(a + 4) >> 3;  // 0..32
  uint32_t b = (bg | uint32_t(bg) << 16) & 0x07E0F81F;
  uint32_t f = (fg | uint32_t(fg) << 16) & 0x07E0F81F;
  uint32_t r = ((b * (32 - q) + f * q) >> 5) & 0x07E0F81F;
  return uint16_t(r | r >> 16);
}

float sine(float t) {
  t -= int(t);
  if (t < 0) t += 1;
  const bool neg = t >= 0.5f;
  if (neg) t -= 0.5f;
  const float p = t * (0.5f - t);
  const float v = 16 * p / (1.25f - 4 * p);  // aproximacion de Bhaskara
  return neg ? -v : v;
}

void Lienzo::fill(const Rect& r, Color c) {
  const uint16_t v = rgb565(c);
  for (int y = r.y0; y < r.y1; y++) {
    uint16_t* p = px + y * PW;
    for (int x = r.x0; x < r.x1; x++) p[x] = v;
  }
  touched.add(r);
}

void Lienzo::column(int x, float lo, float hi, const Span* s, int n, uint16_t c, int alpha) {
  const int y0 = int(lo), y1 = minv(int(hi) + 1, PH);
  // Tramo donde las 4 muestras cubren el pixel completo
  float solidLo = lo, solidHi = hi;
  for (int i = 0; i < n; i++) {
    solidLo = maxv(solidLo, s[i].top);
    solidHi = minv(solidHi, s[i].bottom);
  }
  const int full0 = int(solidLo) + 1, full1 = int(solidHi);
  uint16_t* p = px + y0 * PW + x;
  for (int y = y0; y < y1; y++, p += PW) {
    int a;
    if (n == 4 && y >= full0 && y < full1) {
      a = 256;
    } else {
      float cov = 0;
      for (int i = 0; i < n; i++) {
        const float d = minv(s[i].bottom, y + 1.0f) - maxv(s[i].top, float(y));
        if (d > 0) cov += d;
      }
      a = int(cov * 64);
    }
    a = a * alpha >> 8;
    if (a >= 252) *p = c;
    else if (a > 3) *p = blend(*p, c, a);
  }
  touched.add(x, y0, x + 1, y1);
}

void Lienzo::ellipse(float cx, float cy, float rx, float ry, Color c, float alpha) {
  if (rx < 0.3f || ry < 0.3f) return;
  columns(cx - rx, cx + rx, c, alpha, [&](float x) {
    const float u = (x - cx) / rx, h = ry * root(1 - u * u);
    return Span{cy - h, cy + h};
  });
}

void Lienzo::roundRect(float x, float y, float w, float h, float r, Color c, float alpha) {
  columns(x, x + w, c, alpha, [&](float sx) {
    const float d = maxv(maxv(x + r - sx, sx - (x + w - r)), 0.0f);
    const float cut = r - root(r * r - d * d);
    return Span{y + cut, y + h - cut};
  });
}

void Lienzo::triangle(float x0, float y0, float x1, float y1, float x2, float y2, Color c) {
  const float ex[3][4] = {{x0, y0, x1, y1}, {x1, y1, x2, y2}, {x2, y2, x0, y0}};
  columns(minv(x0, minv(x1, x2)), maxv(x0, maxv(x1, x2)), c, 1, [&](float x) {
    Span s{BOTTOM, TOP};
    for (const auto& e : ex) {
      if ((x < e[0]) == (x < e[2])) continue;
      const float y = e[1] + (e[3] - e[1]) * (x - e[0]) / (e[2] - e[0]);
      s.top = minv(s.top, y);
      s.bottom = maxv(s.bottom, y);
    }
    return s;
  });
}

static const Glyph* next(const Font& f, const char*& s) {
  uint32_t code = uint8_t(*s++);
  if (code >= 0xC0 && *s) code = (code & 0x1F) << 6 | (uint8_t(*s++) & 0x3F);
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  return nullptr;
}

int Lienzo::textWidth(const Font& f, const char* s) {
  int w = 0;
  while (*s)
    if (const Glyph* g = next(f, s)) w += g->advance;
  return int(w / SCALE + 0.99f);
}

int Lienzo::text(const Font& f, int x, int y, const char* s, Color color, float alpha) {
  const uint16_t c = rgb565(color);
  const int a = int(clampv(alpha, 0.0f, 1.0f) * 256);
  const int start = x;
  x = int(x * SCALE + OX), y = int(y * SCALE + OY);
  const int from = x;
  while (*s) {
    const Glyph* g = next(f, s);
    if (!g) continue;
    const int stride = (g->w + 1) / 2, gx = x + g->x, gy = y + g->y;
    for (int r = maxv(0, -gy); r < g->h && gy + r < PH; r++) {
      const uint8_t* d = f.data + g->offset + r * stride;
      uint16_t* p = px + (gy + r) * PW;
      for (int k = maxv(0, -gx); k < g->w && gx + k < PW; k++) {
        const int v = k & 1 ? d[k / 2] & 15 : d[k / 2] >> 4;
        if (v) p[gx + k] = blend(p[gx + k], c, (v * 273 >> 4) * a >> 8);
      }
    }
    if (g->w) touched.add(gx, gy, gx + g->w, gy + g->h);
    x += g->advance;
  }
  return start + int((x - from) / SCALE + 0.99f);
}

}  // namespace monito
