#include <Arduino.h>
#include <Preferences.h>
#include <monito.h>

#include "celular.h"
#include "nombre.h"
#include "placa.h"
#include "red.h"

constexpr int PIN_BOOT = 0;  // el mismo en las dos placas
static monito::App app;
static uint16_t* framebuffer = nullptr;
static bool newborn = false;

void setup() {
  placa::light(255);  // lo primero: si hay luz, el programa arranco
  Serial.setTxBufferSize(2048);
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);  // sin computadora conectada no hay que esperar
  Serial.printf("Momo %s, motivo de reinicio %d, PSRAM %u\n", FW_VERSION, int(esp_reset_reason()), ESP.getPsramSize());

  pinMode(PIN_BOOT, INPUT_PULLUP);
  placa::begin();

  const size_t bytes = monito::PW * monito::PH * sizeof(uint16_t);
  framebuffer = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM));
  if (!framebuffer) framebuffer = static_cast<uint16_t*>(malloc(bytes));
  if (!framebuffer) {
    placa::fail("Error: sin memoria PSRAM");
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
      s.volume = p.getUChar("volumen", s.volume);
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
  static int millivolts = 0;
  if (int32_t(start - nextBattery) >= 0) {
    nextBattery = start + 2000;
    app.setBattery(millivolts = placa::millivolts());
  }
  celular::step(app, start);
  app.button(digitalRead(PIN_BOOT) == LOW, start);
  static float gx = 0, gy = 0, gz = 0;
  if (placa::gravity(gx, gy, gz)) app.motion(gx, gy, gz, start);
  bool down = false;
  int x = 0, y = 0;
  if (placa::finger(down, x, y)) app.touch(down, x, y, start);
  const monito::Sound sound = app.takeSound();
  if (sound != monito::Sound::NADA) placa::sound(sound, app.settings().volume);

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
      p.putUChar("volumen", settings.volume);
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
  if (!r.empty()) placa::show(framebuffer, r, app.flipped());

  const int goal = app.brightness();
  if (light != goal) {
    light += light < goal ? min(4, goal - light) : -min(4, light - goal);
    placa::light(light);
  }

  // Señal de vida para Logs & Console en la pagina
  static uint32_t frames = 0, report = 0;
  frames++;
  if (start - report >= 5000) {
    Serial.printf("Vivo: %u cuadros en %u ms, luz %d, memoria %u, pila %d mV (%d%%), movimiento %.2f %.2f %.2f\n", frames, start - report, light,
                  ESP.getFreeHeap(), millivolts, app.battery(), gx, gy, gz);
    frames = 0;
    report = start;
  }

  const uint32_t spent = millis() - start;
  delay(spent < 15 ? 16 - spent : 1);
}
