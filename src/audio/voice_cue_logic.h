#ifndef KAIROS_VOICE_CUE_LOGIC_H
#define KAIROS_VOICE_CUE_LOGIC_H

#include <stddef.h>
#include <stdint.h>

namespace Kairos {

/**
 * Pure C++17 speech-onset detector for 16 kHz PCM frames.
 * Requires sustained energy above threshold across 4 consecutive frames (~120 ms)
 * so transient clicks or claps do not false-trigger timer start.
 */
class VoiceCueDetector {
public:
    static constexpr uint32_t VOICE_THRESHOLD = 900;
    static constexpr uint8_t REQUIRED_FRAMES = 4;

    void reset() {
        m_levelPct = 0;
        m_consecutiveFrames = 0;
        m_triggered = false;
    }

    bool processFrame(const int16_t *samples, size_t count) {
        if (!samples || count == 0) {
            m_levelPct = 0;
            m_consecutiveFrames = 0;
            return false;
        }

        uint64_t sumAbs = 0;
        for (size_t i = 0; i < count; ++i) {
            const int32_t s = static_cast<int32_t>(samples[i]);
            sumAbs += static_cast<uint64_t>((s < 0) ? -s : s);
        }

        const uint32_t avgAbs = static_cast<uint32_t>(sumAbs / count);
        const uint32_t pct = avgAbs / 35U;
        m_levelPct = (pct > 100U) ? 100U : static_cast<uint8_t>(pct);

        if (avgAbs >= VOICE_THRESHOLD) {
            if (m_consecutiveFrames < 255U) {
                ++m_consecutiveFrames;
            }
            if (!m_triggered && m_consecutiveFrames >= REQUIRED_FRAMES) {
                m_triggered = true;
                return true;
            }
        } else {
            m_consecutiveFrames = 0;
        }
        return false;
    }

    uint8_t levelPercent() const { return m_levelPct; }

private:
    uint8_t m_levelPct = 0;
    uint8_t m_consecutiveFrames = 0;
    bool m_triggered = false;
};

} // namespace Kairos

#endif // KAIROS_VOICE_CUE_LOGIC_H
