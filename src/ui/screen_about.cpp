#include "ui/screen_about.h"

#include <string.h>

#include "board_pins.h"
#include "ui/i18n.h"

namespace {

constexpr const char *LINKEDIN_URL = "https://www.linkedin.com/in/anyulled/";
constexpr const char *DISPLAY_NAME = "Anyul Rivas";
constexpr const char *DISPLAY_HANDLE = "@anyulled";

lv_obj_t *s_hintLbl = nullptr;

} // namespace

namespace ScreenAbout {

void create(lv_obj_t *parent) {
#ifdef KAIROS_BOARD_WAVESHARE_128
    constexpr lv_coord_t cardSize = 112;
    constexpr lv_coord_t cardRadius = 10;
    constexpr lv_coord_t cardOffY = -14;
    constexpr lv_coord_t qrSize = 96;
    constexpr lv_coord_t nameOffY = 58;
    constexpr lv_coord_t handleOffY = 78;
    constexpr lv_coord_t hintOffY = -8;
    const lv_font_t *nameFont = &lv_font_montserrat_16;
    const lv_font_t *handleFont = &lv_font_montserrat_12;
    const lv_font_t *hintFont = &lv_font_montserrat_10;
#elif defined(KAIROS_BOARD_M5STACK_C152)
    constexpr lv_coord_t cardSize = 227;
    constexpr lv_coord_t cardRadius = 18;
    constexpr lv_coord_t cardOffY = -28;
    constexpr lv_coord_t qrSize = 203;
    constexpr lv_coord_t nameOffY = 114;
    constexpr lv_coord_t handleOffY = 148;
    constexpr lv_coord_t hintOffY = -20;
    const lv_font_t *nameFont = &lv_font_montserrat_28;
    const lv_font_t *handleFont = &lv_font_montserrat_18;
    const lv_font_t *hintFont = &lv_font_montserrat_14;
#else
    constexpr lv_coord_t cardSize = 196;
    constexpr lv_coord_t cardRadius = 16;
    constexpr lv_coord_t cardOffY = -24;
    constexpr lv_coord_t qrSize = 174;
    constexpr lv_coord_t nameOffY = 98;
    constexpr lv_coord_t handleOffY = 128;
    constexpr lv_coord_t hintOffY = -16;
    const lv_font_t *nameFont = &lv_font_montserrat_24;
    const lv_font_t *handleFont = &lv_font_montserrat_16;
    const lv_font_t *hintFont = &lv_font_montserrat_14;
#endif

    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, cardSize, cardSize);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, cardOffY);
    lv_obj_set_style_radius(card, cardRadius, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *qr = lv_qrcode_create(card, qrSize, lv_color_hex(0x000000), lv_color_hex(0xFFFFFF));
    lv_qrcode_update(qr, LINKEDIN_URL, static_cast<uint32_t>(strlen(LINKEDIN_URL)));
    lv_obj_center(qr);
    lv_obj_clear_flag(qr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(qr, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *nameLbl = lv_label_create(parent);
    lv_label_set_text(nameLbl, DISPLAY_NAME);
    lv_obj_set_style_text_font(nameLbl, nameFont, 0);
    lv_obj_set_style_text_color(nameLbl, lv_color_hex(0xF8FAFC), 0);
    lv_obj_align(nameLbl, LV_ALIGN_CENTER, 0, nameOffY);

    lv_obj_t *handleLbl = lv_label_create(parent);
    lv_label_set_text(handleLbl, DISPLAY_HANDLE);
    lv_obj_set_style_text_font(handleLbl, handleFont, 0);
    lv_obj_set_style_text_color(handleLbl, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(handleLbl, LV_ALIGN_CENTER, 0, handleOffY);

    s_hintLbl = lv_label_create(parent);
    lv_obj_set_style_text_font(s_hintLbl, hintFont, 0);
    lv_obj_set_style_text_color(s_hintLbl, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(s_hintLbl, LV_ALIGN_BOTTOM_MID, 0, hintOffY);

    refreshLanguage();
}

void refreshLanguage() {
    if (s_hintLbl) {
        lv_label_set_text_fmt(s_hintLbl, LV_SYMBOL_LEFT " %s", I18n::strings().swipe);
    }
}

} // namespace ScreenAbout
