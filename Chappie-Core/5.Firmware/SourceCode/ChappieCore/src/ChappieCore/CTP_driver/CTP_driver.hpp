#ifndef _CTP_DRIVER_HPP_
#define _CTP_DRIVER_HPP_

#include "../HARDWARE-PORT/HARDWARE_PORT.h"
#include "Arduino.h"
#include "board_pins.h"

#define CTP_DEV_ADDR 0x15
#define CTP_INT_PIN 3
// Raw portrait coordinates. Verify orientation on the actual CST816 panel.
#ifndef CTP_REVERS_XPOS
#define CTP_REVERS_XPOS 0
#endif
#ifndef CTP_REVERS_YPOS
#define CTP_REVERS_YPOS 0
#endif
#ifndef CTP_REVERS_XY
#define CTP_REVERS_XY 0
#endif

class CTP : public I2C_PORT {
    int _x_pos = -1, _y_pos = -1;
    bool _ready = false;
    void _reset_coor() { _x_pos = -1; _y_pos = -1; }
    bool _update_coor() {
        uint8_t data[4]{};
        _reset_coor();
        if (!_ready || !_I2C_readBuff(0x03, 4, data)) return false;
        int x = ((data[0] & 0x0F) << 8) | data[1];
        int y = ((data[2] & 0x0F) << 8) | data[3];
#if CTP_REVERS_XY
        int temporary = x; x = y; y = temporary;
#endif
        if (x >= Board::LCD_WIDTH || y >= Board::LCD_HEIGHT) return false;
#if CTP_REVERS_XPOS
        x = Board::LCD_WIDTH - 1 - x;
#endif
#if CTP_REVERS_YPOS
        y = Board::LCD_HEIGHT - 1 - y;
#endif
        _x_pos = x; _y_pos = y;
        return true;
    }
public:
    bool begin(TwoWire* wire, uint32_t timeout_ms = 3000) {
        _ready = false; _reset_coor();
        if (!wire) return false;
        _I2C_init(wire, CTP_DEV_ADDR);
        wire->setTimeOut(20);
        const uint32_t start = millis();
        while (_I2C_checkDevAvl()) {
            const uint32_t elapsed = uint32_t(millis() - start);
            if (elapsed >= timeout_ms) {
                Serial.println("[CTP] initialization timed out; touch disabled");
                return false;
            }
            const uint32_t remaining = timeout_ms - elapsed;
            delay(remaining < 25 ? remaining : 25);
        }
        _ready = _I2C_write1Byte(0xFE, 0xFF);
        return _ready;
    }
    bool is_touched() {
        uint8_t fingers = 0;
        return _ready && _I2C_readBuff(0x02, 1, &fingers) && fingers == 1;
    }
    bool get_touch_pos(int* x, int* y) {
        if (!x || !y) return false;
        const bool ok = _update_coor();
        *x = _x_pos; *y = _y_pos;
        return ok;
    }
    void print_coordinate() {
        if (is_touched()) _update_coor(); else _reset_coor();
        Serial.printf("X:%d Y:%d\r\n", _x_pos, _y_pos);
    }
};
#endif
