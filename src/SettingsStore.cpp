#include "SettingsStore.h"

#include <ArduinoJson.h>

bool SettingsStore::begin() { return LittleFS.begin(); }

bool SettingsStore::load(AppSettings& s) {
  if (!LittleFS.exists(kConfigPath)) return false;
  File file = LittleFS.open(kConfigPath, "r");
  if (!file) return false;

  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, file);
  file.close();
  if (error || doc["version"].as<int>() != 1) return false;

  s.wifiSsid = doc["wifi"]["ssid"] | "";
  s.wifiPassword = doc["wifi"]["password"] | "";
  s.adminPassword = doc["adminPassword"] | "";
  s.deviceName = doc["deviceName"] | "Aquaris";
  s.moistureThreshold = doc["watering"]["threshold"] | 30.0F;
  s.wateringDurationSec = doc["watering"]["durationSec"] | 10;
  s.autoWatering = doc["watering"]["auto"] | true;
  s.soakMinutes = doc["watering"]["soakMinutes"] | 10;
  s.maxCycles = doc["watering"]["maxCycles"] | 3;
  s.schedule1Minute = doc["schedules"][0]["minute"] | 360;
  s.schedule1Enabled = doc["schedules"][0]["enabled"] | true;
  s.schedule2Minute = doc["schedules"][1]["minute"] | 1080;
  s.schedule2Enabled = doc["schedules"][1]["enabled"] | true;
  s.dryAdc = doc["calibration"]["dry"] | 850;
  s.wetAdc = doc["calibration"]["wet"] | 350;
  s.timezoneOffsetMinutes = doc["timezoneOffsetMinutes"] | 330;
  s.sensorIntervalMinutes = doc["sensorIntervalMinutes"] | 30;
  return true;
}

bool SettingsStore::save(const AppSettings& s) {
  JsonDocument doc;
  doc["version"] = 1;
  doc["wifi"]["ssid"] = s.wifiSsid;
  doc["wifi"]["password"] = s.wifiPassword;
  doc["adminPassword"] = s.adminPassword;
  doc["deviceName"] = s.deviceName;
  doc["watering"]["threshold"] = s.moistureThreshold;
  doc["watering"]["durationSec"] = s.wateringDurationSec;
  doc["watering"]["auto"] = s.autoWatering;
  doc["watering"]["soakMinutes"] = s.soakMinutes;
  doc["watering"]["maxCycles"] = s.maxCycles;
  doc["schedules"][0]["minute"] = s.schedule1Minute;
  doc["schedules"][0]["enabled"] = s.schedule1Enabled;
  doc["schedules"][1]["minute"] = s.schedule2Minute;
  doc["schedules"][1]["enabled"] = s.schedule2Enabled;
  doc["calibration"]["dry"] = s.dryAdc;
  doc["calibration"]["wet"] = s.wetAdc;
  doc["timezoneOffsetMinutes"] = s.timezoneOffsetMinutes;
  doc["sensorIntervalMinutes"] = s.sensorIntervalMinutes;

  File file = LittleFS.open(kConfigPath, "w");
  if (!file) return false;
  const bool ok = serializeJson(doc, file) > 0;
  file.close();
  return ok;
}

bool SettingsStore::reset() {
  return !LittleFS.exists(kConfigPath) || LittleFS.remove(kConfigPath);
}
