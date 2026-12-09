#include "net/clock_recovery.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <string.h>
#include <time.h>

#include "drivers/rtc_rx8130.h"
#include "net/web_config.h"
#include "power/power_manager.h"

namespace {

constexpr char STORAGE_NAMESPACE[] = "kairos";
constexpr char STORAGE_KEY[] = "clockWifi";
constexpr uint32_t ATTEMPT_MS = 20000;
constexpr uint32_t RETRY_MS = 300000;

struct Network {
    char ssid[33];
    char password[65];
    char timezone[97];
};

enum class Phase { Idle, Connecting, Syncing };

Network s_network{};
Phase s_phase = Phase::Idle;
uint32_t s_startedAt = 0;
uint32_t s_lastCheck = 0;
bool s_checkImmediately = true;

bool store(const Network &network) {
    Preferences prefs;
    if (!prefs.begin(STORAGE_NAMESPACE, false) ||
        prefs.putBytes(STORAGE_KEY, &network, sizeof(network)) != sizeof(network)) {
        return false;
    }
    s_network = network;
    s_checkImmediately = true;
    return true;
}

bool writeRtc() {
    const time_t now = time(nullptr);
    struct tm local {};
    if (!localtime_r(&now, &local) || local.tm_year < 120 || local.tm_year > 199) {
        return false;
    }
    RtcRx8130::RtcDateTime dt{};
    dt.year = static_cast<uint16_t>(1900 + local.tm_year);
    dt.month = static_cast<uint8_t>(local.tm_mon + 1);
    dt.day = static_cast<uint8_t>(local.tm_mday);
    dt.hour = static_cast<uint8_t>(local.tm_hour);
    dt.minute = static_cast<uint8_t>(local.tm_min);
    dt.second = static_cast<uint8_t>(local.tm_sec);
    return RtcRx8130::setDateTime(dt);
}

} // namespace

namespace ClockRecovery {

void begin() {
    Preferences prefs;
    if (prefs.begin(STORAGE_NAMESPACE, true) &&
        prefs.getBytesLength(STORAGE_KEY) == sizeof(s_network)) {
        prefs.getBytes(STORAGE_KEY, &s_network, sizeof(s_network));
        s_network.ssid[sizeof(s_network.ssid) - 1] = '\0';
        s_network.password[sizeof(s_network.password) - 1] = '\0';
        s_network.timezone[sizeof(s_network.timezone) - 1] = '\0';
    }
}

bool isConfigured() {
    return s_network.ssid[0] != '\0' && s_network.timezone[0] != '\0';
}

bool saveNetwork(const char *ssid, const char *password, const char *timezone) {
    const size_t passwordLength = strlen(password);
    if (!*ssid || strlen(ssid) >= sizeof(s_network.ssid) ||
        passwordLength >= sizeof(s_network.password) ||
        (passwordLength > 0 && passwordLength < 8) ||
        (passwordLength == 64 && strspn(password, "0123456789abcdefABCDEF") != 64) ||
        !*timezone || strlen(timezone) >= sizeof(s_network.timezone)) {
        return false;
    }

    Network network{};
    strcpy(network.ssid, ssid);
    strcpy(network.password, password);
    strcpy(network.timezone, timezone);
    return store(network);
}

bool forgetNetwork() {
    return !isConfigured() || store(Network{});
}

void stop() {
    if (s_phase == Phase::Idle) {
        return;
    }
    if (s_phase == Phase::Syncing) {
        esp_sntp_stop();
    }
    WiFi.mode(WIFI_OFF);
    PowerManager::setSleepInhibited(false);
    s_phase = Phase::Idle;
    s_lastCheck = millis();
}

void update() {
    if (WebConfig::isActive() || !isConfigured()) {
        return;
    }

    const uint32_t now = millis();
    if (s_phase == Phase::Idle) {
        if (!s_checkImmediately && now - s_lastCheck < RETRY_MS) {
            return;
        }
        s_checkImmediately = false;
        s_lastCheck = now;
        RtcRx8130::RtcDateTime current{};
        if (!RtcRx8130::isAvailable() || RtcRx8130::getDateTime(current)) {
            return;
        }

        WiFi.persistent(false);
        if (!WiFi.mode(WIFI_STA)) {
            WiFi.mode(WIFI_OFF);
            return;
        }
        WiFi.setAutoReconnect(false);
        WiFi.begin(s_network.ssid, s_network.password[0] ? s_network.password : nullptr);
        PowerManager::setSleepInhibited(true);
        s_startedAt = now;
        s_phase = Phase::Connecting;
        return;
    }

    if (now - s_startedAt >= ATTEMPT_MS) {
        stop();
        return;
    }
    if (s_phase == Phase::Connecting && WiFi.status() == WL_CONNECTED) {
        // Discard any result from a previous attempt before starting SNTP.
        sntp_get_sync_status();
        configTzTime(s_network.timezone, "pool.ntp.org", "time.cloudflare.com");
        s_phase = Phase::Syncing;
    }
    if (s_phase == Phase::Syncing && sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        if (writeRtc()) {
            Serial.println("[RTC] Recovered date and time over Wi-Fi");
        }
        stop();
    }
}

} // namespace ClockRecovery
