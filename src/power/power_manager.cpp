#include "power/power_manager.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_timer.h>

#include "board_pins.h"
#include "ble/hid_keyboard.h"
#include "drivers/board_hal.h"
#include "drivers/imu_bmi270.h"
#include "drivers/m5ioe1.h"
#include "drivers/m5pm1.h"
#include "power/power_state.h"
#include "ui/ui_manager.h"

namespace {

uint8_t s_glanceBrightnessPct = 25U;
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

void applyConfig(uint16_t dimTimeoutSec, uint8_t glanceBrightnessPct, uint16_t sleepTimeoutMin) {
    s_policy.setTimeouts(dimTimeoutSec, sleepTimeoutMin);
    s_glanceBrightnessPct =
        (glanceBrightnessPct < 5U) ? 5U : ((glanceBrightnessPct > 80U) ? 80U : glanceBrightnessPct);
    if (s_policy.isDimmed()) {
        DisplayHal::setBrightness(s_glanceBrightnessPct);
    }
}

void setSleepInhibited(bool inhibited) {
    s_policy.setSleepInhibited(inhibited);
}

void notifyTouchActivity() {
    if (s_policy.notifyTouch(esp_timer_get_time())) {
        UiManager::setGlanceMode(false);
        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
    }
}

void notifyGlanceActivity() {
    s_policy.keepAliveWithoutWake(esp_timer_get_time());
}

bool toggleGlance() {
    const bool dimmed = s_policy.toggleDimmed(esp_timer_get_time());
    if (dimmed) {
        DisplayHal::setBrightness(s_glanceBrightnessPct);
        UiManager::setGlanceMode(true);
    } else {
        UiManager::setGlanceMode(false);
        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
    }
    return dimmed;
}

void setGlance(bool active) {
    s_policy.setDimmed(active, esp_timer_get_time());
    if (active) {
        DisplayHal::setBrightness(s_glanceBrightnessPct);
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
        DisplayHal::setBrightness(s_glanceBrightnessPct);
        UiManager::setGlanceMode(true);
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
    ImuBmi270::enterLowPower();
    M5pm1::enableMotionWake();
    DisplayHal::enterSleep();
    M5ioe1::setVibration(0);
    M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, false);
    M5ioe1::digitalWrite(IOE1_PIN_AU_EN, false);
    M5ioe1::digitalWrite(IOE1_PIN_L3B_EN, false);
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
