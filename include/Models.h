#pragma once

#include <Arduino.h>

struct AppSettings {
  String wifiSsid;
  String wifiPassword;
  String adminPassword;
  String deviceName = "Aquaris";
  float moistureThreshold = 30.0F;
  uint16_t wateringDurationSec = 10;
  uint16_t schedule1Minute = 6 * 60;
  uint16_t schedule2Minute = 18 * 60;
  bool schedule1Enabled = true;
  bool schedule2Enabled = true;
  bool autoWatering = true;
  uint16_t dryAdc = 850;
  uint16_t wetAdc = 350;
  int16_t timezoneOffsetMinutes = 330;
  uint16_t sensorIntervalMinutes = 30;
  uint16_t soakMinutes = 10;
  uint8_t maxCycles = 3;
};

enum class WateringState : uint8_t {
  Idle,
  SensorWarmup,
  Watering,
  SoakWait,
  Fault
};

enum class SensorPurpose : uint8_t {
  Periodic,
  Scheduled,
  PostSoak,
  UserRequested
};

struct MoistureSample {
  uint32_t timestamp;
  uint32_t uptimeSec;
  uint16_t raw;
  float percent;
};

struct ActivityEvent {
  uint32_t timestamp;
  uint32_t uptimeSec;
  String type;
  String message;
};
