#include "drivers/m5ioe1.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"

namespace {

constexpr uint8_t REG_UID_L = 0x00;
constexpr uint8_t REG_GPIO_MODE_L = 0x03;
constexpr uint8_t REG_GPIO_MODE_H = 0x04;
constexpr uint8_t REG_GPIO_OUT_L = 0x05;
constexpr uint8_t REG_GPIO_OUT_H = 0x06;
constexpr uint8_t REG_GPIO_DRV_L = 0x13;
constexpr uint8_t REG_GPIO_DRV_H = 0x14;
constexpr uint8_t REG_PWM1_DUTY_L = 0x1B;
constexpr uint8_t REG_I2C_CFG = 0x23;
constexpr uint8_t REG_PWM_FREQ_L = 0x25;

constexpr uint8_t PWM_ENABLE_BIT = (1U << 7);
constexpr uint16_t MOTOR_PWM_HZ = 2000;
constexpr uint8_t IO_COUNT = 14;

// Low-byte pins: IO3 (AU_EN, bit 2), IO4 (TP_RST, bit 3), IO5 (OLED_RST, bit 4), IO8 (L3B_EN, bit 7)
constexpr uint8_t LOW_OUTPUT_MASK = 0x9CU;
constexpr uint8_t LOW_DISPLAY_TOUCH_HIGH = 0x98U; // IO4, IO5, IO8 HIGH; IO3 LOW
constexpr uint8_t LOW_RESET_MASK = 0x18U;         // IO4 | IO5

// High-byte pins: IO9 (MT_PWM, bit 0), IO10 (SPK_EN, bit 1)
constexpr uint8_t HIGH_MT_PWM_BIT = (1U << 0);
constexpr uint8_t HIGH_SPK_EN_BIT = (1U << 1);

bool s_ready = false;

bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(M5IOE1_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool writeRegs(uint8_t reg, const uint8_t *data, size_t len) {
    Wire.beginTransmission(M5IOE1_I2C_ADDR);
    Wire.write(reg);
    for (size_t i = 0; i < len; ++i) {
        Wire.write(data[i]);
    }
    return Wire.endTransmission(true) == 0;
}

bool readReg(uint8_t reg, uint8_t &value) {
    Wire.beginTransmission(M5IOE1_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(M5IOE1_I2C_ADDR), static_cast<uint8_t>(1), static_cast<uint8_t>(true));
    if (received != 1) {
        return false;
    }
    value = static_cast<uint8_t>(Wire.read());
    return true;
}

bool readRegs(uint8_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(M5IOE1_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(M5IOE1_I2C_ADDR), static_cast<uint8_t>(len), static_cast<uint8_t>(true));
    if (received != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool updateBits(uint8_t reg, uint8_t setMask, uint8_t clearMask) {
    uint8_t val = 0;
    if (!readReg(reg, val)) {
        return false;
    }
    val = static_cast<uint8_t>((val & static_cast<uint8_t>(~clearMask)) | setMask);
    return writeReg(reg, val);
}

} // namespace

namespace M5ioe1 {

bool begin() {
    // Keep OLED_CS HIGH before enabling the 3V3_L3B AMOLED panel rail.
    pinMode(PIN_LCD_CS, OUTPUT);
    ::digitalWrite(PIN_LCD_CS, HIGH);

    // M5IOE1 boots slower than M5PM1 on cold power-up; poll up to 500 ms.
    uint8_t uid[2] = {};
    bool detected = false;
    for (int retry = 0; retry < 500; ++retry) {
        if (readRegs(REG_UID_L, uid, sizeof(uid))) {
            detected = true;
            break;
        }
        delay(1);
    }
    if (!detected) {
        return false;
    }

    // Disable I2C idle sleep.
    if (!writeReg(REG_I2C_CFG, 0x00)) {
        return false;
    }

    // Configure IO3, IO4, IO5, IO8 as push-pull outputs; leave IO1 (MUX_CTR) untouched.
    if (!updateBits(REG_GPIO_DRV_L, 0x00, LOW_OUTPUT_MASK)) {
        return false;
    }
    if (!updateBits(REG_GPIO_MODE_L, LOW_OUTPUT_MASK, 0x00)) {
        return false;
    }
    if (!updateBits(REG_GPIO_OUT_L, LOW_DISPLAY_TOUCH_HIGH, 1U << IOE1_PIN_AU_EN)) {
        return false;
    }

    // Pulse IO4 (TP_RST) and IO5 (OLED_RST) LOW for 8 ms.
    delay(10);
    if (!updateBits(REG_GPIO_OUT_L, 0x00, LOW_RESET_MASK)) {
        return false;
    }
    delay(8);
    if (!updateBits(REG_GPIO_OUT_L, LOW_RESET_MASK, 0x00)) {
        return false;
    }
    delay(2);

    // Configure IO10 (SPK_EN) and IO9 (MT_PWM) as push-pull outputs LOW.
    // Disable PWM_CH1 before enabling IO9 output direction so the motor cannot glitch.
    const uint8_t zeroDuty[2] = {0x00, 0x00};
    writeRegs(REG_PWM1_DUTY_L, zeroDuty, sizeof(zeroDuty));
    const uint8_t freqData[2] = {
        static_cast<uint8_t>(MOTOR_PWM_HZ & 0xFFU),
        static_cast<uint8_t>((MOTOR_PWM_HZ >> 8) & 0xFFU),
    };
    writeRegs(REG_PWM_FREQ_L, freqData, sizeof(freqData));

    if (!updateBits(REG_GPIO_DRV_H, 0x00, HIGH_MT_PWM_BIT | HIGH_SPK_EN_BIT)) {
        return false;
    }
    if (!updateBits(REG_GPIO_OUT_H, 0x00, HIGH_MT_PWM_BIT | HIGH_SPK_EN_BIT)) {
        return false;
    }
    if (!updateBits(REG_GPIO_MODE_H, HIGH_MT_PWM_BIT | HIGH_SPK_EN_BIT, 0x00)) {
        return false;
    }

    s_ready = true;
    Serial.printf("[IOE1] M5IOE1 ready (uid=0x%02X%02X)\n", uid[1], uid[0]);
    return true;
}

bool digitalWrite(uint8_t pin, bool high) {
    if (!s_ready || pin >= IO_COUNT) {
        return false;
    }
    const uint8_t reg = static_cast<uint8_t>(REG_GPIO_OUT_L + (pin >> 3));
    const uint8_t bit = static_cast<uint8_t>(1U << (pin & 0x07U));
    return updateBits(reg, high ? bit : 0x00U, high ? 0x00U : bit);
}

bool pulseReset(uint8_t pin, uint32_t lowMs, uint32_t highMs) {
    if (!digitalWrite(pin, false)) {
        return false;
    }
    delay(lowMs);
    if (!digitalWrite(pin, true)) {
        return false;
    }
    delay(highMs);
    return true;
}

bool setVibration(uint8_t level) {
    if (!s_ready) {
        return false;
    }
    if (level == 0) {
        const uint8_t offData[2] = {0x00, 0x00};
        return writeRegs(REG_PWM1_DUTY_L, offData, sizeof(offData));
    }
    const uint32_t duty12 = (static_cast<uint32_t>(level) * 0x0FFFU) / 255U;
    const uint8_t dutyData[2] = {
        static_cast<uint8_t>(duty12 & 0xFFU),
        static_cast<uint8_t>(((duty12 >> 8) & 0x0FU) | PWM_ENABLE_BIT),
    };
    return writeRegs(REG_PWM1_DUTY_L, dutyData, sizeof(dutyData));
}

} // namespace M5ioe1

#endif // KAIROS_BOARD_M5STACK_C152
