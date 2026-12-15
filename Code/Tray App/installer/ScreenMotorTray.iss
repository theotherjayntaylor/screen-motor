#define MyAppName "Screen Motor Tray"
#define MyAppVersion "1.0.0"
#define MyAppExeName "ScreenMotorTray.exe"
#define MyPublishDir "..\bin\Release\net10.0-windows\win-x64\publish"

[Setup]
AppId={{6CB5B9F4-FA76-436B-A0E4-DF50E83FA341}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
; Per-user install (no admin rights needed), matching the per-user (HKCU)
; startup registration below.
DefaultDirName={localappdata}\ScreenMotorTray
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=Output
OutputBaseFilename=ScreenMotorTraySetup
Compression=lzma
SolidCompression=yes
UninstallDisplayIcon={app}\{#MyAppExeName}

[Files]
Source: "{#MyPublishDir}\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
; Present only once a real app.ico has been added to the project (it's
; copied into the publish folder alongside the exe when it exists).
Source: "{#MyPublishDir}\app.ico"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"

[Registry]
; The installer owns this entry (not the app) so uninstalling removes it
; automatically via the uninsdeletevalue flag.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "ScreenMotorTray"; ValueData: """{app}\{#MyAppExeName}"""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName} now"; Flags: nowait postinstall skipifsilent

[Code]
// The tray app is normally running whenever this installer runs (install,
// reinstall, or uninstall), which would otherwise lock the exe file.
procedure KillRunningTrayApp;
var
  ResultCode: Integer;
begin
  Exec('taskkill.exe', '/F /IM {#MyAppExeName}', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;

function InitializeSetup(): Boolean;
begin
  KillRunningTrayApp;
  Result := True;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    KillRunningTrayApp;
end;
