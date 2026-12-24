// Sensor de movimiento QMI8658 de la placa (I2C: SDA 48, SCL 47, direccion 0x6B, segun el
// demo oficial). Solo se usa el acelerometro.
#pragma once

namespace sensor {
bool begin();
// Direccion de la gravedad vista desde la pantalla, en g: x derecha, y abajo, z hacia
// quien la mira. Devuelve false si no hay lectura.
bool read(float& x, float& y, float& z);
}  // namespace sensor
