#include "Arduino.h"
#include "esp_timer.h"

#include "audio/haptic_click.h"
#include "ble/hid_keyboard.h"
#include "board_pins.h"
#include "drivers/board_hal.h"
#include "drivers/imu_bmi270.h"
#include "drivers/m5ioe1.h"
#include "drivers/m5pm1.h"
#include "drivers/rtc_rx8130.h"
#include "drivers/touch_stopwatch.h"
#include "net/web_config.h"
#include "power/power_manager.h"

namespace {
uint32_t g_fakeMillis = 100;
bool g_muted = false;
bool g_vibEnabled = true;
bool g_fastCharge = false;
bool g_imuEnabled = true;
bool g_touchLocked = false;
bool g_wifiActive = false;
} // namespace

extern "C" uint32_t millis(void) {
    return g_fakeMillis;
}

extern "C" void delay(uint32_t) {}

void previewAdvanceMillis(uint32_t ms) {
    g_fakeMillis += ms;
}

extern "C" int64_t esp_timer_get_time(void) {
    return static_cast<int64_t>(g_fakeMillis) * 1000LL;
}

namespace HapticAudio {
bool begin() { return true; }
void update() {}
void playClick() {}
void playPrevClick() {}
void playStageClick() {}
void playWarning(uint8_t) {}
void playAlarm() {}
void suspendSpeaker() {}
void resumeSpeaker() {}
void setMuted(bool muted) { g_muted = muted; }
bool isMuted() { return g_muted; }
bool toggleMute() {
    g_muted = !g_muted;
    return g_muted;
}
void setVibrationEnabled(bool enabled) { g_vibEnabled = enabled; }
bool isVibrationEnabled() { return g_vibEnabled; }
} // namespace HapticAudio

namespace BleHidKeyboard {
bool begin(const char *) { return true; }
void end() {}
bool sendKey(uint8_t, uint8_t) { return true; }
bool sendChar(char) { return true; }
bool isConnected() { return true; }
void setBatteryLevel(uint8_t) {}
} // namespace BleHidKeyboard

namespace DisplayCo5300 {
bool begin() { return true; }
lv_disp_t *registerLvglDisplay() { return nullptr; }
void drawBitmap(int16_t, int16_t, int16_t, int16_t, const uint16_t *) {}
void setBrightness(uint8_t) {}
uint8_t getBrightness() { return 100; }
void setFlipped180(bool) {}
bool isFlipped180() { return false; }
void enterSleep() {}
void exitSleep() {}
} // namespace DisplayCo5300

namespace TouchStopwatch {
bool begin() { return true; }
bool readPoint(int16_t &, int16_t &) { return false; }
void setActivityCallback(ActivityCallback) {}
void setSerialLogEnabled(bool) {}
void setFlipped180(bool) {}
void setTouchLocked(bool locked) { g_touchLocked = locked; }
void setFaceDownLocked(bool) {}
bool isUserLocked() { return g_touchLocked; }
bool isTouchLocked() { return g_touchLocked; }
lv_indev_t *registerLvglTouch(uint8_t, uint8_t) { return nullptr; }
} // namespace TouchStopwatch

namespace M5ioe1 {
bool begin() { return true; }
bool digitalWrite(uint8_t, bool) { return true; }
bool pulseReset(uint8_t, uint32_t, uint32_t) { return true; }
bool setVibration(uint8_t) { return true; }
} // namespace M5ioe1

namespace M5pm1 {
bool begin() { return true; }
bool readBatteryMillivolts(uint16_t &mv) {
    mv = 4120;
    return true;
}
bool readVbusMillivolts(uint16_t &mv) {
    mv = 5050;
    return true;
}
bool isUsbPowerPresent() { return true; }
bool setFastCharge(bool fast425mA) {
    g_fastCharge = fast425mA;
    return true;
}
bool isFastChargeEnabled() { return g_fastCharge; }
bool enableMotionWake() { return true; }
bool consumeSingleClick() { return false; }
bool powerOff() { return true; }
} // namespace M5pm1

namespace ImuBmi270 {
bool begin() { return true; }
bool readAccelG(float &, float &, float &) { return false; }
bool setEnabled(bool enabled) {
    g_imuEnabled = enabled;
    return true;
}
bool isEnabled() { return g_imuEnabled; }
void enterLowPower() {}
} // namespace ImuBmi270

namespace RtcRx8130 {
bool begin() { return true; }
bool isAvailable() { return true; }
bool getDateTime(RtcDateTime &dt) {
    dt = {2026, 12, 3, 4, 17, 22, 0};
    return true;
}
bool setDateTime(const RtcDateTime &) { return true; }
bool getTime(uint8_t &hour, uint8_t &minute, uint8_t &second) {
    hour = 17;
    minute = 22;
    second = 0;
    return true;
}
bool setTime(uint8_t, uint8_t, uint8_t) { return true; }
} // namespace RtcRx8130

namespace WebConfig {
bool start() {
    g_wifiActive = true;
    return true;
}
void stop() { g_wifiActive = false; }
bool toggle() {
    g_wifiActive = !g_wifiActive;
    return g_wifiActive;
}
bool isActive() { return g_wifiActive; }
void update() {}
const char *ssid() { return "Kairos-Setup"; }
const char *password() { return "kairos1234"; }
const char *ipAddress() { return "192.168.4.1"; }
} // namespace WebConfig

namespace PowerManager {
void begin() {}
void applyConfig(uint16_t, uint8_t, uint16_t) {}
void setSleepInhibited(bool) {}
void update(bool) {}
void notifyTouchActivity() {}
void notifyGlanceActivity() {}
bool toggleGlance() { return false; }
void setGlance(bool) {}
bool isDimmed() { return false; }
uint8_t getBatteryPercent() { return 85; }
uint16_t getBatteryMillivolts() { return 4120; }
[[noreturn]] void enterDeepSleep() {
    for (;;) {}
}
} // namespace PowerManager
