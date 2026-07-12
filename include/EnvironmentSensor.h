#pragma once

#include <Arduino.h>
#include <DHT.h>

class EnvironmentSensor {
 public:
  explicit EnvironmentSensor(uint8_t pin);

  void begin();
  void loop();

  bool valid() const { return valid_; }
  bool fault() const { return fault_; }
  float temperatureC() const { return temperatureC_; }
  float humidityPercent() const { return humidityPercent_; }
  uint32_t ageSeconds() const;

 private:
  static constexpr uint32_t kReadIntervalMs = 10000UL;
  static constexpr uint32_t kInitialDelayMs = 2200UL;

  DHT dht_;
  uint32_t lastAttemptMs_ = 0;
  uint32_t lastValidMs_ = 0;
  float temperatureC_ = 0.0F;
  float humidityPercent_ = 0.0F;
  bool valid_ = false;
  bool fault_ = false;

  void read();
};
