#pragma once
#include "HARDWARE-PORT/I2C_PORT/I2C_PORT.h"

// Course board only. LDO2 feeds LCD and CST816; preserve all other outputs.
// Readback confirms register state, not the measured voltage at the connector.
class PanelPower : private I2C_PORT {
    bool update(uint8_t reg, uint8_t mask, uint8_t bits) {
        uint8_t old = 0, check = 0;
        if (!_I2C_readBuff(reg, 1, &old)) return false;
        const uint8_t wanted = (old & ~mask) | bits;
        if (old == wanted) return true;
        return _I2C_write1Byte(reg, wanted) &&
               _I2C_readBuff(reg, 1, &check) && check == wanted;
    }
public:
    bool enable(TwoWire& bus) {
        _I2C_init(&bus, 0x34);
        return update(0x28, 0xf0, 0xc0) && update(0x12, 0x04, 0x04);
    }
};
