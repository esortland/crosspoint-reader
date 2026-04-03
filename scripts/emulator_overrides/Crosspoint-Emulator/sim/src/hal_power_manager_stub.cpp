#include "HalPowerManager.h"

HalPowerManager powerManager;

void HalPowerManager::startDeepSleep(HalGPIO& gpio) const {
  (void)gpio;
}

uint16_t HalPowerManager::getBatteryPercentage() const {
  static const BatteryMonitor battery(BAT_GPIO0);
  return battery.readPercentage();
}
