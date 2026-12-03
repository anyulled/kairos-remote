#include "ui/i18n.h"

#ifdef ESP32
#include <Preferences.h>
#endif

namespace {

Kairos::Language s_lang = Kairos::Language::EN;
void (*s_onChange)() = nullptr;

#ifdef ESP32
constexpr const char *NVS_NS = "kairos";
constexpr const char *NVS_KEY_LANG = "lang";
#endif

} // namespace

namespace I18n {

void begin() {
#ifdef ESP32
    Preferences prefs;
    if (prefs.begin(NVS_NS, true)) {
        const uint8_t raw = prefs.getUChar(NVS_KEY_LANG, 0U);
        prefs.end();
        s_lang = (raw <= 2U) ? static_cast<Kairos::Language>(raw) : Kairos::Language::EN;
    }
#endif
}

Kairos::Language getLanguage() {
    return s_lang;
}

const Kairos::UiStrings &strings() {
    return Kairos::stringsFor(s_lang);
}

void setLanguage(Kairos::Language lang) {
    if (static_cast<uint8_t>(lang) > 2U) {
        lang = Kairos::Language::EN;
    }
    const bool changed = (s_lang != lang);
    s_lang = lang;

#ifdef ESP32
    Preferences prefs;
    if (prefs.begin(NVS_NS, false)) {
        prefs.putUChar(NVS_KEY_LANG, static_cast<uint8_t>(lang));
        prefs.end();
    }
#endif

    if (changed && s_onChange != nullptr) {
        s_onChange();
    }
}

void setOnChangeCallback(void (*cb)()) {
    s_onChange = cb;
}

} // namespace I18n
