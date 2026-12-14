# Screen Motor

Firmware for a motorized projection screen lift, built around two ESP32 boards that talk to each other over classic Bluetooth (SPP).

## Overview

- **[Switchbox](Code/Switchbox)** — a small control box with two physical buttons (up/down). Reports raw button press/release events over Bluetooth to the motor controller. It has no logic of its own about when to stop; it just forwards button state.
- **[Motor Controller](Code/Motor%20Controller)** — lives in the screen housing. Drives a 12V motor through a BTS7960 H-bridge driver, is powered via a 12V-to-5V regulator, and reads a reflective IR sensor to detect the black top/bottom borders printed on the screen material. All of the decision-making about starting, stopping, and ignoring noisy sensor input lives here.

Both boards run on an ESP32 (DOIT DevKit V1) under PlatformIO with the Arduino framework.

## How it works

1. Pressing a button on the Switchbox sends a JSON command (`{"request": ..., "pin_status": ...}`) to the Motor Controller over Bluetooth.
2. A button press starts the motor moving in the requested direction. The motor then runs until either the IR position sensor detects a black border, or any button is pressed again — releasing the button does **not** stop the motor by itself.
3. The IR sensor is a single reflective module: it reports the same "border detected" signal regardless of whether the screen is nearing the top or the bottom.

## Known issue: sensor false triggers

The IR sensor module's own indicator LED has been observed flickering briefly — consistent with electrical noise (likely motor brush noise) momentarily tripping its onboard comparator — causing the screen to stop mid-travel when it shouldn't. Work is in progress to debounce/burst-sample the sensor reading in firmware to filter out these transient glitches without missing genuine border detections.

## Roadmap

- **WiFi HTTP API** on the Motor Controller, so the screen can be raised/lowered programmatically (from a locally-served control page, and later a Windows tray app), alongside the existing Bluetooth/Switchbox control.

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
