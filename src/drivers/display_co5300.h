#ifndef KAIROS_DISPLAY_CO5300_H
#define KAIROS_DISPLAY_CO5300_H

#include <lvgl.h>
#include <stdint.h>

/**
 * QSPI AMOLED display driver for the Chipone CO5300 (468x468 logical, 1.75" round)
 * on the M5Stack StopWatch C152, with 2-pixel XY alignment, internal DMA SRAM
 * double-buffering, async QSPI DMA transfers, and hardware TE VSync.
 */
namespace DisplayCo5300 {

bool begin();
lv_disp_t *registerLvglDisplay();
void drawBitmap(int16_t x1, int16_t y1, int16_t x2, int16_t y2, const uint16_t *pixels);
void setBrightness(uint8_t percent);
uint8_t getBrightness();
void setFlipped180(bool flipped);
bool isFlipped180();
void enterSleep();
void exitSleep();

} // namespace DisplayCo5300

#endif // KAIROS_DISPLAY_CO5300_H
