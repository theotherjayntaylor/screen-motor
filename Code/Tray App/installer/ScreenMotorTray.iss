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

// The app is a framework-dependent build - it needs the matching .NET
// Desktop Runtime already on the machine. `dotnet --list-runtimes` is the
// most reliable way to check: it works whether the SDK or just the
// runtime is installed, and simply produces no matching output (rather
// than erroring) if dotnet isn't present at all.
function IsDesktopRuntimeInstalled(): Boolean;
var
  ResultCode: Integer;
  OutputFile: String;
  Output: AnsiString;
begin
  Result := False;
  OutputFile := ExpandConstant('{tmp}\dotnet-runtimes.txt');
  if Exec(ExpandConstant('{cmd}'), '/C dotnet --list-runtimes > "' + OutputFile + '" 2>nul', '',
          SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    if LoadStringFromFile(OutputFile, Output) then
      Result := Pos('Microsoft.WindowsDesktop.App 10.', String(Output)) > 0;
  end;
end;

function InitializeSetup(): Boolean;
var
  ResultCode: Integer;
begin
  if not IsDesktopRuntimeInstalled() then
  begin
    if MsgBox('Screen Motor Tray needs the .NET 10 Desktop Runtime, which was not found on this computer.' + #13#10 + #13#10 +
              'Click OK to open the .NET download page, then run this installer again afterward.',
              mbError, MB_OKCANCEL) = IDOK then
      ShellExec('open', 'https://aka.ms/dotnet-download', '', '', SW_SHOWNORMAL, ewNoWait, ResultCode);
    Result := False;
    Exit;
  end;

  KillRunningTrayApp;
  Result := True;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    KillRunningTrayApp;
end;
