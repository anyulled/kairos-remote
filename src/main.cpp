#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lvgl.h>

#include "board_pins.h"
#include "audio/haptic_click.h"
#include "ble/hid_keyboard.h"
#include "drivers/board_hal.h"
#if KAIROS_HAS_IMU
#include "drivers/imu_bmi270.h"
#include "drivers/imu_logic.h"
#endif
#if KAIROS_HAS_M5IOE1
#include "drivers/m5ioe1.h"
#endif
#if KAIROS_HAS_M5PM1
#include "drivers/m5pm1.h"
#endif
#if KAIROS_HAS_RTC
#include "drivers/rtc_rx8130.h"
#endif
#if KAIROS_HAS_SIDE_BUTTONS
#include "drivers/stopwatch_buttons.h"
#endif
#include "power/power_manager.h"
#include "ui/i18n.h"
#include "ui/nav_math.h"
#include "ui/screen_about.h"
#include "ui/screen_device.h"
#include "ui/screen_nav.h"
#include "ui/screen_stage.h"
#include "ui/screen_timer.h"
#include "ui/ui_manager.h"

namespace {

bool s_lastBleConnected = false;
#if KAIROS_HAS_AMOLED_GLANCE
bool s_lastGlanceActive = false;
#endif
#if KAIROS_HAS_IMU
Kairos::ImuGestureEngine s_imuEngine;
constexpr int64_t IMU_POLL_US = 50000LL;
int64_t s_lastImuPollUs = 0;
#endif
constexpr int64_t UI_AUX_REFRESH_US = 250000LL;
int64_t s_lastAuxRefreshUs = 0;

void onTouchActivity(int16_t x, int16_t y, bool pressed) {
    (void)x;
    (void)y;
    if (pressed) {
        PowerManager::notifyTouchActivity();
    }
}

void onLanguageChanged() {
    ScreenNav::refreshLanguage();
    ScreenStage::refreshLanguage();
    ScreenTimer::refreshLanguage();
    ScreenDevice::refreshLanguage();
    ScreenAbout::refreshLanguage();
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("[KAIROS] Booting Kairos-remote...");
    Serial.printf("[KAIROS] Board: %s | PSRAM: %u bytes\n",
                  KAIROS_BOARD_NAME,
                  static_cast<unsigned>(ESP.getPsramSize()));

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
#if KAIROS_HAS_M5PM1
    if (!M5pm1::begin()) {
        Serial.println("[KAIROS] ERROR: M5PM1 init failed");
    }
#endif
#if KAIROS_HAS_M5IOE1
    if (!M5ioe1::begin()) {
        Serial.println("[KAIROS] ERROR: M5IOE1 init failed");
    }
#endif
#if KAIROS_HAS_IMU
    if (!ImuBmi270::begin()) {
        Serial.println("[KAIROS] WARNING: BMI270 IMU init failed");
    }
    s_imuEngine.reset(esp_timer_get_time());
    s_lastImuPollUs = esp_timer_get_time();
#endif
#if KAIROS_HAS_RTC
    if (!RtcRx8130::begin()) {
        Serial.println("[KAIROS] WARNING: RX8130CE init failed");
    }
#endif
#if KAIROS_HAS_SIDE_BUTTONS
    StopwatchButtons::begin();
#endif

    if (!DisplayHal::begin()) {
        Serial.println("[KAIROS] ERROR: Display init failed");
    }

    TouchHal::begin();
    TouchHal::setActivityCallback(onTouchActivity);
    HapticAudio::begin();
    BleHidKeyboard::begin("Kairos-remote");

    lv_init();
    DisplayHal::registerLvglDisplay();
    TouchHal::registerLvglTouch(TOUCH_SCROLL_LIMIT, TOUCH_SCROLL_THROW);

    I18n::begin();
    I18n::setOnChangeCallback(onLanguageChanged);

    UiManager::begin();
    ScreenNav::create(UiManager::getTile(0));
    ScreenStage::create(UiManager::getTile(1));
    ScreenTimer::create(UiManager::getTile(2));
    ScreenDevice::create(UiManager::getTile(3));
    ScreenAbout::create(UiManager::getTile(4));

    PowerManager::begin();

    s_lastBleConnected = BleHidKeyboard::isConnected();
    UiManager::updateBleStatus(s_lastBleConnected);
    Serial.println("[KAIROS] Firmware ready");
}

void loop() {
    const bool bleNow = BleHidKeyboard::isConnected();
    if (bleNow != s_lastBleConnected) {
        s_lastBleConnected = bleNow;
        UiManager::updateBleStatus(bleNow);
    }

    HapticAudio::update();
#if KAIROS_HAS_SIDE_BUTTONS
    StopwatchButtons::update();
#endif

    PowerManager::update(bleNow);

    const int64_t nowUs = esp_timer_get_time();
#if KAIROS_HAS_IMU
    if ((nowUs - s_lastImuPollUs) >= IMU_POLL_US && ImuBmi270::isEnabled()) {
        s_lastImuPollUs = nowUs;
        float ax = 0.0f;
        float ay = 0.0f;
        float az = 0.0f;
        if (ImuBmi270::readAccelG(ax, ay, az)) {
            const Kairos::ImuStepResult imuRes =
                s_imuEngine.update(ax, ay, az, nowUs, PowerManager::isDimmed());
            if (imuRes.enterGlance) {
                PowerManager::setGlance(true);
            } else if (imuRes.exitGlance) {
                PowerManager::setGlance(false);
            }
        }
    }
#endif
#if KAIROS_HAS_AMOLED_GLANCE
    const bool glanceNow = UiManager::isGlanceActive();
    const bool glanceEntered = glanceNow && !s_lastGlanceActive;
    s_lastGlanceActive = glanceNow;
    if (glanceEntered || (nowUs - s_lastAuxRefreshUs) >= UI_AUX_REFRESH_US) {
#else
    if ((nowUs - s_lastAuxRefreshUs) >= UI_AUX_REFRESH_US) {
#endif
        s_lastAuxRefreshUs = nowUs;
#if KAIROS_HAS_AMOLED_GLANCE
        if (UiManager::isGlanceActive()) {
            char timerBuf[8] = {};
            char dateTimeBuf[32] = "";
            ScreenTimer::getFormattedRemaining(timerBuf, sizeof(timerBuf));
#if KAIROS_HAS_RTC
            RtcRx8130::RtcDateTime dt = {};
            if (RtcRx8130::getDateTime(dt)) {
                Kairos::formatDateTimeGlance(
                    I18n::getLanguage(), dt.year, dt.month, dt.day, dt.hour, dt.minute,
                    dateTimeBuf, sizeof(dateTimeBuf));
            }
#endif
            const bool timerSet = ScreenTimer::isTimerSet() || ScreenTimer::isExpired();
            UiManager::updateGlance(timerSet, timerBuf, dateTimeBuf,
                                    ScreenTimer::isWarningAmber(),
                                    ScreenTimer::isExpired(),
                                    bleNow);
        }
#endif
        if (UiManager::getActiveTileIndex() == 3) {
            ScreenDevice::refreshTelemetry();
        }
    }

    const uint32_t nextMs = lv_timer_handler();
    const uint32_t sleepMs = (nextMs > 5U) ? 5U : ((nextMs < 1U) ? 1U : nextMs);
    vTaskDelay(pdMS_TO_TICKS(sleepMs));
}
