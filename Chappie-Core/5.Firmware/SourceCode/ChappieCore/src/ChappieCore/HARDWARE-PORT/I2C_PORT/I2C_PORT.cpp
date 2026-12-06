#include "I2C_PORT.h"


/* Port interface */
#ifdef ARDUINO
void I2C_PORT::_I2C_init(TwoWire * wire, uint8_t dev_addr) {
    _wire = wire;
    _dev_addr = dev_addr;
}

bool I2C_PORT::_I2C_checkDevAvl() {
    if (!_wire) return true; // Existing API: true means unavailable.
    _wire->beginTransmission(_dev_addr);
    return ( _wire->endTransmission() ? true : false);
}

bool I2C_PORT::_I2C_write1Byte(uint8_t addr, uint8_t data) {
    if (!_wire) return false;
    _wire->beginTransmission(_dev_addr);
    _wire->write(addr);
    _wire->write(data);
    return _wire->endTransmission() == 0;
}

uint8_t I2C_PORT::_I2C_read8Bit(uint8_t addr) {
    uint8_t value = 0;
    _I2C_readBuff(addr, 1, &value);
    return value;
}

uint16_t I2C_PORT::_I2C_read12Bit(uint8_t addr) {
    uint8_t buff[2];
    _I2C_readBuff(addr, 2, buff);
    return (uint16_t(buff[0]) << 4) | (buff[1] & 0x0F);
}

uint16_t I2C_PORT::_I2C_read13Bit(uint8_t addr) {
    uint8_t buff[2];
    _I2C_readBuff(addr, 2, buff);
    return (uint16_t(buff[0]) << 5) | (buff[1] & 0x1F);
}

uint16_t I2C_PORT::_I2C_read16Bit(uint8_t addr) {
    uint8_t buff[2];
    _I2C_readBuff(addr, 2, buff);
    return (buff[0] << 8) + buff[1];
}

uint32_t I2C_PORT::_I2C_read24Bit(uint8_t addr) {
    uint8_t buff[4];
    _I2C_readBuff(addr, 3, buff);
    return (buff[0] << 16) + (buff[1] << 8) + buff[2];
}

uint32_t I2C_PORT::_I2C_read32Bit(uint8_t addr) {
    uint8_t buff[4];
    _I2C_readBuff(addr, 4, buff);
    return (uint32_t(buff[0]) << 24) | (uint32_t(buff[1]) << 16) |
           (uint32_t(buff[2]) << 8) | uint32_t(buff[3]);
}

bool I2C_PORT::_I2C_readBuff(uint8_t addr, int size, uint8_t buff[]) {
    if (!buff || size <= 0) return false;
    for (int i = 0; i < size; ++i) buff[i] = 0;
    if (!_wire) return false;
    _wire->beginTransmission(_dev_addr);
    _wire->write(addr);
    if (_wire->endTransmission(false) != 0) return false;
    if (_wire->requestFrom(_dev_addr, (size_t)size) != (size_t)size ||
        _wire->available() < size) return false;
    for (int i = 0; i < size; i++) {
        int value = _wire->read();
        if (value < 0) {
            for (int j = 0; j < size; ++j) buff[j] = 0;
            return false;
        }
        buff[i] = uint8_t(value);
    }
    return true;
}

uint16_t I2C_PORT::_I2C_read16Bit_lowFirst(uint8_t addr) {
    uint8_t buff[2];
    _I2C_readBuff(addr, 2, buff);
    return buff[0] + (buff[1] << 8);
}

void I2C_PORT::_I2C_write16Bit(uint8_t addr, uint8_t data_1, uint8_t data_2) {
    if (!_wire) return;
    _wire->beginTransmission(_dev_addr);
    _wire->write(addr);
    _wire->write(data_1);
    _wire->write(data_2);
    _wire->endTransmission();
}

/**
 * @brief I2C device scan
 * 
 * @return int I2C device number
 */
int I2C_PORT::I2C_dev_scan() {
    uint8_t error, address;
    int nDevices;

    Serial.println("[I2C_SCAN] device scanning...");

    nDevices = 0;
    for (address = 1; address < 127; address++ ) {
        // The i2c_scanner uses the return value of
        // the Write.endTransmisstion to see if
        // a device did acknowledge to the address.
        Wire.beginTransmission(address);
        error = Wire.endTransmission();

        if (error == 0) {
            Serial.print("[I2C_SCAN]: device found at address 0x");
            if (address < 16)
                Serial.print("0");
            Serial.print(address, HEX);
            Serial.println(" !");

            nDevices++;
        }
        else if (error == 4) {
            Serial.print("[I2C_SCAN]: unknow error at address 0x");
            if (address < 16)
                Serial.print("0");
            Serial.println(address, HEX);
        }
    }

    Serial.print("[I2C_SCAN]:");
    Serial.printf(" %d devices was found\r\n", nDevices);
    return nDevices;
}

#else
void I2C_PORT::_I2C_init(uint8_t dev_addr) { }
void I2C_PORT::_I2C_checkDevAvl() { }
#endif

