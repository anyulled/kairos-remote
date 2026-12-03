#ifndef KAIROS_CONFIG_STORE_H
#define KAIROS_CONFIG_STORE_H

#include "config/app_config.h"

namespace ConfigStore {

using ChangeCallback = void (*)(const Kairos::AppConfig &cfg);

void begin();
const Kairos::AppConfig &get();
void update(const Kairos::AppConfig &nextCfg);
void resetDefaults();
void setOnChangeCallback(ChangeCallback cb);

} // namespace ConfigStore

#endif // KAIROS_CONFIG_STORE_H
