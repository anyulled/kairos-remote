#include "audio/haptic_click.h"

#include "board_pins.h"

#if KAIROS_HAS_AUDIO

#include <Arduino.h>
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>
#if KAIROS_AUDIO_CODEC_ES8311 || KAIROS_HAS_VIBRATION
#include <Wire.h>
#include <algorithm>
#include <esp_timer.h>
#include "drivers/m5ioe1.h"
#endif

namespace {

constexpr i2s_port_t SPK_I2S_PORT = I2S_NUM_0;
#if KAIROS_AUDIO_CODEC_ES8311
constexpr uint32_t SAMPLE_RATE_HZ = 44100;
#else
constexpr uint32_t SAMPLE_RATE_HZ = 22050;
#endif
constexpr float TWO_PI_F = 6.28318530718f;

constexpr uint32_t EVT_PLAY_CLICK = (1U << 0);
constexpr uint32_t EVT_PLAY_ALARM = (1U << 1);

// 18 ms click + 235 ms double-pulse alarm
constexpr size_t CLICK_FRAMES = (SAMPLE_RATE_HZ * 18) / 1000;
constexpr size_t ALARM_FRAMES = (SAMPLE_RATE_HZ * 235) / 1000;

int16_t *s_clickBuf = nullptr;
int16_t *s_alarmBuf = nullptr;
TaskHandle_t s_audioTask = nullptr;
volatile bool s_muted = false;
volatile bool s_speakerSuspended = false;
volatile bool s_audioWriting = false;
bool s_speakerInstalled = false;
bool s_ready = false;

#if KAIROS_HAS_VIBRATION
enum class VibPattern : uint8_t {
    NONE = 0,
    SINGLE_PULSE,
    WARN2_P1,
    WARN2_GAP,
    WARN2_P2,
    ALARM_P1,
    ALARM_G1,
    ALARM_P2,
    ALARM_G2,
    ALARM_P3,
};

VibPattern s_vibPattern = VibPattern::NONE;
int64_t s_vibStepEndUs = 0;

void startVibSingle(uint8_t level, int64_t durationUs) {
    s_vibPattern = VibPattern::SINGLE_PULSE;
    s_vibStepEndUs = esp_timer_get_time() + durationUs;
    M5ioe1::setVibration(level);
}

void startVibWarning(uint8_t pulses) {
    if (pulses <= 1) {
        startVibSingle(175, 90000LL);
        return;
    }
    s_vibPattern = VibPattern::WARN2_P1;
    s_vibStepEndUs = esp_timer_get_time() + 70000LL;
    M5ioe1::setVibration(190);
}

void startVibAlarm() {
    s_vibPattern = VibPattern::ALARM_P1;
    s_vibStepEndUs = esp_timer_get_time() + 120000LL;
    M5ioe1::setVibration(230);
}
#endif

#if KAIROS_AUDIO_CODEC_ES8311
bool writeEs8311Reg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(ES8311_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool initEs8311Codec() {
    M5ioe1::digitalWrite(IOE1_PIN_AU_EN, true);
    delay(10);

    struct RegPair {
        uint8_t reg;
        uint8_t val;
    };
    static constexpr RegPair kCodecInit[] = {
        {0x00, 0x80}, // CSM power on
        {0x01, 0xB5}, // MCLK = BCLK clock manager
        {0x02, 0x18}, // MULT_PRE = 3 (44.1 kHz)
        {0x0D, 0x01}, // Power up analog circuitry
        {0x12, 0x00}, // Power up DAC
        {0x13, 0x10}, // Enable output to HP drive
        {0x32, 0xBF}, // DAC volume 0 dB
        {0x37, 0x08}, // Bypass DAC equalizer
    };

    return std::all_of(std::begin(kCodecInit), std::end(kCodecInit), [](const RegPair &entry) {
        return writeEs8311Reg(entry.reg, entry.val);
    });
}
#endif

bool installI2sTx() {
    i2s_config_t i2sCfg = {};
    i2sCfg.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    i2sCfg.sample_rate = SAMPLE_RATE_HZ;
    i2sCfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    i2sCfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    i2sCfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    i2sCfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    i2sCfg.dma_buf_count = 4;
    i2sCfg.dma_buf_len = 256;
    i2sCfg.use_apll = false;
    i2sCfg.tx_desc_auto_clear = true;
    i2sCfg.fixed_mclk = 0;

    i2s_pin_config_t pinCfg = {};
#if KAIROS_AUDIO_CODEC_ES8311
    pinCfg.mck_io_num = PIN_SPK_MCLK;
#else
    pinCfg.mck_io_num = I2S_PIN_NO_CHANGE;
#endif
    pinCfg.bck_io_num = PIN_SPK_BCLK;
    pinCfg.ws_io_num = PIN_SPK_WS;
    pinCfg.data_out_num = PIN_SPK_DOUT;
    pinCfg.data_in_num = I2S_PIN_NO_CHANGE;

    if (i2s_driver_install(SPK_I2S_PORT, &i2sCfg, 0, nullptr) != ESP_OK) {
        return false;
    }
    if (i2s_set_pin(SPK_I2S_PORT, &pinCfg) != ESP_OK) {
        i2s_driver_uninstall(SPK_I2S_PORT);
        return false;
    }
    i2s_zero_dma_buffer(SPK_I2S_PORT);
    s_speakerInstalled = true;
    return true;
}

void writeStereoFrame(int16_t *buf, size_t idx, float sampleNorm) {
    if (sampleNorm > 1.0f) {
        sampleNorm = 1.0f;
    } else if (sampleNorm < -1.0f) {
        sampleNorm = -1.0f;
    }
    const int16_t s = static_cast<int16_t>(sampleNorm * 32767.0f);
    buf[idx * 2] = s;
    buf[idx * 2 + 1] = s;
}

void synthesizeClick() {
    // Crisp mechanical switch profile: 0.5 ms attack + exponential decay (tau = 3.2 ms)
    const size_t attackFrames = (SAMPLE_RATE_HZ * 5) / 10000; // 0.5 ms
    const size_t activeFrames = (SAMPLE_RATE_HZ * 14) / 1000; // 14 ms tone, 4 ms zero tail
    for (size_t i = 0; i < CLICK_FRAMES; ++i) {
        if (i >= activeFrames) {
            writeStereoFrame(s_clickBuf, i, 0.0f);
            continue;
        }
        const float t = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE_HZ);
        const float envAttack = (i < attackFrames)
                                    ? (0.5f * (1.0f - cosf(3.14159265f * static_cast<float>(i) / static_cast<float>(attackFrames))))
                                    : 1.0f;
        const float envDecay = expf(-t / 0.0032f);
        const float tone = 0.65f * sinf(TWO_PI_F * 1150.0f * t) + 0.35f * sinf(TWO_PI_F * 2600.0f * t);
        writeStereoFrame(s_clickBuf, i, 0.42f * envAttack * envDecay * tone);
    }
}

float renderTonePulse(float tLocal, float durationSec, float freqHz) {
    if (tLocal < 0.0f || tLocal >= durationSec) {
        return 0.0f;
    }
    constexpr float rampSec = 0.006f;
    float env = 1.0f;
    if (tLocal < rampSec) {
        env = tLocal / rampSec;
    } else if (tLocal > durationSec - rampSec) {
        env = (durationSec - tLocal) / rampSec;
    }
    return 0.40f * env * sinf(TWO_PI_F * freqHz * tLocal);
}

void synthesizeAlarm() {
    // Double pulse: 70 ms @ 880 Hz, 70 ms pause, 90 ms @ 1175 Hz, 5 ms tail
    for (size_t i = 0; i < ALARM_FRAMES; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE_HZ);
        float sample = 0.0f;
        if (t < 0.070f) {
            sample = renderTonePulse(t, 0.070f, 880.0f);
        } else if (t >= 0.140f && t < 0.230f) {
            sample = renderTonePulse(t - 0.140f, 0.090f, 1175.0f);
        }
        writeStereoFrame(s_alarmBuf, i, sample);
    }
}

void audioTask(void *arg) {
    (void)arg;
    uint32_t notifyVal = 0;
    for (;;) {
        if (xTaskNotifyWait(0, UINT32_MAX, &notifyVal, portMAX_DELAY) == pdTRUE) {
            if (!s_ready || s_muted || s_speakerSuspended || !s_speakerInstalled) {
                continue;
            }
            s_audioWriting = true;
            size_t written = 0;
            if ((notifyVal & EVT_PLAY_ALARM) && !s_speakerSuspended) {
                i2s_write(SPK_I2S_PORT, s_alarmBuf, ALARM_FRAMES * 2 * sizeof(int16_t), &written, portMAX_DELAY);
                i2s_zero_dma_buffer(SPK_I2S_PORT);
            } else if ((notifyVal & EVT_PLAY_CLICK) && !s_speakerSuspended) {
                i2s_write(SPK_I2S_PORT, s_clickBuf, CLICK_FRAMES * 2 * sizeof(int16_t), &written, portMAX_DELAY);
                i2s_zero_dma_buffer(SPK_I2S_PORT);
            }
            s_audioWriting = false;
        }
    }
}

} // namespace

namespace HapticAudio {

bool begin() {
    if (s_ready) {
        return true;
    }

    s_clickBuf = static_cast<int16_t *>(malloc(CLICK_FRAMES * 2 * sizeof(int16_t)));
    s_alarmBuf = static_cast<int16_t *>(malloc(ALARM_FRAMES * 2 * sizeof(int16_t)));
    if (!s_clickBuf || !s_alarmBuf) {
        return false;
    }

    synthesizeClick();
    synthesizeAlarm();

#if KAIROS_AUDIO_CODEC_ES8311
    if (!initEs8311Codec()) {
        Serial.println("[AUDIO] ERROR: ES8311 init failed");
        return false;
    }
#endif

    if (!installI2sTx()) {
        return false;
    }

#if KAIROS_AUDIO_CODEC_ES8311
    M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, !s_muted);
#endif

    s_ready = true;
    xTaskCreatePinnedToCore(audioTask, "kairos_audio", 2560, nullptr, 3, &s_audioTask, 0);
    return true;
}

void update() {
#if KAIROS_HAS_VIBRATION
    if (s_vibPattern == VibPattern::NONE) {
        return;
    }
    const int64_t nowUs = esp_timer_get_time();
    if (nowUs < s_vibStepEndUs) {
        return;
    }
    switch (s_vibPattern) {
        case VibPattern::SINGLE_PULSE:
        case VibPattern::WARN2_P2:
        case VibPattern::ALARM_P3:
            s_vibPattern = VibPattern::NONE;
            M5ioe1::setVibration(0);
            break;
        case VibPattern::WARN2_P1:
            s_vibPattern = VibPattern::WARN2_GAP;
            s_vibStepEndUs = nowUs + 70000LL;
            M5ioe1::setVibration(0);
            break;
        case VibPattern::WARN2_GAP:
            s_vibPattern = VibPattern::WARN2_P2;
            s_vibStepEndUs = nowUs + 70000LL;
            M5ioe1::setVibration(190);
            break;
        case VibPattern::ALARM_P1:
            s_vibPattern = VibPattern::ALARM_G1;
            s_vibStepEndUs = nowUs + 80000LL;
            M5ioe1::setVibration(0);
            break;
        case VibPattern::ALARM_G1:
            s_vibPattern = VibPattern::ALARM_P2;
            s_vibStepEndUs = nowUs + 120000LL;
            M5ioe1::setVibration(230);
            break;
        case VibPattern::ALARM_P2:
            s_vibPattern = VibPattern::ALARM_G2;
            s_vibStepEndUs = nowUs + 80000LL;
            M5ioe1::setVibration(0);
            break;
        case VibPattern::ALARM_G2:
            s_vibPattern = VibPattern::ALARM_P3;
            s_vibStepEndUs = nowUs + 180000LL;
            M5ioe1::setVibration(230);
            break;
        case VibPattern::NONE:
            break;
    }
#endif
}

void playClick() {
#if KAIROS_HAS_VIBRATION
    startVibSingle(160, 35000LL);
#endif
    if (s_ready && !s_muted && !s_speakerSuspended && s_audioTask) {
        xTaskNotify(s_audioTask, EVT_PLAY_CLICK, eSetBits);
    }
}

void playPrevClick() {
#if KAIROS_HAS_VIBRATION
    startVibSingle(120, 22000LL);
#endif
    if (s_ready && !s_muted && !s_speakerSuspended && s_audioTask) {
        xTaskNotify(s_audioTask, EVT_PLAY_CLICK, eSetBits);
    }
}

void playStageClick() {
#if KAIROS_HAS_VIBRATION
    startVibSingle(185, 50000LL);
#endif
    if (s_ready && !s_muted && !s_speakerSuspended && s_audioTask) {
        xTaskNotify(s_audioTask, EVT_PLAY_CLICK, eSetBits);
    }
}

void playWarning(uint8_t pulses) {
#if KAIROS_HAS_VIBRATION
    startVibWarning(pulses);
#else
    (void)pulses;
#endif
}

void playAlarm() {
#if KAIROS_HAS_VIBRATION
    startVibAlarm();
#endif
    if (s_ready && !s_muted && !s_speakerSuspended && s_audioTask) {
        xTaskNotify(s_audioTask, EVT_PLAY_ALARM, eSetBits);
    }
}

void suspendSpeaker() {
#if KAIROS_AUDIO_CODEC_ES8311
    if (!s_ready || s_speakerSuspended) {
        return;
    }
    s_speakerSuspended = true;
    M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, false);
    for (int wait = 0; wait < 60 && s_audioWriting; ++wait) {
        delay(5);
    }
    if (s_speakerInstalled) {
        i2s_driver_uninstall(SPK_I2S_PORT);
        s_speakerInstalled = false;
    }
#endif
}

void resumeSpeaker() {
#if KAIROS_AUDIO_CODEC_ES8311
    if (!s_ready || !s_speakerSuspended) {
        return;
    }
    initEs8311Codec();
    if (installI2sTx()) {
        s_speakerSuspended = false;
        M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, !s_muted);
    }
#endif
}

void setMuted(bool muted) {
    s_muted = muted;
#if KAIROS_AUDIO_CODEC_ES8311
    if (s_ready && !s_speakerSuspended) {
        M5ioe1::digitalWrite(IOE1_PIN_SPK_EN, !s_muted);
    }
#endif
}

bool isMuted() {
    return s_muted;
}

bool toggleMute() {
    setMuted(!s_muted);
    return s_muted;
}

} // namespace HapticAudio

#else

namespace {
volatile bool s_muted = false;
} // namespace

namespace HapticAudio {

bool begin() {
    return true;
}

void update() {}

void playClick() {}

void playPrevClick() {}

void playStageClick() {}

void playWarning(uint8_t pulses) {
    (void)pulses;
}

void playAlarm() {}

void suspendSpeaker() {}

void resumeSpeaker() {}

void setMuted(bool muted) {
    s_muted = muted;
}

bool isMuted() {
    return s_muted;
}

bool toggleMute() {
    s_muted = !s_muted;
    return s_muted;
}

} // namespace HapticAudio

#endif // KAIROS_HAS_AUDIO
