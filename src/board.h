// Pines de la Waveshare ESP32-S3-LCD-2, confirmados con el demo oficial:
// https://files.waveshare.com/wiki/ESP32-S3-LCD-2/ESP32-S3-LCD-2-Demo.zip
// (Arduino/examples/02_gfx_helloworld y 01_factory; ESP-IDF/06_lvgl_example)
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

constexpr int PIN_LCD_SCLK = 39;
constexpr int PIN_LCD_MOSI = 38;
constexpr int PIN_LCD_CS = 45;
constexpr int PIN_LCD_DC = 42;
constexpr int PIN_LCD_BL = 1;
constexpr int PIN_BOOT = 0;
constexpr int PIN_SD_CS = 41;  // la microSD comparte el bus SPI de la pantalla

class Display : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;

 public:
  Display() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 80000000;  // igual que el demo ESP-IDF
    b.spi_3wire = true;       // no se lee la pantalla
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = PIN_LCD_SCLK;
    b.pin_mosi = PIN_LCD_MOSI;
    b.pin_miso = -1;
    b.pin_dc = PIN_LCD_DC;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = PIN_LCD_CS;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = p.memory_width = 240;
    p.panel_height = p.memory_height = 320;
    p.readable = false;
    p.invert = true;  // panel IPS
    p.rgb_order = false;
    p.bus_shared = true;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = PIN_LCD_BL;
    l.freq = 10000;
    l.pwm_channel = 7;
    l.invert = false;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};
