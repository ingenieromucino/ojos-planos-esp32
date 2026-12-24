// Pines de la Waveshare ESP32-S3-LCD-2, confirmados con el demo oficial:
// https://files.waveshare.com/wiki/ESP32-S3-LCD-2/ESP32-S3-LCD-2-Demo.zip
// (Arduino/examples/02_gfx_helloworld y 01_factory; ESP-IDF/06_lvgl_example)
#pragma once
#include <Arduino_GFX_Library.h>

constexpr int PIN_LCD_SCLK = 39;
constexpr int PIN_LCD_MOSI = 38;
constexpr int PIN_LCD_MISO = 40;
constexpr int PIN_LCD_CS = 45;
constexpr int PIN_LCD_DC = 42;
constexpr int PIN_LCD_BL = 1;
constexpr int PIN_BOOT = 0;
constexpr int PIN_SD_CS = 41;  // la microSD comparte el bus SPI de la pantalla

// Misma libreria (y version), bus y parametros que 02_gfx_helloworld de Waveshare,
// que se vio funcionando en la placa real. No cambiar sin probar en la placa.
class Display {
  Arduino_ESP32SPI bus{PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCLK, PIN_LCD_MOSI, PIN_LCD_MISO};
  Arduino_ST7789 tft{&bus, GFX_NOT_DEFINED /* reset sin pin */, 1 /* horizontal */, true /* IPS */, 240, 320};

 public:
  Arduino_GFX& gfx() { return tft; }

  // Manda solo la zona [x0,x1) x [y0,y1) de una imagen RGB565 de ancho "stride"
  void push(const uint16_t* image, int stride, int x0, int y0, int x1, int y1) {
    tft.startWrite();
    tft.writeAddrWindow(x0, y0, x1 - x0, y1 - y0);
    for (int y = y0; y < y1; y++) tft.writePixels(const_cast<uint16_t*>(image) + y * stride + x0, x1 - x0);
    tft.endWrite();
  }

  // Lo mismo, con la imagen girada 180 grados. Se gira aqui y no en la pantalla para no
  // tocar los ajustes que ya se probaron en la placa.
  void pushFlipped(const uint16_t* image, int stride, int height, int x0, int y0, int x1, int y1) {
    static uint16_t line[320];
    const int w = x1 - x0;
    tft.startWrite();
    tft.writeAddrWindow(stride - x1, height - y1, w, y1 - y0);
    for (int y = y1 - 1; y >= y0; y--) {
      const uint16_t* p = image + y * stride + x1;
      for (int i = 0; i < w; i++) line[i] = *--p;
      tft.writePixels(line, w);
    }
    tft.endWrite();
  }
};
