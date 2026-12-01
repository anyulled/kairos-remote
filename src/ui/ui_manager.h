#ifndef KAIROS_UI_MANAGER_H
#define KAIROS_UI_MANAGER_H

#include <lvgl.h>
#include <stdint.h>

/**
 * Manages the circular LVGL Tileview container, top status bar
 * (battery percentage, mute toggle, touch lock indicator, BLE state),
 * and optional AMOLED true-black Stage Glance overlay.
 */
namespace UiManager {

void begin();
lv_obj_t *getTile(uint8_t index);
void setActiveTile(uint8_t index, bool animate = true);
uint8_t getActiveTileIndex();

void updateBleStatus(bool connected);
void updateBattery(uint8_t percent, bool charging = false);
void refreshMuteIcon();
void updateLockStatus(bool locked);

void setGlanceMode(bool active);
void updateGlance(const char *timerStr, const char *clockStr,
                  bool warning, bool expired, bool bleConnected, bool locked);

} // namespace UiManager

#endif // KAIROS_UI_MANAGER_H
