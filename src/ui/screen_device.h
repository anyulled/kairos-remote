#ifndef KAIROS_SCREEN_DEVICE_H
#define KAIROS_SCREEN_DEVICE_H

#include <lvgl.h>

/**
 * Screen 4 (M5Stack StopWatch C152): Device telemetry & hardware controls
 * (fast charge 185/425 mA, IMU gestures, touch lock, mic voice-cue, power-off).
 */
namespace ScreenDevice {

void create(lv_obj_t *parent);
void refreshTelemetry();
bool isImuFeaturesEnabled();

} // namespace ScreenDevice

#endif // KAIROS_SCREEN_DEVICE_H
