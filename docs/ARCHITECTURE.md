# Architecture

Aquaris separates device concerns so the pump safety logic does not depend on the web interface or network availability.

## Components

```text
src/main.cpp
  composition root
  ├── Wi-Fi station and fallback access point
  ├── captive DNS
  ├── mDNS
  ├── NTP configuration
  ├── SettingsStore
  ├── WateringController
  ├── EnvironmentSensor
  └── WebApp

SettingsStore
  └── versioned /config.json in LittleFS

WateringController
  ├── relay and sensor GPIO
  ├── non-blocking state machine
  ├── schedule evaluation
  ├── safety watchdog
  └── bounded RAM history

EnvironmentSensor
  ├── DHT11 on GPIO14 / D5
  ├── non-blocking 10-second sampling
  └── last-valid temperature, humidity, and fault state

WebApp
  ├── static LittleFS assets
  ├── authenticated JSON API
  ├── captive setup endpoints
  └── authenticated firmware updater
```

## Watering state machine

```text
                      scheduled time
Idle ─────────────────────────────────> Sensor warmup
 ^                                           │ 200 ms
 │                                           v
 │                                      Read moisture
 │                                      /           \
 │                              wet/fault             dry
 │                                 │                   │
 │                                 v                   v
 │                                Idle             Watering
 │                                                      │ dose ends
 │                                                      v
 └──── moisture recovered <── Read sensor <── Soak wait
                                     │
                                     └── still dry and cycles remain ──> Watering
```

Manual watering enters `Watering` directly and runs one dose. It does not start the automatic soak/recheck sequence.

## Persistence

`SettingsStore` writes one versioned JSON document. Wi-Fi credentials, dashboard password, schedules, threshold, calibration, timezone, and cycle settings survive restart. Telemetry history stays in RAM to avoid repeated flash writes and resets on reboot.

## Time behavior

The ESP8266 requests UTC time from NTP when Wi-Fi is available. Schedules apply the configured fixed UTC offset. If NTP is unavailable, the dashboard posts the browser's current epoch. A reboot without NTP or a dashboard visit leaves schedules paused until time becomes valid.

## Trust boundary

The REST API and firmware updater require HTTP Basic authentication. State-changing JSON requests also require `X-Aquaris: 1`, preventing ordinary cross-origin forms from actuating the pump. Aquaris does not enable CORS.

This is defense for a trusted LAN, not secure internet exposure. HTTP traffic is unencrypted, setup mode uses a temporary open access point, and the ESP8266 should never receive a public port forward.

## Resource limits

- 48 moisture samples in a circular buffer
- 24 activity events in a circular buffer
- One synchronous HTTP request at a time
- Static assets stored in LittleFS
- Tailwind CSS compiled ahead of time; no runtime framework or CDN
- No external web dependencies

The release build uses roughly 42% of ESP8266 RAM and 39% of application flash. Actual free heap is visible in the Device tab.
