#ifndef KAIROS_SCREEN_STAGE_H
#define KAIROS_SCREEN_STAGE_H

#include <lvgl.h>

/**
 * Screen 2: Stage Control Quadrant View (Overview, Q&A, Home, Fullscreen, OK).
 */
namespace ScreenStage {

void create(lv_obj_t *parent);
void refreshLanguage();

} // namespace ScreenStage

#endif // KAIROS_SCREEN_STAGE_H
