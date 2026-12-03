#ifndef KAIROS_POWER_STATE_H
#define KAIROS_POWER_STATE_H

#include <stdint.h>

#include "ui/nav_math.h"

namespace Kairos {

struct PowerStepResult {
    bool batterySampleDue = false;
    bool brightnessChanged = false;
    uint8_t targetBrightnessPct = 100;
    bool enterDeepSleep = false;
};

/**
 * Pure C++17 power policy state machine:
 *  - EMA-filtered battery sampling cadence (5 s)
 *  - Configurable idle dim/Glance timeout (default 10 s; 0 disables auto-dim)
 *  - Configurable Deep Sleep timeout (default 15 min idle without BLE; can be inhibited e.g. for Wi-Fi)
 */
class PowerPolicy {
public:
    static constexpr int64_t BAT_SAMPLE_INTERVAL_US = 5000000LL;
    static constexpr int64_t DIM_TIMEOUT_US = 10000000LL;
    static constexpr int64_t SLEEP_TIMEOUT_US = 900000000LL;
    static constexpr uint8_t FULL_BRIGHTNESS = 100;
    static constexpr uint8_t DIM_BRIGHTNESS = 15;
    static constexpr uint16_t CHARGING_MV_THRESHOLD = 4210U;

    void reset(int64_t nowUs, float initialMv) {
        m_lastActivityUs = nowUs;
        m_lastBatReadUs = nowUs;
        m_filteredMv = (initialMv < 0.0f) ? 0.0f : initialMv;
        m_dimmed = false;
    }

    void setTimeouts(uint16_t dimTimeoutSec, uint16_t sleepTimeoutMin) {
        if (dimTimeoutSec == 0U) {
            m_dimTimeoutUs = 0LL;
        } else {
            const uint16_t clampedDim = (dimTimeoutSec < 5U) ? 5U : ((dimTimeoutSec > 300U) ? 300U : dimTimeoutSec);
            m_dimTimeoutUs = static_cast<int64_t>(clampedDim) * 1000000LL;
        }
        const uint16_t clampedSleep =
            (sleepTimeoutMin < 1U) ? 1U : ((sleepTimeoutMin > 120U) ? 120U : sleepTimeoutMin);
        m_sleepTimeoutUs = static_cast<int64_t>(clampedSleep) * 60000000LL;
    }

    void setSleepInhibited(bool inhibited) {
        m_sleepInhibited = inhibited;
    }

    /**
     * Records user touch activity; returns true if backlight should be restored immediately.
     */
    bool notifyTouch(int64_t nowUs) {
        m_lastActivityUs = nowUs;
        if (m_dimmed) {
            m_dimmed = false;
            return true;
        }
        return false;
    }

    void keepAliveWithoutWake(int64_t nowUs) {
        m_lastActivityUs = nowUs;
    }

    bool toggleDimmed(int64_t nowUs) {
        m_lastActivityUs = nowUs;
        m_dimmed = !m_dimmed;
        return m_dimmed;
    }

    bool setDimmed(bool dimmed, int64_t nowUs) {
        m_lastActivityUs = nowUs;
        const bool changed = (m_dimmed != dimmed);
        m_dimmed = dimmed;
        return changed;
    }

    void recordBatterySample(float rawMv) {
        const float clamped = (rawMv < 0.0f) ? 0.0f : rawMv;
        m_filteredMv = (0.80f * m_filteredMv) + (0.20f * clamped);
    }

    PowerStepResult evaluate(int64_t nowUs, bool bleConnected) {
        PowerStepResult res;
        if ((nowUs - m_lastBatReadUs) >= BAT_SAMPLE_INTERVAL_US) {
            m_lastBatReadUs = nowUs;
            res.batterySampleDue = true;
        }

        const int64_t idleUs = nowUs - m_lastActivityUs;
        if (!m_dimmed && m_dimTimeoutUs > 0LL && idleUs >= m_dimTimeoutUs) {
            m_dimmed = true;
            res.brightnessChanged = true;
            res.targetBrightnessPct = DIM_BRIGHTNESS;
        }

        if (!m_sleepInhibited && !bleConnected && idleUs >= m_sleepTimeoutUs) {
            res.enterDeepSleep = true;
        }
        return res;
    }

    bool isDimmed() const { return m_dimmed; }
    uint16_t batteryMillivolts() const { return static_cast<uint16_t>(m_filteredMv); }
    uint8_t batteryPercent() const { return KairosMath::voltageMvToPercent(batteryMillivolts()); }
    bool isProbableCharging() const { return batteryMillivolts() >= CHARGING_MV_THRESHOLD; }

private:
    float m_filteredMv = 4000.0f;
    int64_t m_lastActivityUs = 0;
    int64_t m_lastBatReadUs = 0;
    int64_t m_dimTimeoutUs = DIM_TIMEOUT_US;
    int64_t m_sleepTimeoutUs = SLEEP_TIMEOUT_US;
    bool m_dimmed = false;
    bool m_sleepInhibited = false;
};

} // namespace Kairos

#endif // KAIROS_POWER_STATE_H
