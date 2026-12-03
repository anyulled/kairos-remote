#ifndef KAIROS_TIMER_ENGINE_H
#define KAIROS_TIMER_ENGINE_H

#include <stdint.h>

namespace Kairos {

enum class TimerEvent : uint8_t {
    NONE = 0,
    WARN_2MIN,
    WARN_1MIN,
    EXPIRED,
};

/**
 * Pure C++17 countdown timer state machine backed by monotonic microsecond timestamps.
 * Supports live minute increments, 2-minute and 1-minute warning milestones, single-shot
 * expiration notification, and 1.5 s hold-to-reset protection.
 */
class CountdownEngine {
public:
    static constexpr int64_t HOLD_RESET_US = 1500000LL;
    static constexpr uint64_t MAX_TIMER_MS = 120ULL * 60000ULL;  // 120:00
    static constexpr uint64_t DEFAULT_TIMER_MS = 15ULL * 60000ULL;
    static constexpr uint64_t AMBER_THRESHOLD_MS = 120000ULL;
    static constexpr uint64_t ONE_MIN_THRESHOLD_MS = 60000ULL;

    explicit CountdownEngine(uint64_t initialMs = DEFAULT_TIMER_MS)
        : m_remainingMs(initialMs > MAX_TIMER_MS ? MAX_TIMER_MS : initialMs) {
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
        return !m_expired && rem > 0 && rem < AMBER_THRESHOLD_MS;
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
     * Advances timer state and reports milestone transitions (2-min, 1-min, or 00:00).
     */
    TimerEvent tickEvent(int64_t nowUs) {
        if (!m_running) {
            return TimerEvent::NONE;
        }
        if (nowUs >= m_targetEndUs) {
            m_running = false;
            m_remainingMs = 0;
            m_warn2MinFired = true;
            m_warn1MinFired = true;
            if (!m_expired) {
                m_expired = true;
                return TimerEvent::EXPIRED;
            }
            return TimerEvent::NONE;
        }
        const uint64_t rem = remainingMs(nowUs);
        if (!m_warn1MinFired && rem <= ONE_MIN_THRESHOLD_MS) {
            m_warn1MinFired = true;
            m_warn2MinFired = true;
            return TimerEvent::WARN_1MIN;
        }
        if (!m_warn2MinFired && rem <= AMBER_THRESHOLD_MS) {
            m_warn2MinFired = true;
            return TimerEvent::WARN_2MIN;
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
            m_warn2MinFired = true;
            m_warn1MinFired = true;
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
        m_warn2MinFired = (remMs <= AMBER_THRESHOLD_MS);
        m_warn1MinFired = (remMs <= ONE_MIN_THRESHOLD_MS);
    }

    uint64_t m_remainingMs = DEFAULT_TIMER_MS;
    int64_t m_targetEndUs = 0;
    bool m_running = false;
    bool m_expired = false;
    bool m_warn2MinFired = false;
    bool m_warn1MinFired = false;
    int64_t m_stopPressStartUs = 0;
    bool m_resetTriggered = false;
};

} // namespace Kairos

#endif // KAIROS_TIMER_ENGINE_H
