#include "ui/ui_manager.h"

#include "audio/haptic_click.h"
#include "board_pins.h"

namespace {

#if KAIROS_HAS_DEVICE_SCREEN
constexpr uint8_t TILE_COUNT = 4;
#else
constexpr uint8_t TILE_COUNT = 3;
#endif

lv_obj_t *s_tileview = nullptr;
lv_obj_t *s_tiles[TILE_COUNT] = {};

lv_obj_t *s_statusPill = nullptr;
lv_obj_t *s_batLabel = nullptr;
#if KAIROS_HAS_AUDIO
lv_obj_t *s_muteBtn = nullptr;
lv_obj_t *s_muteLabel = nullptr;
#endif
#if KAIROS_HAS_SIDE_BUTTONS
lv_obj_t *s_lockLabel = nullptr;
#endif
lv_obj_t *s_bleLabel = nullptr;

#if KAIROS_HAS_AMOLED_GLANCE
lv_obj_t *s_glanceOverlay = nullptr;
lv_obj_t *s_glanceTimerLbl = nullptr;
lv_obj_t *s_glanceClockLbl = nullptr;
lv_obj_t *s_glanceMetaLbl = nullptr;
bool s_glanceActive = false;
#endif

uint8_t s_activeTile = 0;

void styleTile(lv_obj_t *tile) {
    lv_obj_set_size(tile, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_style_bg_color(tile, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(tile, 0, 0);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
}

void onTileChanged(lv_event_t *e) {
    lv_obj_t *tv = lv_event_get_target(e);
    const lv_obj_t *act = lv_tileview_get_tile_act(tv);
    for (uint8_t i = 0; i < TILE_COUNT; ++i) {
        if (s_tiles[i] == act) {
            s_activeTile = i;
            break;
        }
    }
}

#if KAIROS_HAS_AUDIO
void onMuteClicked(lv_event_t *e) {
    (void)e;
    const bool muted = HapticAudio::toggleMute();
    if (!muted) {
        HapticAudio::playClick();
    }
    UiManager::refreshMuteIcon();
}
#endif

void createStatusBar() {
    lv_obj_t *topLayer = lv_layer_top();

#ifdef KAIROS_BOARD_WAVESHARE_128
    constexpr lv_coord_t pillW = 112;
    constexpr lv_coord_t pillH = 18;
    constexpr lv_coord_t pillY = 10;
    constexpr lv_coord_t pillPadHor = 8;
    const lv_font_t *statusFont = &lv_font_montserrat_10;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    constexpr lv_coord_t pillW = 216;
    constexpr lv_coord_t pillH = 26;
    constexpr lv_coord_t pillY = 16;
    constexpr lv_coord_t pillPadHor = 12;
    const lv_font_t *statusFont = &lv_font_montserrat_14;
#else
    constexpr lv_coord_t pillW = 174;
    constexpr lv_coord_t pillH = 24;
    constexpr lv_coord_t pillY = 14;
    constexpr lv_coord_t pillPadHor = 10;
    const lv_font_t *statusFont = &lv_font_montserrat_14;
#endif

    s_statusPill = lv_obj_create(topLayer);
    lv_obj_set_size(s_statusPill, pillW, pillH);
    lv_obj_align(s_statusPill, LV_ALIGN_TOP_MID, 0, pillY);
    lv_obj_set_style_radius(s_statusPill, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_statusPill, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_statusPill, LV_OPA_70, 0);
    lv_obj_set_style_border_width(s_statusPill, 0, 0);
    lv_obj_set_style_pad_hor(s_statusPill, pillPadHor, 0);
    lv_obj_set_style_pad_ver(s_statusPill, 0, 0);
    lv_obj_clear_flag(s_statusPill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(s_statusPill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_statusPill, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    s_batLabel = lv_label_create(s_statusPill);
    lv_obj_set_style_text_font(s_batLabel, statusFont, 0);

#if KAIROS_HAS_AUDIO
    s_muteBtn = lv_btn_create(s_statusPill);
    lv_obj_set_size(s_muteBtn, 26, 20);
    lv_obj_set_style_radius(s_muteBtn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_muteBtn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(s_muteBtn, lv_color_hex(0x1E293B), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(s_muteBtn, 0, 0);
    lv_obj_set_style_pad_all(s_muteBtn, 0, 0);
    lv_obj_add_event_cb(s_muteBtn, onMuteClicked, LV_EVENT_CLICKED, nullptr);

    s_muteLabel = lv_label_create(s_muteBtn);
    lv_obj_set_style_text_font(s_muteLabel, statusFont, 0);
    lv_obj_center(s_muteLabel);
#endif

#if KAIROS_HAS_SIDE_BUTTONS
    s_lockLabel = lv_label_create(s_statusPill);
    lv_obj_set_style_text_font(s_lockLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(s_lockLabel, lv_color_hex(0xF59E0B), 0);
    lv_label_set_text(s_lockLabel, "LOCK");
    lv_obj_add_flag(s_lockLabel, LV_OBJ_FLAG_HIDDEN);
#endif

    s_bleLabel = lv_label_create(s_statusPill);
    lv_obj_set_style_text_font(s_bleLabel, statusFont, 0);
}

#if KAIROS_HAS_AMOLED_GLANCE
void createGlanceOverlay() {
    lv_obj_t *topLayer = lv_layer_top();
    s_glanceOverlay = lv_obj_create(topLayer);
    lv_obj_set_size(s_glanceOverlay, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_center(s_glanceOverlay);
    lv_obj_set_style_radius(s_glanceOverlay, 0, 0);
    lv_obj_set_style_bg_color(s_glanceOverlay, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_glanceOverlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_glanceOverlay, 0, 0);
    lv_obj_set_style_pad_all(s_glanceOverlay, 0, 0);
    lv_obj_clear_flag(s_glanceOverlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_glanceOverlay, LV_OBJ_FLAG_SCROLLABLE);

    s_glanceTimerLbl = lv_label_create(s_glanceOverlay);
    lv_label_set_text(s_glanceTimerLbl, "15:00");
    lv_obj_set_style_text_font(s_glanceTimerLbl, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_letter_space(s_glanceTimerLbl, 4, 0);
    lv_obj_set_style_text_color(s_glanceTimerLbl, lv_color_hex(0xE2E8F0), 0);
    lv_obj_align(s_glanceTimerLbl, LV_ALIGN_CENTER, 0, -14);

    s_glanceClockLbl = lv_label_create(s_glanceOverlay);
    lv_label_set_text(s_glanceClockLbl, "");
    lv_obj_set_style_text_font(s_glanceClockLbl, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(s_glanceClockLbl, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(s_glanceClockLbl, LV_ALIGN_CENTER, 0, 42);

    s_glanceMetaLbl = lv_label_create(s_glanceOverlay);
    lv_label_set_text(s_glanceMetaLbl, "");
    lv_obj_set_style_text_font(s_glanceMetaLbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(s_glanceMetaLbl, lv_color_hex(0x64748B), 0);
    lv_obj_align(s_glanceMetaLbl, LV_ALIGN_CENTER, 0, 82);

    lv_obj_add_flag(s_glanceOverlay, LV_OBJ_FLAG_HIDDEN);
}
#endif

const char *batterySymbolFor(uint8_t percent, bool charging) {
    if (charging) {
        return LV_SYMBOL_CHARGE;
    }
    if (percent >= 85) {
        return LV_SYMBOL_BATTERY_FULL;
    }
    if (percent >= 60) {
        return LV_SYMBOL_BATTERY_3;
    }
    if (percent >= 35) {
        return LV_SYMBOL_BATTERY_2;
    }
    if (percent >= 15) {
        return LV_SYMBOL_BATTERY_1;
    }
    return LV_SYMBOL_BATTERY_EMPTY;
}

} // namespace

namespace UiManager {

void begin() {
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    s_tileview = lv_tileview_create(scr);
    lv_obj_set_size(s_tileview, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_center(s_tileview);
    lv_obj_set_style_bg_color(s_tileview, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_tileview, LV_OPA_COVER, 0);
    lv_obj_set_scrollbar_mode(s_tileview, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(s_tileview, onTileChanged, LV_EVENT_VALUE_CHANGED, nullptr);

    s_tiles[0] = lv_tileview_add_tile(s_tileview, 0, 0, LV_DIR_RIGHT);
    s_tiles[1] = lv_tileview_add_tile(s_tileview, 1, 0, LV_DIR_HOR);
#if KAIROS_HAS_DEVICE_SCREEN
    s_tiles[2] = lv_tileview_add_tile(s_tileview, 2, 0, LV_DIR_HOR);
    s_tiles[3] = lv_tileview_add_tile(s_tileview, 3, 0, LV_DIR_LEFT);
#else
    s_tiles[2] = lv_tileview_add_tile(s_tileview, 2, 0, LV_DIR_LEFT);
#endif
    for (uint8_t i = 0; i < TILE_COUNT; ++i) {
        styleTile(s_tiles[i]);
    }

    createStatusBar();
#if KAIROS_HAS_AMOLED_GLANCE
    createGlanceOverlay();
#endif
    updateBleStatus(false);
    updateBattery(100, false);
    refreshMuteIcon();
}

lv_obj_t *getTile(uint8_t index) {
    return (index < TILE_COUNT) ? s_tiles[index] : nullptr;
}

void setActiveTile(uint8_t index, bool animate) {
    if (!s_tileview || index >= TILE_COUNT) {
        return;
    }
    s_activeTile = index;
    lv_obj_set_tile_id(s_tileview, index, 0, animate ? LV_ANIM_ON : LV_ANIM_OFF);
}

uint8_t getActiveTileIndex() {
    return s_activeTile;
}

void updateBleStatus(bool connected) {
    if (!s_bleLabel) {
        return;
    }
    if (connected) {
        lv_label_set_text(s_bleLabel, LV_SYMBOL_BLUETOOTH " BT ON");
        lv_obj_set_style_text_color(s_bleLabel, lv_color_hex(0x60A5FA), 0);
    } else {
        lv_label_set_text(s_bleLabel, LV_SYMBOL_BLUETOOTH " WAIT");
        lv_obj_set_style_text_color(s_bleLabel, lv_color_hex(0x64748B), 0);
    }
}

void updateBattery(uint8_t percent, bool charging) {
    if (!s_batLabel) {
        return;
    }
    if (percent > 100) {
        percent = 100;
    }
    lv_color_t color = lv_color_hex(0x4ADE80);
    if (!charging && percent <= 15) {
        color = lv_color_hex(0xEF4444);
    } else if (!charging && percent <= 35) {
        color = lv_color_hex(0xF59E0B);
    }
    lv_obj_set_style_text_color(s_batLabel, color, 0);
    lv_label_set_text_fmt(s_batLabel, "%s %u%%", batterySymbolFor(percent, charging), percent);
}

void refreshMuteIcon() {
#if KAIROS_HAS_AUDIO
    if (!s_muteLabel) {
        return;
    }
    const bool muted = HapticAudio::isMuted();
    lv_label_set_text(s_muteLabel, muted ? LV_SYMBOL_MUTE : LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_style_text_color(
        s_muteLabel, muted ? lv_color_hex(0xF87171) : lv_color_hex(0xCBD5E1), 0);
#endif
}

void updateLockStatus(bool locked) {
#if KAIROS_HAS_SIDE_BUTTONS
    if (!s_lockLabel) {
        return;
    }
    if (locked) {
        lv_obj_clear_flag(s_lockLabel, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_lockLabel, LV_OBJ_FLAG_HIDDEN);
    }
#else
    (void)locked;
#endif
}

void setGlanceMode(bool active) {
#if KAIROS_HAS_AMOLED_GLANCE
    if (!s_glanceOverlay || s_glanceActive == active) {
        return;
    }
    s_glanceActive = active;
    if (active) {
        lv_obj_clear_flag(s_glanceOverlay, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_glanceOverlay, LV_OBJ_FLAG_HIDDEN);
    }
#else
    (void)active;
#endif
}

void updateGlance(const char *timerStr, const char *clockStr,
                  bool warning, bool expired, bool bleConnected, bool locked) {
#if KAIROS_HAS_AMOLED_GLANCE
    if (!s_glanceOverlay || !s_glanceActive) {
        return;
    }
    if (s_glanceTimerLbl && timerStr) {
        lv_label_set_text(s_glanceTimerLbl, timerStr);
        lv_color_t color = lv_color_hex(0xE2E8F0);
        if (expired) {
            color = lv_color_hex(0xEF4444);
        } else if (warning) {
            color = lv_color_hex(0xF59E0B);
        }
        lv_obj_set_style_text_color(s_glanceTimerLbl, color, 0);
    }
    if (s_glanceClockLbl) {
        lv_label_set_text(s_glanceClockLbl, clockStr ? clockStr : "");
    }
    if (s_glanceMetaLbl) {
        const char *bleTxt = bleConnected ? LV_SYMBOL_BLUETOOTH " ON" : LV_SYMBOL_BLUETOOTH " WAIT";
        if (locked) {
            lv_label_set_text_fmt(s_glanceMetaLbl, "%s | TOUCH LOCKED", bleTxt);
        } else {
            lv_label_set_text(s_glanceMetaLbl, bleTxt);
        }
        lv_obj_set_style_text_color(
            s_glanceMetaLbl,
            locked ? lv_color_hex(0xF59E0B)
                   : (bleConnected ? lv_color_hex(0x38BDF8) : lv_color_hex(0x64748B)),
            0);
    }
#else
    (void)timerStr;
    (void)clockStr;
    (void)warning;
    (void)expired;
    (void)bleConnected;
    (void)locked;
#endif
}

} // namespace UiManager
