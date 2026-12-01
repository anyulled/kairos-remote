#ifndef KAIROS_BUTTON_LOGIC_H
#define KAIROS_BUTTON_LOGIC_H

#include <stdint.h>

namespace Kairos {

enum class ButtonAction : uint8_t {
    NONE = 0,
    SHORT_A,
    SHORT_B,
    LONG_A,
    LONG_B,
    COMBO_AB,
};

/**
 * Pure C++17 dual-button state machine supporting 30 ms debounce,
 * 600 ms single long-press actions, and simultaneous A+B combo hold.
 */
class DualButtonEngine {
public:
    static constexpr int64_t DEBOUNCE_US = 30000LL;
    static constexpr int64_t LONG_PRESS_US = 600000LL;

    void reset(bool initialA, bool initialB, int64_t nowUs) {
        const bool init[2] = {initialA, initialB};
        for (int i = 0; i < 2; ++i) {
            m_btns[i].lastSample = init[i];
            m_btns[i].stable = init[i];
            m_btns[i].lastChangeUs = nowUs;
            m_btns[i].pressStartUs = nowUs;
            m_btns[i].longFired = false;
        }
        m_comboConsumed = false;
    }

    ButtonAction update(bool rawA, bool rawB, int64_t nowUs) {
        const bool raw[2] = {rawA, rawB};
        ButtonAction action = ButtonAction::NONE;

        for (int i = 0; i < 2; ++i) {
            if (raw[i] != m_btns[i].lastSample) {
                m_btns[i].lastSample = raw[i];
                m_btns[i].lastChangeUs = nowUs;
            }
            if ((nowUs - m_btns[i].lastChangeUs) >= DEBOUNCE_US && raw[i] != m_btns[i].stable) {
                m_btns[i].stable = raw[i];
                if (raw[i]) {
                    m_btns[i].pressStartUs = nowUs;
                    m_btns[i].longFired = false;
                } else {
                    if (!m_comboConsumed && !m_btns[i].longFired && action == ButtonAction::NONE) {
                        action = (i == 0) ? ButtonAction::SHORT_A : ButtonAction::SHORT_B;
                    }
                    m_btns[i].longFired = false;
                }
            }
        }

        if (!m_btns[0].stable && !m_btns[1].stable) {
            m_comboConsumed = false;
            return action;
        }

        if (m_comboConsumed) {
            return action;
        }

        if (m_btns[0].stable && m_btns[1].stable) {
            const int64_t bothStart = (m_btns[0].pressStartUs > m_btns[1].pressStartUs)
                                          ? m_btns[0].pressStartUs
                                          : m_btns[1].pressStartUs;
            if ((nowUs - bothStart) >= LONG_PRESS_US) {
                m_comboConsumed = true;
                m_btns[0].longFired = true;
                m_btns[1].longFired = true;
                return ButtonAction::COMBO_AB;
            }
            return action;
        }

        for (int i = 0; i < 2; ++i) {
            if (m_btns[i].stable && !m_btns[i].longFired &&
                (nowUs - m_btns[i].pressStartUs) >= LONG_PRESS_US) {
                m_btns[i].longFired = true;
                return (i == 0) ? ButtonAction::LONG_A : ButtonAction::LONG_B;
            }
        }

        return action;
    }

private:
    struct BtnState {
        bool lastSample = false;
        bool stable = false;
        int64_t lastChangeUs = 0;
        int64_t pressStartUs = 0;
        bool longFired = false;
    };

    BtnState m_btns[2] = {};
    bool m_comboConsumed = false;
};

} // namespace Kairos

#endif // KAIROS_BUTTON_LOGIC_H
