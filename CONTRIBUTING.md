# Contributing to Aquaris

Thank you for improving Aquaris. Contributions should keep the controller local-first, understandable, and safe around physical hardware.

## Before opening an issue

- Search existing issues and discussions.
- Use a public issue for reproducible bugs and feature proposals.
- Do not publish passwords, Wi-Fi names, IP addresses, tokens, or private network details.
- Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md).

## Development setup

1. Fork and clone the repository.
2. Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html).
3. Create a branch from `main`.
4. Build both firmware and the LittleFS image:

```bash
npm install
npm run build:css
pio run
pio run --target buildfs
```

The ESP8266 dependencies are pinned in `platformio.ini`. Do not commit `.pio`, firmware binaries, Wi-Fi credentials, or device-specific configuration.

## Pull requests

A pull request should:

- Explain the problem and the chosen solution.
- Keep unrelated formatting or refactors out of the change.
- Preserve the active-low relay boot-off behavior and 60-second safety cutoff.
- Avoid blocking delays in the watering control loop.
- Validate all values received through the HTTP API.
- Keep the dashboard functional without external fonts, CDNs, analytics, or cloud APIs.
- Use Tailwind utilities and `ui/input.css`; commit the generated `data/app.css` used by the ESP8266.
- Include build output and physical-test notes when hardware behavior changes.
- Update documentation when wiring, endpoints, settings, or behavior changes.

## Hardware changes

Hardware-affecting changes require extra care. State the exact board, relay polarity, pump voltage/current, sensor type, and test load used. Never test an uncertain change first with an unattended water pump.

## Style

- Use C++ classes to keep storage, watering logic, and HTTP concerns separated.
- Prefer explicit names and small state transitions over hidden side effects.
- Use mobile-first, accessible HTML and CSS with no required internet assets.
- Run JavaScript syntax checks with `node --check data/app.js` and `node --check data/setup.js`.

By participating, you agree to follow the [Code of Conduct](CODE_OF_CONDUCT.md).
