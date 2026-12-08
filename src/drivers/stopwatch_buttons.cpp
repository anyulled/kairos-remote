#include "drivers/stopwatch_buttons.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <esp_timer.h>

#include "audio/haptic_click.h"
#include "ble/hid_keyboard.h"
#include "board_pins.h"
#include "drivers/board_hal.h"
#include "drivers/button_logic.h"
#include "drivers/m5pm1.h"
#include "power/power_manager.h"
#include "ui/screen_timer.h"
#include "ui/ui_manager.h"

namespace {

constexpr int64_t PWR_BTN_POLL_US = 50000LL;
Kairos::DualButtonEngine s_engine;
int64_t s_lastPwrBtnPollUs = 0;

} // namespace

namespace StopwatchButtons {

void begin() {
    pinMode(PIN_BTN_A, INPUT); // External pull-up on C152
    pinMode(PIN_BTN_B, INPUT); // External pull-up on C152
    const bool rawA = (digitalRead(PIN_BTN_A) == LOW);
    const bool rawB = (digitalRead(PIN_BTN_B) == LOW);
    const int64_t nowUs = esp_timer_get_time();
    s_engine.reset(rawA, rawB, nowUs);
    s_lastPwrBtnPollUs = nowUs;
}

void update() {
    const int64_t nowUs = esp_timer_get_time();
    if ((nowUs - s_lastPwrBtnPollUs) >= PWR_BTN_POLL_US) {
        s_lastPwrBtnPollUs = nowUs;
        if (M5pm1::consumeSingleClick()) {
            const bool enteredGlance = PowerManager::toggleGlance();
            if (!enteredGlance) {
                s_engine.suppressRepeat();
            }
            HapticAudio::playStageClick();
        }
    }

    const bool rawA = (digitalRead(PIN_BTN_A) == LOW);
    const bool rawB = (digitalRead(PIN_BTN_B) == LOW);

    const Kairos::ButtonAction action = s_engine.update(rawA, rawB, nowUs);
    const bool glance = UiManager::isGlanceActive();
    const uint8_t tile = UiManager::getActiveTileIndex();
    const Kairos::StopwatchCommand cmd = Kairos::resolveStopwatchCommand(action, tile, glance);
    if (cmd == Kairos::StopwatchCommand::NONE) {
        return;
    }

    if (cmd == Kairos::StopwatchCommand::WAKE_FULL_UI) {
        s_engine.suppressRepeat();
        PowerManager::notifyTouchActivity();
        UiManager::setGlanceMode(false);
        DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
        HapticAudio::playStageClick();
        return;
    }

    if (cmd == Kairos::StopwatchCommand::GO_HOME_TILE) {
        PowerManager::notifyTouchActivity();
        if (glance) {
            UiManager::setGlanceMode(false);
            DisplayHal::setBrightness(FULL_BRIGHTNESS_PCT);
        }
        HapticAudio::playStageClick();
        UiManager::setActiveTile(0, true);
        return;
    }

    if (glance) {
        PowerManager::notifyGlanceActivity();
    } else {
        PowerManager::notifyTouchActivity();
    }

    switch (cmd) {
        case Kairos::StopwatchCommand::SLIDE_PREV:
            HapticAudio::playPrevClick();
            BleHidKeyboard::sendKey(KEY_LEFT_ARROW);
            break;
        case Kairos::StopwatchCommand::SLIDE_NEXT:
            HapticAudio::playClick();
            BleHidKeyboard::sendKey(KEY_SPACE);
            break;
        case Kairos::StopwatchCommand::STAGE_OVERVIEW:
            HapticAudio::playStageClick();
            BleHidKeyboard::sendKey(KEY_ESC);
            break;
        case Kairos::StopwatchCommand::STAGE_BLACKOUT:
            HapticAudio::playStageClick();
            BleHidKeyboard::sendChar('b');
            break;
        case Kairos::StopwatchCommand::STAGE_QUESTIONS:
            HapticAudio::playStageClick();
            BleHidKeyboard::sendChar('q');
            break;
        case Kairos::StopwatchCommand::STAGE_HOME:
            HapticAudio::playStageClick();
            BleHidKeyboard::sendKey(KEY_HOME);
            break;
        case Kairos::StopwatchCommand::STAGE_ENTER:
            HapticAudio::playStageClick();
            BleHidKeyboard::sendKey(KEY_RETURN);
            break;
        case Kairos::StopwatchCommand::TIMER_PLAY_PAUSE:
            s_engine.suppressRepeat();
            HapticAudio::playStageClick();
            ScreenTimer::primaryAction();
            break;
        case Kairos::StopwatchCommand::TIMER_SUB_1M:
            if (ScreenTimer::adjustMinutes(-1)) {
                HapticAudio::playPrevClick();
            }
            break;
        case Kairos::StopwatchCommand::TIMER_ADD_1M:
            if (ScreenTimer::adjustMinutes(1)) {
                HapticAudio::playClick();
            }
            break;
        case Kairos::StopwatchCommand::TIMER_LEFT_HOLD:
            if (ScreenTimer::resetToPreset()) {
                s_engine.suppressRepeat();
                HapticAudio::playStageClick();
            } else if (ScreenTimer::adjustMinutes(-1)) {
                HapticAudio::playPrevClick();
            }
            break;
        case Kairos::StopwatchCommand::GO_HOME_TILE:
        case Kairos::StopwatchCommand::WAKE_FULL_UI:
        case Kairos::StopwatchCommand::NONE:
            break;
    }
}

} // namespace StopwatchButtons

#endif // KAIROS_BOARD_M5STACK_C152
