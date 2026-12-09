#include "net/web_config.h"

#ifdef ESP32

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <stdio.h>
#include <stdlib.h>

#include "app_version.h"
#include "ble/hid_keyboard.h"
#include "config/app_config.h"
#include "config/config_store.h"
#include "drivers/m5pm1.h"
#include "drivers/rtc_rx8130.h"
#include "net/clock_recovery.h"
#include "power/power_manager.h"
#include "ui/i18n.h"
#include "ui/nav_math.h"

namespace {

constexpr const char *AP_SSID = "Kairos-Setup";
constexpr const char *AP_PASS = "kairos1234";
constexpr const char *AP_IP_STR = "192.168.4.1";
constexpr uint16_t DNS_PORT = 53;

DNSServer s_dns;
WebServer s_server(80);
bool s_active = false;
bool s_routesRegistered = false;
bool s_pendingReboot = false;
int64_t s_rebootAtUs = 0;

// Mobile-first Web Configurator page stored in flash.
const char kIndexHtml[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>Kairos Remote Config</title>
<style>
:root{--bg:#0b0f17;--card:#151e2e;--border:#23324a;--text:#f8fafc;--muted:#94a3b8;--accent:#38bdf8;--btn:#0284c7;--danger:#b91c1c;--ok:#059669}
*{box-sizing:border-box}
body{margin:0;padding:16px;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text);line-height:1.45}
.wrap{max-width:520px;margin:0 auto 40px}
header{text-align:center;margin-bottom:16px}
h1{font-size:1.35rem;margin:0 0 4px}
.sub{color:var(--muted);font-size:.85rem}
.card{background:var(--card);border:1px solid var(--border);border-radius:14px;padding:14px 16px;margin-bottom:14px}
.card h2{font-size:.92rem;text-transform:uppercase;letter-spacing:.05em;color:var(--accent);margin:0 0 12px}
.stat-grid{display:grid;grid-template-columns:repeat(2,1fr);gap:8px;font-size:.85rem}
.stat{background:#0f172a;border:1px solid var(--border);border-radius:10px;padding:8px 10px}
.stat span{display:block;color:var(--muted);font-size:.75rem}
label.field{display:block;margin-bottom:11px;font-size:.88rem}
label.field span{display:block;color:var(--muted);margin-bottom:4px;font-size:.8rem}
input[type=text],input[type=url],input[type=number],select{width:100%;padding:10px 12px;border-radius:10px;border:1px solid var(--border);background:#0f172a;color:var(--text);font-size:.95rem}
.row{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.toggle{display:flex;align-items:center;justify-content:space-between;padding:8px 0;border-bottom:1px solid rgba(255,255,255,.06);font-size:.9rem}
.toggle:last-child{border-bottom:0}
input[type=checkbox]{width:22px;height:22px;accent-color:var(--accent)}
.btn{width:100%;padding:12px;border:0;border-radius:12px;font-size:.95rem;font-weight:600;color:#fff;background:var(--btn);cursor:pointer;margin-top:6px}
.btn.sec{background:#1e293b;border:1px solid var(--border)}
.btn.ok{background:var(--ok)}
.btn.warn{background:var(--danger)}
.btn:active{opacity:.85}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#0f172a;border:1px solid var(--accent);color:var(--text);padding:10px 16px;border-radius:999px;font-size:.85rem;display:none;z-index:99;box-shadow:0 8px 24px rgba(0,0,0,.5)}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <h1>Kairos Remote <span id="ver"></span></h1>
    <div class="sub">M5Stack StopWatch C152 Configurator</div>
  </header>

  <div class="card">
    <h2>Device Status</h2>
    <div class="stat-grid">
      <div class="stat"><span>Battery</span><strong id="stBat">--</strong></div>
      <div class="stat"><span>BLE Link</span><strong id="stBle">--</strong></div>
      <div class="stat"><span>RTC Clock</span><strong id="stRtc">--</strong></div>
      <div class="stat"><span>Power Source</span><strong id="stSrc">--</strong></div>
    </div>
    <button type="button" class="btn ok" style="margin-top:12px" onclick="syncTime()">Sync RTC Clock from Phone</button>
  </div>

  <form class="card" method="post" action="/api/clock-network" onsubmit="saveClockNetwork(event)">
    <h2>Automatic Clock Recovery</h2>
    <p id="clockNetworkStatus"></p>
    <label class="field"><span>2.4 GHz Wi-Fi network name</span><input name="ssid" maxlength="32" required></label>
    <label class="field"><span>Wi-Fi password (blank for an open network)</span><input name="password" type="password" maxlength="64"></label>
    <label class="field"><span>Local time zone (POSIX rule)</span>
      <input name="timezone" maxlength="96" placeholder="UTC0" required>
    </label>
    <p>Use UTC0 for UTC or CET-1CEST,M3.5.0,M10.5.0/3 for mainland Spain.</p>
    <button class="btn" type="submit">Save Recovery Network</button>
    <button class="btn danger" type="button" onclick="forgetClockNetwork()">Forget Network</button>
  </form>

  <form id="cfgForm" onsubmit="saveCfg(event)">
    <div class="card">
      <h2>Interface &amp; Hardware</h2>
      <label class="field"><span>Language</span>
        <select name="language" id="f_language">
          <option value="0">English (EN)</option>
          <option value="1">Espanol (ES)</option>
          <option value="2">Catala (CA)</option>
        </select>
      </label>
      <div class="toggle"><span>Mute Speaker Clicks</span><input type="checkbox" name="audioMuted" id="f_audioMuted"></div>
      <div class="toggle"><span>Vibration Haptics</span><input type="checkbox" name="vibrationEnabled" id="f_vibrationEnabled"></div>
      <div class="toggle"><span>Fast Charge (425 mA)</span><input type="checkbox" name="fastCharge" id="f_fastCharge"></div>
      <div class="toggle"><span>IMU Face-Down / Up Glance</span><input type="checkbox" name="imuFaceGlance" id="f_imuFaceGlance"></div>
    </div>

    <div class="card">
      <h2>Glance &amp; Power</h2>
      <div class="row">
        <label class="field"><span>Auto-Glance (s, 0=Off)</span><input type="number" min="0" max="300" name="dimTimeoutSec" id="f_dimTimeoutSec"></label>
        <label class="field"><span>Glance Brightness (%)</span><input type="number" min="5" max="80" name="glanceBrightnessPct" id="f_glanceBrightnessPct"></label>
      </div>
      <label class="field"><span>Deep Sleep Idle (min, 1..120)</span><input type="number" min="1" max="120" name="sleepTimeoutMin" id="f_sleepTimeoutMin"></label>
    </div>

    <div class="card">
      <h2>Timer Haptic Warnings</h2>
      <div class="row">
        <label class="field"><span>2 Pulses Warning (min, 0=Off)</span><input type="number" min="0" max="120" name="warn1Minutes" id="f_warn1Minutes"></label>
        <label class="field"><span>3 Pulses Warning (min, 0=Off)</span><input type="number" min="0" max="120" name="warn2Minutes" id="f_warn2Minutes"></label>
      </div>
    </div>

    <div class="card">
      <h2>About Me QR Profile</h2>
      <label class="field"><span>Name</span><input type="text" maxlength="39" name="aboutName" id="f_aboutName" required></label>
      <label class="field"><span>Handle / Subtitle</span><input type="text" maxlength="31" name="aboutHandle" id="f_aboutHandle"></label>
      <label class="field"><span>Profile / QR URL</span><input type="url" maxlength="127" name="aboutUrl" id="f_aboutUrl" required></label>
    </div>

    <button type="submit" class="btn">Save Settings</button>
    <div class="row" style="margin-top:8px">
      <button type="button" class="btn sec" onclick="resetCfg()">Factory Reset</button>
      <button type="button" class="btn warn" onclick="rebootDev()">Reboot Watch</button>
    </div>
  </form>
</div>
<div id="toast"></div>
<script>
const $ = id => document.getElementById(id);
function toast(msg){const t=$('toast');t.textContent=msg;t.style.display='block';clearTimeout(window._tt);window._tt=setTimeout(()=>t.style.display='none',2400);}
async function loadStatus(){
  const r = await fetch('/api/status');
  const d = await r.json();
  $('ver').textContent = 'v' + d.version;
  $('stBat').textContent = d.batteryPct + '% (' + d.batteryMv + ' mV)';
  $('stBle').textContent = d.bleConnected ? 'Connected' : 'Advertising';
  $('stRtc').textContent = d.rtc;
  $('clockNetworkStatus').textContent = d.clockNetworkSaved
    ? 'A recovery network is saved.'
    : 'Save a network to recover the clock after power loss.';
  $('stSrc').textContent = d.usbPower ? 'USB 5V' : 'Battery';
  const c = d.config;
  $('f_language').value = String(c.language);
  $('f_audioMuted').checked = !!c.audioMuted;
  $('f_vibrationEnabled').checked = !!c.vibrationEnabled;
  $('f_fastCharge').checked = !!c.fastCharge;
  $('f_imuFaceGlance').checked = !!c.imuFaceGlance;
  $('f_dimTimeoutSec').value = c.dimTimeoutSec;
  $('f_glanceBrightnessPct').value = c.glanceBrightnessPct;
  $('f_sleepTimeoutMin').value = c.sleepTimeoutMin;
  $('f_warn1Minutes').value = c.warn1Minutes;
  $('f_warn2Minutes').value = c.warn2Minutes;
  $('f_aboutName').value = c.aboutName;
  $('f_aboutHandle').value = c.aboutHandle;
  $('f_aboutUrl').value = c.aboutUrl;
}
async function saveCfg(e){
  e.preventDefault();
  const body = new URLSearchParams();
  body.set('language', $('f_language').value);
  body.set('audioMuted', $('f_audioMuted').checked ? '1' : '0');
  body.set('vibrationEnabled', $('f_vibrationEnabled').checked ? '1' : '0');
  body.set('fastCharge', $('f_fastCharge').checked ? '1' : '0');
  body.set('imuFaceGlance', $('f_imuFaceGlance').checked ? '1' : '0');
  body.set('dimTimeoutSec', $('f_dimTimeoutSec').value);
  body.set('glanceBrightnessPct', $('f_glanceBrightnessPct').value);
  body.set('sleepTimeoutMin', $('f_sleepTimeoutMin').value);
  body.set('warn1Minutes', $('f_warn1Minutes').value);
  body.set('warn2Minutes', $('f_warn2Minutes').value);
  body.set('aboutName', $('f_aboutName').value);
  body.set('aboutHandle', $('f_aboutHandle').value);
  body.set('aboutUrl', $('f_aboutUrl').value);
  const r = await fetch('/api/config', {method:'POST', body});
  if(r.ok){ toast('Saved to watch'); await loadStatus(); } else { toast('Save failed'); }
}
async function saveClockNetwork(e){
  e.preventDefault();
  const form = e.currentTarget;
  try {
    const body = new URLSearchParams(new FormData(form));
    const r = await fetch('/api/clock-network', {method:'POST', body});
    if(!r.ok) throw new Error();
    form.reset();
    await loadStatus();
    toast('Recovery network saved');
  } catch {
    toast('Could not save recovery network. Check the network name, password and time zone.');
  }
}
async function forgetClockNetwork(){
  try {
    const r = await fetch('/api/clock-network/forget', {method:'POST'});
    if(!r.ok) throw new Error();
    await loadStatus();
    toast('Recovery network forgotten');
  } catch {
    toast('Could not forget recovery network');
  }
}
async function syncTime(showToast = true){
  const now = new Date();
  const body = new URLSearchParams({
    year: String(now.getFullYear()),
    month: String(now.getMonth()+1),
    day: String(now.getDate()),
    hour: String(now.getHours()),
    minute: String(now.getMinutes()),
    second: String(now.getSeconds())
  });
  try {
    const r = await fetch('/api/time', {method:'POST', body});
    if(!r.ok) throw new Error('RTC write failed');
    if(showToast) toast('RTC synced to phone time');
  } catch {
    toast('RTC sync failed');
  }
  await loadStatus();
}
async function resetCfg(){
  if(!confirm('Reset all settings to defaults?')) return;
  const r = await fetch('/api/reset', {method:'POST'});
  if(r.ok){ toast('Defaults restored'); await loadStatus(); }
}
async function rebootDev(){
  if(!confirm('Reboot Kairos Remote now?')) return;
  await fetch('/api/reboot', {method:'POST'});
  toast('Rebooting watch...');
}
syncTime(false).catch(() => toast('Could not load watch status'));
</script>
</body>
</html>)rawliteral";

bool parseBoolArg(const char *argName, bool fallback) {
    if (!s_server.hasArg(argName)) {
        return fallback;
    }
    const String v = s_server.arg(argName);
    return (v == "1" || v == "true" || v == "on");
}

long parseIntArg(const char *argName, long fallback) {
    if (!s_server.hasArg(argName)) {
        return fallback;
    }
    char *end = nullptr;
    const String val = s_server.arg(argName);
    const long parsed = strtol(val.c_str(), &end, 10);
    return (end != val.c_str()) ? parsed : fallback;
}

void sendStatusJson() {
    const Kairos::AppConfig &cfg = ConfigStore::get();
    char nameEsc[80] = {};
    char handleEsc[64] = {};
    char urlEsc[256] = {};
    Kairos::jsonEscape(cfg.aboutName, nameEsc, sizeof(nameEsc));
    Kairos::jsonEscape(cfg.aboutHandle, handleEsc, sizeof(handleEsc));
    Kairos::jsonEscape(cfg.aboutUrl, urlEsc, sizeof(urlEsc));

    char rtcBuf[32] = "Unavailable";
    RtcRx8130::RtcDateTime dt = {};
    if (RtcRx8130::getDateTime(dt)) {
        snprintf(rtcBuf, sizeof(rtcBuf), "%04u-%02u-%02u %02u:%02u:%02u",
                 static_cast<unsigned>(dt.year),
                 static_cast<unsigned>(dt.month),
                 static_cast<unsigned>(dt.day),
                 static_cast<unsigned>(dt.hour),
                 static_cast<unsigned>(dt.minute),
                 static_cast<unsigned>(dt.second));
    }

    char payload[1024] = {};
    snprintf(payload, sizeof(payload),
             "{\"version\":\"%s\",\"batteryPct\":%u,\"batteryMv\":%u,\"usbPower\":%s,"
             "\"bleConnected\":%s,\"rtc\":\"%s\",\"clockNetworkSaved\":%s,\"config\":{\"language\":%u,"
             "\"audioMuted\":%s,\"vibrationEnabled\":%s,\"fastCharge\":%s,"
             "\"imuFaceGlance\":%s,\"dimTimeoutSec\":%u,\"glanceBrightnessPct\":%u,"
             "\"sleepTimeoutMin\":%u,\"warn1Minutes\":%u,\"warn2Minutes\":%u,"
             "\"aboutName\":\"%s\",\"aboutHandle\":\"%s\",\"aboutUrl\":\"%s\"}}",
             KAIROS_APP_VERSION,
             static_cast<unsigned>(PowerManager::getBatteryPercent()),
             static_cast<unsigned>(PowerManager::getBatteryMillivolts()),
             M5pm1::isUsbPowerPresent() ? "true" : "false",
             BleHidKeyboard::isConnected() ? "true" : "false",
             rtcBuf,
             ClockRecovery::isConfigured() ? "true" : "false",
             static_cast<unsigned>(cfg.language),
             cfg.audioMuted ? "true" : "false",
             cfg.vibrationEnabled ? "true" : "false",
             cfg.fastCharge ? "true" : "false",
             cfg.imuFaceGlance ? "true" : "false",
             static_cast<unsigned>(cfg.dimTimeoutSec),
             static_cast<unsigned>(cfg.glanceBrightnessPct),
             static_cast<unsigned>(cfg.sleepTimeoutMin),
             static_cast<unsigned>(cfg.warn1Minutes),
             static_cast<unsigned>(cfg.warn2Minutes),
             nameEsc,
             handleEsc,
             urlEsc);
    s_server.send(200, "application/json", payload);
}

void handleRoot() {
    s_server.send_P(200, "text/html; charset=utf-8", kIndexHtml);
}

void handleSaveConfig() {
    Kairos::AppConfig next = ConfigStore::get();

    const long langVal = parseIntArg("language", static_cast<long>(next.language));
    if (langVal >= 0L && langVal <= 2L) {
        next.language = static_cast<Kairos::Language>(langVal);
    }

    next.audioMuted = parseBoolArg("audioMuted", next.audioMuted);
    next.vibrationEnabled = parseBoolArg("vibrationEnabled", next.vibrationEnabled);
    next.fastCharge = parseBoolArg("fastCharge", next.fastCharge);
    next.imuFaceGlance = parseBoolArg("imuFaceGlance", next.imuFaceGlance);

    const long dimVal = parseIntArg("dimTimeoutSec", next.dimTimeoutSec);
    next.dimTimeoutSec = static_cast<uint16_t>((dimVal < 0L) ? 0L : ((dimVal > 300L) ? 300L : dimVal));

    const long brightVal = parseIntArg("glanceBrightnessPct", next.glanceBrightnessPct);
    next.glanceBrightnessPct = static_cast<uint8_t>((brightVal < 5L) ? 5L : ((brightVal > 80L) ? 80L : brightVal));

    const long sleepVal = parseIntArg("sleepTimeoutMin", next.sleepTimeoutMin);
    next.sleepTimeoutMin = static_cast<uint16_t>((sleepVal < 1L) ? 1L : ((sleepVal > 120L) ? 120L : sleepVal));

    const long w1Val = parseIntArg("warn1Minutes", next.warn1Minutes);
    next.warn1Minutes = static_cast<uint8_t>((w1Val < 0L) ? 0L : ((w1Val > 120L) ? 120L : w1Val));

    const long w2Val = parseIntArg("warn2Minutes", next.warn2Minutes);
    next.warn2Minutes = static_cast<uint8_t>((w2Val < 0L) ? 0L : ((w2Val > 120L) ? 120L : w2Val));

    if (s_server.hasArg("aboutName")) {
        Kairos::copyAsciiTrimmed(s_server.arg("aboutName").c_str(), next.aboutName, sizeof(next.aboutName));
    }
    if (s_server.hasArg("aboutHandle")) {
        Kairos::copyAsciiTrimmed(s_server.arg("aboutHandle").c_str(), next.aboutHandle, sizeof(next.aboutHandle));
    }
    if (s_server.hasArg("aboutUrl")) {
        Kairos::copyAsciiTrimmed(s_server.arg("aboutUrl").c_str(), next.aboutUrl, sizeof(next.aboutUrl));
    }

    ConfigStore::update(next);
    sendStatusJson();
}

void handleSetTime() {
    const long year = parseIntArg("year", -1L);
    const long month = parseIntArg("month", -1L);
    const long day = parseIntArg("day", -1L);
    const long hour = parseIntArg("hour", -1L);
    const long minute = parseIntArg("minute", -1L);
    const long second = parseIntArg("second", -1L);

    if (year < 2000L || year > 2099L || month < 1L || month > 12L ||
        day < 1L || day > 31L || hour < 0L || hour > 23L ||
        minute < 0L || minute > 59L || second < 0L || second > 59L) {
        s_server.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_time\"}");
        return;
    }

    RtcRx8130::RtcDateTime dt = {};
    dt.year = static_cast<uint16_t>(year);
    dt.month = static_cast<uint8_t>(month);
    dt.day = static_cast<uint8_t>(day);
    dt.weekday = Kairos::weekdayFromDate(dt.year, dt.month, dt.day);
    dt.hour = static_cast<uint8_t>(hour);
    dt.minute = static_cast<uint8_t>(minute);
    dt.second = static_cast<uint8_t>(second);

    if (!RtcRx8130::setDateTime(dt)) {
        s_server.send(500, "application/json", "{\"ok\":false,\"error\":\"rtc_write_failed\"}");
        return;
    }
    s_server.send(200, "application/json", "{\"ok\":true}");
}

void handleSaveClockNetwork() {
    if (!ClockRecovery::saveNetwork(s_server.arg("ssid").c_str(),
                                    s_server.arg("password").c_str(),
                                    s_server.arg("timezone").c_str())) {
        s_server.send(400, "application/json", "{\"ok\":false}");
        return;
    }
    s_server.send(200, "application/json", "{\"ok\":true}");
}

void handleForgetClockNetwork() {
    if (!ClockRecovery::forgetNetwork()) {
        s_server.send(500, "application/json", "{\"ok\":false}");
        return;
    }
    s_server.send(200, "application/json", "{\"ok\":true}");
}

void handleReset() {
    if (!ClockRecovery::forgetNetwork()) {
        s_server.send(500, "application/json", "{\"ok\":false}");
        return;
    }
    ConfigStore::resetDefaults();
    sendStatusJson();
}

void handleReboot() {
    s_server.send(200, "application/json", "{\"ok\":true}");
    s_pendingReboot = true;
    s_rebootAtUs = esp_timer_get_time() + 300000LL;
}

void handleCaptiveRedirect() {
    s_server.sendHeader("Location", String("http://") + AP_IP_STR + "/", true);
    s_server.send(302, "text/plain", "");
}

void registerRoutes() {
    if (s_routesRegistered) {
        return;
    }
    s_routesRegistered = true;
    s_server.on("/", HTTP_GET, handleRoot);
    s_server.on("/api/status", HTTP_GET, sendStatusJson);
    s_server.on("/api/config", HTTP_POST, handleSaveConfig);
    s_server.on("/api/time", HTTP_POST, handleSetTime);
    s_server.on("/api/clock-network", HTTP_POST, handleSaveClockNetwork);
    s_server.on("/api/clock-network/forget", HTTP_POST, handleForgetClockNetwork);
    s_server.on("/api/reset", HTTP_POST, handleReset);
    s_server.on("/api/reboot", HTTP_POST, handleReboot);
    s_server.on("/generate_204", HTTP_GET, handleCaptiveRedirect);
    s_server.on("/hotspot-detect.html", HTTP_GET, handleCaptiveRedirect);
    s_server.on("/ncsi.txt", HTTP_GET, handleCaptiveRedirect);
    s_server.onNotFound(handleCaptiveRedirect);
}

} // namespace

namespace WebConfig {

bool start() {
    if (s_active) {
        return true;
    }
    ClockRecovery::stop();
    WiFi.mode(WIFI_AP);
    const IPAddress apIp(192, 168, 4, 1);
    const IPAddress netmask(255, 255, 255, 0);
    if (!WiFi.softAPConfig(apIp, apIp, netmask)) {
        WiFi.mode(WIFI_OFF);
        return false;
    }
    if (!WiFi.softAP(AP_SSID, AP_PASS)) {
        WiFi.mode(WIFI_OFF);
        return false;
    }

    registerRoutes();
    s_dns.start(DNS_PORT, "*", apIp);
    s_server.begin();
    s_active = true;
    PowerManager::setSleepInhibited(true);
    Serial.printf("[WIFI] Web Configurator ready: SSID=%s PASS=%s http://%s/\n",
                  AP_SSID, AP_PASS, AP_IP_STR);
    return true;
}

void stop() {
    if (!s_active) {
        return;
    }
    s_server.stop();
    s_dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    s_active = false;
    PowerManager::setSleepInhibited(false);
    Serial.println("[WIFI] Web Configurator stopped");
}

bool toggle() {
    if (s_active) {
        stop();
        return false;
    }
    return start();
}

bool isActive() {
    return s_active;
}

void update() {
    if (!s_active) {
        return;
    }
    s_dns.processNextRequest();
    s_server.handleClient();
    if (s_pendingReboot && esp_timer_get_time() >= s_rebootAtUs) {
        s_pendingReboot = false;
        ESP.restart();
    }
}

const char *ssid() {
    return AP_SSID;
}

const char *password() {
    return AP_PASS;
}

const char *ipAddress() {
    return AP_IP_STR;
}

} // namespace WebConfig

#else

namespace WebConfig {

bool start() { return false; }
void stop() {}
bool toggle() { return false; }
bool isActive() { return false; }
void update() {}
const char *ssid() { return "Kairos-Setup"; }
const char *password() { return "kairos1234"; }
const char *ipAddress() { return "192.168.4.1"; }

} // namespace WebConfig

#endif // ESP32
