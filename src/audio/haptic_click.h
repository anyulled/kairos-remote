#ifndef KAIROS_HAPTIC_CLICK_H
#define KAIROS_HAPTIC_CLICK_H

#include <stdint.h>

/**
 * Non-blocking I2S audio feedback (PCM5101 or ES8311) and optional motor haptics.
 * Synthesizes a crisp 18 ms damped mechanical click and a double-pulse timer alarm.
 */
namespace HapticAudio {

bool begin();
void update();
void playClick();
void playPrevClick();
void playStageClick();
void playWarning(uint8_t pulses);
void playAlarm();

void suspendSpeaker();
void resumeSpeaker();

void setMuted(bool muted);
bool isMuted();
bool toggleMute();

void setVibrationEnabled(bool enabled);
bool isVibrationEnabled();

} // namespace HapticAudio

#endif // KAIROS_HAPTIC_CLICK_H
