namespace ScreenMotorTray;

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);

        StartupRegistration.Register();

        Application.Run(new TrayApplicationContext());
    }
}
