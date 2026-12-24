#include "qr.h"

namespace monito {

static uint8_t multiply(uint8_t a, uint8_t b) {  // en GF(256), polinomio 0x11D
  int r = 0;
  for (int i = 7; i >= 0; i--) {
    r = (r << 1) ^ ((r >> 7) * 0x11D);
    r ^= ((b >> i) & 1) * a;
  }
  return uint8_t(r);
}

bool makeQr(const char* text, bool out[QR_SIZE][QR_SIZE]) {
  constexpr int N = QR_SIZE, DATA = 55, ECC = 15;
  int len = 0;
  while (text[len]) len++;
  if (!len || len > QR_BYTES) return false;

  // Datos: modo byte (0100), largo de 8 bits, texto, cierre y relleno
  uint8_t code[DATA + ECC] = {};
  int bit = 0;
  auto put = [&](int value, int bits) {
    for (int i = bits - 1; i >= 0; i--, bit++) code[bit >> 3] |= ((value >> i) & 1) << (7 - (bit & 7));
  };
  put(4, 4);
  put(len, 8);
  for (int i = 0; i < len; i++) put(uint8_t(text[i]), 8);
  put(0, 4);
  for (int i = bit / 8, k = 0; i < DATA; i++, k++) code[i] = k & 1 ? 0x11 : 0xEC;

  // Correccion de errores Reed-Solomon
  uint8_t gen[ECC] = {}, root = 1;
  gen[ECC - 1] = 1;
  for (int i = 0; i < ECC; i++) {
    for (int j = 0; j < ECC; j++) gen[j] = multiply(gen[j], root) ^ (j + 1 < ECC ? gen[j + 1] : 0);
    root = multiply(root, 2);
  }
  uint8_t* rest = code + DATA;
  for (int i = 0; i < DATA; i++) {
    const uint8_t f = code[i] ^ rest[0];
    for (int j = 0; j < ECC; j++) rest[j] = (j + 1 < ECC ? rest[j + 1] : 0) ^ multiply(gen[j], f);
  }

  // Figuras fijas
  bool fixed[N][N] = {};
  auto set = [&](int row, int col, bool dark) {
    if (row < 0 || col < 0 || row >= N || col >= N) return;
    out[row][col] = dark;
    fixed[row][col] = true;
  };
  auto far = [](int a, int b) { a = a < 0 ? -a : a, b = b < 0 ? -b : b; return a > b ? a : b; };
  for (int i = 0; i < N; i++) set(6, i, i % 2 == 0), set(i, 6, i % 2 == 0);
  const int corner[3][2] = {{3, 3}, {3, N - 4}, {N - 4, 3}};
  for (auto& c : corner)
    for (int y = -4; y <= 4; y++)
      for (int x = -4; x <= 4; x++) set(c[0] + y, c[1] + x, far(x, y) != 2 && far(x, y) != 4);
  for (int y = -2; y <= 2; y++)
    for (int x = -2; x <= 2; x++) set(22 + y, 22 + x, far(x, y) != 1);

  // Formato: correccion L (01) y mascara 0
  int rem = 8;
  for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
  const int format = (8 << 10 | rem) ^ 0x5412;
  auto f = [&](int i) { return bool((format >> i) & 1); };
  for (int i = 0; i <= 5; i++) set(i, 8, f(i));
  set(7, 8, f(6)), set(8, 8, f(7)), set(8, 7, f(8));
  for (int i = 9; i < 15; i++) set(8, 14 - i, f(i));
  for (int i = 0; i < 8; i++) set(8, N - 1 - i, f(i));
  for (int i = 8; i < 15; i++) set(N - 15 + i, 8, f(i));
  set(N - 8, 8, true);

  // Datos en zigzag, con la mascara 0
  int k = 0;
  for (int right = N - 1; right >= 1; right -= 2) {
    if (right == 6) right = 5;
    for (int v = 0; v < N; v++)
      for (int j = 0; j < 2; j++) {
        const int col = right - j, row = ((right + 1) & 2) == 0 ? N - 1 - v : v;
        if (fixed[row][col]) continue;
        const bool dark = k < (DATA + ECC) * 8 && (code[k >> 3] >> (7 - (k & 7)) & 1);
        k++;
        out[row][col] = dark ^ ((row + col) % 2 == 0);
      }
  }
  return true;
}

}  // namespace monito
