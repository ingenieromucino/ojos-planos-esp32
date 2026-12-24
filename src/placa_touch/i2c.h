// Lectura y escritura de registros en el bus I2C que comparten todos los chips de la placa
#pragma once
#include <Wire.h>

namespace i2c {
inline bool put(uint8_t address, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}
inline bool get(uint8_t address, uint8_t reg, uint8_t* data, uint8_t count) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, count) != count) return false;
  for (int i = 0; i < count; i++) data[i] = Wire.read();
  return true;
}
// Cambia solo los bits de "mask"
inline bool change(uint8_t address, uint8_t reg, uint8_t mask, uint8_t value) {
  uint8_t now = 0;
  return get(address, reg, &now, 1) && put(address, reg, (now & ~mask) | value);
}
}  // namespace i2c
