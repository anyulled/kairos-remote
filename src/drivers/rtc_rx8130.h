#ifndef KAIROS_RTC_RX8130_H
#define KAIROS_RTC_RX8130_H

#include <stdint.h>

/**
 * I2C driver for the Epson RX8130CE hardware RTC (0x32) on the M5Stack StopWatch C152.
 */
namespace RtcRx8130 {

struct RtcDateTime {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday; // 0 = Sun .. 6 = Sat
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
};

bool begin();
bool isAvailable();
bool getTime(uint8_t &hour, uint8_t &minute, uint8_t &second);
bool setTime(uint8_t hour, uint8_t minute, uint8_t second);
bool getDateTime(RtcDateTime &dt);
bool setDateTime(const RtcDateTime &dt);

} // namespace RtcRx8130

#endif // KAIROS_RTC_RX8130_H
