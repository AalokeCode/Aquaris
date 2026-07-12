#pragma once

#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266WebServer.h>

#include "Models.h"
#include "EnvironmentSensor.h"
#include "SettingsStore.h"
#include "WateringController.h"

class WebApp {
 public:
  WebApp(AppSettings& settings, SettingsStore& store,
         WateringController& controller, EnvironmentSensor& environment);

  void begin(bool setupMode);
  void loop();

 private:
  AppSettings& settings_;
  SettingsStore& store_;
  WateringController& controller_;
  EnvironmentSensor& environment_;
  ESP8266WebServer server_{80};
  ESP8266HTTPUpdateServer updater_;
  bool setupMode_ = false;
  uint32_t restartAtMs_ = 0;

  bool authorize();
  bool authorizeMutation();
  void addCommonHeaders();
  void serveFile(const String& path, const String& contentType,
                 bool protectedRoute = true);
  void sendJson(int code, const String& body);
  void sendError(int code, const String& message);
  void handleStatus();
  void handleSettingsGet();
  void handleSettingsPut();
  void handleHistory();
  void handleAction(const String& action);
  void handleTimeSync();
  void handleWifiScan();
  void handleWifiSave();
  void handleFactoryReset();
  void handleRestart();
  void handleNotFound();
};
