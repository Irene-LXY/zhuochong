#pragma once
// Source: hardware PDF pp. 9, 10, 14-15, 23, 28, 30 (1-based).
// GPIO numbers, NOT WROOM module pad numbers. Pending final hardware sign-off.
namespace Board {
constexpr int I2C_SDA = 11, I2C_SCL = 12;
constexpr int LCD_SCLK = 14, LCD_MOSI = 13, LCD_DC = 21;
constexpr int SHARED_LCD_TOUCH_RESET = 10;
constexpr int LCD_CS = -1; // Physically grounded; not a software-controlled pin.
constexpr int LCD_BACKLIGHT = 48, TOUCH_INT = 3;
constexpr int BUZZER = 46;
constexpr int SD_CLK = 15, SD_MOSI = 6, SD_MISO = 16, SD_CS = 5, SD_DETECT = 17;
constexpr int USB_DM = 19, USB_DP = 20, UART_TX = 43, UART_RX = 44, BOOT = 0;
constexpr int LCD_WIDTH = 240, LCD_HEIGHT = 280, LCD_OFFSET_Y = 20;
constexpr int TOUCH_ADDRESS = 0x15; // From existing CST816 driver; verify on board.
// PMU output voltages and rail-enable sequence deliberately not assumed.
}
