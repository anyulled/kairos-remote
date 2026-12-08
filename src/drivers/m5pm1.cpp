#include "drivers/m5pm1.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"

namespace {

constexpr uint8_t REG_DEVICE_ID = 0x00;
constexpr uint8_t REG_WAKE_SRC = 0x05;
constexpr uint8_t REG_PWR_CFG = 0x06;
constexpr uint8_t REG_I2C_CFG = 0x09;
constexpr uint8_t REG_WDT_CNT = 0x0A;
constexpr uint8_t REG_SYS_CMD = 0x0C;
constexpr uint8_t REG_GPIO_MODE = 0x10;
constexpr uint8_t REG_GPIO_OUT = 0x11;
constexpr uint8_t REG_GPIO_DRV = 0x13;
constexpr uint8_t REG_GPIO_FUNC0 = 0x16;
constexpr uint8_t REG_VBAT_L = 0x22;
constexpr uint8_t REG_VIN_L = 0x24;
constexpr uint8_t REG_IRQ_STATUS1 = 0x40;
constexpr uint8_t REG_IRQ_STATUS3 = 0x42;
constexpr uint8_t REG_IRQ_MASK3 = 0x45;
constexpr uint8_t REG_BTN_CFG_1 = 0x49;

constexpr uint8_t PWR_CFG_ENABLE_MASK = 0x17; // CHG_EN | DCDC_EN | LDO_EN | LED_EN
constexpr uint8_t PWR_CFG_BOOST_EN = (1U << 3);
constexpr uint8_t GPIO1_MODE_BIT = (1U << 1);
constexpr uint8_t GPIO1_FUNC_MASK = (3U << 2);
constexpr uint8_t GPIO1_FUNC_IRQ = (1U << 2);
constexpr uint8_t BTN_CFG1_SINGLE_RST_DIS = (1U << 0);
constexpr uint8_t IRQ_BTN_SINGLE_CLICK = (1U << 0);
constexpr uint8_t SYS_CMD_SHUTDOWN = 0xA1;
constexpr uint16_t USB_VBUS_THRESHOLD_MV = 4000;

bool s_ready = false;
bool s_fastCharge = false;

bool writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(M5PM1_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool readRegs(uint8_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(M5PM1_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(M5PM1_I2C_ADDR), static_cast<uint8_t>(len), static_cast<uint8_t>(true));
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
    if (!readRegs(reg, &val, 1)) {
        return false;
    }
    val = static_cast<uint8_t>((val & static_cast<uint8_t>(~clearMask)) | setMask);
    return writeReg(reg, val);
}

bool readU16Le(uint8_t reg, uint16_t &val) {
    uint8_t buf[2] = {};
    if (!readRegs(reg, buf, sizeof(buf))) {
        return false;
    }
    val = static_cast<uint16_t>(buf[0]) | (static_cast<uint16_t>(buf[1]) << 8);
    return true;
}

} // namespace

namespace M5pm1 {

bool begin() {
    uint8_t devId[4] = {};
    bool ok = false;
    for (int retry = 0; retry < 3; ++retry) {
        if (readRegs(REG_DEVICE_ID, devId, sizeof(devId))) {
            ok = true;
            break;
        }
        delay(1);
    }
    if (!ok) {
        return false;
    }

    // Disable I2C idle sleep and watchdog so PMIC remains responsive across boots.
    if (!writeReg(REG_I2C_CFG, 0x00) || !writeReg(REG_WDT_CNT, 0x00)) {
        return false;
    }

    if (!updateBits(REG_PWR_CFG, PWR_CFG_ENABLE_MASK, PWR_CFG_BOOST_EN)) {
        return false;
    }

    // Configure PM1 GPIO2 (CHG_STAT) as plain GPIO input.
    updateBits(REG_GPIO_FUNC0, 0x00, 0x30U);
    updateBits(REG_GPIO_MODE, 0x00, 0x04U);

    // Default charge current: 185 mA (GPIO3 Hi-Z input).
    updateBits(REG_GPIO_FUNC0, 0x00, 0xC0U);
    updateBits(REG_GPIO_MODE, 0x00, 0x08U);
    s_fastCharge = false;

    // PYG1 drives the C152 IRQ line. Without an IRQ GPIO, the PMIC clears its click flags.
    if (!updateBits(REG_GPIO_MODE, 0x00U, GPIO1_MODE_BIT) ||
        !updateBits(REG_GPIO_FUNC0, GPIO1_FUNC_IRQ, GPIO1_FUNC_MASK) ||
        !updateBits(REG_BTN_CFG_1, BTN_CFG1_SINGLE_RST_DIS, 0x00U) ||
        !updateBits(REG_IRQ_MASK3, 0x00U, IRQ_BTN_SINGLE_CLICK) ||
        !writeReg(REG_IRQ_STATUS3, static_cast<uint8_t>(~IRQ_BTN_SINGLE_CLICK))) {
        Serial.println("[PMIC] Red button IRQ setup failed");
    }

    s_ready = true;
    Serial.printf("[PMIC] M5PM1 ready (id=0x%02X model=0x%02X)\n", devId[0], devId[1]);
    return true;
}

bool readBatteryMillivolts(uint16_t &mv) {
    if (!s_ready) {
        return false;
    }
    return readU16Le(REG_VBAT_L, mv);
}

bool readVbusMillivolts(uint16_t &mv) {
    if (!s_ready) {
        return false;
    }
    return readU16Le(REG_VIN_L, mv);
}

bool isUsbPowerPresent() {
    uint16_t vbusMv = 0;
    return readVbusMillivolts(vbusMv) && vbusMv > USB_VBUS_THRESHOLD_MV;
}

bool setFastCharge(bool fast425mA) {
    if (!s_ready) {
        return false;
    }
    // PM1 GPIO3 (CHG_PROG): driven push-pull LOW = 425 mA, Hi-Z input = 185 mA default.
    if (!updateBits(REG_GPIO_FUNC0, 0x00, 0xC0U)) {
        return false;
    }
    bool ok = false;
    if (fast425mA) {
        ok = updateBits(REG_GPIO_DRV, 0x00, 0x08U) &&
             updateBits(REG_GPIO_OUT, 0x00, 0x08U) &&
             updateBits(REG_GPIO_MODE, 0x08U, 0x00);
    } else {
        ok = updateBits(REG_GPIO_MODE, 0x00, 0x08U);
    }
    if (ok) {
        s_fastCharge = fast425mA;
    }
    return ok;
}

bool isFastChargeEnabled() {
    return s_fastCharge;
}

bool enableMotionWake() {
    if (!s_ready) {
        return false;
    }
    // Configure PM1 GPIO0 (PYG0 shared RTC/IMU INT) as input and clear stale wake flags.
    const bool ok = updateBits(REG_GPIO_FUNC0, 0x00, 0x03U) &&
                    updateBits(REG_GPIO_MODE, 0x00, 0x01U) &&
                    writeReg(REG_WAKE_SRC, 0x00) &&
                    writeReg(REG_IRQ_STATUS1, 0x00);
    return ok;
}

bool consumeSingleClick() {
    if (!s_ready) {
        return false;
    }
    uint8_t status = 0;
    if (!readRegs(REG_IRQ_STATUS3, &status, 1)) {
        return false;
    }
    if ((status & IRQ_BTN_SINGLE_CLICK) == 0U) {
        return false;
    }
    // M5PM1 IRQ status registers use write-0-to-clear; clear only bit 0.
    return writeReg(REG_IRQ_STATUS3, static_cast<uint8_t>(~IRQ_BTN_SINGLE_CLICK));
}

bool powerOff() {
    if (!s_ready) {
        return false;
    }
    return writeReg(REG_SYS_CMD, SYS_CMD_SHUTDOWN);
}

} // namespace M5pm1

#endif // KAIROS_BOARD_M5STACK_C152
