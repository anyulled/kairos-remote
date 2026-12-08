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

/*
 * State-driven timer screen (468x468 AMOLED). Only controls relevant to the active state appear:
 *
 *   READY     [ - ]   ( ▶ )   [ + ]     tune talk length (01:00..120:00, hold to repeat), start
 *   RUNNING           ( ❚❚ )  [ +1 ]    pause, or extend by +1 min live
 *   PAUSED    [ ↺ ]   ( ▶ )   [ +1 ]    resume, extend, or HOLD ↺ (1.5 s fill ring) to reset
 *   OVERTIME          ( ■ )   [ +1 ]    red ring, counts up (+MM:SS); ■ stops back to READY
 */

namespace {

using Kairos::TimerState;

constexpr lv_coord_t RING_DIAMETER = 372;
constexpr lv_coord_t RING_WIDTH = 12;
constexpr lv_coord_t TIME_LETTER_SPACE = 4;
constexpr lv_coord_t TIME_OFF_Y = -44;
#if KAIROS_HAS_RTC
constexpr lv_coord_t CLOCK_OFF_Y = -104;
#endif
constexpr lv_coord_t PRIMARY_DIAMETER = 120;
constexpr lv_coord_t PRIMARY_OFF_Y = 78;
constexpr lv_coord_t SIDE_DIAMETER = 72;
constexpr lv_coord_t SIDE_OFF_X = 110;
constexpr lv_coord_t SIDE_OFF_Y = 66;
constexpr lv_coord_t HOLD_RING_PAD = 8;
constexpr lv_coord_t HOLD_RING_WIDTH = 5;
constexpr lv_coord_t HINT_OFF_Y = -16;

constexpr uint32_t COL_WHITE = 0xFFFFFF;
constexpr uint32_t COL_DIM = 0x64748B;
constexpr uint32_t COL_MUTED = 0x94A3B8;
constexpr uint32_t COL_HINT = 0xCBD5E1;
constexpr uint32_t COL_TRACK = 0x1E293B;
constexpr uint32_t COL_TEAL = 0x2DD4BF;
constexpr uint32_t COL_AMBER = 0xF59E0B;
constexpr uint32_t COL_RED = 0xEF4444;
constexpr uint32_t COL_RED_DARK = 0x7F1D1D;
constexpr uint32_t COL_BTN_BG = 0x1A4A5B;
constexpr uint32_t COL_BTN_BORDER = 0x4BA3B5;
constexpr uint32_t COL_BTN_PRESSED = 0x0284C7;
constexpr uint32_t COL_GO_BG = 0x065F46;
constexpr uint32_t COL_GO_BORDER = 0x34D399;
constexpr uint32_t COL_STOP_BG = 0x7F1D1D;
constexpr uint32_t COL_STOP_BORDER = 0xEF4444;
constexpr uint32_t COL_RESET_BG = 0x3A3D40;

constexpr int64_t OVERTIME_BLINK_US = 10000000LL; // blink first 10 s of overtime, then solid red

Kairos::CountdownEngine s_engine;

lv_obj_t *s_ring = nullptr;
lv_obj_t *s_timeLabel = nullptr;
#if KAIROS_HAS_RTC
lv_obj_t *s_clockLabel = nullptr;
#endif
lv_obj_t *s_primaryBtn = nullptr;
lv_obj_t *s_primaryIcon = nullptr;
lv_obj_t *s_minusBtn = nullptr;
lv_obj_t *s_plusBtn = nullptr;
lv_obj_t *s_plusLabel = nullptr;
lv_obj_t *s_resetBtn = nullptr;
lv_obj_t *s_resetRing = nullptr;
lv_obj_t *s_hintLabel = nullptr;

bool s_layoutApplied = false;
TimerState s_lastState = TimerState::READY;
int64_t s_overtimeEnteredUs = 0;

bool isSwiping() {
    const lv_indev_t *indev = lv_indev_get_act();
    return indev && lv_indev_get_scroll_obj(indev) != nullptr;
}

void setVisible(lv_obj_t *obj, bool visible) {
    if (!obj) {
        return;
    }
    if (visible) {
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

void styleButton(lv_obj_t *btn, uint32_t bg, uint32_t border, uint32_t pressed) {
    lv_obj_set_style_bg_color(btn, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(pressed), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(btn, lv_color_hex(border), 0);
}

lv_obj_t *createRoundButton(lv_obj_t *parent, lv_coord_t diameter, lv_coord_t x, lv_coord_t y) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, diameter, diameter);
    lv_obj_align(btn, LV_ALIGN_CENTER, x, y);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    styleButton(btn, COL_BTN_BG, COL_BTN_BORDER, COL_BTN_PRESSED);
    return btn;
}

lv_obj_t *createIcon(lv_obj_t *btn, const char *text, const lv_font_t *font) {
    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(COL_WHITE), 0);
    lv_obj_center(lbl);
    return lbl;
}

lv_obj_t *createDisplayArc(lv_obj_t *parent, lv_coord_t diameter, lv_coord_t width) {
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_size(arc, diameter, diameter);
    lv_arc_set_range(arc, 0, 1000);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(arc, 0, 0);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(arc, 0, 0);
    lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(COL_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);
    return arc;
}

void applyStateLayout(TimerState st) {
    const bool ready = (st == TimerState::READY);
    const bool paused = (st == TimerState::PAUSED);

    setVisible(s_minusBtn, ready);
    setVisible(s_resetBtn, paused);
    setVisible(s_resetRing, false);
    setVisible(s_plusBtn, true);

    if (s_plusLabel) {
        lv_label_set_text(s_plusLabel, ready ? LV_SYMBOL_PLUS : "+1");
        lv_obj_set_style_text_font(
            s_plusLabel, ready ? &lv_font_montserrat_28 : &lv_font_montserrat_24, 0);
    }

    if (s_primaryBtn && s_primaryIcon) {
        switch (st) {
            case TimerState::READY:
            case TimerState::PAUSED:
                lv_label_set_text(s_primaryIcon, LV_SYMBOL_PLAY);
                styleButton(s_primaryBtn, COL_GO_BG, COL_GO_BORDER, 0x059669);
                break;
            case TimerState::RUNNING:
                lv_label_set_text(s_primaryIcon, LV_SYMBOL_PAUSE);
                styleButton(s_primaryBtn, COL_BTN_BG, COL_BTN_BORDER, COL_BTN_PRESSED);
                break;
            case TimerState::OVERTIME:
                lv_label_set_text(s_primaryIcon, LV_SYMBOL_STOP);
                styleButton(s_primaryBtn, COL_STOP_BG, COL_STOP_BORDER, 0xB91C1C);
                break;
        }
    }
}

void refreshTimerUi(int64_t nowUs) {
    const TimerState st = s_engine.state();
    if (!s_layoutApplied || st != s_lastState) {
        if (st == TimerState::OVERTIME) {
            s_overtimeEnteredUs = nowUs;
        }
        s_lastState = st;
        s_layoutApplied = true;
        applyStateLayout(st);
    }

    char buf[12] = {};
    const uint32_t remSec = s_engine.displaySeconds(nowUs);
    if (st == TimerState::OVERTIME) {
        KairosMath::formatOvertimeMMSS(s_engine.overtimeSeconds(nowUs), buf, sizeof(buf));
    } else {
        KairosMath::formatTimerMMSS(remSec, buf, sizeof(buf));
    }
    if (s_timeLabel) {
        lv_label_set_text(s_timeLabel, buf);
    }

    const bool blinkPhase = ((nowUs / 500000LL) % 2) == 0;
    uint32_t textCol = COL_WHITE;
    uint32_t ringCol = COL_TEAL;
    uint16_t ringVal = s_engine.progressPermille(nowUs);
    switch (st) {
        case TimerState::READY:
            ringVal = 1000;
            break;
        case TimerState::RUNNING:
            if (s_engine.isWarningAmber(nowUs)) {
                textCol = COL_AMBER;
                ringCol = COL_AMBER;
            }
            break;
        case TimerState::PAUSED:
            textCol = blinkPhase ? COL_WHITE : COL_DIM;
            if (s_engine.isWarningAmber(nowUs)) {
                textCol = blinkPhase ? COL_AMBER : COL_DIM;
            }
            ringCol = COL_DIM;
            break;
        case TimerState::OVERTIME: {
            const bool stillBlinking = (nowUs - s_overtimeEnteredUs) < OVERTIME_BLINK_US;
            textCol = (stillBlinking && !blinkPhase) ? COL_RED_DARK : COL_RED;
            ringCol = COL_RED;
            ringVal = 1000;
            break;
        }
    }

    if (s_timeLabel) {
        lv_obj_set_style_text_color(s_timeLabel, lv_color_hex(textCol), 0);
    }
    if (s_ring) {
        lv_arc_set_value(s_ring, static_cast<int16_t>(ringVal));
        lv_obj_set_style_arc_color(s_ring, lv_color_hex(ringCol), LV_PART_INDICATOR);
    }

#if KAIROS_HAS_RTC
    if (s_clockLabel) {
        uint8_t hr = 0;
        uint8_t mn = 0;
        uint8_t sec = 0;
        if (RtcRx8130::getTime(hr, mn, sec)) {
            char curBuf[8] = {};
            KairosMath::formatClockHHMM(hr, mn, curBuf, sizeof(curBuf));
            if (st == TimerState::OVERTIME) {
                lv_label_set_text(s_clockLabel, curBuf);
            } else {
                char endBuf[8] = {};
                KairosMath::formatEndTimeHHMM(hr, mn, remSec, endBuf, sizeof(endBuf));
                lv_label_set_text_fmt(
                    s_clockLabel, "%s | %s %s", curBuf, I18n::strings().timerEndPrefix, endBuf);
            }
        } else {
            lv_label_set_text(s_clockLabel, "");
        }
    }
#endif
}

void timerTickCb(lv_timer_t *timer) {
    (void)timer;
    const int64_t nowUs = esp_timer_get_time();
    const Kairos::TimerEvent ev = s_engine.tickEvent(nowUs);
    switch (ev) {
        case Kairos::TimerEvent::WARN_10MIN:
            HapticAudio::playWarning(2);
            break;
        case Kairos::TimerEvent::WARN_5MIN:
            HapticAudio::playWarning(3);
            break;
        case Kairos::TimerEvent::EXPIRED:
            HapticAudio::playAlarm();
            break;
        case Kairos::TimerEvent::NONE:
            break;
    }
    refreshTimerUi(nowUs);
}

void onPrimaryClicked(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED || isSwiping()) {
        return;
    }
    const int64_t nowUs = esp_timer_get_time();
    const TimerState before = s_engine.state();
    s_engine.primaryAction(nowUs);
    if (before == TimerState::OVERTIME || s_engine.state() == TimerState::READY) {
        HapticAudio::playStageClick();
    } else {
        HapticAudio::playClick();
    }
    refreshTimerUi(nowUs);
}

void onStepEvent(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    const bool repeat = (code == LV_EVENT_LONG_PRESSED_REPEAT);
    if ((code != LV_EVENT_SHORT_CLICKED && !repeat) || isSwiping()) {
        return;
    }
    const bool isPlus = (lv_event_get_user_data(e) != nullptr);
    const int64_t nowUs = esp_timer_get_time();

    bool changed = false;
    if (s_engine.state() == TimerState::READY) {
        changed = s_engine.adjustPresetMinutes(isPlus ? 1 : -1);
    } else if (isPlus && !repeat) {
        s_engine.addMinutes(1, nowUs);
        changed = true;
    }
    if (changed) {
        HapticAudio::playClick();
        refreshTimerUi(nowUs);
    }
}

void onResetEvent(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    const int64_t nowUs = esp_timer_get_time();

    if (code == LV_EVENT_PRESSED) {
        s_engine.beginResetHold(nowUs);
        if (s_resetRing) {
            lv_arc_set_value(s_resetRing, 0);
            setVisible(s_resetRing, s_engine.isResetHoldActive());
        }
    } else if (code == LV_EVENT_PRESSING) {
        if (isSwiping()) {
            s_engine.cancelResetHold();
            setVisible(s_resetRing, false);
            return;
        }
        if (s_resetRing && s_engine.isResetHoldActive()) {
            lv_arc_set_value(s_resetRing, static_cast<int16_t>(s_engine.resetHoldPermille(nowUs)));
        }
        if (s_engine.updateResetHold(nowUs)) {
            HapticAudio::playStageClick();
            refreshTimerUi(nowUs);
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        s_engine.cancelResetHold();
        setVisible(s_resetRing, false);
    }
}

} // namespace

namespace ScreenTimer {

void create(lv_obj_t *parent) {
    s_ring = createDisplayArc(parent, RING_DIAMETER, RING_WIDTH);
    lv_arc_set_bg_angles(s_ring, 130, 50);
    lv_arc_set_value(s_ring, 1000);
    lv_obj_align(s_ring, LV_ALIGN_CENTER, 0, 0);

#if KAIROS_HAS_RTC
    s_clockLabel = lv_label_create(parent);
    lv_label_set_text(s_clockLabel, "");
    lv_obj_set_style_text_font(s_clockLabel, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_clockLabel, lv_color_hex(COL_MUTED), 0);
    lv_obj_align(s_clockLabel, LV_ALIGN_CENTER, 0, CLOCK_OFF_Y);
#endif

    s_timeLabel = lv_label_create(parent);
    lv_label_set_text(s_timeLabel, "15:00");
    lv_obj_set_style_text_font(s_timeLabel, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_letter_space(s_timeLabel, TIME_LETTER_SPACE, 0);
    lv_obj_set_style_text_color(s_timeLabel, lv_color_hex(COL_WHITE), 0);
    lv_obj_align(s_timeLabel, LV_ALIGN_CENTER, 0, TIME_OFF_Y);

    s_primaryBtn = createRoundButton(parent, PRIMARY_DIAMETER, 0, PRIMARY_OFF_Y);
    lv_obj_set_style_border_width(s_primaryBtn, 3, 0);
    lv_obj_add_event_cb(s_primaryBtn, onPrimaryClicked, LV_EVENT_SHORT_CLICKED, nullptr);
    s_primaryIcon = createIcon(s_primaryBtn, LV_SYMBOL_PLAY, &lv_font_montserrat_36);

    s_minusBtn = createRoundButton(parent, SIDE_DIAMETER, -SIDE_OFF_X, SIDE_OFF_Y);
    lv_obj_add_event_cb(s_minusBtn, onStepEvent, LV_EVENT_ALL, nullptr);
    createIcon(s_minusBtn, LV_SYMBOL_MINUS, &lv_font_montserrat_28);

    s_resetRing = createDisplayArc(
        parent, SIDE_DIAMETER + 2 * HOLD_RING_PAD, HOLD_RING_WIDTH);
    lv_arc_set_bg_angles(s_resetRing, 0, 360);
    lv_arc_set_rotation(s_resetRing, 270);
    lv_arc_set_value(s_resetRing, 0);
    lv_obj_set_style_arc_color(s_resetRing, lv_color_hex(COL_RED), LV_PART_INDICATOR);
    lv_obj_align(s_resetRing, LV_ALIGN_CENTER, -SIDE_OFF_X, SIDE_OFF_Y);

    s_resetBtn = createRoundButton(parent, SIDE_DIAMETER, -SIDE_OFF_X, SIDE_OFF_Y);
    styleButton(s_resetBtn, COL_RESET_BG, COL_DIM, COL_RED_DARK);
    lv_obj_add_event_cb(s_resetBtn, onResetEvent, LV_EVENT_ALL, nullptr);
    createIcon(s_resetBtn, LV_SYMBOL_REFRESH, &lv_font_montserrat_28);

    s_plusBtn = createRoundButton(parent, SIDE_DIAMETER, SIDE_OFF_X, SIDE_OFF_Y);
    lv_obj_add_event_cb(
        s_plusBtn, onStepEvent, LV_EVENT_ALL, reinterpret_cast<void *>(static_cast<uintptr_t>(1)));
    s_plusLabel = createIcon(s_plusBtn, LV_SYMBOL_PLUS, &lv_font_montserrat_28);

    s_hintLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(s_hintLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_hintLabel, lv_color_hex(COL_HINT), 0);
    lv_obj_align(s_hintLabel, LV_ALIGN_BOTTOM_MID, 0, HINT_OFF_Y);

    lv_timer_create(timerTickCb, 100, nullptr);
    refreshLanguage();
}

void setPresetSeconds(uint32_t seconds) {
    s_engine.setPresetSeconds(seconds);
    refreshTimerUi(esp_timer_get_time());
}

void setWarningMinutes(uint8_t warn1Min, uint8_t warn2Min) {
    s_engine.setWarningMinutes(warn1Min, warn2Min);
    refreshTimerUi(esp_timer_get_time());
}

void primaryAction() {
    const int64_t nowUs = esp_timer_get_time();
    s_engine.primaryAction(nowUs);
    refreshTimerUi(nowUs);
}

bool adjustMinutes(int32_t deltaMinutes) {
    const int64_t nowUs = esp_timer_get_time();
    bool changed = false;
    if (s_engine.state() == TimerState::READY) {
        changed = s_engine.adjustPresetMinutes(deltaMinutes);
    } else if (deltaMinutes > 0) {
        s_engine.addMinutes(static_cast<uint32_t>(deltaMinutes), nowUs);
        changed = true;
    }
    if (changed) {
        refreshTimerUi(nowUs);
    }
    return changed;
}

bool resetToPreset() {
    if (!s_engine.canReset()) {
        return false;
    }
    s_engine.resetToPreset();
    refreshTimerUi(esp_timer_get_time());
    return true;
}

void refreshLanguage() {
    if (s_hintLabel) {
        lv_label_set_text_fmt(
            s_hintLabel, LV_SYMBOL_LEFT " %s " LV_SYMBOL_RIGHT, I18n::strings().swipe);
    }
    refreshTimerUi(esp_timer_get_time());
}

void getFormattedRemaining(char *buf, size_t bufSize) {
    const int64_t nowUs = esp_timer_get_time();
    if (s_engine.isOvertime()) {
        KairosMath::formatOvertimeMMSS(s_engine.overtimeSeconds(nowUs), buf, bufSize);
    } else {
        KairosMath::formatTimerMMSS(s_engine.displaySeconds(nowUs), buf, bufSize);
    }
}

uint32_t getRemainingSeconds() {
    return s_engine.displaySeconds(esp_timer_get_time());
}

bool isTimerSet() {
    return s_engine.isActive();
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
