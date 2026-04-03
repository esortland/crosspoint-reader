#pragma once

#include "Arduino.h"
#include "BatteryMonitor.h"

#include "HalGPIO.h"

class HalPowerManager;
extern HalPowerManager powerManager;

class HalPowerManager {
 public:
  static constexpr int LOW_POWER_FREQ = 10;
  static constexpr unsigned long IDLE_POWER_SAVING_MS = 3000;

  void begin() {}
  void setPowerSaving(bool enabled) { (void)enabled; }
  void startDeepSleep(HalGPIO& gpio) const;
  uint16_t getBatteryPercentage() const;

  class Lock {
   public:
    explicit Lock() {}
    ~Lock() = default;
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
    Lock(Lock&&) = delete;
    Lock& operator=(Lock&&) = delete;
  };
};
