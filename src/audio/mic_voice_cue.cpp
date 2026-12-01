#include "audio/mic_voice_cue.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <Wire.h>
#include <algorithm>
#include <driver/i2s.h>

#include "audio/haptic_click.h"
#include "audio/voice_cue_logic.h"
#include "board_pins.h"
#include "drivers/m5ioe1.h"
#include "ui/screen_timer.h"

namespace {

constexpr i2s_port_t MIC_I2S_PORT = I2S_NUM_1;
constexpr uint32_t MIC_SAMPLE_RATE_HZ = 16000;
constexpr size_t MIC_FRAME_SAMPLES = 256;

bool s_enabled = false;
Kairos::VoiceCueDetector s_detector;

bool writeEs8311Reg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(ES8311_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool initEs8311Mic() {
    M5ioe1::digitalWrite(IOE1_PIN_AU_EN, true);
    delay(5);

    struct RegPair {
        uint8_t reg;
        uint8_t val;
    };
    static constexpr RegPair kMicInit[] = {
        {0x00, 0x80}, // CSM power on
        {0x01, 0xBA}, // MCLK = BCLK, ADC clocks on
        {0x02, 0x18}, // MULT_PRE = 3
        {0x0D, 0x01}, // Power up analog circuitry
        {0x0E, 0x02}, // Enable analog PGA + ADC modulator
        {0x14, 0x17}, // Differential mic +21 dB PGA
        {0x17, 0xCB}, // ADC volume +6 dB
        {0x1C, 0x64}, // Bypass ADC EQ, enable HPF
    };

    return std::all_of(std::begin(kMicInit), std::end(kMicInit), [](const RegPair &entry) {
        return writeEs8311Reg(entry.reg, entry.val);
    });
}

void shutdownEs8311Mic() {
    writeEs8311Reg(0x0D, 0xFC);
    writeEs8311Reg(0x0E, 0x6A);
    writeEs8311Reg(0x00, 0x00);
}

} // namespace

namespace MicVoiceCue {

bool setEnabled(bool enabled) {
    if (s_enabled == enabled) {
        return true;
    }

    if (!enabled) {
        i2s_driver_uninstall(MIC_I2S_PORT);
        shutdownEs8311Mic();
        s_detector.reset();
        s_enabled = false;
        HapticAudio::resumeSpeaker();
        return true;
    }

    // Speaker and microphone share MCLK/BCLK/WS pins across I2S0 and I2S1.
    HapticAudio::suspendSpeaker();

    if (!initEs8311Mic()) {
        HapticAudio::resumeSpeaker();
        return false;
    }

    i2s_config_t i2sCfg = {};
    i2sCfg.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX);
    i2sCfg.sample_rate = MIC_SAMPLE_RATE_HZ;
    i2sCfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    i2sCfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    i2sCfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    i2sCfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    i2sCfg.dma_buf_count = 4;
    i2sCfg.dma_buf_len = MIC_FRAME_SAMPLES;
    i2sCfg.use_apll = false;
    i2sCfg.tx_desc_auto_clear = false;
    i2sCfg.fixed_mclk = 0;

    i2s_pin_config_t pinCfg = {};
    pinCfg.mck_io_num = PIN_SPK_MCLK;
    pinCfg.bck_io_num = PIN_SPK_BCLK;
    pinCfg.ws_io_num = PIN_SPK_WS;
    pinCfg.data_out_num = I2S_PIN_NO_CHANGE;
    pinCfg.data_in_num = PIN_MIC_DIN;

    if (i2s_driver_install(MIC_I2S_PORT, &i2sCfg, 0, nullptr) != ESP_OK) {
        HapticAudio::resumeSpeaker();
        return false;
    }
    if (i2s_set_pin(MIC_I2S_PORT, &pinCfg) != ESP_OK) {
        i2s_driver_uninstall(MIC_I2S_PORT);
        HapticAudio::resumeSpeaker();
        return false;
    }

    // M5Unified verified post-start arming sequence for ES8311 capture.
    for (int i = 0; i < 3; ++i) {
        delay(30);
        writeEs8311Reg(0x0D, 0x01);
    }

    s_detector.reset();
    s_enabled = true;
    Serial.println("[MIC] Voice-cue armed");
    return true;
}

bool isEnabled() {
    return s_enabled;
}

uint8_t getLevelPercent() {
    return s_enabled ? s_detector.levelPercent() : 0;
}

void update() {
    if (!s_enabled) {
        return;
    }

    int16_t buf[MIC_FRAME_SAMPLES] = {};
    size_t bytesRead = 0;
    const esp_err_t err = i2s_read(MIC_I2S_PORT, buf, sizeof(buf), &bytesRead, 0);
    if (err != ESP_OK || bytesRead < sizeof(int16_t)) {
        return;
    }

    const size_t sampleCount = bytesRead / sizeof(int16_t);
    if (s_detector.processFrame(buf, sampleCount)) {
        Serial.println("[MIC] Voice cue detected");
        if (!ScreenTimer::isRunning()) {
            ScreenTimer::togglePlayPause();
        }
        setEnabled(false);
        HapticAudio::playStageClick();
    }
}

} // namespace MicVoiceCue

#endif // KAIROS_BOARD_M5STACK_C152
