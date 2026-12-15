# Tray App

A small Windows system tray app for raising and lowering the screen without opening a browser. Talks to the Motor Controller's [WiFi HTTP API](../../README.md#wifi-http-api).

Part of the [Screen Motor](../../) project — see the top-level README for the full picture.

## Behavior

- Lives entirely in the system tray - no main window.
- **Left-click** the tray icon to open the menu (Up / Down / Stop / Settings... / Exit); left-click the icon again to close it. The menu stays open after clicking a command, so repeated clicks (e.g. nudging Up a few times) don't require reopening it each time. Right-click does nothing.
- Up / Down / Stop are fire-and-forget: a single `POST` to the Motor Controller, no confirmation or retry.
- Polls `GET /status` about once a second. The tray icon is shown at full strength when the Motor Controller responds, and dimmed when it doesn't (unreachable or powered off). The tray tooltip shows the live state (`idle`/`up`/`down`) or "unreachable".
- Registers itself to launch at login via the `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` registry key (no admin rights needed; visible and removable from Task Manager's Startup apps tab). This re-registers on every launch, so it stays pointed at wherever the exe currently is.

## Configuring the Motor Controller's address

Open **Settings...** from the tray menu and enter its IP address (the one set up in [wifi_credentials.h](../Motor%20Controller/include/wifi_credentials.h.example)). Saved to `settings.json` next to the executable.

## Icon

Drop a file named `app.ico` next to the executable (or in this project folder before building, so it's copied into the build output) to use your own icon. Without one, a placeholder circle is drawn at runtime. Either way, the "unreachable" state is generated automatically by dimming whichever icon is in use - no second file needed.

## Building

```powershell
dotnet build
```

## Running

```powershell
dotnet run
```

or launch `bin/Debug/net10.0-windows/ScreenMotorTray.exe` directly.

For everyday use (so the startup registry entry points somewhere stable rather than a Debug build folder), publish a self-contained single-file exe and run it from wherever you want it to live long-term:

```powershell
dotnet publish -c Release -r win-x64 --self-contained -p:PublishSingleFile=true
```

The output lands in `bin\Release\net10.0-windows\win-x64\publish\ScreenMotorTray.exe`.
