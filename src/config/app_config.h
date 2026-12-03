#ifndef KAIROS_APP_CONFIG_H
#define KAIROS_APP_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ui/i18n.h"

namespace Kairos {

struct AppConfig {
    Language language;
    bool audioMuted;
    bool vibrationEnabled;
    bool fastCharge;
    bool imuFaceGlance;
    uint16_t dimTimeoutSec;      // 0 = off, else 5..300
    uint8_t glanceBrightnessPct; // 5..80
    uint16_t sleepTimeoutMin;    // 1..120
    uint8_t warn1Minutes;        // 0 = off, else 1..120 (default 10)
    uint8_t warn2Minutes;        // 0 = off, else 1..120 (default 5)
    char aboutName[40];
    char aboutHandle[32];
    char aboutUrl[128];
};

constexpr const char *DEFAULT_ABOUT_NAME = "Anyul Rivas";
constexpr const char *DEFAULT_ABOUT_HANDLE = "@anyulled";
constexpr const char *DEFAULT_ABOUT_URL = "https://www.linkedin.com/in/anyulled/";

inline void copyAsciiTrimmed(const char *src, char *dst, size_t dstSize) {
    if (!dst || dstSize == 0U) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t out = 0U;
    for (size_t i = 0U; src[i] != '\0' && (out + 1U) < dstSize; ++i) {
        const unsigned char ch = static_cast<unsigned char>(src[i]);
        if (ch >= 0x20U && ch <= 0x7EU) {
            dst[out++] = static_cast<char>(ch);
        }
    }
    dst[out] = '\0';
    // Trim leading/trailing spaces cleanly
    size_t start = 0U;
    while (dst[start] == ' ') {
        ++start;
    }
    if (start > 0U) {
        memmove(dst, dst + start, out - start + 1U);
        out -= start;
    }
    while (out > 0U && dst[out - 1U] == ' ') {
        dst[--out] = '\0';
    }
}

inline AppConfig makeDefaultConfig() {
    AppConfig cfg;
    cfg.language = Language::EN;
    cfg.audioMuted = false;
    cfg.vibrationEnabled = true;
    cfg.fastCharge = false;
    cfg.imuFaceGlance = true;
    cfg.dimTimeoutSec = 10U;
    cfg.glanceBrightnessPct = 25U;
    cfg.sleepTimeoutMin = 15U;
    cfg.warn1Minutes = 10U;
    cfg.warn2Minutes = 5U;
    copyAsciiTrimmed(DEFAULT_ABOUT_NAME, cfg.aboutName, sizeof(cfg.aboutName));
    copyAsciiTrimmed(DEFAULT_ABOUT_HANDLE, cfg.aboutHandle, sizeof(cfg.aboutHandle));
    copyAsciiTrimmed(DEFAULT_ABOUT_URL, cfg.aboutUrl, sizeof(cfg.aboutUrl));
    return cfg;
}

inline void sanitizeConfig(AppConfig &cfg) {
    if (static_cast<uint8_t>(cfg.language) > 2U) {
        cfg.language = Language::EN;
    }
    if (cfg.dimTimeoutSec > 0U) {
        if (cfg.dimTimeoutSec < 5U) {
            cfg.dimTimeoutSec = 5U;
        } else if (cfg.dimTimeoutSec > 300U) {
            cfg.dimTimeoutSec = 300U;
        }
    }
    if (cfg.glanceBrightnessPct < 5U) {
        cfg.glanceBrightnessPct = 5U;
    } else if (cfg.glanceBrightnessPct > 80U) {
        cfg.glanceBrightnessPct = 80U;
    }
    if (cfg.sleepTimeoutMin < 1U) {
        cfg.sleepTimeoutMin = 1U;
    } else if (cfg.sleepTimeoutMin > 120U) {
        cfg.sleepTimeoutMin = 120U;
    }
    if (cfg.warn1Minutes > 120U) {
        cfg.warn1Minutes = 120U;
    }
    if (cfg.warn2Minutes > 120U) {
        cfg.warn2Minutes = 120U;
    }
    if (cfg.warn1Minutes > 0U && cfg.warn2Minutes >= cfg.warn1Minutes) {
        cfg.warn2Minutes = static_cast<uint8_t>(cfg.warn1Minutes - 1U);
    }

    copyAsciiTrimmed(cfg.aboutName, cfg.aboutName, sizeof(cfg.aboutName));
    copyAsciiTrimmed(cfg.aboutHandle, cfg.aboutHandle, sizeof(cfg.aboutHandle));
    copyAsciiTrimmed(cfg.aboutUrl, cfg.aboutUrl, sizeof(cfg.aboutUrl));

    if (cfg.aboutName[0] == '\0') {
        copyAsciiTrimmed(DEFAULT_ABOUT_NAME, cfg.aboutName, sizeof(cfg.aboutName));
    }
    if (cfg.aboutUrl[0] == '\0') {
        copyAsciiTrimmed(DEFAULT_ABOUT_URL, cfg.aboutUrl, sizeof(cfg.aboutUrl));
    }
}

inline void jsonEscape(const char *src, char *dst, size_t dstSize) {
    if (!dst || dstSize == 0U) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t out = 0U;
    for (size_t i = 0U; src[i] != '\0' && (out + 1U) < dstSize; ++i) {
        const unsigned char c = static_cast<unsigned char>(src[i]);
        if (c == '"' || c == '\\') {
            if ((out + 2U) >= dstSize) {
                break;
            }
            dst[out++] = '\\';
            dst[out++] = static_cast<char>(c);
        } else if (c == '\n') {
            if ((out + 2U) >= dstSize) {
                break;
            }
            dst[out++] = '\\';
            dst[out++] = 'n';
        } else if (c == '\r') {
            if ((out + 2U) >= dstSize) {
                break;
            }
            dst[out++] = '\\';
            dst[out++] = 'r';
        } else if (c == '\t') {
            if ((out + 2U) >= dstSize) {
                break;
            }
            dst[out++] = '\\';
            dst[out++] = 't';
        } else if (c >= 0x20U && c <= 0x7EU) {
            dst[out++] = static_cast<char>(c);
        }
    }
    dst[out] = '\0';
}

} // namespace Kairos

#endif // KAIROS_APP_CONFIG_H
