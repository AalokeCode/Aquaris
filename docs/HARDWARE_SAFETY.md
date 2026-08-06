# Hardware and safety guide

Aquaris switches water and electrical power. The software safety controls reduce risk, but they do not replace correct electrical design, supervision, or mechanical fail-safes.

## Reference hardware

- ESP8266 NodeMCU 1.0 / ESP-12E
- Resistive soil moisture sensor with analog output
- Waterproof three-wire DS18B20 temperature sensor
- One-channel, active-low relay module compatible with the controller logic level
- 12 V DC pump
- 12 V power supply sized for pump startup current
- Buck converter or separate regulated 5 V supply for the NodeMCU
- Inline fuse appropriate for the pump circuit

## Reference wiring

```text
NodeMCU D2 / GPIO4 ───────────── Sensor VCC
NodeMCU A0 ───────────────────── Sensor AO
NodeMCU GND ──────────────────── Sensor GND

NodeMCU D5 / GPIO14 ──────────── DS18B20 DATA (typically yellow)
NodeMCU 3V3 ──────────────────── DS18B20 VCC (typically red)
NodeMCU GND ──────────────────── DS18B20 GND (typically black)
NodeMCU 3V3 ── 4.7 kΩ resistor ── DS18B20 DATA

NodeMCU D1 / GPIO5 ───────────── Relay IN
Controller/relay ground ──────── Relay GND (when required by module)

12 V positive ── fuse ── relay COM
relay NO ─────────────────────── Pump positive
Pump negative ────────────────── 12 V negative
```

The relay is assumed to be active-low. Aquaris drives GPIO5 high during boot to keep the pump off. Confirm this behavior with a meter or safe test load before connecting the pump.

The pictured probe uses the common red/VCC, black/GND, and yellow/DATA color convention, but cable colors are not standardized; verify them against the probe listing before applying power. The external 4.7 kΩ resistor between DATA and 3.3 V is required for reliable one-wire communication. Power and pull the data line up to 3.3 V when it is connected directly to the ESP8266.

## Analog-input warning

The bare ESP8266 ADC accepts a lower voltage than many NodeMCU development boards, which often include an input divider. Board variants differ. Verify the exact A0 input limit for your board and confirm that the sensor cannot exceed it. An excessive analog voltage can permanently damage the ESP8266.

## Pump circuit

- Never power the pump through the NodeMCU, its USB connector, or a GPIO pin.
- Select relay contacts above the pump's startup/stall current, not only its nominal current.
- Fuse the 12 V supply near the source.
- Use insulated terminals and strain relief.
- Keep wet tubing and reservoirs below and away from electronics.
- Prevent siphoning when the pump is off with correct hose routing or a valve.
- Secure the outlet so it cannot leave the pots and discharge elsewhere.

## Software protections

Aquaris provides:

- Relay-off initialization at boot
- Maximum configurable dose of 60 seconds
- Independent 60-second continuous-run watchdog
- A maximum of three automatic doses per scheduled sequence
- A soak delay between automatic doses
- Open- and short-circuit sensor detection
- Automatic-watering suspension after a sensor fault
- A visible stop control during any active sequence

These protections cannot detect an empty tank, blocked tube, detached hose, welded relay, leaking fitting, incorrect relay polarity, or failed power supply.

## Required commissioning order

1. Assemble the low-voltage controller with the pump disconnected.
2. Confirm GPIO5 keeps the relay off throughout power-up and reset.
3. Provision Wi-Fi and save/reload settings.
4. Test the relay with a meter or non-pump test load.
5. Verify the dashboard stop control.
6. Verify the sensor reports a fault when disconnected.
7. Calibrate the probe in representative dry and wet soil.
8. Bench-test the pump with supervised water containment.
9. Test the complete irrigation pipe for even flow and leaks.
10. Observe several scheduled cycles before leaving the system unattended.

## Recommended next protection

Add a normally closed tank float switch in series with, or monitored independently from, the pump control. Tank-empty protection is the highest-priority hardware upgrade because the current system cannot detect a dry-running pump.
