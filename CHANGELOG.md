# Changelog

All notable project changes will be documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and releases use [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- DS18B20 temperature monitoring on D5 / GPIO14
- Temperature validity and fault telemetry in the local status API
- Tailwind CSS v4 build pipeline with a zero-runtime compiled device stylesheet

### Changed

- Dashboard redesigned around explicit soil, temperature, and relay/pump component modules
- Frontend assets are cache-safe across LittleFS updates, and optional history refresh failures no longer mark the controller offline

## [1.0.0] - 2026-07-12

### Added

- Standalone ESP8266 watering state machine
- Local responsive dashboard and REST API
- Captive Wi-Fi provisioning and password protection
- Moisture calibration, two schedules, soak/recheck cycles, and manual watering
- Sensor-fault handling and 60-second pump safety cutoff
- LittleFS settings, in-memory history, NTP, browser time sync, and local OTA
- Open-source contribution, security, safety, and governance documentation
