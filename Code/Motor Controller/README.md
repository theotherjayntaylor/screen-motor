# Motor Controller

Firmware for the ESP32 inside the screen motor housing. Drives the screen's 12V motor via a BTS7960 H-bridge, and reads a reflective IR sensor to detect the black borders at the top and bottom of the screen material.

Part of the [Screen Motor](../../) project — see the top-level README for the full picture.

## Responsibilities

- Acts as the Bluetooth SPP *slave*, accepting JSON commands (`{"request": ..., "pin_status": ...}`) from the [Switchbox](../Switchbox).
- Owns all of the movement logic: starting the motor, stopping it when the IR sensor detects a border, and stopping early if a button is pressed again mid-travel.
- Drives the two H-bridge channels directly (digital HIGH/LOW, no PWM speed control currently).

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
