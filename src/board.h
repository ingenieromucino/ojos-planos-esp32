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

// Misma secuencia de arranque que la libreria del demo de Waveshare. La placa no
// conecta el reset de la pantalla a ningun pin (y su condensador de reset, C30,
// figura como "NC" en el esquema): el reinicio por software es indispensable.
class PanelWaveshare : public lgfx::Panel_ST7789 {
 protected:
  const uint8_t* getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list[] = {
        0x01, CMD_INIT_DELAY, 150,  // SWRESET
        0x11, CMD_INIT_DELAY, 150,  // SLPOUT
        0x3A, 1, 0x55,              // 16 bits por pixel
        0x36, 1, 0x00,
        0xB0, 2, 0x00, 0xF0,
        0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,
        0xB7, 1, 0x35,
        0xBB, 1, 0x19,
        0xC0, 1, 0x2C,
        0xC2, 1, 0x01,
        0xC3, 1, 0x12,
        0xC4, 1, 0x20,
        0xC6, 1, 0x0F,
        0xD0, 2, 0xA4, 0xA1,
        0xE0, 14, 0xF0, 0x09, 0x13, 0x12, 0x12, 0x2B, 0x3C, 0x44, 0x4B, 0x1B, 0x18, 0x17, 0x1D, 0x21,
        0xE1, 14, 0xF0, 0x09, 0x13, 0x0C, 0x0D, 0x27, 0x3B, 0x44, 0x4D, 0x0B, 0x17, 0x17, 0x1D, 0x21,
        0x13, CMD_INIT_DELAY, 10,  // NORON
        0x21, 0,                   // INVON (panel IPS)
        0x29, CMD_INIT_DELAY, 20,  // DISPON
        0xFF, 0xFF,
    };
    return listno == 0 ? list : nullptr;
  }
};

class Display : public lgfx::LGFX_Device {
  PanelWaveshare panel;
  lgfx::Bus_SPI bus;

 public:
  Display() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;  // conservador; el demo ESP-IDF llega a 80 MHz
    b.spi_3wire = false;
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

    setPanel(&panel);
  }
};
