// Bocina: codec ES8311 por I2S y amplificador NS4150B. Los registros y su orden son los de
// 08_ES8311 de Waveshare (es8311.c), con 16 kHz y reloj maestro de 256 veces eso.
#include "audio.h"

#include <Arduino.h>
#include <driver/i2s.h>

#include "i2c.h"

namespace audio {
constexpr int PIN_MCLK = 42, PIN_BCLK = 9, PIN_WS = 45, PIN_DOUT = 8, PIN_AMP = 46;
constexpr uint8_t ES8311 = 0x18;
constexpr i2s_port_t PORT = I2S_NUM_0;
static QueueHandle_t queue = nullptr;

// El codec va a 100 kHz; los demas chips del bus, a 400
struct Slow {
  Slow() { Wire.setClock(100000); }
  ~Slow() { Wire.setClock(400000); }
};

static bool startCodec() {
  Slow slow;
  auto put = [](uint8_t reg, uint8_t value) { return i2c::put(ES8311, reg, value); };
  if (!put(0x00, 0x1F)) return false;  // reinicio
  delay(20);
  return put(0x00, 0x00) && put(0x00, 0x80) &&  // encendido, como esclavo
         put(0x01, 0x3F) &&                     // reloj desde MCLK
         i2c::change(ES8311, 0x02, 0xF8, 0x00) && put(0x03, 0x10) && put(0x04, 0x10) && put(0x05, 0x00) &&
         i2c::change(ES8311, 0x06, 0x3F, 0x03) && i2c::change(ES8311, 0x07, 0x3F, 0x00) && put(0x08, 0xFF) &&
         put(0x09, 0x0C) && put(0x0A, 0x0C) &&  // I2S de 16 bits
         put(0x0D, 0x01) && put(0x0E, 0x02) && put(0x12, 0x00) && put(0x13, 0x10) &&  // convertidor y salida
         put(0x1C, 0x6A) && put(0x37, 0x08);
}

// En su propia tarea: escribir al I2S espera a la bocina y la cara no debe detenerse.
// El amplificador solo se prende mientras suena, para que no se oiga zumbido.
static void speakTask(void*) {
  static int16_t mono[256], stereo[512];
  monito::Voz voice;
  size_t written;
  for (;;) {
    monito::Sound s;
    if (xQueueReceive(queue, &s, voice.busy() ? 0 : portMAX_DELAY)) {
      voice.play(s);
      digitalWrite(PIN_AMP, HIGH);
    }
    voice.render(mono, 256);
    for (int i = 0; i < 256; i++) stereo[i * 2] = stereo[i * 2 + 1] = mono[i];
    i2s_write(PORT, stereo, sizeof stereo, &written, portMAX_DELAY);
    if (!voice.busy()) {
      vTaskDelay(pdMS_TO_TICKS(120));  // lo que falta por salir
      if (!uxQueueMessagesWaiting(queue)) digitalWrite(PIN_AMP, LOW);
    }
  }
}

bool begin() {
  pinMode(PIN_AMP, OUTPUT);
  digitalWrite(PIN_AMP, LOW);
  i2s_config_t cfg = {};
  cfg.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = monito::SAMPLE_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 256;
  cfg.tx_desc_auto_clear = true;  // sin datos, silencio
  cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = PIN_MCLK;
  pins.bck_io_num = PIN_BCLK;
  pins.ws_io_num = PIN_WS;
  pins.data_out_num = PIN_DOUT;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK || i2s_set_pin(PORT, &pins) != ESP_OK) return false;
  if (!startCodec()) return false;
  QueueHandle_t q = xQueueCreate(1, sizeof(monito::Sound));
  if (!q) return false;
  queue = q;
  return xTaskCreatePinnedToCore(speakTask, "voz", 4096, nullptr, 2, nullptr, 0) == pdPASS;
}

void play(monito::Sound s, int volume) {
  if (!queue) return;
  static int last = 0;
  constexpr uint8_t LEVEL[] = {0, 0x99, 0xB3, 0xCC};  // 60, 70 y 80%
  if (volume != last) {
    Slow slow;
    if (i2c::put(ES8311, 0x32, LEVEL[volume & 3])) last = volume;
  }
  xQueueOverwrite(queue, &s);  // lo nuevo interrumpe a lo anterior
}
}  // namespace audio
