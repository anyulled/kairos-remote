#ifndef KAIROS_WEB_CONFIG_H
#define KAIROS_WEB_CONFIG_H

/**
 * On-demand Wi-Fi SoftAP + HTTP captive portal configurator for phone setup.
 * Exposes all persistent Kairos settings and one-tap RTC clock sync.
 */
namespace WebConfig {

bool start();
void stop();
bool toggle();
bool isActive();
void update();

const char *ssid();
const char *password();
const char *ipAddress();

} // namespace WebConfig

#endif // KAIROS_WEB_CONFIG_H
