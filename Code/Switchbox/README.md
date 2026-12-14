# Switchbox

Firmware for the ESP32 inside the physical control box: two buttons (up/down) that control the screen motor over Bluetooth.

Part of the [Screen Motor](../../) project — see the top-level README for the full picture.

## Responsibilities

- Acts as the Bluetooth SPP *master*, connecting to the [Motor Controller](../Motor%20Controller) and reporting raw button press/release events as JSON (`{"request": ..., "pin_status": ...}`).
- Has no movement logic of its own — all decisions about starting/stopping the motor are made by the Motor Controller.

## Hardware

- ESP32 DOIT DevKit V1
- Two momentary buttons (up/down)

## Building

```powershell
pio run -t upload
```

## Library dependencies

- `BluetoothSerial` (built in to the ESP32 Arduino core)
- `ArduinoJson` (see `platformio.ini`)
