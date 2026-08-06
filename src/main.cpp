#include <Arduino.h>
#include <DNSServer.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>

#include "Models.h"
#include "EnvironmentSensor.h"
#include "SettingsStore.h"
#include "WateringController.h"
#include "WebApp.h"

namespace {
constexpr uint8_t kSensorPowerPin = D2;  // GPIO4
constexpr uint8_t kPumpRelayPin = D1;    // GPIO5, active-low
constexpr uint8_t kTemperaturePin = D5;  // GPIO14, DS18B20 data
constexpr uint32_t kWifiTimeoutMs = 20000;

AppSettings settings;
SettingsStore settingsStore;
WateringController controller(settings, kSensorPowerPin, kPumpRelayPin);
EnvironmentSensor environment(kTemperaturePin);
WebApp webApp(settings, settingsStore, controller, environment);
DNSServer dnsServer;
bool setupMode = false;

String accessPointName() {
  char name[28];
  snprintf(name, sizeof(name), "Aquaris-%06X", ESP.getChipId());
  return String(name);
}

void startSetupAccessPoint() {
  setupMode = true;
  WiFi.mode(WIFI_AP_STA);
  const String name = accessPointName();
  WiFi.softAP(name.c_str());
  dnsServer.start(53, "*", WiFi.softAPIP());
  Serial.printf("[setup] Join '%s' and open http://192.168.4.1\n",
                name.c_str());
}

bool connectToWifi() {
  if (settings.wifiSsid.isEmpty()) return false;
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.hostname("aquaris");
  WiFi.begin(settings.wifiSsid.c_str(), settings.wifiPassword.c_str());
  Serial.printf("[wifi] Connecting to %s", settings.wifiSsid.c_str());
  const uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < kWifiTimeoutMs) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() != WL_CONNECTED) return false;
  Serial.printf("[wifi] Connected at http://%s\n",
                WiFi.localIP().toString().c_str());
  return true;
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n[boot] Aquaris standalone irrigation controller");

  // Set the relay output safe before mounting files or joining Wi-Fi.
  controller.begin();
  environment.begin();

  if (!settingsStore.begin()) {
    Serial.println("[fs] LittleFS mount failed; setup cannot persist");
  } else if (!settingsStore.load(settings)) {
    Serial.println("[config] No valid settings; entering setup mode");
  }

  if (!connectToWifi()) startSetupAccessPoint();

  if (WiFi.status() == WL_CONNECTED) {
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    if (MDNS.begin("aquaris")) {
      MDNS.addService("http", "tcp", 80);
      Serial.println("[mdns] http://aquaris.local");
    }
  }

  webApp.begin(setupMode);
}

void loop() {
  controller.loop();
  environment.loop();
  webApp.loop();
  if (setupMode) dnsServer.processNextRequest();
  if (WiFi.status() == WL_CONNECTED) MDNS.update();
  delay(1);
}
