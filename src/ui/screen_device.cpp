#include "ui/screen_device.h"

#include "board_pins.h"

#if KAIROS_HAS_DEVICE_SCREEN

#include <Arduino.h>
#include <esp_timer.h>

#include "audio/haptic_click.h"
#include "audio/mic_voice_cue.h"
#include "drivers/board_hal.h"
#include "drivers/imu_bmi270.h"
#include "drivers/m5ioe1.h"
#include "drivers/m5pm1.h"
#include "drivers/rtc_rx8130.h"
#include "drivers/touch_stopwatch.h"
#include "power/power_manager.h"
#include "ui/nav_math.h"
#include "ui/ui_manager.h"

namespace {

constexpr int64_t POWER_OFF_HOLD_US = 1500000LL;

lv_obj_t *s_telemetryLbl = nullptr;
lv_obj_t *s_chargeBtn = nullptr;
lv_obj_t *s_chargeLbl = nullptr;
lv_obj_t *s_imuBtn = nullptr;
lv_obj_t *s_imuLbl = nullptr;
lv_obj_t *s_lockBtn = nullptr;
lv_obj_t *s_lockLbl = nullptr;
lv_obj_t *s_micBtn = nullptr;
lv_obj_t *s_micLbl = nullptr;
lv_obj_t *s_micBar = nullptr;
lv_obj_t *s_powerLbl = nullptr;

bool s_imuFeaturesEnabled = true;
int64_t s_powerHoldStartUs = 0;
bool s_powerOffTriggered = false;

bool isSwiping() {
    const lv_indev_t *indev = lv_indev_get_act();
    return indev && lv_indev_get_scroll_obj(indev) != nullptr;
}

void styleToggleBtn(lv_obj_t *btn, bool active, uint32_t activeHex = 0x0284C7) {
    if (!btn) {
        return;
    }
    lv_obj_set_style_bg_color(btn, lv_color_hex(active ? activeHex : 0x1E293B), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(active ? 0x38BDF8 : 0x475569), 0);
}

void onChargeClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    HapticAudio::playClick();
    M5pm1::setFastCharge(!M5pm1::isFastChargeEnabled());
    ScreenDevice::refreshTelemetry();
}

void onImuClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    HapticAudio::playClick();
    s_imuFeaturesEnabled = !s_imuFeaturesEnabled;
    ImuBmi270::setEnabled(s_imuFeaturesEnabled);
    ScreenDevice::refreshTelemetry();
}

void onLockClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    HapticAudio::playStageClick();
    const bool nextLocked = !TouchStopwatch::isUserLocked();
    TouchStopwatch::setTouchLocked(nextLocked);
    UiManager::updateLockStatus(nextLocked);
    ScreenDevice::refreshTelemetry();
}

void onMicClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    const bool nextEnabled = !MicVoiceCue::isEnabled();
    MicVoiceCue::setEnabled(nextEnabled);
    HapticAudio::playClick();
    ScreenDevice::refreshTelemetry();
}

void onPowerOffEvent(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    const int64_t nowUs = esp_timer_get_time();

    if (code == LV_EVENT_PRESSED) {
        s_powerHoldStartUs = nowUs;
        s_powerOffTriggered = false;
    } else if (code == LV_EVENT_PRESSING) {
        if (!isSwiping() && !s_powerOffTriggered && (nowUs - s_powerHoldStartUs) >= POWER_OFF_HOLD_US) {
            s_powerOffTriggered = true;
            HapticAudio::playStageClick();
            if (s_powerLbl) {
                lv_label_set_text(s_powerLbl, "POWERING OFF...");
            }
            delay(80);
            M5ioe1::setVibration(0);
            M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, false);
            M5ioe1::digitalWrite(IOE1_PIN_AU_EN, false);
            DisplayHal::enterSleep();
            M5ioe1::digitalWrite(IOE1_PIN_L3B_EN, false);
            M5pm1::powerOff();
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        s_powerOffTriggered = false;
    }
}

lv_obj_t *createToggleButton(lv_obj_t *parent, int16_t offX, int16_t offY,
                             lv_event_cb_t cb, lv_obj_t **outLabel) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 160, 68);
    lv_obj_align(btn, LV_ALIGN_CENTER, offX, offY);
    lv_obj_set_style_radius(btn, 34, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x0369A1), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x475569), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_SHORT_CLICKED, nullptr);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xF8FAFC), 0);
    lv_obj_center(lbl);
    *outLabel = lbl;
    return btn;
}

} // namespace

namespace ScreenDevice {

void create(lv_obj_t *parent) {
    s_telemetryLbl = lv_label_create(parent);
    lv_label_set_text(s_telemetryLbl, "RTC --:--  ·  ---- mV");
    lv_obj_set_style_text_font(s_telemetryLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_telemetryLbl, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(s_telemetryLbl, LV_ALIGN_CENTER, 0, -138);

    s_chargeBtn = createToggleButton(parent, -88, -58, onChargeClicked, &s_chargeLbl);
    s_imuBtn = createToggleButton(parent, 88, -58, onImuClicked, &s_imuLbl);
    s_lockBtn = createToggleButton(parent, -88, 26, onLockClicked, &s_lockLbl);
    s_micBtn = createToggleButton(parent, 88, 26, onMicClicked, &s_micLbl);

    s_micBar = lv_bar_create(parent);
    lv_obj_set_size(s_micBar, 220, 8);
    lv_obj_align(s_micBar, LV_ALIGN_CENTER, 0, 78);
    lv_bar_set_range(s_micBar, 0, 100);
    lv_bar_set_value(s_micBar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_micBar, lv_color_hex(0x1E293B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_micBar, lv_color_hex(0x38BDF8), LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_micBar, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_radius(s_micBar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);

    lv_obj_t *powerBtn = lv_btn_create(parent);
    lv_obj_set_size(powerBtn, 210, 52);
    lv_obj_align(powerBtn, LV_ALIGN_CENTER, 0, 124);
    lv_obj_set_style_radius(powerBtn, 26, 0);
    lv_obj_set_style_bg_color(powerBtn, lv_color_hex(0x7F1D1D), 0);
    lv_obj_set_style_bg_color(powerBtn, lv_color_hex(0xDC2626), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(powerBtn, 2, 0);
    lv_obj_set_style_border_color(powerBtn, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_shadow_width(powerBtn, 0, 0);
    lv_obj_add_flag(powerBtn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(powerBtn, onPowerOffEvent, LV_EVENT_ALL, nullptr);

    s_powerLbl = lv_label_create(powerBtn);
    lv_label_set_text(s_powerLbl, "HOLD 1.5s: POWER OFF");
    lv_obj_set_style_text_font(s_powerLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_powerLbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(s_powerLbl);

    lv_obj_t *swipeLbl = lv_label_create(parent);
    lv_label_set_text(swipeLbl, LV_SYMBOL_LEFT " Swipe");
    lv_obj_set_style_text_font(swipeLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(swipeLbl, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(swipeLbl, LV_ALIGN_BOTTOM_MID, 0, -20);

    refreshTelemetry();
}

void refreshTelemetry() {
    if (s_telemetryLbl) {
        char clkBuf[8] = "--:--";
        uint8_t hr = 0;
        uint8_t mn = 0;
        uint8_t sec = 0;
        if (RtcRx8130::getTime(hr, mn, sec)) {
            KairosMath::formatClockHHMM(hr, mn, clkBuf, sizeof(clkBuf));
        }
        const uint16_t mv = PowerManager::getBatteryMillivolts();
        const char *src = M5pm1::isUsbPowerPresent() ? "USB" : "BAT";
        lv_label_set_text_fmt(s_telemetryLbl, "%s | %u mV | %s", clkBuf, mv, src);
    }

    const bool fastChg = M5pm1::isFastChargeEnabled();
    if (s_chargeLbl) {
        lv_label_set_text(s_chargeLbl, fastChg ? "CHG\n425mA" : "CHG\n185mA");
    }
    styleToggleBtn(s_chargeBtn, fastChg, 0x065F46);

    if (s_imuLbl) {
        lv_label_set_text(s_imuLbl, s_imuFeaturesEnabled ? "IMU\nON" : "IMU\nOFF");
    }
    styleToggleBtn(s_imuBtn, s_imuFeaturesEnabled, 0x1A4A5B);

    const bool locked = TouchStopwatch::isUserLocked();
    if (s_lockLbl) {
        lv_label_set_text(s_lockLbl, locked ? "TOUCH\nLOCKED" : "TOUCH\nUNLOCKED");
    }
    styleToggleBtn(s_lockBtn, locked, 0x92400E);

    const bool micOn = MicVoiceCue::isEnabled();
    if (s_micLbl) {
        lv_label_set_text(s_micLbl, micOn ? "MIC\nARMED" : "MIC\nOFF");
    }
    styleToggleBtn(s_micBtn, micOn, 0x0284C7);

    if (s_micBar) {
        lv_bar_set_value(s_micBar, MicVoiceCue::getLevelPercent(), LV_ANIM_OFF);
    }
}

bool isImuFeaturesEnabled() {
    return s_imuFeaturesEnabled;
}

} // namespace ScreenDevice

#endif // KAIROS_HAS_DEVICE_SCREEN
