#ifndef KAIROS_POWER_MANAGER_H
#define KAIROS_POWER_MANAGER_H

#include <stdint.h>

/**
 * Manages LiPo battery telemetry, AMOLED Stage Glance auto-dimming,
 * and idle Deep Sleep with physical button wakeup.
 */
namespace PowerManager {

void begin();
void applyConfig(uint16_t dimTimeoutSec, uint8_t glanceBrightnessPct, uint16_t sleepTimeoutMin);
void setSleepInhibited(bool inhibited);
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
