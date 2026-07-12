#pragma once

#include <Arduino.h>
#include <LittleFS.h>

#include "Models.h"

class SettingsStore {
 public:
  bool begin();
  bool load(AppSettings& settings);
  bool save(const AppSettings& settings);
  bool reset();

 private:
  static constexpr const char* kConfigPath = "/config.json";
};
