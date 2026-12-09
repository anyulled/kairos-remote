#ifndef KAIROS_CLOCK_RECOVERY_H
#define KAIROS_CLOCK_RECOVERY_H

namespace ClockRecovery {

void begin();
void update();
void stop();
bool isConfigured();
bool saveNetwork(const char *ssid, const char *password, const char *timezone);
bool forgetNetwork();

} // namespace ClockRecovery

#endif
