#include "power/power_manager.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_timer.h>

#include "board_pins.h"
#include "ble/hid_keyboard.h"
#include "drivers/board_hal.h"
#if KAIROS_HAS_IMU
#include "drivers/imu_bmi270.h"
#endif
#if KAIROS_HAS_M5IOE1
#include "drivers/m5ioe1.h"
#endif
#if KAIROS_HAS_M5PM1
#include "drivers/m5pm1.h"
#endif
#include "power/power_state.h"
#include "ui/ui_manager.h"

namespace {

#if KAIROS_HAS_AMOLED_GLANCE
constexpr uint8_t GLANCE_BRIGHTNESS_PCT = 25;
#endif
Kairos::PowerPolicy s_policy;

float readRawBatteryMv() {
    uint16_t mv = 0;
    if (M5pm1::readBatteryMillivolts(mv) && mv > 0) {
        return static_cast<float>(mv);
    }
    const uint16_t prevMv = s_policy.batteryMillivolts();
    return (prevMv > 0) ? static_cast<float>(prevMv) : 4000.0f;
}

void publishBattery() {
    const uint8_t pct = s_policy.batteryPercent();
    const bool charging = M5pm1::isUsbPowerPresent();
    UiManager::updateBattery(pct, charging);
    BleHidKeyboard::setBatteryLevel(pct);
}

} // namespace

namespace PowerManager {

void begin() {
    pinMode(PIN_WAKE_BTN, INPUT);
    s_policy.reset(esp_timer_get_time(), readRawBatteryMv());
    publishBattery();
}

void notifyTouchActivity() {
    if (s_policy.notifyTouch(esp_timer_get_time())) {
#if KAIROS_HAS_AMOLED_GLANCE
        UiManager::setGlanceMode(false);
#endif
        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
    }
}

void notifyGlanceActivity() {
    s_policy.keepAliveWithoutWake(esp_timer_get_time());
}

bool toggleGlance() {
    const bool dimmed = s_policy.toggleDimmed(esp_timer_get_time());
#if KAIROS_HAS_AMOLED_GLANCE
    if (dimmed) {
        DisplayHal::setBrightness(GLANCE_BRIGHTNESS_PCT);
        UiManager::setGlanceMode(true);
    } else {
        UiManager::setGlanceMode(false);
        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
    }
#else
    DisplayHal::setBrightness(dimmed ? DIM_BRIGHTNESS_PCT : FULL_BRIGHTNESS_PCT);
#endif
    return dimmed;
}

void setGlance(bool active) {
    s_policy.setDimmed(active, esp_timer_get_time());
    if (active) {
        DisplayHal::setBrightness(GLANCE_BRIGHTNESS_PCT);
        UiManager::setGlanceMode(true);
    } else {
        UiManager::setGlanceMode(false);
        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
    }
}

bool isDimmed() {
    return s_policy.isDimmed();
}

void update(bool bleConnected) {
    const Kairos::PowerStepResult step = s_policy.evaluate(esp_timer_get_time(), bleConnected);

    if (step.batterySampleDue) {
        s_policy.recordBatterySample(readRawBatteryMv());
        publishBattery();
    }

    if (step.brightnessChanged) {
#if KAIROS_HAS_AMOLED_GLANCE
        DisplayHal::setBrightness(GLANCE_BRIGHTNESS_PCT);
        UiManager::setGlanceMode(true);
#else
        DisplayHal::setBrightness(step.targetBrightnessPct);
#endif
    }

    if (step.enterDeepSleep) {
        Serial.println("[POWER] Idle timeout reached without BLE; entering Deep Sleep");
        enterDeepSleep();
    }
}

uint8_t getBatteryPercent() {
    return s_policy.batteryPercent();
}

uint16_t getBatteryMillivolts() {
    return s_policy.batteryMillivolts();
}

[[noreturn]] void enterDeepSleep() {
#if KAIROS_HAS_IMU
    ImuBmi270::enterLowPower();
#endif
#if KAIROS_HAS_M5PM1
    M5pm1::enableMotionWake();
#endif
    DisplayHal::enterSleep();
#if KAIROS_HAS_M5IOE1
    M5ioe1::setVibration(0);
    M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, false);
    M5ioe1::digitalWrite(IOE1_PIN_AU_EN, false);
    M5ioe1::digitalWrite(IOE1_PIN_L3B_EN, false);
#endif
    BleHidKeyboard::end();

    const gpio_num_t wakePin = static_cast<gpio_num_t>(PIN_WAKE_BTN);
    rtc_gpio_init(wakePin);
    rtc_gpio_set_direction(wakePin, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_en(wakePin);
    rtc_gpio_pulldown_dis(wakePin);
    esp_sleep_enable_ext0_wakeup(wakePin, 0); // Active LOW

    Serial.flush();
    esp_deep_sleep_start();
}

} // namespace PowerManager
