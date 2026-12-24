#include <Arduino.h>
#include <Preferences.h>
#include <monito.h>

#include "bateria.h"
#include "board.h"
#include "celular.h"
#include "nombre.h"
#include "red.h"
#include "sensor.h"

static Display lcd;
static monito::App app;
static uint16_t* framebuffer = nullptr;
static bool newborn = false;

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

  const bool lcdOk = lcd.gfx().begin();
  // Franjas de prueba al encender: rojo, verde, azul y blanco, de izquierda a derecha
  const uint16_t bars[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
  for (int i = 0; i < 4; i++) lcd.gfx().fillRect(i * 80, 0, 80, 240, bars[i]);
  Serial.printf("Pantalla iniciada: %d, sensor de movimiento: %d\n", lcdOk, sensor::begin());
  delay(1200);

  const size_t bytes = monito::W * monito::H * sizeof(uint16_t);
  framebuffer = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM));
  if (!framebuffer) framebuffer = static_cast<uint16_t*>(malloc(bytes));
  if (!framebuffer) {
    lcd.gfx().setCursor(10, 10);
    lcd.gfx().println("Error: sin memoria PSRAM");
  } else {
    app.begin(framebuffer, esp_random());
    Preferences p;
    if (p.begin("ajustes", true)) {
      monito::Settings s;
      s.reminders = p.getUChar("recordar", 0);
      s.eyes = p.getUChar("ojos", 0);
      s.costume = p.getUChar("disfraz", 0);
      s.birthday = {p.getUChar("cumpleMes", 0), p.getUChar("cumpleDia", 0)};
      s.event = {p.getUChar("cuentaMes", 0), p.getUChar("cuentaDia", 0)};
      app.setSettings(s);
      p.end();
    }
    char name[monito::NAME_BYTES];
    if (nombre::leer(name)) {
      // Nace una sola vez por nombre: la proxima vez que se encienda solo saluda
      if (p.begin("ajustes", false)) {
        newborn = p.getString("nacio", "") != name;
        p.end();
      }
      app.setName(name, newborn);
      Serial.printf("Nombre: %s%s\n", name, newborn ? " (acaba de nacer)" : "");
    }
  }
  bateria::begin();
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
  static uint32_t nextBattery = 0;
  if (int32_t(start - nextBattery) >= 0) {
    nextBattery = start + 2000;
    app.setBattery(bateria::millivolts());
  }
  celular::step(app, start);
  app.button(digitalRead(PIN_BOOT) == LOW, start);
  static float gx = 0, gy = 0, gz = 0;
  if (sensor::read(gx, gy, gz)) app.motion(gx, gy, gz, start);

  static monito::Settings settings = app.settings();
  static uint32_t changedAt = 0;
  if (memcmp(&settings, &app.settings(), sizeof settings)) settings = app.settings(), changedAt = start | 1;
  if (changedAt && start - changedAt > 3000) {  // al dejar de cambiarlo, para no gastar la memoria
    changedAt = 0;
    Preferences p;
    if (p.begin("ajustes", false)) {
      p.putUChar("recordar", settings.reminders);
      p.putUChar("ojos", settings.eyes);
      p.putUChar("disfraz", settings.costume);
      p.putUChar("cumpleMes", settings.birthday.month);
      p.putUChar("cumpleDia", settings.birthday.day);
      p.putUChar("cuentaMes", settings.event.month);
      p.putUChar("cuentaDia", settings.event.day);
      p.end();
    }
  }

  // Se anota que ya nacio cuando termina de presentarse, por si el instalador reinicia a la mitad
  if (newborn && start > 15000) {
    newborn = false;
    char name[monito::NAME_BYTES];
    Preferences p;
    if (nombre::leer(name) && p.begin("ajustes", false)) {
      p.putString("nacio", name);
      p.end();
    }
  }

  // Se dibuja en memoria y se manda solo la zona que cambio: asi no parpadea
  const monito::Rect r = app.frame(start);
  if (!r.empty()) {
    if (app.flipped()) lcd.pushFlipped(framebuffer, monito::W, monito::H, r.x0, r.y0, r.x1, r.y1);
    else lcd.push(framebuffer, monito::W, r.x0, r.y0, r.x1, r.y1);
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
    Serial.printf("Vivo: %u cuadros en %u ms, luz %d, memoria %u, pila %d mV (%d%%), movimiento %.2f %.2f %.2f\n", frames, start - report, light,
                  ESP.getFreeHeap(), bateria::millivolts(), app.battery(), gx, gy, gz);
    frames = 0;
    report = start;
  }

  const uint32_t spent = millis() - start;
  delay(spent < 15 ? 16 - spent : 1);
}
