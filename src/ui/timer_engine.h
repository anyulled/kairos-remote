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
 * Pure C++17 countdown timer state machine backed by monotonic microsecond timestamps.
 * Supports live minute increments, configurable warning milestones (default 10m & 5m),
 * single-shot expiration notification, and 1.5 s hold-to-reset protection.
 */
class CountdownEngine {
public:
    static constexpr int64_t HOLD_RESET_US = 1500000LL;
    static constexpr uint64_t MAX_TIMER_MS = 120ULL * 60000ULL;  // 120:00
    static constexpr uint64_t DEFAULT_TIMER_MS = 15ULL * 60000ULL;
    static constexpr uint64_t DEFAULT_WARN1_MS = 10ULL * 60000ULL;
    static constexpr uint64_t DEFAULT_WARN2_MS = 5ULL * 60000ULL;
    static constexpr uint64_t AMBER_FALLBACK_MS = 120000ULL;

    explicit CountdownEngine(uint64_t initialMs = DEFAULT_TIMER_MS)
        : m_remainingMs(initialMs > MAX_TIMER_MS ? MAX_TIMER_MS : initialMs) {
        syncWarningFlags(m_remainingMs);
    }

    void setWarningMinutes(uint8_t warn1Min, uint8_t warn2Min) {
        const uint8_t w1 = (warn1Min > 120U) ? 120U : warn1Min;
        const uint8_t w2 = (warn2Min > 120U) ? 120U : warn2Min;
        m_warn1Ms = static_cast<uint64_t>(w1) * 60000ULL;
        m_warn2Ms = static_cast<uint64_t>(w2) * 60000ULL;
        syncWarningFlags(m_remainingMs);
    }

    void setRemainingSeconds(uint32_t seconds) {
        m_running = false;
        m_expired = false;
        const uint64_t ms = static_cast<uint64_t>(seconds) * 1000ULL;
        m_remainingMs = (ms > MAX_TIMER_MS) ? MAX_TIMER_MS : ms;
        syncWarningFlags(m_remainingMs);
    }

    uint64_t remainingMs(int64_t nowUs) const {
        if (!m_running) {
            return m_remainingMs;
        }
        if (nowUs >= m_targetEndUs) {
            return 0;
        }
        return static_cast<uint64_t>((m_targetEndUs - nowUs) / 1000LL);
    }

    uint32_t displaySeconds(int64_t nowUs) const {
        const uint64_t rem = remainingMs(nowUs);
        return static_cast<uint32_t>((rem + 999ULL) / 1000ULL);
    }

    bool isRunning() const { return m_running; }
    bool isExpired() const { return m_expired; }
    bool isWarningAmber(int64_t nowUs) const {
        const uint64_t rem = remainingMs(nowUs);
        const uint64_t amberMs = (m_warn2Ms > 0ULL) ? m_warn2Ms : AMBER_FALLBACK_MS;
        return !m_expired && rem > 0ULL && rem < amberMs;
    }

    void togglePlayPause(int64_t nowUs) {
        m_resetTriggered = false;
        if (m_running) {
            m_remainingMs = remainingMs(nowUs);
            m_running = false;
        } else if (m_remainingMs > 0) {
            m_expired = false;
            m_targetEndUs = nowUs + static_cast<int64_t>(m_remainingMs) * 1000LL;
            m_running = true;
        }
    }

    void addMinutes(uint32_t minutes, int64_t nowUs) {
        const uint64_t addMs = static_cast<uint64_t>(minutes) * 60000ULL;
        m_expired = false;
        m_resetTriggered = false;

        uint64_t nextMs = remainingMs(nowUs) + addMs;
        if (nextMs > MAX_TIMER_MS) {
            nextMs = MAX_TIMER_MS;
        }
        m_remainingMs = nextMs;
        syncWarningFlags(nextMs);
        if (m_running) {
            m_targetEndUs = nowUs + static_cast<int64_t>(nextMs) * 1000LL;
        }
    }

    void subtractMinutes(uint32_t minutes, int64_t nowUs) {
        const uint64_t subMs = static_cast<uint64_t>(minutes) * 60000ULL;
        m_resetTriggered = false;
        const uint64_t curMs = remainingMs(nowUs);
        if (curMs <= subMs) {
            m_running = false;
            m_expired = false;
            m_remainingMs = 0;
            syncWarningFlags(0);
            return;
        }
        const uint64_t nextMs = curMs - subMs;
        m_expired = false;
        m_remainingMs = nextMs;
        syncWarningFlags(nextMs);
        if (m_running) {
            m_targetEndUs = nowUs + static_cast<int64_t>(nextMs) * 1000LL;
        }
    }

    /**
     * Advances timer state and reports milestone transitions (10-min, 5-min, or 00:00).
     */
    TimerEvent tickEvent(int64_t nowUs) {
        if (!m_running) {
            return TimerEvent::NONE;
        }
        if (nowUs >= m_targetEndUs) {
            m_running = false;
            m_remainingMs = 0;
            m_warn1Fired = true;
            m_warn2Fired = true;
            if (!m_expired) {
                m_expired = true;
                return TimerEvent::EXPIRED;
            }
            return TimerEvent::NONE;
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

    /**
     * Advances timer state. Returns true on the exact transition to 00:00 (expired).
     */
    bool tick(int64_t nowUs) {
        return tickEvent(nowUs) == TimerEvent::EXPIRED;
    }

    void beginStopHold(int64_t nowUs) {
        m_stopPressStartUs = nowUs;
        m_resetTriggered = false;
    }

    /**
     * Checks hold duration; returns true once when >= 1.5 s threshold triggers reset.
     */
    bool updateStopHold(int64_t nowUs) {
        if (!m_resetTriggered && (nowUs - m_stopPressStartUs) >= HOLD_RESET_US) {
            m_resetTriggered = true;
            m_running = false;
            m_expired = false;
            m_remainingMs = 0;
            m_warn1Fired = true;
            m_warn2Fired = true;
            return true;
        }
        return false;
    }

    /**
     * Handles short tap on STOP/RESET. Returns true if it paused/cleared instead of already reset.
     */
    bool shortStopTap(int64_t nowUs) {
        if (m_resetTriggered) {
            return false;
        }
        if (m_running) {
            m_remainingMs = remainingMs(nowUs);
            m_running = false;
        }
        m_expired = false;
        return true;
    }

    void clearStopHold() {
        m_resetTriggered = false;
    }

private:
    void syncWarningFlags(uint64_t remMs) {
        m_warn1Fired = (m_warn1Ms == 0ULL) || (remMs <= m_warn1Ms);
        m_warn2Fired = (m_warn2Ms == 0ULL) || (remMs <= m_warn2Ms);
    }

    uint64_t m_remainingMs = DEFAULT_TIMER_MS;
    uint64_t m_warn1Ms = DEFAULT_WARN1_MS;
    uint64_t m_warn2Ms = DEFAULT_WARN2_MS;
    int64_t m_targetEndUs = 0;
    bool m_running = false;
    bool m_expired = false;
    bool m_warn1Fired = false;
    bool m_warn2Fired = false;
    int64_t m_stopPressStartUs = 0;
    bool m_resetTriggered = false;
};

} // namespace Kairos

#endif // KAIROS_TIMER_ENGINE_H
