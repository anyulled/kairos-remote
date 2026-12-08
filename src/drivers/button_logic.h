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
    REPEAT_A,
    REPEAT_B,
    COMBO_AB,
};

enum class StopwatchCommand : uint8_t {
    NONE = 0,
    SLIDE_PREV,
    SLIDE_NEXT,
    STAGE_OVERVIEW,
    STAGE_BLACKOUT,
    STAGE_QUESTIONS,
    STAGE_HOME,
    STAGE_ENTER,
    TIMER_PLAY_PAUSE,
    TIMER_SUB_1M,
    TIMER_ADD_1M,
    TIMER_LEFT_HOLD,
    GO_HOME_TILE,
    WAKE_FULL_UI,
};

inline StopwatchCommand resolveStopwatchCommand(
    ButtonAction action, uint8_t activeTile, bool glanceActive) {
    if (action == ButtonAction::NONE) {
        return StopwatchCommand::NONE;
    }
    if (action == ButtonAction::COMBO_AB) {
        return StopwatchCommand::GO_HOME_TILE;
    }

    if (glanceActive) {
        switch (action) {
            case ButtonAction::SHORT_A:
                return StopwatchCommand::SLIDE_PREV;
            case ButtonAction::SHORT_B:
                return StopwatchCommand::SLIDE_NEXT;
            case ButtonAction::LONG_A:
                return StopwatchCommand::STAGE_BLACKOUT;
            case ButtonAction::LONG_B:
                return StopwatchCommand::WAKE_FULL_UI;
            case ButtonAction::REPEAT_A:
            case ButtonAction::REPEAT_B:
            case ButtonAction::COMBO_AB:
            case ButtonAction::NONE:
                return StopwatchCommand::NONE;
        }
    }

    switch (activeTile) {
        case 0: // Navigation
            switch (action) {
                case ButtonAction::SHORT_A:
                    return StopwatchCommand::SLIDE_PREV;
                case ButtonAction::SHORT_B:
                    return StopwatchCommand::SLIDE_NEXT;
                case ButtonAction::LONG_A:
                    return StopwatchCommand::GO_HOME_TILE;
                case ButtonAction::LONG_B:
                    return StopwatchCommand::TIMER_PLAY_PAUSE;
                case ButtonAction::REPEAT_A:
                case ButtonAction::REPEAT_B:
                case ButtonAction::COMBO_AB:
                case ButtonAction::NONE:
                    return StopwatchCommand::NONE;
            }
            break;
        case 1: // Stage
            switch (action) {
                case ButtonAction::SHORT_A:
                    return StopwatchCommand::STAGE_OVERVIEW;
                case ButtonAction::SHORT_B:
                    return StopwatchCommand::STAGE_QUESTIONS;
                case ButtonAction::LONG_A:
                    return StopwatchCommand::STAGE_HOME;
                case ButtonAction::LONG_B:
                    return StopwatchCommand::STAGE_ENTER;
                case ButtonAction::REPEAT_A:
                case ButtonAction::REPEAT_B:
                case ButtonAction::COMBO_AB:
                case ButtonAction::NONE:
                    return StopwatchCommand::NONE;
            }
            break;
        case 2: // Timer
            switch (action) {
                case ButtonAction::SHORT_A:
                case ButtonAction::REPEAT_A:
                    return StopwatchCommand::TIMER_SUB_1M;
                case ButtonAction::LONG_A:
                    return StopwatchCommand::TIMER_LEFT_HOLD;
                case ButtonAction::SHORT_B:
                    return StopwatchCommand::TIMER_ADD_1M;
                case ButtonAction::LONG_B:
                    return StopwatchCommand::TIMER_PLAY_PAUSE;
                case ButtonAction::REPEAT_B:
                case ButtonAction::COMBO_AB:
                case ButtonAction::NONE:
                    return StopwatchCommand::NONE;
            }
            break;
        case 3: // Menu / Device
        default: // About Me (tile >= 4)
            return (action == ButtonAction::LONG_A) ? StopwatchCommand::GO_HOME_TILE
                                                    : StopwatchCommand::NONE;
    }
    return StopwatchCommand::NONE;
}

/**
 * Pure C++17 dual-button state machine supporting 30 ms debounce,
 * 600 ms single long-press actions, 400 ms auto-repeat, and simultaneous A+B combo hold.
 */
class DualButtonEngine {
public:
    static constexpr int64_t DEBOUNCE_US = 30000LL;
    static constexpr int64_t LONG_PRESS_US = 600000LL;
    static constexpr int64_t REPEAT_US = 400000LL;

    void reset(bool initialA, bool initialB, int64_t nowUs) {
        const bool init[2] = {initialA, initialB};
        for (int i = 0; i < 2; ++i) {
            m_btns[i].lastSample = init[i];
            m_btns[i].stable = init[i];
            m_btns[i].lastChangeUs = nowUs;
            m_btns[i].pressStartUs = nowUs;
            m_btns[i].lastRepeatUs = nowUs;
            m_btns[i].longFired = false;
            m_btns[i].repeatSuppressed = false;
        }
        m_comboConsumed = false;
    }

    void suppressRepeat() {
        for (int i = 0; i < 2; ++i) {
            if (m_btns[i].stable) {
                m_btns[i].repeatSuppressed = true;
            }
        }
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
                    m_btns[i].lastRepeatUs = nowUs;
                    m_btns[i].longFired = false;
                    m_btns[i].repeatSuppressed = false;
                } else {
                    if (!m_comboConsumed && !m_btns[i].longFired && action == ButtonAction::NONE) {
                        action = (i == 0) ? ButtonAction::SHORT_A : ButtonAction::SHORT_B;
                    }
                    m_btns[i].longFired = false;
                    m_btns[i].repeatSuppressed = false;
                }
            }
        }

        if (!m_btns[0].stable && !m_btns[1].stable) {
            m_comboConsumed = false;
            return action;
        }

        if (m_comboConsumed || action != ButtonAction::NONE) {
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
            if (m_btns[i].stable) {
                if (!m_btns[i].longFired && (nowUs - m_btns[i].pressStartUs) >= LONG_PRESS_US) {
                    m_btns[i].longFired = true;
                    m_btns[i].lastRepeatUs = nowUs;
                    return (i == 0) ? ButtonAction::LONG_A : ButtonAction::LONG_B;
                }
                if (m_btns[i].longFired && !m_btns[i].repeatSuppressed &&
                    (nowUs - m_btns[i].lastRepeatUs) >= REPEAT_US) {
                    m_btns[i].lastRepeatUs = nowUs;
                    return (i == 0) ? ButtonAction::REPEAT_A : ButtonAction::REPEAT_B;
                }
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
        int64_t lastRepeatUs = 0;
        bool longFired = false;
        bool repeatSuppressed = false;
    };

    BtnState m_btns[2] = {};
    bool m_comboConsumed = false;
};

} // namespace Kairos

#endif // KAIROS_BUTTON_LOGIC_H
