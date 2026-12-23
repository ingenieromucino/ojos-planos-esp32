#include <Arduino.h>
#include <monito.h>

#include "board.h"
#include "red.h"

static Display lcd;
static monito::App app;
static uint16_t* framebuffer = nullptr;

void setup() {
  Serial.setTxBufferSize(2048);
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);  // sin computadora conectada no hay que esperar
  Serial.println("Monito " FW_VERSION);

  pinMode(PIN_BOOT, INPUT_PULLUP);
  pinMode(PIN_SD_CS, OUTPUT);  // microSD fuera del bus compartido
  digitalWrite(PIN_SD_CS, HIGH);

  lcd.init();
  lcd.setBrightness(0);
  lcd.setRotation(1);
  lcd.fillScreen(TFT_BLACK);

  const size_t bytes = monito::W * monito::H * sizeof(uint16_t);
  framebuffer = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM));
  if (!framebuffer) framebuffer = static_cast<uint16_t*>(malloc(bytes));
  if (!framebuffer) {
    lcd.setBrightness(200);
    lcd.drawString("Error: sin memoria PSRAM", 10, 10, &fonts::Font2);
  } else {
    app.begin(framebuffer, esp_random());
  }
  red::begin();
}

void loop() {
  static uint32_t nextData = 0;
  static int light = 0;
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
    lcd.setBrightness(light);
  }

  const uint32_t spent = millis() - start;
  delay(spent < 15 ? 16 - spent : 1);
}
