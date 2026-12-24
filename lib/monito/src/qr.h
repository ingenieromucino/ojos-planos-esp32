// Codigo QR version 3, correccion L, modo byte: 29x29 modulos y hasta 53 bytes. Alcanza para
// la direccion del control por celular.
#pragma once
#include <stdint.h>

namespace monito {
constexpr int QR_SIZE = 29, QR_BYTES = 53;
bool makeQr(const char* text, bool out[QR_SIZE][QR_SIZE]);  // out[fila][columna]
}  // namespace monito
