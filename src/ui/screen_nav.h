#ifndef KAIROS_SCREEN_NAV_H
#define KAIROS_SCREEN_NAV_H

#include <lvgl.h>

/**
 * Screen 1: Radial Touch Navigation for 2D reveal.js decks.
 * Four outer 90-degree directional arcs surround the central advance button.
 */
namespace ScreenNav {

void create(lv_obj_t *parent);
void refreshLanguage();

} // namespace ScreenNav

#endif // KAIROS_SCREEN_NAV_H
