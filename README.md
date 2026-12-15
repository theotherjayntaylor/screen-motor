# Screen Motor

Firmware for a motorized projection screen lift, built around two ESP32 boards that talk to each other over classic Bluetooth (SPP).

## Overview

- **[Switchbox](Code/Switchbox)** — a small control box with two physical buttons (up/down). Reports raw button press/release events over Bluetooth to the motor controller. It has no logic of its own about when to stop; it just forwards button state.
- **[Motor Controller](Code/Motor%20Controller)** — lives in the screen housing. Drives a 12V motor through a BTS7960 H-bridge driver, is powered via a 12V-to-5V regulator, and reads a reflective IR sensor to detect the black top/bottom borders printed on the screen material. All of the decision-making about starting, stopping, and ignoring noisy sensor input lives here.
- **[Tray App](Code/Tray%20App)** — a small Windows system tray app (C#/.NET) for raising and lowering the screen from a PC, using the Motor Controller's HTTP API below.

Both boards run on an ESP32 (DOIT DevKit V1) under PlatformIO with the Arduino framework.

## How it works

1. Pressing a button on the Switchbox sends a JSON command (`{"request": ..., "pin_status": ...}`) to the Motor Controller over Bluetooth.
2. A button press starts the motor moving in the requested direction. The motor then runs until either the IR position sensor detects a black border, or any button is pressed again — releasing the button does **not** stop the motor by itself.
3. The IR sensor is a single reflective module: it reports the same "border detected" signal regardless of whether the screen is nearing the top or the bottom.
4. The same movement/stop logic is also exposed over a WiFi HTTP API on the Motor Controller, so the screen can be controlled from a browser or a script on the same network, alongside the physical Switchbox.

## Sensor noise filtering

The IR sensor module's own indicator LED was observed flickering briefly — consistent with electrical noise (likely motor brush noise) momentarily tripping its onboard comparator — causing the screen to stop mid-travel when it shouldn't. The Motor Controller firmware filters this out: it burst-samples the sensor several times in quick succession and requires that reading to persist across multiple loop passes before treating it as a real border (see `isBorderConfirmed()` in [Motor Controller/src/main.cpp](Code/Motor%20Controller/src/main.cpp)).

## WiFi HTTP API

The Motor Controller joins your WiFi network and serves:

- `GET /` — a small control page (up/down/stop buttons + live status)
- `GET /status` — JSON: current state (`idle`/`up`/`down`), WiFi/Bluetooth connectivity
- `POST /up`, `POST /down` — start moving if idle; stops the screen (same as the physical buttons) if it's already moving, regardless of direction
- `POST /stop` — always stops immediately

Reachable at `http://screenmotor.local` once connected (via mDNS), or by IP. See [Motor Controller/include/wifi_credentials.h.example](Code/Motor%20Controller/include/wifi_credentials.h.example) for setup.

## Hardware

Schematic/PCB design files (KiCad) for the Motor Controller board live locally in `Schematic/` but aren't yet tracked in this repository.

## Building

Each firmware project is a standalone [PlatformIO](https://platformio.org/) project:

```powershell
cd "Code/Motor Controller"
pio run -t upload
```

```powershell
cd "Code/Switchbox"
pio run -t upload
```
