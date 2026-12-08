#ifndef KAIROS_SCREEN_TIMER_H
#define KAIROS_SCREEN_TIMER_H

#include <lvgl.h>
#include <stddef.h>
#include <stdint.h>

/**
 * Screen 3: Local presentation countdown timer backed by esp_timer_get_time().
 * State-driven icon UI (READY / RUNNING / PAUSED / OVERTIME) with a 280° progress ring,
 * -/+ talk-length tuning (01:00..120:00), live +1 min extend chip, configurable 2-pulse & 3-pulse
 * haptic warning milestones, 1.5 s hold-to-reset (with fill ring) back to the talk length,
 * and red overtime count-up (+MM:SS). Keeps running across all tiles.
 */
namespace ScreenTimer {

void create(lv_obj_t *parent);
void setPresetSeconds(uint32_t seconds);
void setWarningMinutes(uint8_t warn1Min, uint8_t warn2Min);
/** Context-sensitive primary action: start / pause / resume / stop overtime. */
void primaryAction();
/** Adjusts talk length (READY) or adds live minutes (other states). Returns true if changed. */
bool adjustMinutes(int32_t deltaMinutes);
/** Resets to the talk length when PAUSED. Returns true if reset occurred. */
bool resetToPreset();
void refreshLanguage();
/** Formats "MM:SS" while counting down or "+MM:SS" in overtime (bufSize >= 8). */
void getFormattedRemaining(char *buf, size_t bufSize);
uint32_t getRemainingSeconds();
bool isTimerSet();
bool isRunning();
bool isWarningAmber();
bool isExpired();

} // namespace ScreenTimer

#endif // KAIROS_SCREEN_TIMER_H
