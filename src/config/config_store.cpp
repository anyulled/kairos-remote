#include "config/config_store.h"

#ifdef ESP32
#include <Preferences.h>
#endif

namespace {

Kairos::AppConfig s_cfg = Kairos::makeDefaultConfig();
ConfigStore::ChangeCallback s_onChange = nullptr;

#ifdef ESP32
constexpr const char *NVS_NS = "kairos";

void saveToNvs(const Kairos::AppConfig &cfg) {
    Preferences prefs;
    if (!prefs.begin(NVS_NS, false)) {
        return;
    }
    prefs.putUChar("lang", static_cast<uint8_t>(cfg.language));
    prefs.putBool("muted", cfg.audioMuted);
    prefs.putBool("vib", cfg.vibrationEnabled);
    prefs.putBool("fastChg", cfg.fastCharge);
    prefs.putBool("imuGlance", cfg.imuFaceGlance);
    prefs.putUShort("dimSec", cfg.dimTimeoutSec);
    prefs.putUChar("glancePct", cfg.glanceBrightnessPct);
    prefs.putUShort("sleepMin", cfg.sleepTimeoutMin);
    prefs.putUChar("warn1Min", cfg.warn1Minutes);
    prefs.putUChar("warn2Min", cfg.warn2Minutes);
    prefs.putString("aboutName", cfg.aboutName);
    prefs.putString("aboutHdl", cfg.aboutHandle);
    prefs.putString("aboutUrl", cfg.aboutUrl);
    prefs.end();
}
#endif

} // namespace

namespace ConfigStore {

void begin() {
    s_cfg = Kairos::makeDefaultConfig();

#ifdef ESP32
    Preferences prefs;
    if (prefs.begin(NVS_NS, true)) {
        s_cfg.language = static_cast<Kairos::Language>(prefs.getUChar("lang", 0U));
        s_cfg.audioMuted = prefs.getBool("muted", s_cfg.audioMuted);
        s_cfg.vibrationEnabled = prefs.getBool("vib", s_cfg.vibrationEnabled);
        s_cfg.fastCharge = prefs.getBool("fastChg", s_cfg.fastCharge);
        s_cfg.imuFaceGlance = prefs.getBool("imuGlance", s_cfg.imuFaceGlance);
        s_cfg.dimTimeoutSec = prefs.getUShort("dimSec", s_cfg.dimTimeoutSec);
        s_cfg.glanceBrightnessPct = prefs.getUChar("glancePct", s_cfg.glanceBrightnessPct);
        s_cfg.sleepTimeoutMin = prefs.getUShort("sleepMin", s_cfg.sleepTimeoutMin);
        s_cfg.warn1Minutes = prefs.getUChar("warn1Min", s_cfg.warn1Minutes);
        s_cfg.warn2Minutes = prefs.getUChar("warn2Min", s_cfg.warn2Minutes);

        const String name = prefs.getString("aboutName", Kairos::DEFAULT_ABOUT_NAME);
        const String hdl = prefs.getString("aboutHdl", Kairos::DEFAULT_ABOUT_HANDLE);
        const String url = prefs.getString("aboutUrl", Kairos::DEFAULT_ABOUT_URL);
        Kairos::copyAsciiTrimmed(name.c_str(), s_cfg.aboutName, sizeof(s_cfg.aboutName));
        Kairos::copyAsciiTrimmed(hdl.c_str(), s_cfg.aboutHandle, sizeof(s_cfg.aboutHandle));
        Kairos::copyAsciiTrimmed(url.c_str(), s_cfg.aboutUrl, sizeof(s_cfg.aboutUrl));
        prefs.end();
    }
#endif

    Kairos::sanitizeConfig(s_cfg);
}

const Kairos::AppConfig &get() {
    return s_cfg;
}

void update(const Kairos::AppConfig &nextCfg) {
    s_cfg = nextCfg;
    Kairos::sanitizeConfig(s_cfg);
#ifdef ESP32
    saveToNvs(s_cfg);
#endif
    if (s_onChange != nullptr) {
        s_onChange(s_cfg);
    }
}

void resetDefaults() {
    update(Kairos::makeDefaultConfig());
}

void setOnChangeCallback(ChangeCallback cb) {
    s_onChange = cb;
}

} // namespace ConfigStore
