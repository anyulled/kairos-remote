#ifndef KAIROS_I18N_H
#define KAIROS_I18N_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace Kairos {

enum class Language : uint8_t {
    EN = 0,
    ES = 1,
    CA = 2,
};

struct UiStrings {
    const char *navUp;
    const char *navDown;
    const char *navLeft;
    const char *navRight;
    const char *navCenter;

    const char *stageOverview;
    const char *stageBlack;
    const char *stageHome;
    const char *stageFullscreen;
    const char *stageOk;

    const char *timerPlayPause;
    const char *timerStopReset;
    const char *timerHoldReset;
    const char *timerEndPrefix;

    const char *menuLanguage;
    const char *menuFastChg;
    const char *menuStdChg;
    const char *menuWifiOff;
    const char *menuWifiOn;
    const char *menuHoldPowerOff;
    const char *menuPoweringOff;

    const char *swipe;
    const char *weekdays[7];
    const char *months[12];
};

inline const UiStrings &stringsFor(Language lang) {
    static constexpr UiStrings kTable[3] = {
        // EN (default)
        {
            "UP",
            "DOWN",
            "LEFT",
            "RIGHT",
            "NEXT",
            "OVERVIEW",
            "BLACK",
            "HOME",
            "FULL\nSCREEN",
            "OK",
            "PLAY /\nPAUSE",
            "STOP /\nRESET",
            "Hold 1.5s: Reset",
            "End",
            "LANGUAGE",
            "FAST CHG 425mA",
            "STD CHG 185mA",
            "WIFI CONFIG",
            "WIFI ON",
            "HOLD 1.5s: POWER OFF",
            "POWERING OFF...",
            "Swipe",
            {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
            {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
        },
        // ES
        {
            "ARRIBA",
            "ABAJO",
            "IZQ",
            "DER",
            "AVANCE",
            "VISTA\nGENERAL",
            "NEGRO",
            "INICIO",
            "PANTALLA\nCOMPLETA",
            "OK",
            "PLAY /\nPAUSA",
            "PARAR /\nRESET",
            "Mantener 1.5s: Reset",
            "Fin",
            "IDIOMA",
            "CARGA 425mA",
            "CARGA 185mA",
            "CONFIG WIFI",
            "WIFI ACTIVO",
            "MANTENER 1.5s: APAGAR",
            "APAGANDO...",
            "Desliza",
            {"Dom", "Lun", "Mar", "Mie", "Jue", "Vie", "Sab"},
            {"Ene", "Feb", "Mar", "Abr", "May", "Jun", "Jul", "Ago", "Sep", "Oct", "Nov", "Dic"},
        },
        // CA
        {
            "AMUNT",
            "AVALL",
            "ESQ",
            "DRETA",
            "ENDAVANT",
            "VISTA\nGENERAL",
            "NEGRE",
            "INICI",
            "PANTALLA\nCOMPLETA",
            "OK",
            "PLAY /\nPAUSA",
            "ATURAR /\nRESET",
            "Mantenir 1.5s: Reset",
            "Fi",
            "IDIOMA",
            "425mA MAX",
            "185mA ECO",
            "CONFIG WIFI",
            "WIFI ACTIU",
            "MANTENIR 1.5s: APAGAR",
            "APAGANT...",
            "Llisca",
            {"Dg", "Dl", "Dt", "Dc", "Dj", "Dv", "Ds"},
            {"Gen", "Feb", "Mar", "Abr", "Mai", "Jun", "Jul", "Ago", "Set", "Oct", "Nov", "Des"},
        },
    };

    const uint8_t idx = static_cast<uint8_t>(lang);
    return kTable[(idx < 3U) ? idx : 0U];
}

inline uint8_t weekdayFromDate(uint16_t year, uint8_t month, uint8_t day) {
    if (month < 1U || month > 12U || day < 1U || day > 31U) {
        return 0;
    }
    static constexpr uint8_t kOffsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint16_t y = year;
    if (month < 3U) {
        y = static_cast<uint16_t>(y - 1U);
    }
    return static_cast<uint8_t>(
        (y + (y / 4U) - (y / 100U) + (y / 400U) + kOffsets[month - 1U] + day) % 7U);
}

inline void formatDateTimeGlance(Language lang, uint16_t year, uint8_t month, uint8_t day,
                                 uint8_t hour, uint8_t minute, char *buf, size_t bufSize) {
    if (!buf || bufSize == 0) {
        return;
    }
    if (month < 1U || month > 12U || day < 1U || day > 31U) {
        snprintf(buf, bufSize, "%02u:%02u",
                 static_cast<unsigned>(hour % 24U),
                 static_cast<unsigned>(minute % 60U));
        return;
    }
    const UiStrings &str = stringsFor(lang);
    const uint8_t wd = weekdayFromDate(year, month, day);
    snprintf(buf, bufSize, "%s %u %s, %02u:%02u",
             str.weekdays[wd],
             static_cast<unsigned>(day),
             str.months[month - 1U],
             static_cast<unsigned>(hour % 24U),
             static_cast<unsigned>(minute % 60U));
}

} // namespace Kairos

namespace I18n {

void begin();
Kairos::Language getLanguage();
const Kairos::UiStrings &strings();
void setLanguage(Kairos::Language lang);
void setOnChangeCallback(void (*cb)());

} // namespace I18n

#endif // KAIROS_I18N_H
