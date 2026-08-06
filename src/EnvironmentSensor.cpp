#include "EnvironmentSensor.h"

#include <math.h>

EnvironmentSensor::EnvironmentSensor(uint8_t pin)
    : oneWire_(pin), sensors_(&oneWire_) {}

void EnvironmentSensor::begin() {
  sensors_.begin();
  sensors_.setResolution(12);
  sensors_.setWaitForConversion(false);
  lastAttemptMs_ = millis() - kReadIntervalMs + kInitialDelayMs;
}

void EnvironmentSensor::loop() {
  const uint32_t now = millis();
  if (conversionPending_ &&
      (sensors_.isConversionComplete() ||
       now - conversionStartedMs_ >= kConversionTimeMs)) {
    finishConversion();
  } else if (!conversionPending_ &&
             now - lastAttemptMs_ >= kReadIntervalMs) {
    startConversion();
  }
}

void EnvironmentSensor::startConversion() {
  lastAttemptMs_ = millis();
  sensors_.requestTemperatures();
  conversionStartedMs_ = millis();
  conversionPending_ = true;
}

void EnvironmentSensor::finishConversion() {
  conversionPending_ = false;
  const float temperature = sensors_.getTempCByIndex(0);

  if (isnan(temperature) || temperature == DEVICE_DISCONNECTED_C ||
      temperature < -55.0F || temperature > 125.0F) {
    fault_ = true;
    Serial.println("[temperature] DS18B20 read failed");
    return;
  }

  temperatureC_ = temperature;
  lastValidMs_ = millis();
  valid_ = true;
  fault_ = false;
  Serial.printf("[temperature] %.2f C\n", temperatureC_);
}

uint32_t EnvironmentSensor::ageSeconds() const {
  return valid_ ? (millis() - lastValidMs_) / 1000UL : 0;
}
