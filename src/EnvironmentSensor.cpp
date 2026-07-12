#include "EnvironmentSensor.h"

#include <math.h>

EnvironmentSensor::EnvironmentSensor(uint8_t pin) : dht_(pin, DHT11) {}

void EnvironmentSensor::begin() {
  dht_.begin();
  lastAttemptMs_ = millis() - kReadIntervalMs + kInitialDelayMs;
}

void EnvironmentSensor::loop() {
  if (millis() - lastAttemptMs_ >= kReadIntervalMs) read();
}

void EnvironmentSensor::read() {
  lastAttemptMs_ = millis();
  const float humidity = dht_.readHumidity();
  const float temperature = dht_.readTemperature();

  if (isnan(humidity) || isnan(temperature) || humidity < 0.0F ||
      humidity > 100.0F || temperature < -20.0F || temperature > 80.0F) {
    fault_ = true;
    Serial.println("[climate] DHT11 read failed");
    return;
  }

  humidityPercent_ = humidity;
  temperatureC_ = temperature;
  lastValidMs_ = millis();
  valid_ = true;
  fault_ = false;
  Serial.printf("[climate] %.1f C, %.0f%% RH\n", temperatureC_,
                humidityPercent_);
}

uint32_t EnvironmentSensor::ageSeconds() const {
  return valid_ ? (millis() - lastValidMs_) / 1000UL : 0;
}
