#include <unity.h>

#include "ble/hid_keymap.h"
#include "config/app_config.h"
#include "drivers/button_logic.h"
#include "drivers/imu_logic.h"
#include "power/power_state.h"
#include "ui/i18n.h"
#include "ui/nav_math.h"
#include "ui/timer_engine.h"

using Kairos::ButtonAction;
using Kairos::CountdownEngine;
using Kairos::DualButtonEngine;
using Kairos::ImuGestureEngine;
using Kairos::ImuStepResult;
using Kairos::PowerPolicy;
using Kairos::PowerStepResult;
using Kairos::StopwatchCommand;
using Kairos::TimerEvent;
using Kairos::TimerState;
using KairosMath::NavZone;

void setUp(void) {}
void tearDown(void) {}

void test_radial_center_space(void) {
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::CENTER_SPACE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(206, 206)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::CENTER_SPACE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(250, 250)));
}

void test_radial_four_arcs(void) {
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_UP),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(206, 56)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_DOWN),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(206, 356)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_LEFT),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(56, 206)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_RIGHT),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(356, 206)));
}

void test_radial_deadbands(void) {
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(206 + 90, 206)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(206 + 105, 206 + 105)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(10, 10)));
}

void test_radial_240x240_zones(void) {
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::CENTER_SPACE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(120, 120, 120, 46, 52, 120)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::CENTER_SPACE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(140, 140, 120, 46, 52, 120)));

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_UP),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(120, 35, 120, 46, 52, 120)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_DOWN),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(120, 205, 120, 46, 52, 120)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_LEFT),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(35, 120, 120, 46, 52, 120)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_RIGHT),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(205, 120, 120, 46, 52, 120)));

    // Deadbands: gap ring (46..52 px), diagonal gap (45 deg), and out-of-disc corner
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(120 + 49, 120, 120, 46, 52, 120)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(120 + 60, 120 + 60, 120, 46, 52, 120)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(5, 5, 120, 46, 52, 120)));
}

void test_radial_468x468_zones(void) {
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::CENTER_SPACE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(234, 234, 234, 96, 108, 234)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::CENTER_SPACE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(280, 280, 234, 96, 108, 234)));

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_UP),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(234, 66, 234, 96, 108, 234)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_DOWN),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(234, 402, 234, 96, 108, 234)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_LEFT),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(66, 234, 234, 96, 108, 234)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::ARC_RIGHT),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(402, 234, 234, 96, 108, 234)));

    // Deadbands: gap ring (96..108 px), diagonal gap (45 deg), and out-of-disc corner
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(234 + 102, 234, 234, 96, 108, 234)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(234 + 120, 234 + 120, 234, 96, 108, 234)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(NavZone::NONE),
                            static_cast<uint8_t>(KairosMath::classifyRadialTouch(10, 10, 234, 96, 108, 234)));
}

void test_lipo_voltage_to_percent(void) {
    TEST_ASSERT_EQUAL_UINT8(0, KairosMath::voltageMvToPercent(3100));
    TEST_ASSERT_EQUAL_UINT8(0, KairosMath::voltageMvToPercent(3300));
    TEST_ASSERT_EQUAL_UINT8(42, KairosMath::voltageMvToPercent(3700));
    TEST_ASSERT_EQUAL_UINT8(100, KairosMath::voltageMvToPercent(4200));
    TEST_ASSERT_EQUAL_UINT8(100, KairosMath::voltageMvToPercent(4350));
}

void test_timer_formatting(void) {
    char buf[8] = {};
    KairosMath::formatTimerMMSS(0, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("00:00", buf);

    KairosMath::formatTimerMMSS(119, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("01:59", buf);

    KairosMath::formatTimerMMSS(900, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("15:00", buf);

    KairosMath::formatTimerMMSS(7200, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("120:00", buf);

    KairosMath::formatTimerMMSS(9000, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("120:00", buf);
}

void test_hid_ascii_keymap(void) {
    uint8_t mod = 0;
    uint8_t code = 0;

    TEST_ASSERT_TRUE(asciiToHidKey('b', mod, code));
    TEST_ASSERT_EQUAL_HEX8(HID_MOD_NONE, mod);
    TEST_ASSERT_EQUAL_HEX8(0x05, code);

    TEST_ASSERT_TRUE(asciiToHidKey('q', mod, code));
    TEST_ASSERT_EQUAL_HEX8(HID_MOD_NONE, mod);
    TEST_ASSERT_EQUAL_HEX8(0x14, code);

    TEST_ASSERT_TRUE(asciiToHidKey('f', mod, code));
    TEST_ASSERT_EQUAL_HEX8(HID_MOD_NONE, mod);
    TEST_ASSERT_EQUAL_HEX8(0x09, code);

    TEST_ASSERT_TRUE(asciiToHidKey(' ', mod, code));
    TEST_ASSERT_EQUAL_HEX8(KEY_SPACE, code);

    TEST_ASSERT_TRUE(asciiToHidKey('A', mod, code));
    TEST_ASSERT_EQUAL_HEX8(HID_MOD_LEFT_SHIFT, mod);
    TEST_ASSERT_EQUAL_HEX8(0x04, code);

    TEST_ASSERT_FALSE(asciiToHidKey('\x01', mod, code));
}

void test_timer_engine_play_pause_and_live_add(void) {
    CountdownEngine timer(120 * 1000ULL); // 2:00
    int64_t now = 1000000LL;

    TEST_ASSERT_FALSE(timer.isActive());
    TEST_ASSERT_FALSE(timer.isRunning());
    TEST_ASSERT_EQUAL_UINT32(120, timer.displaySeconds(now));

    timer.primaryAction(now);
    TEST_ASSERT_TRUE(timer.isActive());
    TEST_ASSERT_TRUE(timer.isRunning());

    // Advance 30 s -> 90 s left (under default 5 min warn2 -> amber warning)
    now += 30000000LL;
    TEST_ASSERT_FALSE(timer.tick(now));
    TEST_ASSERT_EQUAL_UINT32(90, timer.displaySeconds(now));
    TEST_ASSERT_TRUE(timer.isWarningAmber(now));

    // Live +5 min while running -> 390 s left (not amber)
    timer.addMinutes(5, now);
    TEST_ASSERT_TRUE(timer.isRunning());
    TEST_ASSERT_EQUAL_UINT32(390, timer.displaySeconds(now));
    TEST_ASSERT_FALSE(timer.isWarningAmber(now));

    // Pause keeps remaining time frozen (still active for Glance)
    timer.primaryAction(now);
    TEST_ASSERT_FALSE(timer.isRunning());
    TEST_ASSERT_TRUE(timer.isActive());
    now += 60000000LL;
    TEST_ASSERT_EQUAL_UINT32(390, timer.displaySeconds(now));

    // Clamps at 120:00
    timer.addMinutes(120, now);
    TEST_ASSERT_EQUAL_UINT32(7200, timer.displaySeconds(now));
}

void test_timer_engine_preset_adjust_ready_only(void) {
    CountdownEngine timer; // 15:00 default
    int64_t now = 0;

    TEST_ASSERT_TRUE(timer.adjustPresetMinutes(1));
    TEST_ASSERT_EQUAL_UINT32(16 * 60, timer.displaySeconds(now));
    TEST_ASSERT_TRUE(timer.adjustPresetMinutes(-2));
    TEST_ASSERT_EQUAL_UINT32(14 * 60, timer.displaySeconds(now));

    // Clamped to 01:00 .. 120:00
    TEST_ASSERT_TRUE(timer.adjustPresetMinutes(-100));
    TEST_ASSERT_EQUAL_UINT32(60, timer.displaySeconds(now));
    TEST_ASSERT_FALSE(timer.adjustPresetMinutes(-1));
    TEST_ASSERT_TRUE(timer.adjustPresetMinutes(200));
    TEST_ASSERT_EQUAL_UINT32(7200, timer.displaySeconds(now));

    // Preset cannot be changed once running
    timer.setPresetSeconds(10 * 60);
    timer.primaryAction(now);
    TEST_ASSERT_FALSE(timer.adjustPresetMinutes(-1));
    TEST_ASSERT_EQUAL_UINT32(10 * 60, timer.displaySeconds(now));
}

void test_timer_engine_expiration_overtime_count_up(void) {
    CountdownEngine timer(5000ULL); // clamps to 01:00 minimum preset
    TEST_ASSERT_EQUAL_UINT32(60, timer.displaySeconds(0));

    int64_t now = 0;
    timer.primaryAction(now);

    now = 60000000LL;
    TEST_ASSERT_TRUE(timer.tick(now));
    TEST_ASSERT_TRUE(timer.isExpired());
    TEST_ASSERT_TRUE(timer.isOvertime());
    TEST_ASSERT_TRUE(timer.isActive());
    TEST_ASSERT_FALSE(timer.isRunning());
    TEST_ASSERT_EQUAL_UINT32(0, timer.displaySeconds(now));

    // Subsequent ticks must not re-fire alarm; overtime counts up
    TEST_ASSERT_FALSE(timer.tick(now + 100000LL));
    TEST_ASSERT_EQUAL_UINT32(42, timer.overtimeSeconds(now + 42500000LL));

    char buf[12] = {};
    KairosMath::formatOvertimeMMSS(timer.overtimeSeconds(now + 83000000LL), buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("+01:23", buf);

    // Adding +1 min in overtime starts a fresh 1-min countdown
    timer.addMinutes(1, now + 90000000LL);
    TEST_ASSERT_TRUE(timer.isRunning());
    TEST_ASSERT_FALSE(timer.isExpired());
    TEST_ASSERT_EQUAL_UINT32(60, timer.displaySeconds(now + 90000000LL));

    // Expire again, then primaryAction stops and restores the preset in READY
    TEST_ASSERT_TRUE(timer.tick(now + 150000000LL));
    timer.primaryAction(now + 151000000LL);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerState::READY),
                            static_cast<uint8_t>(timer.state()));
    TEST_ASSERT_FALSE(timer.isActive());
    TEST_ASSERT_EQUAL_UINT32(60, timer.displaySeconds(now + 151000000LL));
}

void test_timer_engine_hold_reset_restores_preset(void) {
    CountdownEngine timer(15 * 60000ULL);
    int64_t now = 1000000LL;
    timer.primaryAction(now);

    // Reset is not offered while running
    timer.beginResetHold(now);
    TEST_ASSERT_FALSE(timer.isResetHoldActive());
    TEST_ASSERT_FALSE(timer.updateResetHold(now + 2000000LL));

    // Pause after 60 s -> 14:00
    now += 60000000LL;
    timer.primaryAction(now);
    TEST_ASSERT_TRUE(timer.canReset());
    TEST_ASSERT_EQUAL_UINT32(14 * 60, timer.displaySeconds(now));

    // Hold < 1.5 s reports ring progress and cancels cleanly on release
    timer.beginResetHold(now);
    TEST_ASSERT_EQUAL_UINT16(500, timer.resetHoldPermille(now + 750000LL));
    TEST_ASSERT_FALSE(timer.updateResetHold(now + 1400000LL));
    timer.cancelResetHold();
    TEST_ASSERT_EQUAL_UINT16(0, timer.resetHoldPermille(now + 1400000LL));
    TEST_ASSERT_EQUAL_UINT32(14 * 60, timer.displaySeconds(now + 1400000LL));

    // Hold >= 1.5 s restores the full talk length (15:00) in READY
    timer.beginResetHold(now + 2000000LL);
    TEST_ASSERT_TRUE(timer.updateResetHold(now + 3500000LL));
    TEST_ASSERT_FALSE(timer.updateResetHold(now + 3600000LL));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerState::READY),
                            static_cast<uint8_t>(timer.state()));
    TEST_ASSERT_EQUAL_UINT32(15 * 60, timer.displaySeconds(now + 3500000LL));
}

void test_timer_engine_progress_tracks_extensions(void) {
    CountdownEngine timer(10 * 60000ULL);
    int64_t now = 0;
    TEST_ASSERT_EQUAL_UINT16(1000, timer.progressPermille(now));

    timer.primaryAction(now);
    now += 5 * 60000000LL; // 5:00 of 10:00 left
    TEST_ASSERT_EQUAL_UINT16(500, timer.progressPermille(now));

    // +5 min -> 10:00 left of a 15:00 budget
    timer.addMinutes(5, now);
    TEST_ASSERT_EQUAL_UINT16(666, timer.progressPermille(now));
}

void test_power_policy_dim_restore_and_sleep(void) {
    PowerPolicy p;
    int64_t now = 0;
    p.reset(now, 4000.0f);

    // At 5 s: battery sample due, not dimmed yet
    PowerStepResult r = p.evaluate(5000000LL, false);
    TEST_ASSERT_TRUE(r.batterySampleDue);
    TEST_ASSERT_FALSE(r.brightnessChanged);
    TEST_ASSERT_FALSE(r.enterDeepSleep);

    p.recordBatterySample(3800.0f); // 0.8*4000 + 0.2*3800 = 3960 mV
    TEST_ASSERT_EQUAL_UINT16(3960, p.batteryMillivolts());
    TEST_ASSERT_FALSE(p.isProbableCharging());

    // At 10 s idle: dims to 15%
    r = p.evaluate(10000000LL, false);
    TEST_ASSERT_TRUE(r.brightnessChanged);
    TEST_ASSERT_EQUAL_UINT8(15, r.targetBrightnessPct);
    TEST_ASSERT_TRUE(p.isDimmed());

    // Touch restores immediately
    TEST_ASSERT_TRUE(p.notifyTouch(11000000LL));
    TEST_ASSERT_FALSE(p.isDimmed());

    // With BLE connected at 15 min idle: dims again, but must NOT deep sleep
    r = p.evaluate(11000000LL + PowerPolicy::SLEEP_TIMEOUT_US, true);
    TEST_ASSERT_TRUE(r.brightnessChanged);
    TEST_ASSERT_FALSE(r.enterDeepSleep);

    // Without BLE connected past 15 min idle: enters Deep Sleep
    r = p.evaluate(11000000LL + PowerPolicy::SLEEP_TIMEOUT_US + 1000LL, false);
    TEST_ASSERT_TRUE(r.enterDeepSleep);
}

void test_timer_warning_milestones_and_rearm(void) {
    CountdownEngine timer(12 * 60000ULL); // 12:00
    int64_t now = 0;
    timer.primaryAction(now);

    // At 10:01 remaining -> no warning yet
    now = 119 * 1000000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::NONE),
                            static_cast<uint8_t>(timer.tickEvent(now)));

    // Cross 10:00 boundary -> WARN_10MIN fires once
    now = 120 * 1000000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::WARN_10MIN),
                            static_cast<uint8_t>(timer.tickEvent(now)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::NONE),
                            static_cast<uint8_t>(timer.tickEvent(now + 100000LL)));

    // Live +2 min moves remaining to 12:00 and re-arms 10m warning
    timer.addMinutes(2, now);
    now += 120 * 1000000LL; // back at 10:00 remaining
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::WARN_10MIN),
                            static_cast<uint8_t>(timer.tickEvent(now)));

    // Cross 5:00 boundary -> WARN_5MIN fires once
    now += 300 * 1000000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::WARN_5MIN),
                            static_cast<uint8_t>(timer.tickEvent(now)));

    // Expire at 00:00 -> EXPIRED fires once
    now += 300 * 1000000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::EXPIRED),
                            static_cast<uint8_t>(timer.tickEvent(now)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::NONE),
                            static_cast<uint8_t>(timer.tickEvent(now + 100000LL)));

    // Custom warning thresholds: 4 min & 2 min (0 disables a milestone)
    timer.setWarningMinutes(4, 2);
    timer.setPresetSeconds(5 * 60U);
    timer.primaryAction(now);
    now += 60 * 1000000LL; // 4:00 left
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::WARN_10MIN),
                            static_cast<uint8_t>(timer.tickEvent(now)));
    now += 120 * 1000000LL; // 2:00 left
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TimerEvent::WARN_5MIN),
                            static_cast<uint8_t>(timer.tickEvent(now)));
}

void test_clock_and_end_time_formatting(void) {
    char buf[8] = {};
    KairosMath::formatClockHHMM(9, 5, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("09:05", buf);

    KairosMath::formatEndTimeHHMM(14, 20, 15 * 60, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("14:35", buf);

    // Rounds partial minutes up and wraps past midnight
    KairosMath::formatEndTimeHHMM(23, 50, 15 * 60 + 1, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("00:06", buf);
}

void test_dual_button_short_long_and_combo(void) {
    DualButtonEngine btns;
    int64_t now = 0;
    btns.reset(false, false, now);

    // Bounce under 30 ms must not trigger
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(true, false, now + 10000LL)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, false, now + 20000LL)));

    // Short press A: down 50 ms, release
    now = 100000LL;
    btns.update(true, false, now);
    btns.update(true, false, now + 35000LL);
    btns.update(false, false, now + 80000LL);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::SHORT_A),
                            static_cast<uint8_t>(btns.update(false, false, now + 115000LL)));

    // Long press B: hold >= 600 ms fires LONG_B, continues emitting REPEAT_B every 400 ms, and release is swallowed
    now = 300000LL;
    btns.update(false, true, now);
    btns.update(false, true, now + 35000LL);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::LONG_B),
                            static_cast<uint8_t>(btns.update(false, true, now + 640000LL)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, true, now + 800000LL)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::REPEAT_B),
                            static_cast<uint8_t>(btns.update(false, true, now + 1050000LL)));
    btns.update(false, false, now + 1100000LL);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, false, now + 1135000LL)));

    // Combo A+B: hold both >= 600 ms fires COMBO_AB and swallows both releases
    now = 1200000LL;
    btns.update(true, true, now);
    btns.update(true, true, now + 35000LL);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::COMBO_AB),
                            static_cast<uint8_t>(btns.update(true, true, now + 640000LL)));
    btns.update(false, false, now + 700000LL);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, false, now + 735000LL)));
}

void test_imu_gestures_wake_flip_facedown(void) {
    ImuGestureEngine imu;
    int64_t now = 0;
    imu.reset(now);

    // Steady face-up must never emit exitGlance or enterGlance
    ImuStepResult r = imu.update(0.0f, 0.0f, 1.0f, now, false);
    TEST_ASSERT_FALSE(r.faceDown);
    TEST_ASSERT_FALSE(r.enterGlance);
    TEST_ASSERT_FALSE(r.exitGlance);
    now += 500000LL;
    r = imu.update(0.0f, 0.0f, 1.0f, now, true);
    TEST_ASSERT_FALSE(r.faceDown);
    TEST_ASSERT_FALSE(r.enterGlance);
    TEST_ASSERT_FALSE(r.exitGlance);

    // Brief tilt (< 350 ms) must not enter Glance
    now += 100000LL;
    r = imu.update(0.0f, 0.0f, -0.90f, now, false);
    TEST_ASSERT_FALSE(r.enterGlance);

    // Sustained face-down (>= 350 ms) emits enterGlance once
    now += ImuGestureEngine::HOLD_US;
    r = imu.update(0.0f, 0.0f, -0.90f, now, false);
    TEST_ASSERT_TRUE(r.enterGlance);
    TEST_ASSERT_FALSE(r.exitGlance);
    TEST_ASSERT_TRUE(r.faceDown);

    // Staying face-down or in neutral hysteresis zone does not re-trigger or flap
    now += 100000LL;
    r = imu.update(0.0f, 0.0f, -0.90f, now, true);
    TEST_ASSERT_FALSE(r.enterGlance);
    TEST_ASSERT_TRUE(r.faceDown);
    now += 500000LL;
    r = imu.update(0.0f, 0.0f, -0.20f, now, true);
    TEST_ASSERT_FALSE(r.exitGlance);
    TEST_ASSERT_TRUE(r.faceDown);

    // Turning back face-up (> +0.45g sustained 350 ms) emits exitGlance once
    now += 100000LL;
    r = imu.update(0.0f, 0.0f, 0.85f, now, true);
    TEST_ASSERT_FALSE(r.exitGlance);
    now += ImuGestureEngine::HOLD_US;
    r = imu.update(0.0f, 0.0f, 0.85f, now, true);
    TEST_ASSERT_TRUE(r.exitGlance);
    TEST_ASSERT_FALSE(r.faceDown);

    // Staying face-up does not re-emit exitGlance
    now += 500000LL;
    r = imu.update(0.0f, 0.0f, 0.90f, now, false);
    TEST_ASSERT_FALSE(r.exitGlance);
}

void test_stopwatch_per_screen_button_mapping(void) {
    using Kairos::resolveStopwatchCommand;

    // Tile 0: Navigation
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::SLIDE_PREV),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_A, 0, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::SLIDE_NEXT),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_B, 0, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::GO_HOME_TILE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_A, 0, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_PLAY_PAUSE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_B, 0, false)));

    // Tile 1: Stage
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::STAGE_OVERVIEW),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_A, 1, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::STAGE_QUESTIONS),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_B, 1, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::STAGE_HOME),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_A, 1, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::STAGE_ENTER),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_B, 1, false)));

    // Tile 2: Timer
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_SUB_1M),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_A, 2, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_ADD_1M),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_B, 2, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_LEFT_HOLD),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_A, 2, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_SUB_1M),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::REPEAT_A, 2, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_PLAY_PAUSE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_B, 2, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::REPEAT_B, 2, false)));

    // Tile 3: Menu / Device (touch lock removed)
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_A, 3, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_B, 3, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::GO_HOME_TILE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_A, 3, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_B, 3, false)));

    // Tile 4: About Me
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_A, 4, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_B, 4, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::GO_HOME_TILE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_A, 4, false)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_B, 4, false)));

    // Stage Glance overlay (overrides active tile)
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::SLIDE_PREV),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_A, 3, true)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::SLIDE_NEXT),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::SHORT_B, 3, true)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::STAGE_BLACKOUT),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_A, 3, true)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::WAKE_FULL_UI),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::LONG_B, 3, true)));

    // Global A+B combo returns to Screen 1 from any screen (including Glance) & NONE
    for (uint8_t tile = 0; tile <= 4; ++tile) {
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::GO_HOME_TILE),
                                static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::COMBO_AB, tile, false)));
    }
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::GO_HOME_TILE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::COMBO_AB, 3, true)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                            static_cast<uint8_t>(resolveStopwatchCommand(ButtonAction::NONE, 0, false)));

    // PowerPolicy::keepAliveWithoutWake keeps dimmed Glance active while delaying deep sleep
    PowerPolicy policy;
    policy.reset(0, 3950.0f);
    policy.evaluate(PowerPolicy::DIM_TIMEOUT_US + 1000LL, false);
    TEST_ASSERT_TRUE(policy.isDimmed());
    policy.keepAliveWithoutWake(PowerPolicy::SLEEP_TIMEOUT_US - 1000LL);
    TEST_ASSERT_TRUE(policy.isDimmed());
    const PowerStepResult r = policy.evaluate(PowerPolicy::SLEEP_TIMEOUT_US + 1000LL, false);
    TEST_ASSERT_FALSE(r.enterDeepSleep);
}

void test_i18n_and_glance_datetime_formatting(void) {
    using Kairos::Language;

    // 2026-12-03 is Thursday (weekday 4)
    TEST_ASSERT_EQUAL_UINT8(4, Kairos::weekdayFromDate(2026, 12, 3));

    char buf[32] = {};
    Kairos::formatDateTimeGlance(Language::EN, 2026, 12, 3, 17, 22, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Thu 3 Dec, 17:22", buf);

    Kairos::formatDateTimeGlance(Language::ES, 2026, 12, 3, 17, 22, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Jue 3 Dic, 17:22", buf);

    Kairos::formatDateTimeGlance(Language::CA, 2026, 12, 3, 17, 22, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Dj 3 Des, 17:22", buf);

    TEST_ASSERT_EQUAL_STRING("OVERVIEW", Kairos::stringsFor(Language::EN).stageOverview);
    TEST_ASSERT_EQUAL_STRING("Q&A", Kairos::stringsFor(Language::EN).stageQuestions);
    TEST_ASSERT_EQUAL_STRING("PREGUNTAS", Kairos::stringsFor(Language::ES).stageQuestions);
    TEST_ASSERT_EQUAL_STRING("PREGUNTES", Kairos::stringsFor(Language::CA).stageQuestions);
    TEST_ASSERT_EQUAL_STRING("ENDAVANT", Kairos::stringsFor(Language::CA).navCenter);
}

void test_glance_wake_hold_does_not_repeat_timer(void) {
    using Kairos::resolveStopwatchCommand;

    DualButtonEngine btns;
    int64_t now = 0;
    btns.reset(false, false, now);

    constexpr uint8_t kTimerTile = 2;
    bool glance = true;

    // 1. Press and hold BtnB on Timer tile while Glance is active
    now = 100000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, true, now)));
    now += DualButtonEngine::DEBOUNCE_US + 5000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, true, now)));

    // 2. Holding past LONG_PRESS_US wakes full UI and suppresses repeat for that hold
    now += DualButtonEngine::LONG_PRESS_US;
    const ButtonAction wakeAction = btns.update(false, true, now);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::LONG_B),
                            static_cast<uint8_t>(wakeAction));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::WAKE_FULL_UI),
                            static_cast<uint8_t>(resolveStopwatchCommand(wakeAction, kTimerTile, glance)));
    btns.suppressRepeat();
    glance = false;

    // 3. Continuing to hold BtnB past two REPEAT_US intervals emits no repeat/timer adjustment
    for (int step = 0; step < 2; ++step) {
        now += DualButtonEngine::REPEAT_US + 50000LL;
        const ButtonAction heldAction = btns.update(false, true, now);
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                                static_cast<uint8_t>(heldAction));
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::NONE),
                                static_cast<uint8_t>(resolveStopwatchCommand(heldAction, kTimerTile, glance)));
    }

    // 4. Releasing BtnB emits NONE (no spurious SHORT_B)
    now += 50000LL;
    btns.update(false, false, now);
    now += DualButtonEngine::DEBOUNCE_US + 5000LL;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::NONE),
                            static_cast<uint8_t>(btns.update(false, false, now)));

    // 5. Fresh holds outside Glance map LONG_B -> TIMER_PLAY_PAUSE (no repeat) and LONG_A -> TIMER_LEFT_HOLD + REPEAT_A
    now += 100000LL;
    btns.update(false, true, now);
    now += DualButtonEngine::DEBOUNCE_US + 5000LL;
    btns.update(false, true, now);
    now += DualButtonEngine::LONG_PRESS_US;
    const ButtonAction playAction = btns.update(false, true, now);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::LONG_B),
                            static_cast<uint8_t>(playAction));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_PLAY_PAUSE),
                            static_cast<uint8_t>(resolveStopwatchCommand(playAction, kTimerTile, glance)));

    now += 50000LL;
    btns.update(false, false, now);
    now += DualButtonEngine::DEBOUNCE_US + 5000LL;
    btns.update(false, false, now);

    now += 100000LL;
    btns.update(true, false, now);
    now += DualButtonEngine::DEBOUNCE_US + 5000LL;
    btns.update(true, false, now);
    now += DualButtonEngine::LONG_PRESS_US;
    const ButtonAction leftHoldAction = btns.update(true, false, now);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_LEFT_HOLD),
                            static_cast<uint8_t>(resolveStopwatchCommand(leftHoldAction, kTimerTile, glance)));

    now += DualButtonEngine::REPEAT_US + 50000LL;
    const ButtonAction repeatAction = btns.update(true, false, now);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ButtonAction::REPEAT_A),
                            static_cast<uint8_t>(repeatAction));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(StopwatchCommand::TIMER_SUB_1M),
                            static_cast<uint8_t>(resolveStopwatchCommand(repeatAction, kTimerTile, glance)));
}

void test_power_policy_toggle_glance(void) {
    PowerPolicy policy;
    int64_t now = 0;
    policy.reset(now, 4000.0f);
    TEST_ASSERT_FALSE(policy.isDimmed());

    // Manual toggle enters Glance immediately and resets activity timestamp
    const int64_t t1 = 2000000LL;
    TEST_ASSERT_TRUE(policy.toggleDimmed(t1));
    TEST_ASSERT_TRUE(policy.isDimmed());
    const PowerStepResult idleStep = policy.evaluate(t1 + PowerPolicy::SLEEP_TIMEOUT_US - 1000LL, false);
    TEST_ASSERT_FALSE(idleStep.enterDeepSleep);

    // Manual toggle exits Glance and delays auto-dimming for another full DIM_TIMEOUT_US
    const int64_t t2 = t1 + 5000000LL;
    TEST_ASSERT_FALSE(policy.toggleDimmed(t2));
    TEST_ASSERT_FALSE(policy.isDimmed());

    const PowerStepResult beforeDim = policy.evaluate(t2 + PowerPolicy::DIM_TIMEOUT_US - 1000LL, false);
    TEST_ASSERT_FALSE(beforeDim.brightnessChanged);
    TEST_ASSERT_FALSE(policy.isDimmed());

    const PowerStepResult atDim = policy.evaluate(t2 + PowerPolicy::DIM_TIMEOUT_US, false);
    TEST_ASSERT_TRUE(atDim.brightnessChanged);
    TEST_ASSERT_TRUE(policy.isDimmed());
}

void test_app_config_sanitize_and_json_escape(void) {
    Kairos::AppConfig cfg = Kairos::makeDefaultConfig();
    TEST_ASSERT_EQUAL_UINT8(10U, cfg.warn1Minutes);
    TEST_ASSERT_EQUAL_UINT8(5U, cfg.warn2Minutes);
    TEST_ASSERT_EQUAL_STRING("Anyul Rivas", cfg.aboutName);
    TEST_ASSERT_EQUAL_STRING("@anyulled", cfg.aboutHandle);
    TEST_ASSERT_EQUAL_STRING("https://www.linkedin.com/in/anyulled/", cfg.aboutUrl);

    // Clamp out-of-range numeric settings, strip non-ASCII/spaces, and restore empty required fields
    cfg.language = static_cast<Kairos::Language>(9);
    cfg.dimTimeoutSec = 2U;        // clamped to 5..300
    cfg.glanceBrightnessPct = 99U; // clamped to 5..80
    cfg.sleepTimeoutMin = 0U;      // clamped to 1..120
    cfg.warn1Minutes = 8U;
    cfg.warn2Minutes = 12U;        // forced < warn1Minutes -> 7
    Kairos::copyAsciiTrimmed("   ", cfg.aboutName, sizeof(cfg.aboutName));
    Kairos::copyAsciiTrimmed("", cfg.aboutUrl, sizeof(cfg.aboutUrl));

    Kairos::sanitizeConfig(cfg);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(Kairos::Language::EN),
                            static_cast<uint8_t>(cfg.language));
    TEST_ASSERT_EQUAL_UINT16(5U, cfg.dimTimeoutSec);
    TEST_ASSERT_EQUAL_UINT8(80U, cfg.glanceBrightnessPct);
    TEST_ASSERT_EQUAL_UINT16(1U, cfg.sleepTimeoutMin);
    TEST_ASSERT_EQUAL_UINT8(7U, cfg.warn2Minutes);
    TEST_ASSERT_EQUAL_STRING("Anyul Rivas", cfg.aboutName);
    TEST_ASSERT_EQUAL_STRING("https://www.linkedin.com/in/anyulled/", cfg.aboutUrl);

    // dimTimeoutSec = 0 disables auto-dim, and setSleepInhibited blocks deep sleep
    Kairos::PowerPolicy policy;
    policy.reset(0, 4000.0f);
    policy.setTimeouts(0U, 1U);
    policy.setSleepInhibited(true);
    const PowerStepResult pRes = policy.evaluate(120000000LL, false);
    TEST_ASSERT_FALSE(pRes.brightnessChanged);
    TEST_ASSERT_FALSE(policy.isDimmed());
    TEST_ASSERT_FALSE(pRes.enterDeepSleep);

    char escaped[64] = {};
    Kairos::jsonEscape("A\"B\\C\nD", escaped, sizeof(escaped));
    TEST_ASSERT_EQUAL_STRING("A\\\"B\\\\C\\nD", escaped);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    UNITY_BEGIN();
    RUN_TEST(test_radial_center_space);
    RUN_TEST(test_radial_four_arcs);
    RUN_TEST(test_radial_deadbands);
    RUN_TEST(test_radial_240x240_zones);
    RUN_TEST(test_radial_468x468_zones);
    RUN_TEST(test_lipo_voltage_to_percent);
    RUN_TEST(test_timer_formatting);
    RUN_TEST(test_hid_ascii_keymap);
    RUN_TEST(test_timer_engine_play_pause_and_live_add);
    RUN_TEST(test_timer_engine_preset_adjust_ready_only);
    RUN_TEST(test_timer_engine_expiration_overtime_count_up);
    RUN_TEST(test_timer_engine_hold_reset_restores_preset);
    RUN_TEST(test_timer_engine_progress_tracks_extensions);
    RUN_TEST(test_power_policy_dim_restore_and_sleep);
    RUN_TEST(test_timer_warning_milestones_and_rearm);
    RUN_TEST(test_clock_and_end_time_formatting);
    RUN_TEST(test_dual_button_short_long_and_combo);
    RUN_TEST(test_imu_gestures_wake_flip_facedown);
    RUN_TEST(test_stopwatch_per_screen_button_mapping);
    RUN_TEST(test_i18n_and_glance_datetime_formatting);
    RUN_TEST(test_glance_wake_hold_does_not_repeat_timer);
    RUN_TEST(test_power_policy_toggle_glance);
    RUN_TEST(test_app_config_sanitize_and_json_escape);
    return UNITY_END();
}
