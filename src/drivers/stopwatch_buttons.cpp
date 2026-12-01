#include "drivers/stopwatch_buttons.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <esp_timer.h>

#include "audio/haptic_click.h"
#include "ble/hid_keyboard.h"
#include "board_pins.h"
#include "drivers/button_logic.h"
#include "drivers/display_co5300.h"
#include "drivers/touch_stopwatch.h"
#include "power/power_manager.h"
#include "ui/screen_timer.h"
#include "ui/ui_manager.h"

namespace {

Kairos::DualButtonEngine s_engine;

} // namespace

namespace StopwatchButtons {

void begin() {
    pinMode(PIN_BTN_A, INPUT); // External pull-up on C152
    pinMode(PIN_BTN_B, INPUT); // External pull-up on C152
    const bool rawA = (digitalRead(PIN_BTN_A) == LOW);
    const bool rawB = (digitalRead(PIN_BTN_B) == LOW);
    s_engine.reset(rawA, rawB, esp_timer_get_time());
}

void update() {
    const bool physA = (digitalRead(PIN_BTN_A) == LOW);
    const bool physB = (digitalRead(PIN_BTN_B) == LOW);
    const bool flipped = DisplayCo5300::isFlipped180();
    const bool logicalA = flipped ? physB : physA;
    const bool logicalB = flipped ? physA : physB;

    const Kairos::ButtonAction action = s_engine.update(logicalA, logicalB, esp_timer_get_time());
    switch (action) {
        case Kairos::ButtonAction::SHORT_B:
            PowerManager::notifyTouchActivity();
            HapticAudio::playClick();
            BleHidKeyboard::sendKey(KEY_SPACE);
            break;
        case Kairos::ButtonAction::SHORT_A:
            PowerManager::notifyTouchActivity();
            HapticAudio::playPrevClick();
            BleHidKeyboard::sendKey(KEY_LEFT_ARROW);
            break;
        case Kairos::ButtonAction::LONG_A:
            PowerManager::notifyTouchActivity();
            HapticAudio::playStageClick();
            BleHidKeyboard::sendChar('b');
            break;
        case Kairos::ButtonAction::LONG_B:
            PowerManager::notifyTouchActivity();
            HapticAudio::playStageClick();
            ScreenTimer::togglePlayPause();
            break;
        case Kairos::ButtonAction::COMBO_AB: {
            PowerManager::notifyTouchActivity();
            HapticAudio::playStageClick();
            const bool nextLocked = !TouchStopwatch::isUserLocked();
            TouchStopwatch::setTouchLocked(nextLocked);
            UiManager::updateLockStatus(nextLocked);
            break;
        }
        case Kairos::ButtonAction::NONE:
            break;
    }
}

} // namespace StopwatchButtons

#endif // KAIROS_BOARD_M5STACK_C152
