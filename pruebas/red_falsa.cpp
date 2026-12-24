#include <Arduino.h>
#include "../src/comun/red.h"
extern "C" esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
int main() {
  red::begin();
  bool shown = false;
  for (;;) {
    vTaskDelay(50);
    const monito::Weather w = red::weather();
    if (w.valid && !shown) {
      shown = true;
      fprintf(stderr, "CLIMA %d %d %d %d %d %d MANANA %d %d %d %d %d\n", w.temp, w.max, w.min, w.rain, w.code, w.day,
              w.hasTomorrow, w.tomorrowMax, w.tomorrowMin, w.tomorrowRain, w.tomorrowCode);
    }
  }
}
