// El control por celular de la placa (src/comun/celular.cpp) con el monito real, en la computadora.
// Entrada: "boton MS" lo mantiene presionado; "wifi 0|1". Salida: una linea JSON cuando algo cambia.
#include <ArduinoJson.h>
#include <WiFi.h>

#include <iostream>
#include <mutex>

#include "../src/comun/celular.h"
#include "../src/comun/nombre.h"

uint32_t esp_random() {
  uint32_t r = 0;
  FILE* f = fopen("/dev/urandom", "r");
  (void)!fread(&r, 4, 1, f), fclose(f);
  return r;
}
namespace nombre {
bool guardar(const char* n) {  // lo mismo que lee la placa al encender
  uint8_t raw[monito::NAME_SECTOR];
  char back[monito::NAME_BYTES] = {};
  monito::writeName(n, raw);
  fprintf(stderr, "GUARDADO %s\n", monito::readName(raw, back) ? back : "-");
  return true;
}
}  // namespace nombre

int main() {
  static uint16_t image[monito::W * monito::H];
  static monito::App app;
  app.begin(image, 1);
  monito::Clock c;
  c.valid = true, c.hour = 12;
  app.setClock(c);
  std::mutex m;
  uint32_t until = 0;
  WiFi.begin("Casa", "secreta123");
  std::thread([&] {
    std::string what;
    int n;
    while (std::cin >> what >> n) {
      std::lock_guard<std::mutex> hold(m);
      if (what == "boton") until = millis() + n;
      else if (n) WiFi.begin("Casa", "secreta123");
      else WiFi.disconnect();
    }
    _exit(0);
  }).detach();
  std::string before;
  for (;;) {
    vTaskDelay(16);
    std::lock_guard<std::mutex> hold(m);
    const uint32_t now = millis();
    celular::step(app, now);
    app.button(now < until, now);
    app.frame(now);
    const monito::Settings& s = app.settings();
    std::string quoted;
    JsonDocument text;
    text.set(app.lastMessage());
    serializeJson(text, quoted);
    char line[500];
    snprintf(line, sizeof line, "{\"pantalla\":%d,\"emocion\":%d,\"aviso\":%d,\"fase\":%d,\"recordar\":%d,\"ojos\":%d,\"disfraz\":%d,\"cumple\":\"%d/%d\",\"cuenta\":\"%d/%d\",\"nombre\":\"%s\",\"liga\":\"%s\",\"mensaje\":%s}",
             app.screen(), app.emotion(), app.alerting(), int(app.phase()), s.reminders, s.eyes, s.costume, s.birthday.day, s.birthday.month,
             s.event.day, s.event.month, app.name(), app.link(), quoted.c_str());
    if (before != line) puts(before.assign(line).c_str()), fflush(stdout);
  }
}
