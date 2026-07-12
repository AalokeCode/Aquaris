#include "WateringController.h"

#include <time.h>

namespace {
constexpr uint32_t kSensorWarmupMs = 200;
constexpr uint32_t kPumpSafetyMs = 60000;
constexpr uint32_t kValidEpoch = 1704067200UL;  // 2024-01-01
}  // namespace

WateringController::WateringController(AppSettings& settings,
                                       uint8_t sensorPowerPin,
                                       uint8_t pumpRelayPin)
    : settings_(settings),
      sensorPowerPin_(sensorPowerPin),
      pumpRelayPin_(pumpRelayPin) {}

void WateringController::begin() {
  pinMode(sensorPowerPin_, OUTPUT);
  pinMode(pumpRelayPin_, OUTPUT);
  digitalWrite(sensorPowerPin_, LOW);
  digitalWrite(pumpRelayPin_, HIGH);  // Active-low relay: boot safely off.
  stateStartedMs_ = millis();
  lastPeriodicReadMs_ = millis() -
                        static_cast<uint32_t>(settings_.sensorIntervalMinutes) *
                            60000UL;
  addEvent("boot", "Controller started; pump output verified off");
}

void WateringController::loop() {
  const uint32_t now = millis();

  switch (state_) {
    case WateringState::SensorWarmup:
      if (now - stateStartedMs_ >= kSensorWarmupMs) completeSensorRead();
      break;
    case WateringState::Watering:
      if (now - stateStartedMs_ >=
          static_cast<uint32_t>(settings_.wateringDurationSec) * 1000UL) {
        stopPump();
        cycle_++;
        if (!scheduledSequence_) {
          setState(WateringState::Idle);
          addEvent("watering_complete", "Manual watering completed");
        } else if (cycle_ >= settings_.maxCycles) {
          scheduledSequence_ = false;
          setState(WateringState::Idle);
          addEvent("max_cycles", "Stopped after the maximum watering cycles");
        } else {
          setState(WateringState::SoakWait);
          addEvent("soaking", "Waiting for water to settle before rechecking");
        }
      }
      break;
    case WateringState::SoakWait:
      if (now - stateStartedMs_ >=
          static_cast<uint32_t>(settings_.soakMinutes) * 60000UL) {
        startSensorRead(SensorPurpose::PostSoak);
      }
      break;
    case WateringState::Fault:
      // A user-requested sensor read is the explicit path out of a fault state.
      break;
    case WateringState::Idle:
      if (now - lastPeriodicReadMs_ >=
          static_cast<uint32_t>(settings_.sensorIntervalMinutes) * 60000UL) {
        startSensorRead(SensorPurpose::Periodic);
      }
      break;
  }

  // Evaluate the intended dose first so a valid 60-second dose completes
  // normally. This guard still catches a corrupted state or oversized dose.
  if (pumpRunning_ && now - pumpStartedMs_ >= kPumpSafetyMs) {
    stopPump();
    scheduledSequence_ = false;
    setState(WateringState::Fault);
    addEvent("safety", "Pump stopped at the 60 second safety limit");
    return;
  }

  if (now - lastSchedulerCheckMs_ >= 1000UL) {
    lastSchedulerCheckMs_ = now;
    checkSchedules();
  }
}

bool WateringController::waterNow() {
  if (state_ != WateringState::Idle || pumpRunning_) return false;
  scheduledSequence_ = false;
  cycle_ = 0;
  addEvent("manual", "Manual watering requested");
  startPump();
  return true;
}

bool WateringController::stop() {
  if (state_ == WateringState::Idle) return false;
  if (pumpRunning_) stopPump();
  digitalWrite(sensorPowerPin_, LOW);
  scheduledSequence_ = false;
  setState(WateringState::Idle);
  addEvent("stopped", "Watering sequence stopped by user");
  return true;
}

bool WateringController::readNow() {
  if (state_ != WateringState::Idle && state_ != WateringState::Fault)
    return false;
  startSensorRead(SensorPurpose::UserRequested);
  return true;
}

void WateringController::settingsChanged() {
  if (settings_.wateringDurationSec > 60) settings_.wateringDurationSec = 60;
}

void WateringController::setState(WateringState next) {
  state_ = next;
  stateStartedMs_ = millis();
}

void WateringController::startSensorRead(SensorPurpose purpose) {
  sensorPurpose_ = purpose;
  digitalWrite(sensorPowerPin_, HIGH);
  setState(WateringState::SensorWarmup);
}

void WateringController::completeSensorRead() {
  moistureRaw_ = analogRead(A0);
  digitalWrite(sensorPowerPin_, LOW);
  faultOpen_ = moistureRaw_ > 980;
  faultShort_ = moistureRaw_ < 20;

  if (!sensorFault() && settings_.dryAdc != settings_.wetAdc) {
    const float value =
        (static_cast<float>(settings_.dryAdc) - moistureRaw_) /
        (static_cast<float>(settings_.dryAdc) - settings_.wetAdc) * 100.0F;
    moisturePercent_ = constrain(value, 0.0F, 100.0F);
  }

  lastPeriodicReadMs_ = millis();
  lastReadEpoch_ = nowEpoch();
  addSample();
  handleSensorResult();
}

void WateringController::handleSensorResult() {
  if (sensorFault()) {
    scheduledSequence_ = false;
    setState(WateringState::Fault);
    addEvent("sensor_fault",
             faultOpen_ ? "Sensor appears disconnected (open circuit)"
                        : "Sensor input appears shorted");
    return;
  }

  if (sensorPurpose_ == SensorPurpose::Scheduled ||
      sensorPurpose_ == SensorPurpose::PostSoak) {
    if (moisturePercent_ >= settings_.moistureThreshold) {
      scheduledSequence_ = false;
      setState(WateringState::Idle);
      addEvent(sensorPurpose_ == SensorPurpose::Scheduled ? "skipped"
                                                         : "watering_complete",
               "Soil is above the configured moisture threshold");
    } else if (cycle_ >= settings_.maxCycles) {
      scheduledSequence_ = false;
      setState(WateringState::Idle);
      addEvent("max_cycles", "Soil remains dry; check tank and calibration");
    } else {
      startPump();
    }
    return;
  }

  setState(WateringState::Idle);
  addEvent("reading", "Soil moisture reading updated");
}

void WateringController::startPump() {
  digitalWrite(pumpRelayPin_, LOW);
  pumpRunning_ = true;
  pumpStartedMs_ = millis();
  setState(WateringState::Watering);
  addEvent("watering_started", "Pump started");
}

void WateringController::stopPump() {
  digitalWrite(pumpRelayPin_, HIGH);
  pumpRunning_ = false;
  lastWateredEpoch_ = nowEpoch();
}

void WateringController::checkSchedules() {
  if (!settings_.autoWatering || state_ != WateringState::Idle) return;
  const uint32_t epoch = nowEpoch();
  if (epoch < kValidEpoch) return;

  const uint32_t localEpoch =
      epoch + static_cast<int32_t>(settings_.timezoneOffsetMinutes) * 60L;
  const uint32_t minuteKey = localEpoch / 60UL;
  if (minuteKey == lastScheduleKey_) return;
  lastScheduleKey_ = minuteKey;
  const uint16_t minuteOfDay = minuteKey % 1440UL;
  const bool match =
      (settings_.schedule1Enabled &&
       minuteOfDay == settings_.schedule1Minute) ||
      (settings_.schedule2Enabled &&
       minuteOfDay == settings_.schedule2Minute);
  if (!match) return;

  scheduledSequence_ = true;
  cycle_ = 0;
  addEvent("schedule", "Automatic schedule started a moisture check");
  startSensorRead(SensorPurpose::Scheduled);
}

void WateringController::addSample() {
  samples_[sampleHead_] = {nowEpoch(), millis() / 1000UL, moistureRaw_,
                           moisturePercent_};
  sampleHead_ = (sampleHead_ + 1) % kSampleCapacity;
  if (sampleCount_ < kSampleCapacity) sampleCount_++;
}

void WateringController::addEvent(const String& type, const String& message) {
  events_[eventHead_] = {nowEpoch(), millis() / 1000UL, type, message};
  eventHead_ = (eventHead_ + 1) % kEventCapacity;
  if (eventCount_ < kEventCapacity) eventCount_++;
  Serial.printf("[%s] %s\n", type.c_str(), message.c_str());
}

uint32_t WateringController::nowEpoch() const {
  const time_t current = time(nullptr);
  return current > static_cast<time_t>(kValidEpoch)
             ? static_cast<uint32_t>(current)
             : 0;
}

const MoistureSample& WateringController::sampleAt(
    uint8_t chronologicalIndex) const {
  const uint8_t oldest = (sampleHead_ + kSampleCapacity - sampleCount_) %
                         kSampleCapacity;
  return samples_[(oldest + chronologicalIndex) % kSampleCapacity];
}

const ActivityEvent& WateringController::eventAt(
    uint8_t chronologicalIndex) const {
  const uint8_t oldest =
      (eventHead_ + kEventCapacity - eventCount_) % kEventCapacity;
  return events_[(oldest + chronologicalIndex) % kEventCapacity];
}

const char* WateringController::stateName() const {
  switch (state_) {
    case WateringState::Idle:
      return "idle";
    case WateringState::SensorWarmup:
      return "reading";
    case WateringState::Watering:
      return "watering";
    case WateringState::SoakWait:
      return "soaking";
    case WateringState::Fault:
      return "fault";
  }
  return "unknown";
}
