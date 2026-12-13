#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <algorithm>
#include "lvgl.h"

namespace spi_display {
// P169H002-CTP portrait configuration from ChappieCore.
inline lgfx::LGFX_Device lcd;
inline lgfx::Panel_ST7789 panel;
inline lgfx::Bus_SPI bus;
inline unsigned clockMHz = 0;

inline void write(int x, int y, int width, int height, const lv_color_t* pixels) {
    lcd.startWrite();
    lcd.setAddrWindow(x, y, width, height);
    lcd.writePixels(&pixels->full, width * height, LV_COLOR_16_SWAP == 0);
    lcd.waitDMA();
    bus.wait();  // Wait through the last pixel on the wire before reporting completion.
    lcd.endWrite();
}

inline bool begin(unsigned mhz, lv_color_t* strip, int rows) {
    if (clockMHz == 0) {
        auto spi = bus.config();
        spi.spi_host = SPI3_HOST;
        spi.spi_mode = 2;
        spi.freq_write = 5000000;
        spi.pin_sclk = 14;
        spi.pin_mosi = 13;
        spi.pin_miso = -1;
        spi.pin_dc = 21;
        spi.dma_channel = SPI_DMA_CH_AUTO;
        bus.config(spi);
        panel.setBus(&bus);

        auto cfg = panel.config();
        cfg.panel_width = 240;
        cfg.panel_height = 280;
        cfg.offset_x = 0;
        cfg.offset_y = 20;
        cfg.pin_cs = -1;  // Permanently selected on the product schematic.
        cfg.pin_rst = 10;
        cfg.readable = false;
        cfg.invert = true;
        cfg.rgb_order = true;
        panel.config(cfg);
        lcd.setPanel(&panel);
        if (!lcd.init()) return false;
        lcd.setColorDepth(16);
    }

    bus.setClock(mhz * 1000000);
    clockMHz = mhz;
    const lv_color_t bars[] = {lv_color_hex(0xff0000), lv_color_hex(0x00ff00), lv_color_hex(0x0000ff)};
    for (int y = 0; y < 280; y += rows) {
        int lines = std::min(rows, 280 - y);
        for (int j = 0; j < lines; ++j) {
            for (int x = 0; x < 240; ++x) {
                const bool edge = x == 0 || x == 239 || y + j == 0 || y + j == 279;
                strip[j * 240 + x] = edge ? lv_color_white() : bars[x / 80];
            }
        }
        write(0, y, 240, lines, strip);
    }
    pinMode(48, OUTPUT);
    digitalWrite(48, HIGH);  // Logic input of the external backlight driver.
    return true;
}
}
