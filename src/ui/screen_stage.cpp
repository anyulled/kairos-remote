#include "ui/screen_stage.h"

#include "audio/haptic_click.h"
#include "ble/hid_keyboard.h"
#include "board_pins.h"
#include "ui/i18n.h"

namespace {

enum class StageAction : uint8_t {
    ESC_OVERVIEW = 0,
    BLACK_SCREEN,
    HOME_START,
    FULLSCREEN,
    ENTER_CONFIRM,
};

struct QuadrantSpec {
    StageAction action;
    lv_align_t align;
    int16_t contentOffX;
    int16_t contentOffY;
    uint32_t bgIdleHex;
    uint32_t bgPressedHex;
};

#ifdef KAIROS_BOARD_WAVESHARE_128
constexpr lv_coord_t STAGE_QUAD_SIZE = 118;
constexpr lv_coord_t STAGE_ENTER_SIZE = 74;
constexpr lv_coord_t STAGE_ENTER_BORDER = 2;
constexpr lv_coord_t STAGE_ENTER_OUTLINE = 4;

constexpr QuadrantSpec kQuadrants[] = {
    {StageAction::ESC_OVERVIEW, LV_ALIGN_TOP_LEFT,     14,  14, 0x1C3F60, 0x2563EB},
    {StageAction::BLACK_SCREEN, LV_ALIGN_TOP_RIGHT,   -14,  14, 0x000000, 0x1E293B},
    {StageAction::HOME_START,   LV_ALIGN_BOTTOM_LEFT,  14, -14, 0x2D572C, 0x16A34A},
    {StageAction::FULLSCREEN,   LV_ALIGN_BOTTOM_RIGHT,-14, -14, 0x16535E, 0x0891B2},
};
#elif defined(KAIROS_BOARD_M5STACK_C152)
constexpr lv_coord_t STAGE_QUAD_SIZE = 232;
constexpr lv_coord_t STAGE_ENTER_SIZE = 144;
constexpr lv_coord_t STAGE_ENTER_BORDER = 3;
constexpr lv_coord_t STAGE_ENTER_OUTLINE = 6;

constexpr QuadrantSpec kQuadrants[] = {
    {StageAction::ESC_OVERVIEW, LV_ALIGN_TOP_LEFT,     26,  24, 0x1C3F60, 0x2563EB},
    {StageAction::BLACK_SCREEN, LV_ALIGN_TOP_RIGHT,   -26,  24, 0x000000, 0x1E293B},
    {StageAction::HOME_START,   LV_ALIGN_BOTTOM_LEFT,  26, -24, 0x2D572C, 0x16A34A},
    {StageAction::FULLSCREEN,   LV_ALIGN_BOTTOM_RIGHT,-26, -24, 0x16535E, 0x0891B2},
};
#else
constexpr lv_coord_t STAGE_QUAD_SIZE = 204;
constexpr lv_coord_t STAGE_ENTER_SIZE = 126;
constexpr lv_coord_t STAGE_ENTER_BORDER = 3;
constexpr lv_coord_t STAGE_ENTER_OUTLINE = 5;

constexpr QuadrantSpec kQuadrants[] = {
    {StageAction::ESC_OVERVIEW, LV_ALIGN_TOP_LEFT,     22,  22, 0x1C3F60, 0x2563EB},
    {StageAction::BLACK_SCREEN, LV_ALIGN_TOP_RIGHT,   -22,  22, 0x000000, 0x1E293B},
    {StageAction::HOME_START,   LV_ALIGN_BOTTOM_LEFT,  22, -22, 0x2D572C, 0x16A34A},
    {StageAction::FULLSCREEN,   LV_ALIGN_BOTTOM_RIGHT,-22, -22, 0x16535E, 0x0891B2},
};
#endif

lv_obj_t *s_quadLabels[4] = {nullptr, nullptr, nullptr, nullptr};
lv_obj_t *s_okLabel = nullptr;

void dispatchStageAction(StageAction action) {
    HapticAudio::playStageClick();
    switch (action) {
        case StageAction::ESC_OVERVIEW:
            BleHidKeyboard::sendKey(KEY_ESC);
            break;
        case StageAction::BLACK_SCREEN:
            BleHidKeyboard::sendChar('b');
            break;
        case StageAction::HOME_START:
            BleHidKeyboard::sendKey(KEY_HOME);
            break;
        case StageAction::FULLSCREEN:
            BleHidKeyboard::sendChar('f');
            break;
        case StageAction::ENTER_CONFIRM:
            BleHidKeyboard::sendKey(KEY_RETURN);
            break;
    }
}

void onStageButtonEvent(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_SHORT_CLICKED) {
        return;
    }
    const lv_indev_t *indev = lv_indev_get_act();
    if (indev && lv_indev_get_scroll_obj(indev) != nullptr) {
        return;
    }
    const auto action = static_cast<StageAction>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    dispatchStageAction(action);
}

lv_obj_t *createQuadrantSector(lv_obj_t *clipCircle, const QuadrantSpec &spec) {
#ifdef KAIROS_BOARD_WAVESHARE_128
    const lv_font_t *titleFont = &lv_font_montserrat_12;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    const lv_font_t *titleFont = &lv_font_montserrat_22;
#else
    const lv_font_t *titleFont = &lv_font_montserrat_18;
#endif

    lv_obj_t *btn = lv_btn_create(clipCircle);
    lv_obj_set_size(btn, STAGE_QUAD_SIZE, STAGE_QUAD_SIZE);
    lv_obj_align(btn, spec.align, 0, 0);
    lv_obj_set_style_radius(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(spec.bgIdleHex), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(spec.bgPressedHex), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(
        btn, onStageButtonEvent, LV_EVENT_SHORT_CLICKED,
        reinterpret_cast<void *>(static_cast<uintptr_t>(spec.action)));

    lv_obj_t *title = lv_label_create(btn);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, titleFont, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, spec.contentOffX, spec.contentOffY);
    lv_obj_clear_flag(title, LV_OBJ_FLAG_CLICKABLE);
    return title;
}

} // namespace

namespace ScreenStage {

void create(lv_obj_t *parent) {
#ifdef KAIROS_BOARD_WAVESHARE_128
    const lv_font_t *okFont = &lv_font_montserrat_18;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    const lv_font_t *okFont = &lv_font_montserrat_28;
#else
    const lv_font_t *okFont = &lv_font_montserrat_24;
#endif

    lv_obj_t *clipCircle = lv_obj_create(parent);
    lv_obj_set_size(clipCircle, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_center(clipCircle);
    lv_obj_set_style_radius(clipCircle, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(clipCircle, true, 0);
    lv_obj_set_style_bg_color(clipCircle, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(clipCircle, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(clipCircle, 0, 0);
    lv_obj_set_style_pad_all(clipCircle, 0, 0);
    lv_obj_clear_flag(clipCircle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(clipCircle, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);

    for (size_t i = 0; i < 4; ++i) {
        s_quadLabels[i] = createQuadrantSector(clipCircle, kQuadrants[i]);
    }

    lv_obj_t *enterBtn = lv_btn_create(clipCircle);
    lv_obj_set_size(enterBtn, STAGE_ENTER_SIZE, STAGE_ENTER_SIZE);
    lv_obj_center(enterBtn);
    lv_obj_set_style_radius(enterBtn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(enterBtn, lv_color_hex(0x20586E), 0);
    lv_obj_set_style_bg_color(enterBtn, lv_color_hex(0x0284C7), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(enterBtn, STAGE_ENTER_BORDER, 0);
    lv_obj_set_style_border_color(enterBtn, lv_color_hex(0x4BA3B5), 0);
    lv_obj_set_style_outline_width(enterBtn, STAGE_ENTER_OUTLINE, 0);
    lv_obj_set_style_outline_color(enterBtn, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_width(enterBtn, 0, 0);
    lv_obj_add_flag(enterBtn, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_add_event_cb(
        enterBtn, onStageButtonEvent, LV_EVENT_SHORT_CLICKED,
        reinterpret_cast<void *>(static_cast<uintptr_t>(StageAction::ENTER_CONFIRM)));

    s_okLabel = lv_label_create(enterBtn);
    lv_obj_set_style_text_font(s_okLabel, okFont, 0);
    lv_obj_set_style_text_color(s_okLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(s_okLabel);

    refreshLanguage();
}

void refreshLanguage() {
    const Kairos::UiStrings &str = I18n::strings();
    const char *quadTexts[4] = {
        str.stageOverview,
        str.stageBlack,
        str.stageHome,
        str.stageFullscreen,
    };
    for (size_t i = 0; i < 4; ++i) {
        if (s_quadLabels[i]) {
            lv_label_set_text(s_quadLabels[i], quadTexts[i]);
        }
    }
    if (s_okLabel) {
        lv_label_set_text(s_okLabel, str.stageOk);
    }
}

} // namespace ScreenStage
