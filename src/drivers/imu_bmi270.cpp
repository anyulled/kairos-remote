#include "drivers/imu_bmi270.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"
#include "drivers/bmi270_config.h"

namespace {

constexpr uint8_t REG_CHIP_ID = 0x00;
constexpr uint8_t REG_ACC_X_LSB = 0x0C;
constexpr uint8_t REG_INTERNAL_STATUS = 0x21;
constexpr uint8_t REG_ACC_CONF = 0x40;
constexpr uint8_t REG_ACC_RANGE = 0x41;
constexpr uint8_t REG_INIT_CTRL = 0x59;
constexpr uint8_t REG_INIT_ADDR_0 = 0x5B;
constexpr uint8_t REG_INIT_DATA = 0x5E;
constexpr uint8_t REG_PWR_CONF = 0x7C;
constexpr uint8_t REG_PWR_CTRL = 0x7D;
constexpr uint8_t REG_CMD = 0x7E;

constexpr uint8_t CHIP_ID_BMI270 = 0x24;
constexpr uint8_t CMD_SOFT_RESET = 0xB6;
constexpr size_t CONFIG_CHUNK_BYTES = 32;
constexpr float ACCEL_4G_SCALE = 4.0f / 32768.0f;

bool s_ready = false;
bool s_enabled = false;

bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(BMI270_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool writeBytes(uint8_t reg, const uint8_t *data, size_t len) {
    Wire.beginTransmission(BMI270_I2C_ADDR);
    Wire.write(reg);
    for (size_t i = 0; i < len; ++i) {
        Wire.write(data[i]);
    }
    return Wire.endTransmission(true) == 0;
}

bool readRegs(uint8_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(BMI270_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(BMI270_I2C_ADDR), static_cast<uint8_t>(len), static_cast<uint8_t>(true));
    if (received != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool uploadConfigBlob() {
    const size_t total = sizeof(kBmi270ConfigFile);
    for (size_t offset = 0; offset < total; offset += CONFIG_CHUNK_BYTES) {
        const size_t rem = total - offset;
        const size_t chunk = (rem < CONFIG_CHUNK_BYTES) ? rem : CONFIG_CHUNK_BYTES;
        const uint8_t addr[2] = {
            static_cast<uint8_t>((offset >> 1) & 0x0FU),
            static_cast<uint8_t>((offset >> 5) & 0xFFU),
        };
        if (!writeBytes(REG_INIT_ADDR_0, addr, sizeof(addr)) ||
            !writeBytes(REG_INIT_DATA, kBmi270ConfigFile + offset, chunk)) {
            return false;
        }
    }
    return true;
}

} // namespace

namespace ImuBmi270 {

bool begin() {
    uint8_t chipId = 0;
    readRegs(REG_CHIP_ID, &chipId, 1);
    if (!readRegs(REG_CHIP_ID, &chipId, 1) || chipId != CHIP_ID_BMI270) {
        return false;
    }

    if (!writeReg(REG_CMD, CMD_SOFT_RESET)) {
        return false;
    }
    delay(5);

    if (!writeReg(REG_PWR_CONF, 0x00)) {
        return false;
    }
    delay(1);

    if (!writeReg(REG_INIT_CTRL, 0x00) || !uploadConfigBlob() || !writeReg(REG_INIT_CTRL, 0x01)) {
        return false;
    }

    uint8_t internalStatus = 0;
    bool initOk = false;
    for (int retry = 0; retry < 20; ++retry) {
        delay(5);
        if (readRegs(REG_INTERNAL_STATUS, &internalStatus, 1) && (internalStatus & 0x0FU) == 0x01U) {
            initOk = true;
            break;
        }
    }
    if (!initOk) {
        return false;
    }

    // 50 Hz normal filter, +/-4g range, accelerometer enabled.
    if (!writeReg(REG_ACC_CONF, 0xA7) || !writeReg(REG_ACC_RANGE, 0x01) || !writeReg(REG_PWR_CTRL, 0x04)) {
        return false;
    }

    s_ready = true;
    s_enabled = true;
    Serial.println("[IMU] BMI270 ready");
    return true;
}

bool readAccelG(float &ax, float &ay, float &az) {
    if (!s_ready || !s_enabled) {
        return false;
    }
    uint8_t raw[6] = {};
    if (!readRegs(REG_ACC_X_LSB, raw, sizeof(raw))) {
        return false;
    }
    const int16_t ix = static_cast<int16_t>(static_cast<uint16_t>(raw[0]) | (static_cast<uint16_t>(raw[1]) << 8));
    const int16_t iy = static_cast<int16_t>(static_cast<uint16_t>(raw[2]) | (static_cast<uint16_t>(raw[3]) << 8));
    const int16_t iz = static_cast<int16_t>(static_cast<uint16_t>(raw[4]) | (static_cast<uint16_t>(raw[5]) << 8));
    ax = static_cast<float>(ix) * ACCEL_4G_SCALE;
    ay = static_cast<float>(iy) * ACCEL_4G_SCALE;
    az = static_cast<float>(iz) * ACCEL_4G_SCALE;
    return true;
}

bool setEnabled(bool enabled) {
    if (!s_ready) {
        return false;
    }
    const bool ok = writeReg(REG_PWR_CTRL, enabled ? 0x04 : 0x00) &&
                    writeReg(REG_PWR_CONF, enabled ? 0x00 : 0x01);
    if (ok) {
        s_enabled = enabled;
    }
    return ok;
}

bool isEnabled() {
    return s_ready && s_enabled;
}

void enterLowPower() {
    if (s_ready) {
        setEnabled(false);
    }
}

} // namespace ImuBmi270

#endif // KAIROS_BOARD_M5STACK_C152
