#include "WebApp.h"

#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <sys/time.h>

namespace {
constexpr const char* kAdminUser = "admin";
constexpr const char* kCsrfHeader = "X-Aquaris";

String contentTypeFor(const String& path) {
  if (path.endsWith(".css")) return "text/css; charset=utf-8";
  if (path.endsWith(".js")) return "application/javascript; charset=utf-8";
  if (path.endsWith(".svg")) return "image/svg+xml";
  return "text/html; charset=utf-8";
}

String jsonString(const JsonDocument& doc) {
  String body;
  serializeJson(doc, body);
  return body;
}
}  // namespace

WebApp::WebApp(AppSettings& settings, SettingsStore& store,
               WateringController& controller,
               EnvironmentSensor& environment)
    : settings_(settings),
      store_(store),
      controller_(controller),
      environment_(environment) {}

void WebApp::begin(bool setupMode) {
  setupMode_ = setupMode;
  server_.collectHeaders(kCsrfHeader);

  server_.on("/", HTTP_GET, [this]() {
    serveFile(setupMode_ ? "/setup.html" : "/index.html",
              "text/html; charset=utf-8", !setupMode_);
  });
  server_.on("/setup", HTTP_GET, [this]() {
    serveFile("/setup.html", "text/html; charset=utf-8", false);
  });
  server_.on("/app.css", HTTP_GET, [this]() {
    serveFile("/app.css", "text/css; charset=utf-8", !setupMode_);
  });
  server_.on("/app.js", HTTP_GET, [this]() {
    serveFile("/app.js", "application/javascript; charset=utf-8", true);
  });
  server_.on("/setup.js", HTTP_GET, [this]() {
    serveFile("/setup.js", "application/javascript; charset=utf-8", false);
  });
  server_.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
  server_.on("/api/settings", HTTP_GET, [this]() { handleSettingsGet(); });
  server_.on("/api/settings", HTTP_PUT, [this]() { handleSettingsPut(); });
  server_.on("/api/history", HTTP_GET, [this]() { handleHistory(); });
  server_.on("/api/actions/water", HTTP_POST,
             [this]() { handleAction("water"); });
  server_.on("/api/actions/stop", HTTP_POST,
             [this]() { handleAction("stop"); });
  server_.on("/api/actions/read", HTTP_POST,
             [this]() { handleAction("read"); });
  server_.on("/api/time", HTTP_POST, [this]() { handleTimeSync(); });
  server_.on("/api/wifi/scan", HTTP_GET, [this]() { handleWifiScan(); });
  server_.on("/api/wifi", HTTP_POST, [this]() { handleWifiSave(); });
  server_.on("/api/factory-reset", HTTP_POST,
             [this]() { handleFactoryReset(); });
  server_.on("/api/restart", HTTP_POST, [this]() { handleRestart(); });
  server_.onNotFound([this]() { handleNotFound(); });

  if (!setupMode_ && !settings_.adminPassword.isEmpty()) {
    updater_.setup(&server_, "/update", kAdminUser,
                   settings_.adminPassword.c_str());
  }
  server_.begin();
}

void WebApp::loop() {
  server_.handleClient();
  if (restartAtMs_ != 0 &&
      static_cast<int32_t>(millis() - restartAtMs_) >= 0) {
    ESP.restart();
  }
}

bool WebApp::authorize() {
  if (setupMode_) {
    sendError(503, "Finish Wi-Fi setup before using device controls");
    return false;
  }
  if (!settings_.adminPassword.isEmpty() &&
      server_.authenticate(kAdminUser, settings_.adminPassword.c_str())) {
    return true;
  }
  server_.requestAuthentication(BASIC_AUTH, settings_.deviceName.c_str(),
                                "Sign in to manage watering");
  return false;
}

bool WebApp::authorizeMutation() {
  if (!authorize()) return false;
  if (server_.header(kCsrfHeader) != "1") {
    sendError(403, "Missing same-origin request header");
    return false;
  }
  return true;
}

void WebApp::addCommonHeaders() {
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("X-Frame-Options", "DENY");
  server_.sendHeader("Referrer-Policy", "no-referrer");
  server_.sendHeader(
      "Content-Security-Policy",
      "default-src 'self'; style-src 'self'; script-src 'self'; "
      "img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'");
}

void WebApp::serveFile(const String& path, const String& contentType,
                       bool protectedRoute) {
  if (protectedRoute && !authorize()) return;
  if (!LittleFS.exists(path)) {
    sendError(500, "Web asset missing; upload the LittleFS image");
    return;
  }
  File file = LittleFS.open(path, "r");
  addCommonHeaders();
  server_.sendHeader("Cache-Control",
                     path.endsWith(".html") ? "no-store" : "public, max-age=3600");
  server_.streamFile(file, contentType);
  file.close();
}

void WebApp::sendJson(int code, const String& body) {
  addCommonHeaders();
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(code, "application/json; charset=utf-8", body);
}

void WebApp::sendError(int code, const String& message) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = message;
  sendJson(code, jsonString(doc));
}

void WebApp::handleStatus() {
  if (!authorize()) return;
  JsonDocument doc;
  doc["deviceName"] = settings_.deviceName;
  doc["state"] = controller_.stateName();
  doc["pumpRunning"] = controller_.pumpRunning();
  doc["moisture"]["percent"] = controller_.moisturePercent();
  doc["moisture"]["raw"] = controller_.moistureRaw();
  doc["moisture"]["threshold"] = settings_.moistureThreshold;
  doc["sensor"]["fault"] = controller_.sensorFault();
  doc["sensor"]["faultType"] =
      controller_.faultOpen() ? "open"
                              : controller_.faultShort() ? "short" : "none";
  doc["cycle"] = controller_.cycle();
  doc["maxCycles"] = settings_.maxCycles;
  doc["lastRead"] = controller_.lastReadEpoch();
  doc["lastWatered"] = controller_.lastWateredEpoch();
  doc["autoWatering"] = settings_.autoWatering;
  doc["climate"]["valid"] = environment_.valid();
  doc["climate"]["fault"] = environment_.fault();
  doc["climate"]["temperatureC"] = environment_.temperatureC();
  doc["climate"]["humidityPercent"] = environment_.humidityPercent();
  doc["climate"]["ageSec"] = environment_.ageSeconds();
  doc["timeSynced"] = time(nullptr) > 1704067200;
  doc["uptimeSec"] = millis() / 1000UL;
  doc["wifi"]["connected"] = WiFi.status() == WL_CONNECTED;
  doc["wifi"]["rssi"] = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
  doc["wifi"]["ip"] = WiFi.localIP().toString();
  doc["wifi"]["ssid"] = WiFi.SSID();
  doc["system"]["freeHeap"] = ESP.getFreeHeap();
  doc["system"]["chipId"] = String(ESP.getChipId(), HEX);
  doc["system"]["flashSize"] = ESP.getFlashChipRealSize();
  doc["system"]["firmware"] = "1.0.0";
  sendJson(200, jsonString(doc));
}

void WebApp::handleSettingsGet() {
  if (!authorize()) return;
  JsonDocument doc;
  doc["deviceName"] = settings_.deviceName;
  doc["threshold"] = settings_.moistureThreshold;
  doc["durationSec"] = settings_.wateringDurationSec;
  doc["autoWatering"] = settings_.autoWatering;
  doc["schedule1Minute"] = settings_.schedule1Minute;
  doc["schedule1Enabled"] = settings_.schedule1Enabled;
  doc["schedule2Minute"] = settings_.schedule2Minute;
  doc["schedule2Enabled"] = settings_.schedule2Enabled;
  doc["dryAdc"] = settings_.dryAdc;
  doc["wetAdc"] = settings_.wetAdc;
  doc["timezoneOffsetMinutes"] = settings_.timezoneOffsetMinutes;
  doc["sensorIntervalMinutes"] = settings_.sensorIntervalMinutes;
  doc["soakMinutes"] = settings_.soakMinutes;
  doc["maxCycles"] = settings_.maxCycles;
  sendJson(200, jsonString(doc));
}

void WebApp::handleSettingsPut() {
  if (!authorizeMutation()) return;
  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, server_.arg("plain"));
  if (error) {
    sendError(400, "Invalid JSON body");
    return;
  }

  const float threshold = doc["threshold"] | settings_.moistureThreshold;
  const int duration = doc["durationSec"] | settings_.wateringDurationSec;
  const int schedule1 = doc["schedule1Minute"] | settings_.schedule1Minute;
  const int schedule2 = doc["schedule2Minute"] | settings_.schedule2Minute;
  const int dry = doc["dryAdc"] | settings_.dryAdc;
  const int wet = doc["wetAdc"] | settings_.wetAdc;
  const int interval =
      doc["sensorIntervalMinutes"] | settings_.sensorIntervalMinutes;
  const int soak = doc["soakMinutes"] | settings_.soakMinutes;
  const int maxCycles = doc["maxCycles"] | settings_.maxCycles;
  const int timezone =
      doc["timezoneOffsetMinutes"] | settings_.timezoneOffsetMinutes;

  if (threshold < 5 || threshold > 95 || duration < 1 || duration > 60 ||
      schedule1 < 0 || schedule1 > 1439 || schedule2 < 0 ||
      schedule2 > 1439 || dry < 1 || dry > 1023 || wet < 1 || wet > 1023 ||
      dry - wet < 50 || interval < 5 || interval > 1440 || soak < 1 ||
      soak > 60 || maxCycles < 1 || maxCycles > 3 || timezone < -720 ||
      timezone > 840) {
    sendError(422, "One or more settings are outside their safe range");
    return;
  }

  settings_.deviceName = String(doc["deviceName"] | settings_.deviceName.c_str());
  settings_.deviceName.trim();
  if (settings_.deviceName.length() < 2 || settings_.deviceName.length() > 24) {
    sendError(422, "Device name must be 2 to 24 characters");
    return;
  }
  settings_.moistureThreshold = threshold;
  settings_.wateringDurationSec = duration;
  settings_.autoWatering = doc["autoWatering"] | settings_.autoWatering;
  settings_.schedule1Minute = schedule1;
  settings_.schedule1Enabled =
      doc["schedule1Enabled"] | settings_.schedule1Enabled;
  settings_.schedule2Minute = schedule2;
  settings_.schedule2Enabled =
      doc["schedule2Enabled"] | settings_.schedule2Enabled;
  settings_.dryAdc = dry;
  settings_.wetAdc = wet;
  settings_.timezoneOffsetMinutes = timezone;
  settings_.sensorIntervalMinutes = interval;
  settings_.soakMinutes = soak;
  settings_.maxCycles = maxCycles;
  controller_.settingsChanged();

  if (!store_.save(settings_)) {
    sendError(500, "Could not save settings to flash");
    return;
  }
  JsonDocument response;
  response["ok"] = true;
  sendJson(200, jsonString(response));
}

void WebApp::handleHistory() {
  if (!authorize()) return;
  addCommonHeaders();
  server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server_.send(200, "application/json; charset=utf-8", "");
  server_.sendContent("{\"samples\":[");
  for (uint8_t i = 0; i < controller_.sampleCount(); i++) {
    const MoistureSample& sample = controller_.sampleAt(i);
    char row[112];
    snprintf(row, sizeof(row),
             "%s{\"timestamp\":%lu,\"uptimeSec\":%lu,\"raw\":%u,"
             "\"percent\":%.1f}",
             i == 0 ? "" : ",", static_cast<unsigned long>(sample.timestamp),
             static_cast<unsigned long>(sample.uptimeSec), sample.raw,
             sample.percent);
    server_.sendContent(row);
  }
  server_.sendContent("],\"events\":[");
  for (uint8_t i = 0; i < controller_.eventCount(); i++) {
    const ActivityEvent& event = controller_.eventAt(i);
    JsonDocument doc;
    doc["timestamp"] = event.timestamp;
    doc["uptimeSec"] = event.uptimeSec;
    doc["type"] = event.type;
    doc["message"] = event.message;
    String row = i == 0 ? "" : ",";
    serializeJson(doc, row);
    server_.sendContent(row);
  }
  server_.sendContent("]}");
  server_.sendContent("");
}

void WebApp::handleAction(const String& action) {
  if (!authorizeMutation()) return;
  bool accepted = false;
  if (action == "water") accepted = controller_.waterNow();
  if (action == "stop") accepted = controller_.stop();
  if (action == "read") accepted = controller_.readNow();
  if (!accepted) {
    sendError(409, "Device is busy or already in the requested state");
    return;
  }
  JsonDocument doc;
  doc["ok"] = true;
  doc["state"] = controller_.stateName();
  sendJson(202, jsonString(doc));
}

void WebApp::handleTimeSync() {
  if (!authorizeMutation()) return;
  JsonDocument doc;
  if (deserializeJson(doc, server_.arg("plain"))) {
    sendError(400, "Invalid JSON body");
    return;
  }
  const uint32_t epoch = doc["epoch"] | 0;
  if (epoch < 1704067200UL) {
    sendError(422, "Browser time is not valid");
    return;
  }
  timeval tv{static_cast<time_t>(epoch), 0};
  settimeofday(&tv, nullptr);
  JsonDocument response;
  response["ok"] = true;
  sendJson(200, jsonString(response));
}

void WebApp::handleWifiScan() {
  if (!setupMode_ && !authorize()) return;
  const int count = WiFi.scanNetworks();
  JsonDocument doc;
  JsonArray networks = doc["networks"].to<JsonArray>();
  for (int i = 0; i < count && i < 12; i++) {
    JsonObject network = networks.add<JsonObject>();
    network["ssid"] = WiFi.SSID(i);
    network["rssi"] = WiFi.RSSI(i);
    network["secure"] = WiFi.encryptionType(i) != ENC_TYPE_NONE;
  }
  WiFi.scanDelete();
  sendJson(200, jsonString(doc));
}

void WebApp::handleWifiSave() {
  if (!setupMode_ && !authorizeMutation()) return;
  if (setupMode_ && server_.header(kCsrfHeader) != "1") {
    sendError(403, "Missing setup request header");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server_.arg("plain"))) {
    sendError(400, "Invalid JSON body");
    return;
  }
  String ssid = doc["ssid"] | "";
  String password = doc["password"] | "";
  String adminPassword = doc["adminPassword"] | "";
  ssid.trim();
  if (ssid.isEmpty() || ssid.length() > 32 || password.length() > 63 ||
      adminPassword.length() < 8 || adminPassword.length() > 63) {
    sendError(422,
              "Enter a Wi-Fi name and an admin password of 8 to 63 characters");
    return;
  }
  settings_.wifiSsid = ssid;
  settings_.wifiPassword = password;
  settings_.adminPassword = adminPassword;
  settings_.timezoneOffsetMinutes =
      doc["timezoneOffsetMinutes"] | settings_.timezoneOffsetMinutes;
  if (!store_.save(settings_)) {
    sendError(500, "Could not save Wi-Fi settings");
    return;
  }
  JsonDocument response;
  response["ok"] = true;
  response["message"] = "Saved. Aquaris is restarting.";
  sendJson(200, jsonString(response));
  restartAtMs_ = millis() + 1500;
}

void WebApp::handleFactoryReset() {
  if (!authorizeMutation()) return;
  if (!store_.reset()) {
    sendError(500, "Could not erase configuration");
    return;
  }
  JsonDocument response;
  response["ok"] = true;
  response["message"] = "Configuration erased. Restarting in setup mode.";
  sendJson(200, jsonString(response));
  restartAtMs_ = millis() + 1500;
}

void WebApp::handleRestart() {
  if (!authorizeMutation()) return;
  JsonDocument response;
  response["ok"] = true;
  response["message"] = "Restarting controller";
  sendJson(200, jsonString(response));
  restartAtMs_ = millis() + 1000;
}

void WebApp::handleNotFound() {
  if (setupMode_) {
    server_.sendHeader("Location", "http://192.168.4.1/setup", true);
    server_.send(302, "text/plain", "");
    return;
  }
  const String uri = server_.uri();
  if (uri.startsWith("/api/")) {
    sendError(404, "Endpoint not found");
    return;
  }
  if (uri.indexOf("..") >= 0) {
    sendError(400, "Invalid path");
    return;
  }
  serveFile(uri, contentTypeFor(uri), true);
}
