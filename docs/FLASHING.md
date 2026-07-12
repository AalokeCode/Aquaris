# Flashing and first connection

## Prerequisites

- ESP8266 NodeMCU connected with a data-capable USB cable
- A computer with Python and PlatformIO Core
- A 2.4 GHz Wi-Fi network
- Pump physically disconnected during first commissioning

Install PlatformIO using its [official installation instructions](https://docs.platformio.org/en/latest/core/installation/index.html), then verify:

```bash
pio --version
```

## Build

From the repository root:

```bash
npm install
npm run build:css
pio run
pio run --target buildfs
```

This builds two separate images:

- `.pio/build/nodemcuv2/firmware.bin` — controller firmware
- `.pio/build/nodemcuv2/littlefs.bin` — dashboard and setup portal

Tailwind runs only on the development computer. `data/app.css` is the compiled static stylesheet served by the ESP8266.

## Find the serial port

```bash
pio device list
```

If more than one device appears, set `upload_port` in `platformio.ini` or pass `--upload-port` to the upload commands.

## Upload both images

```bash
pio run --target upload
pio run --target uploadfs
```

The filesystem upload is required. If it is skipped, the API can run but the browser will report that web assets are missing.

If upload fails:

1. Use a known data-capable USB cable.
2. Close serial monitors using the port.
3. Hold `FLASH`, tap `RST`, then release `FLASH` if the board does not enter bootloader mode automatically.
4. Reduce `upload_speed` in `platformio.ini` from `921600` to `115200`.
5. Confirm the correct USB-to-serial driver is installed for the board.

## Read boot output

```bash
pio device monitor --baud 115200
```

On a new device, the log prints an access point named `Aquaris-XXXXXX` and the setup address `http://192.168.4.1`.

## Provision Aquaris

1. Join the `Aquaris-XXXXXX` Wi-Fi network from a phone or laptop.
2. Wait for the captive portal or open `http://192.168.4.1`.
3. Select the normal 2.4 GHz Wi-Fi network.
4. Enter its Wi-Fi password.
5. Create a separate Aquaris admin password of 8–63 characters.
6. Save and wait for the controller to restart.
7. Rejoin normal Wi-Fi.
8. Open `http://aquaris.local` and sign in as `admin`.

If mDNS does not work, use the IP shown in the serial log or router client list.

## Updating later

Open `http://aquaris.local/update`, authenticate, and upload a newly built `firmware.bin`. A firmware-only OTA update preserves the existing LittleFS settings and dashboard. Upload a new filesystem image over USB when dashboard assets change.
