#ifndef KAIROS_SCREEN_DEVICE_H
#define KAIROS_SCREEN_DEVICE_H

#include <lvgl.h>

/**
 * Screen 4: Menu & Device Controls across all boards
 * (3-way EN/ES/CA language switch, plus M5Stack C152 telemetry, fast charge, and power-off).
 */
namespace ScreenDevice {

void create(lv_obj_t *parent);
void refreshTelemetry();
void refreshLanguage();

} // namespace ScreenDevice

#endif // KAIROS_SCREEN_DEVICE_H
