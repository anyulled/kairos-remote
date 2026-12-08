#include "drivers/rtc_rx8130.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"
#include "ui/i18n.h"

namespace {

constexpr uint8_t REG_SEC = 0x10;
constexpr uint8_t REG_EXT = 0x1C;
constexpr uint8_t REG_FLAG = 0x1D;
constexpr uint8_t REG_CTL0 = 0x1E;
constexpr uint8_t REG_CTL1 = 0x1F;
constexpr uint8_t REG_USR0 = 0x30;

constexpr uint8_t FLAG_VLF = (1U << 1);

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
    RtcDateTime cur = {};
    if (getDateTime(cur)) {
        Serial.printf("[RTC] RX8130CE ready (%04u-%02u-%02u %02u:%02u:%02u)\n",
                      cur.year, cur.month, cur.day,
                      cur.hour, cur.minute, cur.second);
    } else {
        Serial.println("[RTC] RX8130CE needs phone time sync");
    }
    return true;
}

bool isAvailable() {
    return s_ready;
}

bool getDateTime(RtcDateTime &dt) {
    if (!s_ready) {
        return false;
    }
    uint8_t flags = 0;
    if (!readRegs(REG_FLAG, &flags, 1) || (flags & FLAG_VLF) != 0U) {
        return false;
    }
    uint8_t raw[7] = {};
    if (!readRegs(REG_SEC, raw, sizeof(raw))) {
        return false;
    }
    const uint8_t secBcd = raw[0] & 0x7FU;
    const uint8_t minBcd = raw[1] & 0x7FU;
    const uint8_t hrBcd = raw[2] & 0x3FU;
    const uint8_t dayBcd = raw[4] & 0x3FU;
    const uint8_t monBcd = raw[5] & 0x1FU;
    const uint8_t yrBcd = raw[6];
    if (!isValidBcd(secBcd) || !isValidBcd(minBcd) || !isValidBcd(hrBcd) ||
        !isValidBcd(dayBcd) || !isValidBcd(monBcd) || !isValidBcd(yrBcd)) {
        return false;
    }

    const uint8_t s = bcdToDec(secBcd);
    const uint8_t m = bcdToDec(minBcd);
    const uint8_t h = bcdToDec(hrBcd);
    const uint8_t d = bcdToDec(dayBcd);
    const uint8_t mon = bcdToDec(monBcd);
    const uint16_t yr = static_cast<uint16_t>(2000U + bcdToDec(yrBcd));
    if (s >= 60U || m >= 60U || h >= 24U || d < 1U || d > 31U || mon < 1U || mon > 12U) {
        return false;
    }

    dt.year = yr;
    dt.month = mon;
    dt.day = d;
    dt.weekday = Kairos::weekdayFromDate(yr, mon, d);
    dt.hour = h;
    dt.minute = m;
    dt.second = s;
    return true;
}

bool setDateTime(const RtcDateTime &dt) {
    if (!s_ready || dt.year < 2000U || dt.year > 2099U ||
        dt.month < 1U || dt.month > 12U || dt.day < 1U || dt.day > 31U ||
        dt.hour >= 24U || dt.minute >= 60U || dt.second >= 60U) {
        return false;
    }
    const uint8_t wd = Kairos::weekdayFromDate(dt.year, dt.month, dt.day);
    const uint8_t buf[7] = {
        decToBcd(dt.second),
        decToBcd(dt.minute),
        decToBcd(dt.hour),
        static_cast<uint8_t>(1U << wd),
        decToBcd(dt.day),
        decToBcd(dt.month),
        decToBcd(static_cast<uint8_t>(dt.year - 2000U)),
    };
    if (!writeRegs(REG_SEC, buf, sizeof(buf))) {
        return false;
    }
    uint8_t flags = 0;
    if (!readRegs(REG_FLAG, &flags, 1)) {
        return false;
    }
    return (flags & FLAG_VLF) == 0U ||
           writeReg(REG_FLAG, static_cast<uint8_t>(flags & ~FLAG_VLF));
}

bool getTime(uint8_t &hour, uint8_t &minute, uint8_t &second) {
    RtcDateTime dt = {};
    if (!getDateTime(dt)) {
        return false;
    }
    hour = dt.hour;
    minute = dt.minute;
    second = dt.second;
    return true;
}

bool setTime(uint8_t hour, uint8_t minute, uint8_t second) {
    RtcDateTime dt = {};
    if (!getDateTime(dt)) {
        return false;
    }
    dt.hour = hour;
    dt.minute = minute;
    dt.second = second;
    return setDateTime(dt);
}

} // namespace RtcRx8130

#endif // KAIROS_BOARD_M5STACK_C152
