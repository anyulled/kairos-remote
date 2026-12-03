#include "ui/screen_device.h"

#include <Arduino.h>
#include <esp_timer.h>

#include "audio/haptic_click.h"
#include "board_pins.h"
#include "drivers/board_hal.h"
#if KAIROS_HAS_M5IOE1
#include "drivers/m5ioe1.h"
#endif
#if KAIROS_HAS_M5PM1
#include "drivers/m5pm1.h"
#endif
#if KAIROS_HAS_RTC
#include "drivers/rtc_rx8130.h"
#endif
#include "power/power_manager.h"
#include "ui/i18n.h"
#include "ui/nav_math.h"

namespace {

const char *kLangMap[] = {"EN", "ES", "CA", ""};

lv_obj_t *s_telemetryLbl = nullptr;
lv_obj_t *s_langTitleLbl = nullptr;
lv_obj_t *s_langMatrix = nullptr;
lv_obj_t *s_swipeLbl = nullptr;

#if KAIROS_HAS_M5PM1
constexpr int64_t POWER_OFF_HOLD_US = 1500000LL;
lv_obj_t *s_chargeBtn = nullptr;
lv_obj_t *s_chargeLbl = nullptr;
lv_obj_t *s_powerLbl = nullptr;
int64_t s_powerHoldStartUs = 0;
bool s_powerOffTriggered = false;
#endif

bool isSwiping() {
    const lv_indev_t *indev = lv_indev_get_act();
    return indev && lv_indev_get_scroll_obj(indev) != nullptr;
}

void onLanguageSelected(lv_event_t *e) {
    if (isSwiping()) {
        return;
    }
    const lv_obj_t *matrix = lv_event_get_target(e);
    const uint16_t btnId = lv_btnmatrix_get_selected_btn(matrix);
    if (btnId <= 2U) {
        HapticAudio::playClick();
        I18n::setLanguage(static_cast<Kairos::Language>(btnId));
    }
}

#if KAIROS_HAS_M5PM1
void styleToggleBtn(lv_obj_t *btn, bool active, uint32_t activeHex) {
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
                lv_label_set_text(s_powerLbl, I18n::strings().menuPoweringOff);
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
#endif

} // namespace

namespace ScreenDevice {

void create(lv_obj_t *parent) {
#ifdef KAIROS_BOARD_WAVESHARE_128
    constexpr lv_coord_t telOffY = -66;
    constexpr lv_coord_t titleOffY = -30;
    constexpr lv_coord_t matrixW = 186;
    constexpr lv_coord_t matrixH = 44;
    constexpr lv_coord_t matrixOffY = 12;
    constexpr lv_coord_t swipeOffY = -8;
    const lv_font_t *telFont = &lv_font_montserrat_12;
    const lv_font_t *titleFont = &lv_font_montserrat_14;
    const lv_font_t *matrixFont = &lv_font_montserrat_14;
    const lv_font_t *swipeFont = &lv_font_montserrat_10;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    constexpr lv_coord_t telOffY = -140;
    constexpr lv_coord_t titleOffY = -92;
    constexpr lv_coord_t matrixW = 316;
    constexpr lv_coord_t matrixH = 60;
    constexpr lv_coord_t matrixOffY = -36;
    constexpr lv_coord_t swipeOffY = -20;
    const lv_font_t *telFont = &lv_font_montserrat_14;
    const lv_font_t *titleFont = &lv_font_montserrat_18;
    const lv_font_t *matrixFont = &lv_font_montserrat_20;
    const lv_font_t *swipeFont = &lv_font_montserrat_14;
#else
    constexpr lv_coord_t telOffY = -96;
    constexpr lv_coord_t titleOffY = -44;
    constexpr lv_coord_t matrixW = 276;
    constexpr lv_coord_t matrixH = 58;
    constexpr lv_coord_t matrixOffY = 14;
    constexpr lv_coord_t swipeOffY = -16;
    const lv_font_t *telFont = &lv_font_montserrat_16;
    const lv_font_t *titleFont = &lv_font_montserrat_18;
    const lv_font_t *matrixFont = &lv_font_montserrat_20;
    const lv_font_t *swipeFont = &lv_font_montserrat_14;
#endif

    s_telemetryLbl = lv_label_create(parent);
    lv_label_set_text(s_telemetryLbl, "");
    lv_obj_set_style_text_font(s_telemetryLbl, telFont, 0);
    lv_obj_set_style_text_color(s_telemetryLbl, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(s_telemetryLbl, LV_ALIGN_CENTER, 0, telOffY);

    s_langTitleLbl = lv_label_create(parent);
    lv_obj_set_style_text_font(s_langTitleLbl, titleFont, 0);
    lv_obj_set_style_text_color(s_langTitleLbl, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(s_langTitleLbl, LV_ALIGN_CENTER, 0, titleOffY);

    s_langMatrix = lv_btnmatrix_create(parent);
    lv_btnmatrix_set_map(s_langMatrix, kLangMap);
    lv_btnmatrix_set_btn_ctrl_all(s_langMatrix, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(s_langMatrix, true);
    lv_obj_set_size(s_langMatrix, matrixW, matrixH);
    lv_obj_align(s_langMatrix, LV_ALIGN_CENTER, 0, matrixOffY);
    lv_obj_set_style_radius(s_langMatrix, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_langMatrix, lv_color_hex(0x0F172A), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_langMatrix, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_langMatrix, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_langMatrix, lv_color_hex(0x334155), LV_PART_MAIN);
    lv_obj_set_style_pad_all(s_langMatrix, 4, LV_PART_MAIN);
    lv_obj_set_style_pad_column(s_langMatrix, 6, LV_PART_MAIN);
    lv_obj_set_style_radius(s_langMatrix, LV_RADIUS_CIRCLE, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(s_langMatrix, lv_color_hex(0x1E293B), LV_PART_ITEMS);
    lv_obj_set_style_text_color(s_langMatrix, lv_color_hex(0xCBD5E1), LV_PART_ITEMS);
    lv_obj_set_style_text_font(s_langMatrix, matrixFont, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(s_langMatrix, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(s_langMatrix, lv_color_hex(0x0284C7), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(s_langMatrix, lv_color_hex(0xFFFFFF), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_add_flag(s_langMatrix, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(s_langMatrix, onLanguageSelected, LV_EVENT_VALUE_CHANGED, nullptr);

#if KAIROS_HAS_M5PM1
    s_chargeBtn = lv_btn_create(parent);
    lv_obj_set_size(s_chargeBtn, 250, 56);
    lv_obj_align(s_chargeBtn, LV_ALIGN_CENTER, 0, 44);
    lv_obj_set_style_radius(s_chargeBtn, 28, 0);
    lv_obj_set_style_bg_color(s_chargeBtn, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_bg_color(s_chargeBtn, lv_color_hex(0x0369A1), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(s_chargeBtn, 2, 0);
    lv_obj_set_style_border_color(s_chargeBtn, lv_color_hex(0x475569), 0);
    lv_obj_set_style_shadow_width(s_chargeBtn, 0, 0);
    lv_obj_add_flag(s_chargeBtn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(s_chargeBtn, onChargeClicked, LV_EVENT_SHORT_CLICKED, nullptr);

    s_chargeLbl = lv_label_create(s_chargeBtn);
    lv_obj_set_style_text_font(s_chargeLbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_chargeLbl, lv_color_hex(0xF8FAFC), 0);
    lv_obj_center(s_chargeLbl);

    lv_obj_t *powerBtn = lv_btn_create(parent);
    lv_obj_set_size(powerBtn, 240, 54);
    lv_obj_align(powerBtn, LV_ALIGN_CENTER, 0, 118);
    lv_obj_set_style_radius(powerBtn, 27, 0);
    lv_obj_set_style_bg_color(powerBtn, lv_color_hex(0x7F1D1D), 0);
    lv_obj_set_style_bg_color(powerBtn, lv_color_hex(0xDC2626), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(powerBtn, 2, 0);
    lv_obj_set_style_border_color(powerBtn, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_shadow_width(powerBtn, 0, 0);
    lv_obj_add_flag(powerBtn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(powerBtn, onPowerOffEvent, LV_EVENT_ALL, nullptr);

    s_powerLbl = lv_label_create(powerBtn);
    lv_obj_set_style_text_font(s_powerLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_powerLbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(s_powerLbl);
#endif

    s_swipeLbl = lv_label_create(parent);
    lv_obj_set_style_text_font(s_swipeLbl, swipeFont, 0);
    lv_obj_set_style_text_color(s_swipeLbl, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(s_swipeLbl, LV_ALIGN_BOTTOM_MID, 0, swipeOffY);

    refreshLanguage();
    refreshTelemetry();
}

void refreshTelemetry() {
#if KAIROS_HAS_M5PM1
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
        const Kairos::UiStrings &str = I18n::strings();
        lv_label_set_text(s_chargeLbl, fastChg ? str.menuFastChg : str.menuStdChg);
    }
    styleToggleBtn(s_chargeBtn, fastChg, 0x065F46);
#else
    if (s_telemetryLbl) {
        const uint16_t mv = PowerManager::getBatteryMillivolts();
        const uint8_t pct = PowerManager::getBatteryPercent();
        lv_label_set_text_fmt(s_telemetryLbl, "%u%% | %u mV", pct, mv);
    }
#endif
}

void refreshLanguage() {
    const Kairos::UiStrings &str = I18n::strings();
    if (s_langTitleLbl) {
        lv_label_set_text(s_langTitleLbl, str.menuLanguage);
    }
    if (s_langMatrix) {
        lv_btnmatrix_set_btn_ctrl(
            s_langMatrix, static_cast<uint16_t>(I18n::getLanguage()), LV_BTNMATRIX_CTRL_CHECKED);
    }
#if KAIROS_HAS_M5PM1
    if (s_powerLbl) {
        lv_label_set_text(s_powerLbl, str.menuHoldPowerOff);
    }
#endif
    if (s_swipeLbl) {
        lv_label_set_text_fmt(s_swipeLbl, LV_SYMBOL_LEFT " %s " LV_SYMBOL_RIGHT, str.swipe);
    }
    refreshTelemetry();
}

} // namespace ScreenDevice
