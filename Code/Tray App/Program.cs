namespace ScreenMotorTray;

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);

        // Launching at login is handled by the installer (it owns the
        // HKCU Run key so uninstalling actually cleans it up), not here.
        Application.Run(new TrayApplicationContext());
    }
}
