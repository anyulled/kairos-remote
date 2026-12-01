#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>
#include <lvgl.h>

#include "board_pins.h"
#include "audio/haptic_click.h"
#if KAIROS_HAS_MIC
#include "audio/mic_voice_cue.h"
#endif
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
#if KAIROS_HAS_TCA9554
#include "drivers/tca9554.h"
#endif
#include "power/power_manager.h"
#if KAIROS_HAS_DEVICE_SCREEN
#include "ui/screen_device.h"
#endif
#include "ui/nav_math.h"
#include "ui/screen_nav.h"
#include "ui/screen_stage.h"
#include "ui/screen_timer.h"
#include "ui/ui_manager.h"

namespace {

bool s_lastBleConnected = false;
#if KAIROS_HAS_IMU
constexpr int64_t IMU_POLL_INTERVAL_US = 50000LL;
Kairos::ImuGestureEngine s_imuEngine;
int64_t s_lastImuPollUs = 0;
bool s_lastFaceDown = false;
#endif
#if KAIROS_HAS_AMOLED_GLANCE || KAIROS_HAS_DEVICE_SCREEN
constexpr int64_t UI_AUX_REFRESH_US = 250000LL;
int64_t s_lastAuxRefreshUs = 0;
#endif

void onTouchActivity(int16_t x, int16_t y, bool pressed) {
    (void)x;
    (void)y;
    if (pressed) {
        PowerManager::notifyTouchActivity();
    }
}

} // namespace

void setup() {
#if KAIROS_HAS_POWER_HOLD
    // Latch battery power immediately on battery boot.
    pinMode(PIN_POWER_HOLD, OUTPUT);
    digitalWrite(PIN_POWER_HOLD, HIGH);
#endif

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
#if KAIROS_HAS_TCA9554
    if (!Tca9554::begin()) {
        Serial.println("[KAIROS] ERROR: TCA9554 init failed");
    }
#endif
#if KAIROS_HAS_RTC
    if (!RtcRx8130::begin()) {
        Serial.println("[KAIROS] WARNING: RX8130CE init failed");
    }
#endif
#if KAIROS_HAS_IMU
    if (!ImuBmi270::begin()) {
        Serial.println("[KAIROS] WARNING: BMI270 init failed");
    }
    s_imuEngine.reset(esp_timer_get_time());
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

    UiManager::begin();
    ScreenNav::create(UiManager::getTile(0));
    ScreenStage::create(UiManager::getTile(1));
    ScreenTimer::create(UiManager::getTile(2));
#if KAIROS_HAS_DEVICE_SCREEN
    ScreenDevice::create(UiManager::getTile(3));
#endif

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
#if KAIROS_HAS_MIC
    MicVoiceCue::update();
#endif

    const int64_t nowUs = esp_timer_get_time();
#if KAIROS_HAS_IMU
    if ((nowUs - s_lastImuPollUs) >= IMU_POLL_INTERVAL_US) {
        s_lastImuPollUs = nowUs;
        if (ScreenDevice::isImuFeaturesEnabled()) {
            float ax = 0.0f;
            float ay = 0.0f;
            float az = 0.0f;
            if (ImuBmi270::readAccelG(ax, ay, az)) {
                const Kairos::ImuStepResult imu =
                    s_imuEngine.update(ax, ay, az, nowUs, PowerManager::isDimmed());
                if (imu.raiseToWake) {
                    PowerManager::notifyTouchActivity();
                }
                if (imu.flipChanged) {
                    DisplayCo5300::setFlipped180(imu.targetFlipped);
                    TouchStopwatch::setFlipped180(imu.targetFlipped);
                }
                if (imu.faceDown != s_lastFaceDown) {
                    s_lastFaceDown = imu.faceDown;
                    TouchStopwatch::setFaceDownLocked(imu.faceDown);
                    if (imu.faceDown) {
                        DisplayHal::setBrightness(DIM_BRIGHTNESS_PCT);
                        UiManager::setGlanceMode(true);
                    } else if (!PowerManager::isDimmed()) {
                        UiManager::setGlanceMode(false);
                        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
                    }
                }
            }
        } else if (s_lastFaceDown) {
            s_lastFaceDown = false;
            TouchStopwatch::setFaceDownLocked(false);
            if (!PowerManager::isDimmed()) {
                UiManager::setGlanceMode(false);
                DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
            }
        }
    }
#endif

    PowerManager::update(bleNow);

#if KAIROS_HAS_AMOLED_GLANCE || KAIROS_HAS_DEVICE_SCREEN
    if ((nowUs - s_lastAuxRefreshUs) >= UI_AUX_REFRESH_US) {
        s_lastAuxRefreshUs = nowUs;
#if KAIROS_HAS_AMOLED_GLANCE
        if (PowerManager::isDimmed() || s_lastFaceDown) {
            char timerBuf[8] = {};
            char clockBuf[8] = "";
            ScreenTimer::getFormattedRemaining(timerBuf, sizeof(timerBuf));
#if KAIROS_HAS_RTC
            uint8_t hr = 0;
            uint8_t mn = 0;
            uint8_t sec = 0;
            if (RtcRx8130::getTime(hr, mn, sec)) {
                KairosMath::formatClockHHMM(hr, mn, clockBuf, sizeof(clockBuf));
            }
#endif
            UiManager::updateGlance(timerBuf, clockBuf,
                                    ScreenTimer::isWarningAmber(),
                                    ScreenTimer::isExpired(),
                                    bleNow,
                                    TouchStopwatch::isTouchLocked());
        }
#endif
#if KAIROS_HAS_DEVICE_SCREEN
        if (UiManager::getActiveTileIndex() == 3) {
            ScreenDevice::refreshTelemetry();
        }
#endif
    }
#else
    (void)nowUs;
#endif

    lv_timer_handler();
    delay(5);
}
