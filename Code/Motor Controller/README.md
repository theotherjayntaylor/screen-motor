# Motor Controller

Firmware for the ESP32 inside the screen motor housing. Drives the screen's 12V motor via a BTS7960 H-bridge, and reads a reflective IR sensor to detect the black borders at the top and bottom of the screen material.

Part of the [Screen Motor](../../) project — see the top-level README for the full picture.

## Responsibilities

- Acts as the Bluetooth SPP *slave*, accepting JSON commands (`{"request": ..., "pin_status": ...}`) from the [Switchbox](../Switchbox).
- Owns all of the movement logic: starting the motor, stopping it when the IR sensor detects a border, and stopping early if a button is pressed again mid-travel.
- Drives the two H-bridge channels directly (digital HIGH/LOW, no PWM speed control currently).
- Filters the position sensor's reading to reject brief electrical-noise glitches (`isBorderConfirmed()` in `src/main.cpp`): it burst-samples the pin and requires the result to hold across several main-loop passes before treating it as a real border.
- Lets a movement escape the border zone it starts in: the screen rests a little past the sensor's threshold at each end, so a fresh move away from a limit begins inside that zone. The stop-on-border check only arms once the sensor has actually gone clear since the current movement started (`borderClearedThisMove` in `src/main.cpp`), rather than firing immediately on the first still-in-the-zone reading.
- Remembers which limit it last reached (`knownPosition`, persisted in flash via `Preferences`/NVS, so it survives a power cycle) and refuses - without engaging the motor at all - a fresh request to drive further into a limit it's currently, genuinely resting at. This is a convenience, not a safety mechanism: it only refuses when the sensor also confirms the border live, so stale or never-learned state can only fail to refuse, never wrongly block an escape.
- Backstops the above with `MAX_MOVE_DURATION_MS` (`enforceMaxMoveDuration()`): any movement running longer than a real border-to-border or escape move should ever take gets force-stopped, regardless of sensor or stored-position state. This is the actual safety net - it also covers a sensor that's failed outright.
- Joins WiFi and serves an HTTP API (`/up`, `/down`, `/stop`, `/status`, and a small control page at `/`) that drives the same movement logic as the Bluetooth path, reachable at `http://screenmotor.local`.
- The Switchbox connection is optional: the firmware doesn't block waiting for it at startup, WiFi/HTTP work whether or not it's ever connected, and the built-in LED reflects its live connected/disconnected state.

## WiFi setup

1. Copy `include/wifi_credentials.h.example` to `include/wifi_credentials.h`.
2. Fill in your network's `WIFI_SSID` and `WIFI_PASSWORD`.
3. (Optional) To use a static IP instead of DHCP, uncomment `USE_STATIC_IP` and the four address lines and fill in values for your network.

`wifi_credentials.h` is gitignored and never committed. WiFi is additive — if it can't connect within 15s, the firmware continues without it and Bluetooth/button control still works normally.

## Hardware

- ESP32 DOIT DevKit V1
- BTS7960 motor driver
- 12V DC motor
- 12V-to-5V regulator (powers the ESP32 and sensor)
- Reflective IR sensor module (digital output) for border detection

See the [Schematic](../../Schematic) directory (KiCad) for the board layout.

## Building

```powershell
pio run -t upload
```

## Library dependencies

- `BluetoothSerial` (built in to the ESP32 Arduino core)
- `ArduinoJson` (see `platformio.ini`)
