#ifndef KAIROS_UI_MANAGER_H
#define KAIROS_UI_MANAGER_H

#include <lvgl.h>
#include <stdint.h>

/**
 * Manages the circular LVGL Tileview container, top status bar
 * (battery percentage, mute toggle, BLE state),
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

void setGlanceMode(bool active);
bool isGlanceActive();
void updateGlance(bool timerSet, const char *timerStr, const char *dateTimeStr,
                  bool warning, bool expired, bool bleConnected);

} // namespace UiManager

#endif // KAIROS_UI_MANAGER_H
