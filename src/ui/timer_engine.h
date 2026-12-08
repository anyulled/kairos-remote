#ifndef KAIROS_TIMER_ENGINE_H
#define KAIROS_TIMER_ENGINE_H

#include <stdint.h>

namespace Kairos {

enum class TimerEvent : uint8_t {
    NONE = 0,
    WARN_10MIN,
    WARN_5MIN,
    EXPIRED,
};

/**
 * Explicit, user-visible timer states. The UI renders a dedicated control set per state:
 *   READY    -> talk length can be tuned with -/+; primary button starts.
 *   RUNNING  -> counting down; primary button pauses; +1 min extends live.
 *   PAUSED   -> frozen; primary button resumes; hold-to-reset restores the talk length.
 *   OVERTIME -> past 00:00, counts up (+MM:SS); primary button stops and returns to READY.
 */
enum class TimerState : uint8_t {
    READY = 0,
    RUNNING,
    PAUSED,
    OVERTIME,
};

/**
 * Pure C++17 countdown timer state machine backed by monotonic microsecond timestamps.
 * Supports a configurable talk preset (01:00..120:00), live minute extensions, configurable
 * warning milestones (default 10m & 5m), single-shot expiration followed by an overtime
 * count-up, and 1.5 s hold-to-reset (while paused) back to the configured talk length.
 */
class CountdownEngine {
public:
    static constexpr int64_t HOLD_RESET_US = 1500000LL;
    static constexpr uint64_t MAX_TIMER_MS = 120ULL * 60000ULL;  // 120:00
    static constexpr uint64_t MIN_PRESET_MS = 60000ULL;          // 01:00
    static constexpr uint64_t DEFAULT_TIMER_MS = 15ULL * 60000ULL;
    static constexpr uint64_t DEFAULT_WARN1_MS = 10ULL * 60000ULL;
    static constexpr uint64_t DEFAULT_WARN2_MS = 5ULL * 60000ULL;
    static constexpr uint64_t AMBER_FALLBACK_MS = 120000ULL;
    static constexpr uint32_t MAX_OVERTIME_SEC = 7200U;          // +120:00

    explicit CountdownEngine(uint64_t presetMs = DEFAULT_TIMER_MS) {
        setPresetMs(presetMs);
    }

    // ---------------------------------------------------------------- configuration

    void setWarningMinutes(uint8_t warn1Min, uint8_t warn2Min) {
        const uint8_t w1 = (warn1Min > 120U) ? 120U : warn1Min;
        const uint8_t w2 = (warn2Min > 120U) ? 120U : warn2Min;
        m_warn1Ms = static_cast<uint64_t>(w1) * 60000ULL;
        m_warn2Ms = static_cast<uint64_t>(w2) * 60000ULL;
        syncWarningFlags(m_state == TimerState::READY ? m_presetMs : m_remainingMs);
    }

    /** Sets the talk length and returns to READY. Values are clamped to 01:00..120:00. */
    void setPresetSeconds(uint32_t seconds) {
        setPresetMs(static_cast<uint64_t>(seconds) * 1000ULL);
    }

    uint64_t presetMs() const { return m_presetMs; }

    /**
     * Adjusts the talk length by whole minutes while READY. Returns true if the value changed
     * (false when not READY or already at the clamp boundary).
     */
    bool adjustPresetMinutes(int32_t deltaMinutes) {
        if (m_state != TimerState::READY || deltaMinutes == 0) {
            return false;
        }
        const int64_t next = static_cast<int64_t>(m_presetMs) +
                             static_cast<int64_t>(deltaMinutes) * 60000LL;
        uint64_t clamped = MIN_PRESET_MS;
        if (next > static_cast<int64_t>(MAX_TIMER_MS)) {
            clamped = MAX_TIMER_MS;
        } else if (next > static_cast<int64_t>(MIN_PRESET_MS)) {
            clamped = static_cast<uint64_t>(next);
        }
        if (clamped == m_presetMs) {
            return false;
        }
        setPresetMs(clamped);
        return true;
    }

    // ---------------------------------------------------------------- queries

    TimerState state() const { return m_state; }
    bool isActive() const { return m_state != TimerState::READY; }
    bool isRunning() const { return m_state == TimerState::RUNNING; }
    bool isOvertime() const { return m_state == TimerState::OVERTIME; }
    /** True once 00:00 has been reached (OVERTIME). */
    bool isExpired() const { return isOvertime(); }

    uint64_t remainingMs(int64_t nowUs) const {
        switch (m_state) {
            case TimerState::RUNNING:
                if (nowUs >= m_targetEndUs) {
                    return 0;
                }
                return static_cast<uint64_t>((m_targetEndUs - nowUs) / 1000LL);
            case TimerState::OVERTIME:
                return 0;
            case TimerState::READY:
            case TimerState::PAUSED:
                break;
        }
        return m_remainingMs;
    }

    uint32_t displaySeconds(int64_t nowUs) const {
        const uint64_t rem = remainingMs(nowUs);
        return static_cast<uint32_t>((rem + 999ULL) / 1000ULL);
    }

    /** Whole seconds elapsed past 00:00 (0 unless in OVERTIME), clamped to 120:00. */
    uint32_t overtimeSeconds(int64_t nowUs) const {
        if (m_state != TimerState::OVERTIME || nowUs <= m_targetEndUs) {
            return 0;
        }
        const int64_t sec = (nowUs - m_targetEndUs) / 1000000LL;
        return (sec > static_cast<int64_t>(MAX_OVERTIME_SEC)) ? MAX_OVERTIME_SEC
                                                               : static_cast<uint32_t>(sec);
    }

    /** Remaining fraction of the current talk budget (preset + live extensions) in 0..1000. */
    uint16_t progressPermille(int64_t nowUs) const {
        if (m_totalMs == 0) {
            return 0;
        }
        const uint64_t rem = remainingMs(nowUs);
        const uint64_t permille = (rem * 1000ULL) / m_totalMs;
        return static_cast<uint16_t>(permille > 1000ULL ? 1000ULL : permille);
    }

    bool isWarningAmber(int64_t nowUs) const {
        if (m_state != TimerState::RUNNING && m_state != TimerState::PAUSED) {
            return false;
        }
        const uint64_t rem = remainingMs(nowUs);
        const uint64_t amberMs = (m_warn2Ms > 0ULL) ? m_warn2Ms : AMBER_FALLBACK_MS;
        return rem > 0ULL && rem < amberMs;
    }

    // ---------------------------------------------------------------- actions

    /**
     * Single context-sensitive primary action:
     * READY -> start, RUNNING -> pause, PAUSED -> resume, OVERTIME -> stop (back to READY).
     */
    void primaryAction(int64_t nowUs) {
        m_holdActive = false;
        switch (m_state) {
            case TimerState::READY:
            case TimerState::PAUSED:
                if (m_remainingMs > 0) {
                    m_targetEndUs = nowUs + static_cast<int64_t>(m_remainingMs) * 1000LL;
                    m_state = TimerState::RUNNING;
                }
                break;
            case TimerState::RUNNING: {
                const uint64_t rem = remainingMs(nowUs);
                if (rem == 0) {
                    resetToPreset();
                } else {
                    m_remainingMs = rem;
                    m_state = TimerState::PAUSED;
                }
                break;
            }
            case TimerState::OVERTIME:
                resetToPreset();
                break;
        }
    }

    /**
     * Adds whole minutes. READY: lengthens the talk preset. RUNNING/PAUSED: extends the live
     * countdown (and the progress budget). OVERTIME: restarts a fresh countdown of that length.
     */
    void addMinutes(uint32_t minutes, int64_t nowUs) {
        if (minutes == 0) {
            return;
        }
        const uint64_t addMs = static_cast<uint64_t>(minutes) * 60000ULL;
        switch (m_state) {
            case TimerState::READY:
                adjustPresetMinutes(static_cast<int32_t>(minutes > 120U ? 120U : minutes));
                return;
            case TimerState::OVERTIME: {
                const uint64_t ms = clampMs(addMs);
                m_remainingMs = ms;
                m_totalMs = ms;
                m_targetEndUs = nowUs + static_cast<int64_t>(ms) * 1000LL;
                m_state = TimerState::RUNNING;
                syncWarningFlags(ms);
                return;
            }
            case TimerState::RUNNING:
            case TimerState::PAUSED: {
                const uint64_t nextMs = clampMs(remainingMs(nowUs) + addMs);
                const uint64_t nextTotal = clampMs(m_totalMs + addMs);
                m_remainingMs = nextMs;
                m_totalMs = (nextTotal < nextMs) ? nextMs : nextTotal;
                syncWarningFlags(nextMs);
                if (m_state == TimerState::RUNNING) {
                    m_targetEndUs = nowUs + static_cast<int64_t>(nextMs) * 1000LL;
                }
                return;
            }
        }
    }

    /** Returns to READY with the full configured talk length. */
    void resetToPreset() {
        m_state = TimerState::READY;
        m_remainingMs = m_presetMs;
        m_totalMs = m_presetMs;
        m_holdActive = false;
        syncWarningFlags(m_presetMs);
    }

    /**
     * Advances timer state and reports milestone transitions (warn1, warn2, or 00:00).
     * On 00:00 the engine enters OVERTIME and counts up from the target end timestamp.
     */
    TimerEvent tickEvent(int64_t nowUs) {
        if (m_state != TimerState::RUNNING) {
            return TimerEvent::NONE;
        }
        if (nowUs >= m_targetEndUs) {
            m_state = TimerState::OVERTIME;
            m_remainingMs = 0;
            m_warn1Fired = true;
            m_warn2Fired = true;
            return TimerEvent::EXPIRED;
        }
        const uint64_t rem = remainingMs(nowUs);
        if (!m_warn2Fired && m_warn2Ms > 0ULL && rem <= m_warn2Ms) {
            m_warn2Fired = true;
            m_warn1Fired = true;
            return TimerEvent::WARN_5MIN;
        }
        if (!m_warn1Fired && m_warn1Ms > 0ULL && rem <= m_warn1Ms) {
            m_warn1Fired = true;
            return TimerEvent::WARN_10MIN;
        }
        return TimerEvent::NONE;
    }

    /** Advances timer state. Returns true on the exact transition to 00:00 (overtime). */
    bool tick(int64_t nowUs) {
        return tickEvent(nowUs) == TimerEvent::EXPIRED;
    }

    // ---------------------------------------------------------------- hold-to-reset

    /** Reset is only offered while PAUSED (READY is already reset; OVERTIME uses primary). */
    bool canReset() const { return m_state == TimerState::PAUSED; }

    void beginResetHold(int64_t nowUs) {
        m_holdActive = canReset();
        m_holdStartUs = nowUs;
    }

    bool isResetHoldActive() const { return m_holdActive; }

    /** Hold progress in 0..1000 for driving a visual fill ring. */
    uint16_t resetHoldPermille(int64_t nowUs) const {
        if (!m_holdActive) {
            return 0;
        }
        const int64_t elapsed = nowUs - m_holdStartUs;
        if (elapsed <= 0) {
            return 0;
        }
        if (elapsed >= HOLD_RESET_US) {
            return 1000;
        }
        return static_cast<uint16_t>((elapsed * 1000LL) / HOLD_RESET_US);
    }

    /** Returns true exactly once when the hold reaches 1.5 s and the timer resets to preset. */
    bool updateResetHold(int64_t nowUs) {
        if (m_holdActive && (nowUs - m_holdStartUs) >= HOLD_RESET_US) {
            resetToPreset();
            return true;
        }
        return false;
    }

    void cancelResetHold() { m_holdActive = false; }

private:
    static uint64_t clampMs(uint64_t ms) {
        return (ms > MAX_TIMER_MS) ? MAX_TIMER_MS : ms;
    }

    void setPresetMs(uint64_t ms) {
        if (ms < MIN_PRESET_MS) {
            ms = MIN_PRESET_MS;
        }
        m_presetMs = clampMs(ms);
        resetToPreset();
    }

    void syncWarningFlags(uint64_t remMs) {
        m_warn1Fired = (m_warn1Ms == 0ULL) || (remMs <= m_warn1Ms);
        m_warn2Fired = (m_warn2Ms == 0ULL) || (remMs <= m_warn2Ms);
    }

    TimerState m_state = TimerState::READY;
    uint64_t m_presetMs = DEFAULT_TIMER_MS;
    uint64_t m_remainingMs = DEFAULT_TIMER_MS;
    uint64_t m_totalMs = DEFAULT_TIMER_MS;
    uint64_t m_warn1Ms = DEFAULT_WARN1_MS;
    uint64_t m_warn2Ms = DEFAULT_WARN2_MS;
    int64_t m_targetEndUs = 0;
    bool m_warn1Fired = false;
    bool m_warn2Fired = false;
    bool m_holdActive = false;
    int64_t m_holdStartUs = 0;
};

} // namespace Kairos

#endif // KAIROS_TIMER_ENGINE_H
