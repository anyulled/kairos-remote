#ifndef KAIROS_IMU_LOGIC_H
#define KAIROS_IMU_LOGIC_H

#include <stdint.h>

namespace Kairos {

struct ImuStepResult {
    bool enterGlance = false;
    bool exitGlance = false;
    bool faceDown = false;
};

/**
 * Pure C++17 posture detector for BMI270 accelerometer readings (in g, +Z out of screen):
 *  - Transition to face-down (az < -0.70 g sustained 350 ms) emits enterGlance once.
 *  - Transition from face-down back to face-up (az > +0.45 g sustained 350 ms) emits exitGlance once.
 *  - Steady face-up never emits exitGlance so manual/idle Glance stays active until flipped.
 */
class ImuGestureEngine {
public:
    static constexpr int64_t HOLD_US = 350000LL;

    void reset(int64_t nowUs) {
        (void)nowUs;
        m_state = Posture::UNKNOWN;
        m_candidate = Posture::UNKNOWN;
        m_candidateStartUs = 0;
    }

    ImuStepResult update(float axG, float ayG, float azG, int64_t nowUs, bool screenDimmed) {
        (void)axG;
        (void)ayG;
        (void)screenDimmed;

        ImuStepResult res;

        Posture instant = Posture::UNKNOWN;
        if (azG < -0.70f) {
            instant = Posture::FACE_DOWN;
        } else if (azG > 0.45f) {
            instant = Posture::FACE_UP;
        }

        if (instant == Posture::UNKNOWN || instant == m_state) {
            m_candidate = Posture::UNKNOWN;
            m_candidateStartUs = 0;
        } else if (instant != m_candidate) {
            m_candidate = instant;
            m_candidateStartUs = nowUs;
        } else if ((nowUs - m_candidateStartUs) >= HOLD_US) {
            const Posture prev = m_state;
            m_state = instant;
            m_candidate = Posture::UNKNOWN;
            m_candidateStartUs = 0;

            if (m_state == Posture::FACE_DOWN && prev != Posture::FACE_DOWN) {
                res.enterGlance = true;
            } else if (m_state == Posture::FACE_UP && prev == Posture::FACE_DOWN) {
                res.exitGlance = true;
            }
        }

        res.faceDown = (m_state == Posture::FACE_DOWN);
        return res;
    }

    bool isFaceDown() const { return m_state == Posture::FACE_DOWN; }

private:
    enum class Posture : uint8_t {
        UNKNOWN = 0,
        FACE_UP,
        FACE_DOWN,
    };

    Posture m_state = Posture::UNKNOWN;
    Posture m_candidate = Posture::UNKNOWN;
    int64_t m_candidateStartUs = 0;
};

} // namespace Kairos

#endif // KAIROS_IMU_LOGIC_H
