using Microsoft.Win32;

namespace ScreenMotorTray;

/// <summary>
/// Registers the app to launch at login via the per-user Run key. No admin
/// rights needed, and it shows up (and can be toggled off) in Task
/// Manager's Startup apps tab.
/// </summary>
public static class StartupRegistration
{
    private const string RunKeyPath = @"SOFTWARE\Microsoft\Windows\CurrentVersion\Run";
    private const string ValueName = "ScreenMotorTray";

    /// <summary>
    /// Idempotent: called on every launch so the registered path always
    /// matches wherever the exe currently is.
    /// </summary>
    public static void Register()
    {
        using var key = Registry.CurrentUser.OpenSubKey(RunKeyPath, writable: true);
        key?.SetValue(ValueName, $"\"{Application.ExecutablePath}\"");
    }
}
