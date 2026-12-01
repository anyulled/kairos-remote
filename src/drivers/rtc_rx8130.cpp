#include "drivers/rtc_rx8130.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"

namespace {

constexpr uint8_t REG_SEC = 0x10;
constexpr uint8_t REG_EXT = 0x1C;
constexpr uint8_t REG_CTL0 = 0x1E;
constexpr uint8_t REG_CTL1 = 0x1F;
constexpr uint8_t REG_USR0 = 0x30;

bool s_ready = false;

bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(RX8130_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool writeRegs(uint8_t reg, const uint8_t *data, size_t len) {
    Wire.beginTransmission(RX8130_I2C_ADDR);
    Wire.write(reg);
    for (size_t i = 0; i < len; ++i) {
        Wire.write(data[i]);
    }
    return Wire.endTransmission(true) == 0;
}

bool readRegs(uint8_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(RX8130_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(RX8130_I2C_ADDR), static_cast<uint8_t>(len), static_cast<uint8_t>(true));
    if (received != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool isValidBcd(uint8_t bcd) {
    return ((bcd & 0x0FU) <= 9U) && ((bcd >> 4) <= 9U);
}

uint8_t bcdToDec(uint8_t bcd) {
    return static_cast<uint8_t>((bcd >> 4) * 10U + (bcd & 0x0FU));
}

uint8_t decToBcd(uint8_t val) {
    return static_cast<uint8_t>(((val / 10U) << 4) | (val % 10U));
}

} // namespace

namespace RtcRx8130 {

bool begin() {
    uint8_t ctrl1 = 0;
    if (!readRegs(REG_CTL1, &ctrl1, 1)) {
        return false;
    }
    ctrl1 = static_cast<uint8_t>((ctrl1 & static_cast<uint8_t>(~0x20U)) | 0x10U);
    if (!writeReg(REG_CTL1, ctrl1) || !writeReg(REG_USR0, 0x00) || !writeReg(REG_CTL0, 0x00)) {
        return false;
    }
    uint8_t ext = 0;
    if (readRegs(REG_EXT, &ext, 1)) {
        ext &= static_cast<uint8_t>(~0x10U);
        writeReg(REG_EXT, ext);
    }

    s_ready = true;
    uint8_t h = 0;
    uint8_t m = 0;
    uint8_t s = 0;
    if (getTime(h, m, s)) {
        Serial.printf("[RTC] RX8130CE ready (%02u:%02u:%02u)\n", h, m, s);
    } else {
        Serial.println("[RTC] RX8130CE ready (time unset)");
    }
    return true;
}

bool isAvailable() {
    return s_ready;
}

bool getTime(uint8_t &hour, uint8_t &minute, uint8_t &second) {
    if (!s_ready) {
        return false;
    }
    uint8_t raw[3] = {};
    if (!readRegs(REG_SEC, raw, sizeof(raw))) {
        return false;
    }
    const uint8_t secBcd = raw[0] & 0x7FU;
    const uint8_t minBcd = raw[1] & 0x7FU;
    const uint8_t hrBcd = raw[2] & 0x3FU;
    if (!isValidBcd(secBcd) || !isValidBcd(minBcd) || !isValidBcd(hrBcd)) {
        return false;
    }
    const uint8_t s = bcdToDec(secBcd);
    const uint8_t m = bcdToDec(minBcd);
    const uint8_t h = bcdToDec(hrBcd);
    if (s >= 60U || m >= 60U || h >= 24U) {
        return false;
    }
    second = s;
    minute = m;
    hour = h;
    return true;
}

bool setTime(uint8_t hour, uint8_t minute, uint8_t second) {
    if (!s_ready || hour >= 24U || minute >= 60U || second >= 60U) {
        return false;
    }
    const uint8_t buf[3] = {
        decToBcd(second),
        decToBcd(minute),
        decToBcd(hour),
    };
    return writeRegs(REG_SEC, buf, sizeof(buf));
}

} // namespace RtcRx8130

#endif // KAIROS_BOARD_M5STACK_C152
