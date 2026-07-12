# Aquaris

Aquaris is an open-source, local-first watering controller for the ESP8266. The board runs the automation, stores its settings, and serves a phone-friendly dashboard. It does not need Blynk, Home Assistant, a Raspberry Pi, a home server, an account, or a subscription.

> [!IMPORTANT]
> Aquaris controls a physical pump. Read the [hardware safety guide](docs/HARDWARE_SAFETY.md), calibrate the moisture sensor, and commission the system with the pump disconnected before unattended use.

## What is included

- Captive Wi-Fi setup portal on first boot
- Password-protected local dashboard at `http://aquaris.local`
- Live soil moisture, DHT11 temperature/humidity, pump state, faults, uptime, signal, and memory
- Two schedules, threshold, dose duration, soak time, and cycle limits
- Manual water, immediate stop, and sensor-read controls
- Probe power pulsing: GPIO4 is high for only 200 ms per reading
- Active-low relay boot protection and an independent 60-second pump cutoff
- Open/short sensor detection that prevents automatic watering
- Non-blocking DHT11 sampling with stale/fault status
- 48 recent readings and 24 activity events in RAM
- NTP time with an automatic browser-clock fallback
- Browser firmware update at `/update`
- LittleFS persistence for Wi-Fi, password, schedules, and calibration

## Architecture

```text
Phone browser ── local Wi-Fi ──> ESP8266 HTTP server
                                  ├── dashboard in LittleFS
                                  ├── REST API + Basic Auth
                                  ├── schedule + watering state machine
                                  ├── settings in LittleFS
                                  ├── NTP client
                                  ├── A0 moisture sensor
                                  ├── GPIO14 DHT11 climate sensor
                                  └── GPIO5 relay → 12 V pump
```

Automation continues if the internet drops. Scheduled time survives an internet outage after the clock has synchronized, but an ESP reboot needs either NTP or one dashboard visit to set the clock again because the ESP8266 has no battery-backed RTC.

## Wiring

| NodeMCU | Connects to | Notes |
| --- | --- | --- |
| `A0` | Moisture sensor `AO` | Confirm the NodeMCU board accepts the sensor's analog voltage range |
| `D2` / GPIO4 | Moisture sensor `VCC` | Pulsed power; never leave the resistive probe continuously powered |
| `D1` / GPIO5 | Relay `IN` | Firmware assumes an active-low relay |
| `D5` / GPIO14 | DHT11 `DATA` | Add the module/manufacturer-recommended data pull-up when not integrated |
| `GND` | Sensor and relay ground | Use the relay module's required common-ground arrangement |
| Relay contacts | 12 V pump circuit | Do not power the pump from the NodeMCU |

Use a correctly rated 12 V supply, relay contacts rated above the pump's startup current, a fuse on the pump supply, and insulated terminals. Keep 12 V pump wiring physically separate from the 3.3 V sensor wiring. A flyback-protected relay/module is strongly recommended. Verify the relay stays **off** during boot before connecting the pump.

## Build and flash

Install [PlatformIO](https://platformio.org/install), connect the NodeMCU by USB, then run from this directory:

```bash
pio run
pio run --target upload
pio run --target uploadfs
pio device monitor
```

Both uploads are required: `upload` installs firmware and `uploadfs` installs the dashboard. If serial upload is unreliable, reduce `upload_speed` in `platformio.ini` to `115200`.

The device UI uses Tailwind CSS at development time and has no runtime CDN dependency. Rebuild its static stylesheet after changing UI classes:

```bash
npm install
npm run build:css
```

## First-time setup

1. Power the board with the pump disconnected.
2. Join the open Wi-Fi network named `Aquaris-XXXXXX`.
3. If the portal does not open automatically, visit `http://192.168.4.1`.
4. Select a 2.4 GHz Wi-Fi network and create an admin password of at least eight characters.
5. Rejoin normal Wi-Fi and open `http://aquaris.local`. Sign in with username `admin` and the password you created.

If `.local` discovery is unavailable on the phone/router, read the IP printed in the serial monitor or check the router's connected-device list.

## Calibration

1. Open **Garden** and press **Read sensor** with the probe in representative dry soil. Record **Raw ADC**.
2. Fully water the representative pot, allow the reading to settle, and record another raw value.
3. Open **Plan → Calibration & cycle limits**.
4. Enter the dry reading as 0% and wet reading as 100%. Dry must be at least 50 counts above wet for this sensor orientation.
5. Save and take another reading. Confirm the percentage moves in the expected direction.

The defaults are dry `850`, wet `350`, and threshold `30%`. Real calibration is required before unattended use.

## Watering behavior

- A schedule first takes a moisture reading.
- If soil is at or above the threshold, watering is skipped.
- If it is below the threshold, the pump runs for one configured dose.
- The controller waits the configured soak time, reads again, and repeats only if still dry.
- It stops after the configured maximum of one to three doses.
- **Water now** runs exactly one timed dose without a moisture pre-check. The user can stop it immediately.
- Any open/short sensor result blocks automatic watering. Press **Read sensor** after fixing the wiring to clear the fault.

## Safe commissioning test

1. Leave the pump disconnected and boot the ESP8266. Confirm the relay LED/output is off.
2. Complete Wi-Fi setup and verify settings save, restart, and restore.
3. With the relay still isolated from the pump, run a one-second manual dose and verify relay polarity.
4. Test a sensor read with the probe disconnected; the UI should show an open-circuit fault and automatic watering must not start.
5. Reconnect/calibrate the sensor and verify dry and wet percentages.
6. Connect a lamp or meter as a safe test load before using the actual pump.
7. Test **Stop pump** during a dose.
8. Only then connect the fused pump circuit and observe the first complete scheduled sequence.

## Local API

| Method | Endpoint | Purpose |
| --- | --- | --- |
| `GET` | `/api/status` | Current readings and device health |
| `GET` | `/api/history` | In-memory readings and activity |
| `GET`, `PUT` | `/api/settings` | Read or update the watering plan |
| `POST` | `/api/actions/water` | Run one manual dose |
| `POST` | `/api/actions/stop` | Stop the current sequence |
| `POST` | `/api/actions/read` | Take a fresh sensor reading |
| `POST` | `/api/time` | Set time from a browser |
| `POST` | `/api/restart` | Restart the board |
| `POST` | `/api/factory-reset` | Erase settings and return to setup mode |

Mutating requests require HTTP Basic authentication and the `X-Aquaris: 1` header. The device serves plain HTTP on the trusted LAN; the password prevents casual control but is not transport encryption. Do **not** port-forward the ESP8266 to the public internet.

## Remote access options

The standalone build deliberately stops at the LAN boundary. Cloudflare Tunnel is not a fit without another always-on computer because its `cloudflared` connector must run on a server or VM. [Arduino Cloud supports ESP8266-class boards](https://docs.arduino.cc/arduino-cloud/), so it is a viable later option for authenticated remote telemetry/control, but it brings back a third-party cloud dependency and requires a separate integration layer. Start local; add remote access only if it becomes a real requirement.

## Limits and next hardware upgrades

- History is stored in RAM to avoid flash wear and resets on reboot.
- There is no tank-empty detection. A float switch should be the first upgrade because the current controller cannot detect a dry-running pump.
- One sensor in the final pot assumes similar soil, plants, and flow across every pot.
- An ESP32 migration would provide more ADC channels, better TLS headroom, and multiple independent zones.

## Source layout

```text
include/Models.h                 Shared settings and telemetry models
include/SettingsStore.h          Persistent configuration boundary
include/WateringController.h     Hardware/safety state machine
include/WebApp.h                 HTTP interface boundary
src/SettingsStore.cpp
src/WateringController.cpp
src/WebApp.cpp
src/main.cpp                     Wi-Fi, captive DNS, mDNS, composition root
data/                            Dashboard and setup portal stored in LittleFS
ui/input.css                     Tailwind source and Aquaris component styles
package.json                     Reproducible Tailwind CLI build
```

## Contributing and license

Contributions are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request. Security problems should follow [SECURITY.md](SECURITY.md), not a public issue.

Aquaris is released under the [MIT License](LICENSE).
