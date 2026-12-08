#ifndef KAIROS_M5PM1_H
#define KAIROS_M5PM1_H

#include <stdint.h>

/**
 * I2C driver for the M5PM1 multi-level PMIC (0x6E) on the M5Stack StopWatch C152.
 * Handles rail setup, battery/VBUS telemetry, charge current selection, and shutdown.
 */
namespace M5pm1 {

bool begin();
bool readBatteryMillivolts(uint16_t &mv);
bool readVbusMillivolts(uint16_t &mv);
bool isUsbPowerPresent();
bool setFastCharge(bool fast425mA);
bool isFastChargeEnabled();
bool enableMotionWake();
bool consumeSingleClick();
bool powerOff();

} // namespace M5pm1

#endif // KAIROS_M5PM1_H
