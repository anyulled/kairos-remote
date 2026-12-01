#ifndef KAIROS_SCREEN_TIMER_H
#define KAIROS_SCREEN_TIMER_H

#include <lvgl.h>
#include <stddef.h>
#include <stdint.h>

/**
 * Screen 3: Local presentation countdown timer backed by esp_timer_get_time().
 * Continues running across all tiles, supports live +1/+2/+5 min adjustments,
 * amber (<2 min) and blinking red (00:00) alerts, 2m/1m haptic cues, and 1.5s hold-to-reset.
 */
namespace ScreenTimer {

void create(lv_obj_t *parent);
void setRemainingSeconds(uint32_t seconds);
void togglePlayPause();
void getFormattedRemaining(char *buf, size_t bufSize);
uint32_t getRemainingSeconds();
bool isRunning();
bool isWarningAmber();
bool isExpired();

} // namespace ScreenTimer

#endif // KAIROS_SCREEN_TIMER_H
