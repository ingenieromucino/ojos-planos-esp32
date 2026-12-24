#include "bateria.h"

#include <Arduino.h>

#include <atomic>

constexpr int PIN_BAT_ADC = 5;

namespace bateria {
static std::atomic<int> last{0};

// En su propia tarea y con la prioridad mas baja: si el medidor no responde, la cara sigue
static void measureTask(void*) {
  for (;;) {
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_BAT_ADC);
    last = sum * 3 / 16;
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void begin() { xTaskCreatePinnedToCore(measureTask, "pila", 4096, nullptr, tskIDLE_PRIORITY, nullptr, 0); }
int millivolts() { return last; }
}  // namespace bateria
