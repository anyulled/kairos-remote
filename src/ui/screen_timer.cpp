#include "ui/screen_timer.h"

#include <esp_timer.h>

#include "audio/haptic_click.h"
#include "board_pins.h"
#if KAIROS_HAS_RTC
#include "drivers/rtc_rx8130.h"
#endif
#include "ui/i18n.h"
#include "ui/nav_math.h"
#include "ui/timer_engine.h"

namespace {

Kairos::CountdownEngine s_engine(0);

lv_obj_t *s_timeLabel = nullptr;
#if KAIROS_HAS_RTC
lv_obj_t *s_clockLabel = nullptr;
#endif
lv_obj_t *s_hintLabel = nullptr;
lv_obj_t *s_playBtn = nullptr;
lv_obj_t *s_playLabel = nullptr;
lv_obj_t *s_stopBtn = nullptr;
lv_obj_t *s_stopLabel = nullptr;

bool isSwiping() {
    const lv_indev_t *indev = lv_indev_get_act();
    return indev && lv_indev_get_scroll_obj(indev) != nullptr;
}

void refreshTimerUi(int64_t nowUs) {
    char buf[8] = {};
    const uint32_t remSec = s_engine.displaySeconds(nowUs);
    KairosMath::formatTimerMMSS(remSec, buf, sizeof(buf));
    if (s_timeLabel) {
        lv_label_set_text(s_timeLabel, buf);
    }

#if KAIROS_HAS_RTC
    if (s_clockLabel) {
        uint8_t hr = 0;
        uint8_t mn = 0;
        uint8_t sec = 0;
        if (RtcRx8130::getTime(hr, mn, sec)) {
            char curBuf[8] = {};
            char endBuf[8] = {};
            KairosMath::formatClockHHMM(hr, mn, curBuf, sizeof(curBuf));
            KairosMath::formatEndTimeHHMM(hr, mn, remSec, endBuf, sizeof(endBuf));
            lv_label_set_text_fmt(
                s_clockLabel, "%s | %s %s", curBuf, I18n::strings().timerEndPrefix, endBuf);
        } else {
            lv_label_set_text(s_clockLabel, "");
        }
    }
#endif

    lv_color_t accent = lv_color_hex(0xFFFFFF);
    if (s_engine.isExpired()) {
        const bool blinkOn = ((nowUs / 500000LL) % 2) == 0;
        accent = blinkOn ? lv_color_hex(0xEF4444) : lv_color_hex(0x7F1D1D);
    } else if (s_engine.isWarningAmber(nowUs)) {
        accent = lv_color_hex(0xF59E0B);
    }

    if (s_timeLabel) {
        lv_obj_set_style_text_color(s_timeLabel, accent, 0);
    }

    if (s_playBtn && s_playLabel) {
        const bool running = s_engine.isRunning();
        lv_obj_set_style_bg_color(
            s_playBtn, lv_color_hex(running ? 0x92400E : 0x1A4A5B), 0);
        lv_obj_set_style_border_color(
            s_playBtn, lv_color_hex(running ? 0xF59E0B : 0x3B7A8C), 0);
    }
}

void timerTickCb(lv_timer_t *timer) {
    (void)timer;
    const int64_t nowUs = esp_timer_get_time();
    const Kairos::TimerEvent ev = s_engine.tickEvent(nowUs);
    switch (ev) {
        case Kairos::TimerEvent::WARN_2MIN:
            HapticAudio::playWarning(1);
            break;
        case Kairos::TimerEvent::WARN_1MIN:
            HapticAudio::playWarning(2);
            break;
        case Kairos::TimerEvent::EXPIRED:
            HapticAudio::playAlarm();
            break;
        case Kairos::TimerEvent::NONE:
            break;
    }
    refreshTimerUi(nowUs);
}

void onPlayPauseClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    HapticAudio::playClick();
    const int64_t nowUs = esp_timer_get_time();
    s_engine.togglePlayPause(nowUs);
    refreshTimerUi(nowUs);
}

void onStopResetEvent(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    const int64_t nowUs = esp_timer_get_time();

    if (code == LV_EVENT_PRESSED) {
        s_engine.beginStopHold(nowUs);
    } else if (code == LV_EVENT_PRESSING) {
        if (!isSwiping() && s_engine.updateStopHold(nowUs)) {
            HapticAudio::playStageClick();
            if (s_hintLabel) {
                lv_label_set_text(s_hintLabel, "00:00 RESET");
            }
            refreshTimerUi(nowUs);
        }
    } else if (code == LV_EVENT_SHORT_CLICKED) {
        if (!isSwiping() && s_engine.shortStopTap(nowUs)) {
            HapticAudio::playClick();
            if (s_hintLabel) {
                lv_label_set_text(s_hintLabel, I18n::strings().timerHoldReset);
            }
            refreshTimerUi(nowUs);
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        s_engine.clearStopHold();
    }
}

void onAddMinutesClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    const uint32_t mins = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    const int64_t nowUs = esp_timer_get_time();
    HapticAudio::playClick();
    s_engine.addMinutes(mins, nowUs);
    if (s_hintLabel) {
        lv_label_set_text_fmt(s_hintLabel, LV_SYMBOL_LEFT " %s " LV_SYMBOL_RIGHT, I18n::strings().swipe);
    }
    refreshTimerUi(nowUs);
}

void createQuickAddButton(lv_obj_t *parent, uint32_t minutes, const char *text, int16_t offX, int16_t offY) {
#ifdef KAIROS_BOARD_WAVESHARE_128
    constexpr lv_coord_t addSize = 48;
    const lv_font_t *addFont = &lv_font_montserrat_10;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    constexpr lv_coord_t addSize = 90;
    const lv_font_t *addFont = &lv_font_montserrat_20;
#else
    constexpr lv_coord_t addSize = 80;
    const lv_font_t *addFont = &lv_font_montserrat_18;
#endif

    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, addSize, addSize);
    lv_obj_align(btn, LV_ALIGN_CENTER, offX, offY);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x1A4A5B), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x0284C7), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x4BA3B5), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(
        btn, onAddMinutesClicked, LV_EVENT_SHORT_CLICKED,
        reinterpret_cast<void *>(static_cast<uintptr_t>(minutes)));

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lbl, addFont, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xF8FAFC), 0);
    lv_obj_center(lbl);
}

} // namespace

namespace ScreenTimer {

void create(lv_obj_t *parent) {
#ifdef KAIROS_BOARD_WAVESHARE_128
    const lv_font_t *timeFont = &lv_font_montserrat_36;
    constexpr lv_coord_t timeLetterSpace = 2;
    constexpr lv_coord_t timeOffY = -54;
    constexpr lv_coord_t pillW = 102;
    constexpr lv_coord_t pillH = 48;
    constexpr lv_coord_t pillRadius = 24;
    constexpr lv_coord_t pillOffX = 54;
    constexpr lv_coord_t pillOffY = 4;
    const lv_font_t *pillFont = &lv_font_montserrat_12;
    constexpr lv_coord_t quickOffX = 54;
    constexpr lv_coord_t quickOffY = 62;
    const lv_font_t *hintFont = &lv_font_montserrat_10;
    constexpr lv_coord_t hintOffY = -8;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    const lv_font_t *timeFont = &lv_font_montserrat_48;
    constexpr lv_coord_t timeLetterSpace = 4;
    constexpr lv_coord_t timeOffY = -110;
    constexpr lv_coord_t pillW = 196;
    constexpr lv_coord_t pillH = 94;
    constexpr lv_coord_t pillRadius = 47;
    constexpr lv_coord_t pillOffX = 104;
    constexpr lv_coord_t pillOffY = 8;
    const lv_font_t *pillFont = &lv_font_montserrat_22;
    constexpr lv_coord_t quickOffX = 104;
    constexpr lv_coord_t quickOffY = 122;
    const lv_font_t *hintFont = &lv_font_montserrat_14;
    constexpr lv_coord_t hintOffY = -16;
#else
    const lv_font_t *timeFont = &lv_font_montserrat_48;
    constexpr lv_coord_t timeLetterSpace = 3;
    constexpr lv_coord_t timeOffY = -96;
    constexpr lv_coord_t pillW = 174;
    constexpr lv_coord_t pillH = 84;
    constexpr lv_coord_t pillRadius = 42;
    constexpr lv_coord_t pillOffX = 92;
    constexpr lv_coord_t pillOffY = 6;
    const lv_font_t *pillFont = &lv_font_montserrat_20;
    constexpr lv_coord_t quickOffX = 92;
    constexpr lv_coord_t quickOffY = 108;
    const lv_font_t *hintFont = &lv_font_montserrat_14;
    constexpr lv_coord_t hintOffY = -14;
#endif

#if KAIROS_HAS_RTC
    s_clockLabel = lv_label_create(parent);
    lv_label_set_text(s_clockLabel, "");
    lv_obj_set_style_text_font(s_clockLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_clockLabel, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(s_clockLabel, LV_ALIGN_CENTER, 0, -148);
#endif

    s_timeLabel = lv_label_create(parent);
    lv_label_set_text(s_timeLabel, "00:00");
    lv_obj_set_style_text_font(s_timeLabel, timeFont, 0);
    lv_obj_set_style_text_letter_space(s_timeLabel, timeLetterSpace, 0);
    lv_obj_set_style_text_color(s_timeLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(s_timeLabel, LV_ALIGN_CENTER, 0, timeOffY);

    s_playBtn = lv_btn_create(parent);
    lv_obj_set_size(s_playBtn, pillW, pillH);
    lv_obj_align(s_playBtn, LV_ALIGN_CENTER, -pillOffX, pillOffY);
    lv_obj_set_style_radius(s_playBtn, pillRadius, 0);
    lv_obj_set_style_bg_color(s_playBtn, lv_color_hex(0x1A4A5B), 0);
    lv_obj_set_style_bg_color(s_playBtn, lv_color_hex(0x0284C7), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(s_playBtn, 2, 0);
    lv_obj_set_style_border_color(s_playBtn, lv_color_hex(0x3B7A8C), 0);
    lv_obj_set_style_shadow_width(s_playBtn, 0, 0);
    lv_obj_add_flag(s_playBtn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(s_playBtn, onPlayPauseClicked, LV_EVENT_SHORT_CLICKED, nullptr);

    s_playLabel = lv_label_create(s_playBtn);
    lv_obj_set_style_text_align(s_playLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_playLabel, pillFont, 0);
    lv_obj_set_style_text_color(s_playLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(s_playLabel);

    s_stopBtn = lv_btn_create(parent);
    lv_obj_set_size(s_stopBtn, pillW, pillH);
    lv_obj_align(s_stopBtn, LV_ALIGN_CENTER, pillOffX, pillOffY);
    lv_obj_set_style_radius(s_stopBtn, pillRadius, 0);
    lv_obj_set_style_bg_color(s_stopBtn, lv_color_hex(0x3A3D40), 0);
    lv_obj_set_style_bg_color(s_stopBtn, lv_color_hex(0xDC2626), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(s_stopBtn, 2, 0);
    lv_obj_set_style_border_color(s_stopBtn, lv_color_hex(0x64748B), 0);
    lv_obj_set_style_shadow_width(s_stopBtn, 0, 0);
    lv_obj_add_flag(s_stopBtn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(s_stopBtn, onStopResetEvent, LV_EVENT_ALL, nullptr);

    s_stopLabel = lv_label_create(s_stopBtn);
    lv_obj_set_style_text_align(s_stopLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_stopLabel, pillFont, 0);
    lv_obj_set_style_text_color(s_stopLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(s_stopLabel);

    createQuickAddButton(parent, 1, "+1\nmin", -quickOffX, quickOffY);
    createQuickAddButton(parent, 2, "+2\nmin",          0, quickOffY);
    createQuickAddButton(parent, 5, "+5\nmin",  quickOffX, quickOffY);

    s_hintLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(s_hintLabel, hintFont, 0);
    lv_obj_set_style_text_color(s_hintLabel, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(s_hintLabel, LV_ALIGN_BOTTOM_MID, 0, hintOffY);

    lv_timer_create(timerTickCb, 100, nullptr);
    refreshLanguage();
}

void setRemainingSeconds(uint32_t seconds) {
    s_engine.setRemainingSeconds(seconds);
    refreshTimerUi(esp_timer_get_time());
}

void togglePlayPause() {
    const int64_t nowUs = esp_timer_get_time();
    s_engine.togglePlayPause(nowUs);
    refreshTimerUi(nowUs);
}

void stopAndReset() {
    s_engine.setRemainingSeconds(0);
    if (s_hintLabel) {
        lv_label_set_text(s_hintLabel, "00:00 RESET");
    }
    refreshTimerUi(esp_timer_get_time());
}

void addMinutes(uint32_t minutes) {
    const int64_t nowUs = esp_timer_get_time();
    s_engine.addMinutes(minutes, nowUs);
    refreshTimerUi(nowUs);
}

void subtractMinutes(uint32_t minutes) {
    const int64_t nowUs = esp_timer_get_time();
    s_engine.subtractMinutes(minutes, nowUs);
    refreshTimerUi(nowUs);
}

void refreshLanguage() {
    const Kairos::UiStrings &str = I18n::strings();
    if (s_playLabel) {
        lv_label_set_text(s_playLabel, str.timerPlayPause);
    }
    if (s_stopLabel) {
        lv_label_set_text(s_stopLabel, str.timerStopReset);
    }
    if (s_hintLabel) {
        lv_label_set_text_fmt(s_hintLabel, LV_SYMBOL_LEFT " %s " LV_SYMBOL_RIGHT, str.swipe);
    }
    refreshTimerUi(esp_timer_get_time());
}

void getFormattedRemaining(char *buf, size_t bufSize) {
    KairosMath::formatTimerMMSS(s_engine.displaySeconds(esp_timer_get_time()), buf, bufSize);
}

uint32_t getRemainingSeconds() {
    return s_engine.displaySeconds(esp_timer_get_time());
}

bool isTimerSet() {
    return (s_engine.displaySeconds(esp_timer_get_time()) > 0U) || s_engine.isRunning();
}

bool isRunning() {
    return s_engine.isRunning();
}

bool isWarningAmber() {
    return s_engine.isWarningAmber(esp_timer_get_time());
}

bool isExpired() {
    return s_engine.isExpired();
}

} // namespace ScreenTimer
