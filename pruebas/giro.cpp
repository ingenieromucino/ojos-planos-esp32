// El cuarto de vuelta de la placa redonda: imagen, touch y gravedad deben girar igual.
#include "../src/placa_touch/giro.h"

#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace giro;
#define PIDE(x) do { if (!(x)) { printf("MAL  giro, linea %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main() {
  std::vector<uint16_t> image(PW * PH), panel(PW * PH);
  for (auto& p : image) p = uint16_t(1 + rand() % 65535);
  for (int n = 0; n < 400; n++) {
    monito::Rect r{0, 0, PW, PH};
    if (n > 1) r.x0 = rand() % PW, r.y0 = rand() % PH, r.x1 = r.x0 + 1 + rand() % (PW - r.x0), r.y1 = r.y0 + 1 + rand() % (PH - r.y0);
    const bool flipped = n & 1;
    int ax = 0, ay = 0, aw = 0, ah = 0, sent = 0;
    panel.assign(PW * PH, 0);
    send(image.data(), r, flipped, [&](int x, int y, int w, int h) {
      PIDE(!(x & 1) && !(y & 1) && !(w & 1) && !(h & 1) && x >= 0 && y >= 0 && x + w <= PW && y + h <= PH);
      ax = x, ay = y, aw = w, ah = h;
    }, [&](const uint16_t* d, int count) {
      for (int i = 0; i < count; i++, sent++) panel[(ay + sent / aw) * PW + ax + sent % aw] = d[i];
    });
    PIDE(sent == aw * ah);
    // Tocar un pixel de la pantalla debe caer en el mismo pixel del dibujo
    for (int py = 0; py < PH; py++)
      for (int px = 0; px < PW; px++) {
        int x = px, y = py;
        point(x, y);
        if (flipped) x = PW - 1 - x, y = PH - 1 - y;  // esto lo hace App::touch
        const uint16_t got = panel[py * PW + px];
        if (got) PIDE(got == image[y * PW + x]);
        else PIDE(!(x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1));
      }
  }
  // Con el conector (a la izquierda de la pantalla) hacia el piso, abajo es abajo
  float x = -1, y = 0;
  vector(x, y);
  PIDE(x == 0 && y == 1);
  int tx = 0, ty = PH / 2;
  point(tx, ty);
  PIDE(ty == PH - 1);
  puts("ok   placa redonda: imagen, touch y gravedad giran igual, con el conector abajo");
}
