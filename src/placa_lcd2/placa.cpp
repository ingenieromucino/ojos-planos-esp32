// Waveshare ESP32-S3-LCD-2: pantalla de 320x240, sin touch ni bocina
#include "../comun/placa.h"

#include "bateria.h"
#include "board.h"
#include "sensor.h"

namespace placa {
static Display lcd;

// Luz de la pantalla: de dia, encendida directo como en el demo; el PWM solo se
// usa para atenuarla de noche.
constexpr int BL_CHANNEL = 0;
void light(int level) {
  static bool pwm = false;
  if (level >= 255) {
    if (pwm) ledcDetachPin(PIN_LCD_BL);
    pwm = false;
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);
    return;
  }
  if (!pwm) {
    ledcSetup(BL_CHANNEL, 10000, 8);
    ledcWrite(BL_CHANNEL, level);
    ledcAttachPin(PIN_LCD_BL, BL_CHANNEL);
    pwm = true;
  }
  ledcWrite(BL_CHANNEL, level);
}

void begin() {
  pinMode(PIN_SD_CS, OUTPUT);  // microSD fuera del bus compartido
  digitalWrite(PIN_SD_CS, HIGH);

  const bool lcdOk = lcd.gfx().begin();
  // Franjas de prueba al encender: rojo, verde, azul y blanco, de izquierda a derecha
  const uint16_t bars[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
  for (int i = 0; i < 4; i++) lcd.gfx().fillRect(i * 80, 0, 80, 240, bars[i]);
  Serial.printf("Pantalla iniciada: %d, sensor de movimiento: %d\n", lcdOk, sensor::begin());
  delay(1200);
  bateria::begin();
}

void fail(const char* message) {
  lcd.gfx().setCursor(10, 10);
  lcd.gfx().println(message);
}

void show(const uint16_t* image, const monito::Rect& r, bool flipped) {
  if (flipped) lcd.pushFlipped(image, monito::PW, monito::PH, r.x0, r.y0, r.x1, r.y1);
  else lcd.push(image, monito::PW, r.x0, r.y0, r.x1, r.y1);
}

int millivolts() { return bateria::millivolts(); }
bool gravity(float& x, float& y, float& z) { return sensor::read(x, y, z); }
bool finger(bool&, int&, int&) { return false; }
void sound(monito::Sound, int) {}
}  // namespace placa
