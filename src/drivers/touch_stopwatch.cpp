#include "drivers/touch_stopwatch.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>

#include "board_pins.h"

namespace {

constexpr uint32_t TP_IDLE_RELEASE_US = 60000;

// CST820B / CST816S registers (0x15)
constexpr uint8_t CST820_REG_GESTURE_ID = 0x01;
constexpr uint8_t CST820_REG_CHIP_ID = 0xA7;
constexpr uint8_t CST820_REG_FW_VER = 0xA9;

// CST9217 registers (0x5A)
constexpr uint16_t CST9217_REG_DATA = 0xD000;
constexpr uint16_t CST9217_REG_DEBUG_MODE = 0xD101;
constexpr uint16_t CST9217_REG_NORMAL_MODE = 0xD109;
constexpr uint16_t CST9217_REG_CHECKCODE = 0xD1FC;
constexpr uint16_t CST9217_REG_CHIP_TYPE = 0xD204;
constexpr uint8_t CST9217_EVENT_PRESSED = 0x06;
constexpr size_t CST9217_REPORT_LEN = 15;

enum class TouchModel : uint8_t {
    CST820 = 0,
    CST9217,
};

volatile bool s_irqFlag = false;
TouchModel s_model = TouchModel::CST820;
bool s_cst9217Inited = false;
int16_t s_lastX = LCD_WIDTH / 2;
int16_t s_lastY = LCD_HEIGHT / 2;
int64_t s_lastTouchUs = 0;
bool s_isDown = false;
bool s_logSerial = false;
bool s_flipped180 = false;
bool s_userLocked = false;
bool s_faceDownLocked = false;
TouchStopwatch::ActivityCallback s_activityCb = nullptr;

void IRAM_ATTR onTouchIrq() {
    s_irqFlag = true;
}

bool probeI2c(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission(true) == 0;
}

bool readRegs8(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(addr), static_cast<uint8_t>(len), static_cast<uint8_t>(true));
    if (received != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool writeReg16(uint8_t addr, uint16_t reg) {
    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFF));
    return Wire.endTransmission(true) == 0;
}

bool readRegs16(uint8_t addr, uint16_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFF));
    if (Wire.endTransmission(true) != 0) {
        return false;
    }
    const size_t received = Wire.requestFrom(
        static_cast<uint8_t>(addr), static_cast<uint8_t>(len), static_cast<uint8_t>(true));
    if (received != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool ackCst9217Read() {
    Wire.beginTransmission(TOUCH_CST9217_I2C_ADDR);
    Wire.write(0xD0);
    Wire.write(0x00);
    Wire.write(0xAB);
    return Wire.endTransmission(true) == 0;
}

bool initCst9217() {
    if (s_cst9217Inited) {
        return true;
    }
    if (!writeReg16(TOUCH_CST9217_I2C_ADDR, CST9217_REG_DEBUG_MODE)) {
        return false;
    }
    delay(10);

    uint8_t data[4] = {};
    if (!readRegs16(TOUCH_CST9217_I2C_ADDR, CST9217_REG_CHECKCODE, data, sizeof(data)) ||
        data[2] != 0xCA || data[3] != 0xCA) {
        return false;
    }

    if (!readRegs16(TOUCH_CST9217_I2C_ADDR, CST9217_REG_CHIP_TYPE, data, sizeof(data))) {
        return false;
    }
    const uint16_t chipType =
        static_cast<uint16_t>(data[2]) | (static_cast<uint16_t>(data[3]) << 8);
    if (chipType != 0x9217U) {
        return false;
    }

    if (!writeReg16(TOUCH_CST9217_I2C_ADDR, CST9217_REG_NORMAL_MODE)) {
        return false;
    }
    delay(5);
    s_cst9217Inited = true;
    return true;
}

void updateTouchState(bool pressed, int16_t rx, int16_t ry, int64_t nowUs) {
    if (pressed) {
        if (s_flipped180) {
            rx = static_cast<int16_t>((LCD_WIDTH - 1) - rx);
            ry = static_cast<int16_t>((LCD_HEIGHT - 1) - ry);
        }
        s_lastX = rx;
        s_lastY = ry;
        s_lastTouchUs = nowUs;
        if (!s_isDown && s_logSerial) {
            Serial.printf("[TOUCH] DOWN x=%d y=%d\n", s_lastX, s_lastY);
        }
        s_isDown = true;
        if (s_activityCb) {
            s_activityCb(s_lastX, s_lastY, true);
        }
    } else if (s_isDown) {
        s_isDown = false;
        if (s_logSerial) {
            Serial.printf("[TOUCH] UP x=%d y=%d\n", s_lastX, s_lastY);
        }
        if (s_activityCb) {
            s_activityCb(s_lastX, s_lastY, false);
        }
    }
}

void lvglTouchReadCb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    (void)drv;
    int16_t x = 0;
    int16_t y = 0;
    const bool pressed = TouchStopwatch::readPoint(x, y);
    data->point.x = x;
    data->point.y = y;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

} // namespace

namespace TouchStopwatch {

bool begin() {
    pinMode(PIN_TOUCH_INT, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_TOUCH_INT), onTouchIrq, FALLING);

    bool answered = false;
    for (int retry = 0; retry < 8 && !answered; ++retry) {
        if (retry > 0) {
            delay(10);
        }
        if (probeI2c(TOUCH_CST820_I2C_ADDR)) {
            s_model = TouchModel::CST820;
            answered = true;
        } else if (probeI2c(TOUCH_CST9217_I2C_ADDR)) {
            s_model = TouchModel::CST9217;
            answered = true;
        }
    }

    if (!answered) {
        s_model = TouchModel::CST820;
        Serial.println("[TOUCH] WARNING: StopWatch touch controller did not ACK; defaulting to CST820");
        return false;
    }

    if (s_model == TouchModel::CST9217) {
        const bool ok = initCst9217();
        Serial.printf("[TOUCH] CST9217 @ 0x5A %s\n", ok ? "ready" : "init pending");
        return ok;
    }

    uint8_t chipId = 0;
    uint8_t fwVer = 0;
    const bool chipOk = readRegs8(TOUCH_CST820_I2C_ADDR, CST820_REG_CHIP_ID, &chipId, 1);
    const bool fwOk = readRegs8(TOUCH_CST820_I2C_ADDR, CST820_REG_FW_VER, &fwVer, 1);
    if (chipOk && fwOk) {
        Serial.printf("[TOUCH] CST820B chip=0x%02X fw=0x%02X\n", chipId, fwVer);
        return true;
    }
    Serial.println("[TOUCH] CST820B @ 0x15 ready");
    return true;
}

bool readPoint(int16_t &x, int16_t &y) {
    if (s_userLocked || s_faceDownLocked) {
        s_irqFlag = false;
        s_isDown = false;
        x = s_lastX;
        y = s_lastY;
        return false;
    }

    const int64_t nowUs = esp_timer_get_time();

    if (s_irqFlag || s_isDown || digitalRead(PIN_TOUCH_INT) == LOW) {
        s_irqFlag = false;
        bool readOk = false;
        bool pressed = false;
        int16_t rx = 0;
        int16_t ry = 0;

        if (s_model == TouchModel::CST9217) {
            if (s_cst9217Inited || initCst9217()) {
                uint8_t raw[CST9217_REPORT_LEN] = {};
                readOk = readRegs16(TOUCH_CST9217_I2C_ADDR, CST9217_REG_DATA, raw, sizeof(raw));
                ackCst9217Read();
                if (readOk && raw[6] == 0xAB && raw[0] != 0xAB && raw[0] != 0) {
                    const uint8_t slots = raw[5] & 0x7FU;
                    if (slots > 0 && (raw[0] & 0x0FU) == CST9217_EVENT_PRESSED) {
                        rx = static_cast<int16_t>((static_cast<uint16_t>(raw[1]) << 4) | (raw[3] >> 4));
                        ry = static_cast<int16_t>((static_cast<uint16_t>(raw[2]) << 4) | (raw[3] & 0x0FU));
                        if (rx >= 0 && rx < LCD_WIDTH && ry >= 0 && ry < LCD_HEIGHT) {
                            pressed = true;
                        }
                    }
                }
            }
        } else {
            uint8_t raw[6] = {};
            readOk = readRegs8(TOUCH_CST820_I2C_ADDR, CST820_REG_GESTURE_ID, raw, sizeof(raw));
            if (readOk) {
                const uint8_t points = raw[1];
                const uint8_t event = raw[2] >> 6;
                rx = static_cast<int16_t>(((raw[2] & 0x0F) << 8) | raw[3]);
                ry = static_cast<int16_t>(((raw[4] & 0x0F) << 8) | raw[5]);
                if (points > 0 && event != 1 && rx >= 0 && rx < LCD_WIDTH && ry >= 0 && ry < LCD_HEIGHT) {
                    pressed = true;
                }
            }
        }

        if (readOk) {
            updateTouchState(pressed, rx, ry, nowUs);
        } else if (s_isDown && (nowUs - s_lastTouchUs) >= TP_IDLE_RELEASE_US) {
            updateTouchState(false, s_lastX, s_lastY, nowUs);
        }
    } else if (s_isDown && (nowUs - s_lastTouchUs) >= TP_IDLE_RELEASE_US) {
        updateTouchState(false, s_lastX, s_lastY, nowUs);
    }

    x = s_lastX;
    y = s_lastY;
    return s_isDown;
}

void setActivityCallback(ActivityCallback cb) {
    s_activityCb = cb;
}

void setSerialLogEnabled(bool enabled) {
    s_logSerial = enabled;
}

void setFlipped180(bool flipped) {
    s_flipped180 = flipped;
}

void setTouchLocked(bool locked) {
    s_userLocked = locked;
    if (locked) {
        s_isDown = false;
        s_irqFlag = false;
    }
}

void setFaceDownLocked(bool locked) {
    s_faceDownLocked = locked;
    if (locked) {
        s_isDown = false;
        s_irqFlag = false;
    }
}

bool isUserLocked() {
    return s_userLocked;
}

bool isTouchLocked() {
    return s_userLocked || s_faceDownLocked;
}

lv_indev_t *registerLvglTouch(uint8_t scrollLimit, uint8_t scrollThrow) {
    static lv_indev_drv_t indevDrv;
    lv_indev_drv_init(&indevDrv);
    indevDrv.type = LV_INDEV_TYPE_POINTER;
    indevDrv.read_cb = lvglTouchReadCb;
    indevDrv.scroll_limit = scrollLimit;
    indevDrv.scroll_throw = scrollThrow;
    return lv_indev_drv_register(&indevDrv);
}

} // namespace TouchStopwatch

#endif // KAIROS_BOARD_M5STACK_C152
