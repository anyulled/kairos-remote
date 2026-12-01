#ifndef KAIROS_TOUCH_STOPWATCH_H
#define KAIROS_TOUCH_STOPWATCH_H

#include <lvgl.h>
#include <stdint.h>

/**
 * Capacitive touch driver for the M5Stack StopWatch C152.
 * Auto-detects CST820B (0x15) or CST9217 (0x5A) over I2C with falling-edge IRQ on GPIO 13.
 */
namespace TouchStopwatch {

using ActivityCallback = void (*)(int16_t x, int16_t y, bool pressed);

bool begin();
bool readPoint(int16_t &x, int16_t &y);
void setActivityCallback(ActivityCallback cb);
void setSerialLogEnabled(bool enabled);
void setFlipped180(bool flipped);
void setTouchLocked(bool locked);
void setFaceDownLocked(bool locked);
bool isUserLocked();
bool isTouchLocked();
lv_indev_t *registerLvglTouch(uint8_t scrollLimit = 30, uint8_t scrollThrow = 14);

} // namespace TouchStopwatch

#endif // KAIROS_TOUCH_STOPWATCH_H
