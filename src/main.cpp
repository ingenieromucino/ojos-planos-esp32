#include <Arduino.h>
#include <monito.h>

#include "board.h"
#include "red.h"

static Display lcd;
static monito::App app;
static uint16_t* framebuffer = nullptr;

// Luz de la pantalla: de dia, encendida directo como en el demo; el PWM solo se
// usa para atenuarla de noche.
constexpr int BL_CHANNEL = 0;
static void setLight(int level) {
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

void setup() {
  setLight(255);  // lo primero: si hay luz, el programa arranco
  Serial.setTxBufferSize(2048);
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);  // sin computadora conectada no hay que esperar
  Serial.printf("Monito %s, motivo de reinicio %d, PSRAM %u\n", FW_VERSION, int(esp_reset_reason()), ESP.getPsramSize());

  pinMode(PIN_BOOT, INPUT_PULLUP);
  pinMode(PIN_SD_CS, OUTPUT);  // microSD fuera del bus compartido
  digitalWrite(PIN_SD_CS, HIGH);

  const bool lcdOk = lcd.init();
  lcd.setRotation(1);
  // Franjas de prueba al encender: rojo, verde, azul y blanco, de izquierda a derecha
  const int bars[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE};
  for (int i = 0; i < 4; i++) lcd.fillRect(i * 80, 0, 80, 240, bars[i]);
  Serial.printf("Pantalla iniciada: %d\n", lcdOk);
  delay(1200);

  const size_t bytes = monito::W * monito::H * sizeof(uint16_t);
  framebuffer = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM));
  if (!framebuffer) framebuffer = static_cast<uint16_t*>(malloc(bytes));
  if (!framebuffer) {
    lcd.drawString("Error: sin memoria PSRAM", 10, 10, &fonts::Font2);
  } else {
    app.begin(framebuffer, esp_random());
  }
  red::begin();
}

void loop() {
  static uint32_t nextData = 0;
  static int light = 255;
  const uint32_t start = millis();
  if (!framebuffer) return delay(1000);

  if (int32_t(start - nextData) >= 0) {
    nextData = start + 200;
    app.setClock(red::clock());
    app.setWeather(red::weather());
    app.setWifi(red::wifi());
  }
  app.button(digitalRead(PIN_BOOT) == LOW, start);

  // Se dibuja en memoria y se manda solo la zona que cambio: asi no parpadea
  const monito::Rect r = app.frame(start);
  if (!r.empty()) {
    lcd.setClipRect(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
    lcd.pushImage(0, 0, monito::W, monito::H, reinterpret_cast<const lgfx::rgb565_t*>(framebuffer));
  }

  const int goal = app.brightness();
  if (light != goal) {
    light += light < goal ? min(4, goal - light) : -min(4, light - goal);
    setLight(light);
  }

  // Señal de vida para Logs & Console en la pagina
  static uint32_t frames = 0, report = 0;
  frames++;
  if (start - report >= 5000) {
    Serial.printf("Vivo: %u cuadros en %u ms, luz %d, memoria %u\n", frames, start - report, light, ESP.getFreeHeap());
    frames = 0;
    report = start;
  }

  const uint32_t spent = millis() - start;
  delay(spent < 15 ? 16 - spent : 1);
}
