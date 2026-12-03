#include "ui/screen_about.h"

#include <string.h>

#include "app_version.h"
#include "board_pins.h"
#include "config/config_store.h"
#include "ui/i18n.h"

namespace {

lv_obj_t *s_qr = nullptr;
lv_obj_t *s_nameLbl = nullptr;
lv_obj_t *s_handleLbl = nullptr;
lv_obj_t *s_hintLbl = nullptr;

} // namespace

namespace ScreenAbout {

void create(lv_obj_t *parent) {
    constexpr lv_coord_t verOffY = -162;
    constexpr lv_coord_t cardSize = 196;
    constexpr lv_coord_t cardRadius = 16;
    constexpr lv_coord_t cardOffY = -42;
    constexpr lv_coord_t qrSize = 176;
    constexpr lv_coord_t nameOffY = 88;
    constexpr lv_coord_t handleOffY = 122;
    constexpr lv_coord_t hintOffY = -20;

    lv_obj_t *verLbl = lv_label_create(parent);
    lv_label_set_text(verLbl, "Kairos Remote v" KAIROS_APP_VERSION);
    lv_obj_set_style_text_font(verLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(verLbl, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(verLbl, LV_ALIGN_CENTER, 0, verOffY);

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

    s_qr = lv_qrcode_create(card, qrSize, lv_color_hex(0x000000), lv_color_hex(0xFFFFFF));
    lv_obj_center(s_qr);
    lv_obj_clear_flag(s_qr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(s_qr, LV_OBJ_FLAG_CLICKABLE);

    s_nameLbl = lv_label_create(parent);
    lv_obj_set_style_text_font(s_nameLbl, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(s_nameLbl, lv_color_hex(0xF8FAFC), 0);
    lv_obj_align(s_nameLbl, LV_ALIGN_CENTER, 0, nameOffY);

    s_handleLbl = lv_label_create(parent);
    lv_obj_set_style_text_font(s_handleLbl, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(s_handleLbl, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(s_handleLbl, LV_ALIGN_CENTER, 0, handleOffY);

    s_hintLbl = lv_label_create(parent);
    lv_obj_set_style_text_font(s_hintLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_hintLbl, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(s_hintLbl, LV_ALIGN_BOTTOM_MID, 0, hintOffY);

    refreshProfile();
    refreshLanguage();
}

void refreshProfile() {
    const Kairos::AppConfig &cfg = ConfigStore::get();
    if (s_qr) {
        lv_qrcode_update(s_qr, cfg.aboutUrl, static_cast<uint32_t>(strlen(cfg.aboutUrl)));
    }
    if (s_nameLbl) {
        lv_label_set_text(s_nameLbl, cfg.aboutName);
    }
    if (s_handleLbl) {
        lv_label_set_text(s_handleLbl, cfg.aboutHandle);
    }
}

void refreshLanguage() {
    if (s_hintLbl) {
        lv_label_set_text_fmt(s_hintLbl, LV_SYMBOL_LEFT " %s", I18n::strings().swipe);
    }
}

} // namespace ScreenAbout
