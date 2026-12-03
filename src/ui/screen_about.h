#ifndef KAIROS_SCREEN_ABOUT_H
#define KAIROS_SCREEN_ABOUT_H

#include <lvgl.h>

/**
 * Final Tile: Speaker "About Me" screen showing app name/version,
 * scannable QR code, speaker name, and handle.
 */
namespace ScreenAbout {

void create(lv_obj_t *parent);
void refreshLanguage();
void refreshProfile();

} // namespace ScreenAbout

#endif // KAIROS_SCREEN_ABOUT_H
