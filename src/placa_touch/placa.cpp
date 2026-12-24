// Waveshare ESP32-S3-Touch-AMOLED-1.75 (SKU 31261): pantalla redonda de 466x466, touch y bocina.
// Pines y parametros del repositorio oficial, waveshareteam/ESP32-S3-Touch-AMOLED-1.75:
// docs/HARDWARE_REFERENCE.md, examples/arduino y board_devices.yaml de waveshare_boards 0.4.1.
#include "../comun/placa.h"

#include <Arduino_GFX_Library.h>

#include "audio.h"
#include "i2c.h"

namespace placa {
constexpr int PIN_LCD_CS = 12, PIN_LCD_SCLK = 38, PIN_LCD_D0 = 4, PIN_LCD_D1 = 5, PIN_LCD_D2 = 6, PIN_LCD_D3 = 7;
constexpr int PIN_LCD_RESET = 39, LCD_SPEED = 40000000;
constexpr int PIN_SDA = 15, PIN_SCL = 14, PIN_TOUCH_RESET = 40;
constexpr uint8_t TOUCH = 0x5A, MOTION = 0x6B, POWER = 0x34;
using monito::PH;
using monito::PW;

static Arduino_ESP32QSPI bus{PIN_LCD_CS, PIN_LCD_SCLK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3};
static Arduino_CO5300 lcd{&bus, PIN_LCD_RESET, 0 /* sin girar */, false /* IPS */, PW, PH, 6, 0, 0, 0};
static bool lcdOk = false, motionOk = false, powerOk = false, touchOk = false;

// AMOLED: no hay luz de fondo, el brillo es una orden a la pantalla. Se topa en 80%, como
// en los demos, para gastar menos los colores.
void light(int level) {
  if (lcdOk) lcd.setBrightness(level * 4 / 5);
}

static bool beginMotion() {
  uint8_t id = 0;
  if (!i2c::get(MOTION, 0x00, &id, 1) || id != 0x05) return false;
  i2c::put(MOTION, 0x60, 0xB0);  // reinicio
  delay(50);
  return i2c::put(MOTION, 0x02, 0x40) &&  // lectura corrida, byte bajo primero
         i2c::put(MOTION, 0x03, 0x24) &&  // +-8 g, 500 Hz
         i2c::put(MOTION, 0x06, 0x05) &&  // filtro pasabajas de unos 26 Hz
         i2c::put(MOTION, 0x08, 0x01);    // solo acelerometro
}

static bool beginPower() {
  uint8_t id = 0;
  if (!i2c::get(POWER, 0x03, &id, 1)) return false;
  // Medir el voltaje de la pila y no buscar su termometro (la placa no trae). Los voltajes
  // de alimentacion no se tocan.
  return i2c::change(POWER, 0x30, 0x03, 0x01);
}

void begin() {
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  Wire.setTimeOut(10);
  pinMode(PIN_TOUCH_RESET, OUTPUT);
  digitalWrite(PIN_TOUCH_RESET, LOW);
  delay(10);
  digitalWrite(PIN_TOUCH_RESET, HIGH);

  lcdOk = lcd.begin(LCD_SPEED);
  // Franjas de prueba al encender: rojo, verde, azul y blanco, de izquierda a derecha
  const uint16_t bars[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
  for (int i = 0; i < 4; i++) lcd.fillRect(i * 116, 0, i < 3 ? 116 : 118, PH, bars[i]);
  light(255);

  motionOk = beginMotion();
  powerOk = beginPower();
  Wire.beginTransmission(TOUCH);
  touchOk = Wire.endTransmission() == 0;
  const bool audioOk = audio::begin();
  Serial.printf("Pantalla iniciada: %d, touch: %d, bocina: %d, sensor de movimiento: %d, pila: %d\n", lcdOk, touchOk,
                audioOk, motionOk, powerOk);
  delay(1200);
}

void fail(const char* message) {
  lcd.setCursor(130, 220);
  lcd.println(message);
}

void show(const uint16_t* image, const monito::Rect& r, bool flipped) {
  // Esta pantalla solo acepta zonas que empiezan en par y miden par
  const int x0 = r.x0 & ~1, y0 = r.y0 & ~1, x1 = (r.x1 + 1) & ~1, y1 = (r.y1 + 1) & ~1, w = x1 - x0;
  static uint16_t line[PW];
  lcd.startWrite();
  if (flipped) {
    lcd.writeAddrWindow(PW - x1, PH - y1, w, y1 - y0);
    for (int y = y1 - 1; y >= y0; y--) {
      const uint16_t* p = image + y * PW + x1;
      for (int i = 0; i < w; i++) line[i] = *--p;
      lcd.writePixels(line, w);
    }
  } else {
    lcd.writeAddrWindow(x0, y0, w, y1 - y0);
    for (int y = y0; y < y1; y++) lcd.writePixels(const_cast<uint16_t*>(image) + y * PW + x0, w);
  }
  lcd.endWrite();
}

int millivolts() {
  uint8_t status = 0, d[2];
  if (!powerOk || !i2c::get(POWER, 0x00, &status, 1) || !(status & 8) || !i2c::get(POWER, 0x34, d, 2)) return 0;
  return (d[0] & 0x1F) << 8 | d[1];
}

bool gravity(float& x, float& y, float& z) {
  static int failures = 0;
  uint8_t d[6];
  if (!motionOk) return false;
  if (!i2c::get(MOTION, 0x35, d, 6)) {
    if (++failures >= 20) motionOk = false;  // no frenar la animacion si el sensor muere
    return false;
  }
  failures = 0;
  // Segun 04_Immersive_block, donde los bloques caen hacia abajo: a la derecha es -Y y hacia
  // abajo es +X. De ahi sale que +Z del sensor apunta a quien mira. Falta verlo en la placa.
  constexpr float G = 8.0f / 32768;
  const float ax = int16_t(d[1] << 8 | d[0]) * G, ay = int16_t(d[3] << 8 | d[2]) * G, az = int16_t(d[5] << 8 | d[4]) * G;
  x = -ay, y = ax, z = -az;
  return ax != 0 || ay != 0 || az != 0;  // todo en cero: todavia no hay datos
}

// CST9217: se pide 0xD000, contesta 15 bytes y se le confirma con 0xAB
static bool readTouch(int& x, int& y) {
  uint8_t d[15];
  Wire.beginTransmission(TOUCH);
  Wire.write(0xD0), Wire.write(0x00);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TOUCH, uint8_t(sizeof d)) != sizeof d) return false;
  for (uint8_t& b : d) b = Wire.read();
  Wire.beginTransmission(TOUCH);
  Wire.write(0xD0), Wire.write(0x00), Wire.write(0xAB);
  Wire.endTransmission();
  const int fingers = d[5] & 0x7F;
  if (d[6] != 0xAB || fingers < 1 || fingers > 2 || (d[0] & 0x0F) != 6) return false;
  // Viene al reves en los dos sentidos respecto a la pantalla
  x = PW - 1 - (d[1] << 4 | d[3] >> 4);
  y = PH - 1 - (d[2] << 4 | (d[3] & 0x0F));
  return x >= 0 && y >= 0;
}

bool finger(bool& down, int& x, int& y) {
  static int lastX = 0, lastY = 0;
  static bool touching = false;
  static uint32_t seen = 0;
  if (!touchOk) return false;
  if (readTouch(lastX, lastY)) touching = true, seen = millis();
  else if (millis() - seen > 60) touching = false;  // una lectura perdida no es soltar el dedo
  down = touching, x = lastX, y = lastY;
  return true;
}

void sound(monito::Sound s, int volume) { audio::play(s, volume); }
}  // namespace placa
