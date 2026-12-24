#include "sensor.h"

#include <Arduino.h>
#include <Wire.h>

namespace sensor {

constexpr int PIN_SDA = 48, PIN_SCL = 47;
constexpr uint8_t ADDRESS = 0x6B;
static int failures = 0;
static bool ready = false;

static bool put(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static bool get(uint8_t reg, uint8_t* data, uint8_t count) {
  Wire.beginTransmission(ADDRESS);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(ADDRESS, count) != count) return false;
  for (int i = 0; i < count; i++) data[i] = Wire.read();
  return true;
}

bool begin() {
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  Wire.setTimeOut(10);
  uint8_t id = 0;
  if (!get(0x00, &id, 1) || id != 0x05) return false;
  put(0x60, 0xB0);  // reinicio
  delay(50);
  ready = put(0x02, 0x40) &&  // CTRL1: lectura corrida, byte bajo primero
          put(0x03, 0x24) &&  // CTRL2: +-8 g, 500 Hz
          put(0x06, 0x05) &&  // CTRL5: filtro pasabajas de unos 26 Hz
          put(0x08, 0x01);    // CTRL7: solo acelerometro
  return ready;
}

bool read(float& x, float& y, float& z) {
  if (!ready) return false;
  uint8_t d[6];
  if (!get(0x35, d, 6)) {
    if (++failures >= 20) ready = false;  // no frenar la animacion si el sensor muere
    return false;
  }
  failures = 0;
  // Los ejes impresos junto al chip, con el USB a la derecha: +X apunta a la izquierda
  // de la pantalla, +Y hacia arriba y +Z hacia atras. En reposo el sensor marca +1 g en
  // el eje que apunta hacia arriba, o sea lo contrario de la gravedad: por eso los signos
  // se cancelan y la lectura ya queda como (derecha, abajo, hacia quien mira).
  constexpr float G = 8.0f / 32768;
  x = int16_t(d[1] << 8 | d[0]) * G;
  y = int16_t(d[3] << 8 | d[2]) * G;
  z = int16_t(d[5] << 8 | d[4]) * G;
  return x != 0 || y != 0 || z != 0;  // todo en cero: todavia no hay datos
}

}  // namespace sensor
