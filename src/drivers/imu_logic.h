#ifndef KAIROS_IMU_LOGIC_H
#define KAIROS_IMU_LOGIC_H

#include <math.h>
#include <stdint.h>

namespace Kairos {

struct ImuStepResult {
    bool raiseToWake = false;
    bool flipChanged = false;
    bool targetFlipped = false;
    bool faceDown = false;
};

/**
 * Pure C++17 gesture detector for BMI270 accelerometer readings (in g, +Z out of screen):
 *  - Face-down lock (az < -0.75g sustained 400 ms, hysteresis unlock > -0.45g)
 *  - 180-deg auto-flip (ay hysteresis sustained 600 ms when face-up)
 *  - Raise-to-wake (motion delta > 0.35g while dimmed and upright, 1.5 s cooldown)
 */
class ImuGestureEngine {
public:
    static constexpr int64_t FACE_DOWN_HOLD_US = 400000LL;
    static constexpr int64_t FLIP_HOLD_US = 600000LL;
    static constexpr int64_t WAKE_COOLDOWN_US = 1500000LL;

    void reset(int64_t nowUs) {
        m_faceDown = false;
        m_faceDownStartUs = 0;
        m_flipped = false;
        m_flipStartUs = 0;
        m_lastWakeUs = nowUs - WAKE_COOLDOWN_US;
        m_hasPrev = false;
        m_prevAx = 0.0f;
        m_prevAy = 0.0f;
        m_prevAz = 0.0f;
    }

    ImuStepResult update(float axG, float ayG, float azG, int64_t nowUs, bool screenDimmed) {
        ImuStepResult res;

        if (!m_faceDown) {
            if (azG < -0.75f) {
                if (m_faceDownStartUs == 0) {
                    m_faceDownStartUs = nowUs;
                } else if ((nowUs - m_faceDownStartUs) >= FACE_DOWN_HOLD_US) {
                    m_faceDown = true;
                }
            } else {
                m_faceDownStartUs = 0;
            }
        } else if (azG > -0.45f) {
            m_faceDown = false;
            m_faceDownStartUs = 0;
        }

        if (!m_faceDown && azG > 0.25f) {
            const bool wantFlip = (!m_flipped && ayG < -0.55f) || (m_flipped && ayG > 0.55f);
            if (wantFlip) {
                if (m_flipStartUs == 0) {
                    m_flipStartUs = nowUs;
                } else if ((nowUs - m_flipStartUs) >= FLIP_HOLD_US) {
                    m_flipped = !m_flipped;
                    m_flipStartUs = 0;
                    res.flipChanged = true;
                    res.targetFlipped = m_flipped;
                }
            } else {
                m_flipStartUs = 0;
            }
        } else {
            m_flipStartUs = 0;
        }

        const float delta = m_hasPrev
                                ? (fabsf(axG - m_prevAx) + fabsf(ayG - m_prevAy) + fabsf(azG - m_prevAz))
                                : 0.0f;
        m_prevAx = axG;
        m_prevAy = ayG;
        m_prevAz = azG;
        m_hasPrev = true;

        if (screenDimmed && !m_faceDown && azG > 0.45f && delta > 0.35f &&
            (nowUs - m_lastWakeUs) >= WAKE_COOLDOWN_US) {
            res.raiseToWake = true;
            m_lastWakeUs = nowUs;
        }

        res.faceDown = m_faceDown;
        return res;
    }

    bool isFlipped() const { return m_flipped; }
    bool isFaceDown() const { return m_faceDown; }

private:
    bool m_faceDown = false;
    int64_t m_faceDownStartUs = 0;
    bool m_flipped = false;
    int64_t m_flipStartUs = 0;
    int64_t m_lastWakeUs = 0;
    bool m_hasPrev = false;
    float m_prevAx = 0.0f;
    float m_prevAy = 0.0f;
    float m_prevAz = 0.0f;
};

} // namespace Kairos

#endif // KAIROS_IMU_LOGIC_H
