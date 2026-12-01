#ifndef KAIROS_STOPWATCH_BUTTONS_H
#define KAIROS_STOPWATCH_BUTTONS_H

/**
 * Physical side button handler for the M5Stack StopWatch C152:
 *  - Short BtnB (right/forefinger): SPACE (next slide)
 *  - Short BtnA (left/thumb): LEFT_ARROW (previous slide)
 *  - Long BtnA (600 ms): 'b' (Blackout toggle)
 *  - Long BtnB (600 ms): Timer Play/Pause
 *  - Hold BtnA + BtnB (600 ms): Touchscreen lock toggle
 *  (Automatically swaps logical A/B when the screen is flipped 180 deg.)
 */
namespace StopwatchButtons {

void begin();
void update();

} // namespace StopwatchButtons

#endif // KAIROS_STOPWATCH_BUTTONS_H
