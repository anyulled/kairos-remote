#ifndef KAIROS_M5IOE1_H
#define KAIROS_M5IOE1_H

#include <stdint.h>

/**
 * I2C driver for the M5IOE1 14-pin I/O expander and PWM controller (0x4F)
 * on the M5Stack StopWatch C152.
 */
namespace M5ioe1 {

bool begin();
bool digitalWrite(uint8_t pin, bool high);
bool pulseReset(uint8_t pin, uint32_t lowMs, uint32_t highMs);
bool setVibration(uint8_t level);

} // namespace M5ioe1

#endif // KAIROS_M5IOE1_H
