#pragma once

#include <Arduino.h>

#include "Models.h"

class WateringController {
 public:
  WateringController(AppSettings& settings, uint8_t sensorPowerPin,
                     uint8_t pumpRelayPin);

  void begin();
  void loop();
  bool waterNow();
  bool stop();
  bool readNow();
  void settingsChanged();

  WateringState state() const { return state_; }
  bool pumpRunning() const { return pumpRunning_; }
  bool sensorFault() const { return faultOpen_ || faultShort_; }
  bool faultOpen() const { return faultOpen_; }
  bool faultShort() const { return faultShort_; }
  float moisturePercent() const { return moisturePercent_; }
  uint16_t moistureRaw() const { return moistureRaw_; }
  uint8_t cycle() const { return cycle_; }
  uint32_t lastReadEpoch() const { return lastReadEpoch_; }
  uint32_t lastWateredEpoch() const { return lastWateredEpoch_; }
  uint32_t stateElapsedMs() const { return millis() - stateStartedMs_; }
  const char* stateName() const;

  static constexpr uint8_t kSampleCapacity = 48;
  static constexpr uint8_t kEventCapacity = 24;
  uint8_t sampleCount() const { return sampleCount_; }
  uint8_t eventCount() const { return eventCount_; }
  const MoistureSample& sampleAt(uint8_t chronologicalIndex) const;
  const ActivityEvent& eventAt(uint8_t chronologicalIndex) const;

 private:
  AppSettings& settings_;
  const uint8_t sensorPowerPin_;
  const uint8_t pumpRelayPin_;
  WateringState state_ = WateringState::Idle;
  SensorPurpose sensorPurpose_ = SensorPurpose::Periodic;
  uint32_t stateStartedMs_ = 0;
  uint32_t pumpStartedMs_ = 0;
  uint32_t lastPeriodicReadMs_ = 0;
  uint32_t lastSchedulerCheckMs_ = 0;
  uint32_t lastScheduleKey_ = 0;
  uint32_t lastReadEpoch_ = 0;
  uint32_t lastWateredEpoch_ = 0;
  uint16_t moistureRaw_ = 0;
  float moisturePercent_ = 0;
  bool pumpRunning_ = false;
  bool faultOpen_ = false;
  bool faultShort_ = false;
  bool scheduledSequence_ = false;
  uint8_t cycle_ = 0;

  MoistureSample samples_[kSampleCapacity]{};
  ActivityEvent events_[kEventCapacity]{};
  uint8_t sampleHead_ = 0;
  uint8_t sampleCount_ = 0;
  uint8_t eventHead_ = 0;
  uint8_t eventCount_ = 0;

  void setState(WateringState next);
  void startSensorRead(SensorPurpose purpose);
  void completeSensorRead();
  void startPump();
  void stopPump();
  void handleSensorResult();
  void checkSchedules();
  void addSample();
  void addEvent(const String& type, const String& message);
  uint32_t nowEpoch() const;
};
