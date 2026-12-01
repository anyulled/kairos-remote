#ifndef KAIROS_MIC_VOICE_CUE_H
#define KAIROS_MIC_VOICE_CUE_H

#include <stdint.h>

/**
 * Optional MEMS microphone voice-cue listener (ES8311 ADC + I2S_NUM_1) on the
 * M5Stack StopWatch C152. Automatically starts a paused countdown on sustained speech.
 */
namespace MicVoiceCue {

bool setEnabled(bool enabled);
bool isEnabled();
uint8_t getLevelPercent();
void update();

} // namespace MicVoiceCue

#endif // KAIROS_MIC_VOICE_CUE_H
