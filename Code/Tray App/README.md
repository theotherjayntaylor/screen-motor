# Tray App

A small Windows system tray app for raising and lowering the screen without opening a browser. Talks to the Motor Controller's [WiFi HTTP API](../../README.md#wifi-http-api).

Part of the [Screen Motor](../../) project — see the top-level README for the full picture.

## Behavior

- Lives entirely in the system tray - no main window.
- **Left-click** the tray icon to open the menu (Up / Down / Stop / Settings... / Exit); left-click the icon again to close it. The menu stays open after clicking a command, so repeated clicks (e.g. nudging Up a few times) don't require reopening it each time. Right-click does nothing.
- Up / Down / Stop are fire-and-forget: a single `POST` to the Motor Controller, no confirmation or retry.
- Polls `GET /status` about once a second. The tray icon is shown at full strength when the Motor Controller responds, and dimmed when it doesn't (unreachable or powered off). The tray tooltip shows the live state (`idle`/`up`/`down`) or "unreachable".
- Launches at login via a `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` registry entry (no admin rights needed; visible and removable from Task Manager's Startup apps tab). This is written by the **installer**, not the app itself - see below.

## Configuring the Motor Controller's address

Open **Settings...** from the tray menu and enter its IP address (the one set up in [wifi_credentials.h](../Motor%20Controller/include/wifi_credentials.h.example)). Saved to `settings.json` next to the executable.

## Icon

Drop a file named `app.ico` next to the executable (or in this project folder before building, so it's copied into the build output) to use your own icon. Without one, a placeholder circle is drawn at runtime. Either way, the "unreachable" state is generated automatically by dimming whichever icon is in use - no second file needed.

## Building and running during development

```powershell
dotnet build
dotnet run
```

or launch `bin/Debug/net10.0-windows/ScreenMotorTray.exe` directly. A dev build like this doesn't register itself at startup or create any shortcuts - that's the installer's job (below).

## Installing

An [Inno Setup](https://jrsoftware.org/isinfo.php) script in `installer/ScreenMotorTray.iss` builds a proper `ScreenMotorTraySetup.exe`: it installs per-user to `%LOCALAPPDATA%\ScreenMotorTray` (no admin rights needed), adds Start Menu shortcuts (including an uninstaller), and writes/removes the `HKCU` Run key itself - so uninstalling actually cleans everything up, rather than leaving a stray startup entry behind. It also stops the tray app first if it's currently running, so installing over a running instance (or uninstalling one) doesn't fail on a locked file.

To build the installer:

```powershell
dotnet publish -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer\ScreenMotorTray.iss
```

The resulting installer (around 2 MB) lands in `installer\Output\ScreenMotorTraySetup.exe`.

This is a framework-dependent build - it relies on the .NET Desktop Runtime already being on the machine rather than bundling it, which is why it's a couple MB instead of over 100. That's a safe bet on a machine with the .NET SDK installed (which includes it); if you ever install this on a machine without .NET at all, swap `--self-contained false` back to `--self-contained` to bundle the runtime instead, at the cost of a much larger installer.
