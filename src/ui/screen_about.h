#ifndef KAIROS_SCREEN_ABOUT_H
#define KAIROS_SCREEN_ABOUT_H

#include <lvgl.h>

/**
 * Final Tile: Speaker "About Me" screen with scannable LinkedIn QR code,
 * speaker name, and handle across all supported round displays.
 */
namespace ScreenAbout {

void create(lv_obj_t *parent);
void refreshLanguage();

} // namespace ScreenAbout

#endif // KAIROS_SCREEN_ABOUT_H
