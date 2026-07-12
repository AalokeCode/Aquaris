# Changelog

All notable project changes will be documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and releases use [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- DHT11 temperature and humidity monitoring on D5 / GPIO14
- Climate validity and fault telemetry in the local status API
- Tailwind CSS v4 build pipeline with a zero-runtime compiled device stylesheet

### Changed

- Dashboard redesigned around explicit soil, climate, and relay/pump component modules

## [1.0.0] - 2026-07-12

### Added

- Standalone ESP8266 watering state machine
- Local responsive dashboard and REST API
- Captive Wi-Fi provisioning and password protection
- Moisture calibration, two schedules, soak/recheck cycles, and manual watering
- Sensor-fault handling and 60-second pump safety cutoff
- LittleFS settings, in-memory history, NTP, browser time sync, and local OTA
- Open-source contribution, security, safety, and governance documentation
