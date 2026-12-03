#ifndef KAIROS_POWER_MANAGER_H
#define KAIROS_POWER_MANAGER_H

#include <stdint.h>

/**
 * Manages LiPo battery sampling, 10 s idle auto-dimming (or AMOLED Stage Glance mode),
 * and 15 min idle + disconnected BLE Deep Sleep with physical button wakeup.
 */
namespace PowerManager {

void begin();
void update(bool bleConnected);
void notifyTouchActivity();
void notifyGlanceActivity();
bool toggleGlance();
void setGlance(bool active);
bool isDimmed();
uint8_t getBatteryPercent();
uint16_t getBatteryMillivolts();
[[noreturn]] void enterDeepSleep();

} // namespace PowerManager

#endif // KAIROS_POWER_MANAGER_H
