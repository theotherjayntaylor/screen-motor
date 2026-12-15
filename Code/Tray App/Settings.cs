using System.Text.Json;

namespace ScreenMotorTray;

/// <summary>
/// Persisted to settings.json next to the executable. Lives in the build
/// output folder (bin/...), which is already gitignored.
/// </summary>
public class AppSettings
{
    public string IpAddress { get; set; } = "192.168.1.100";

    private static string ConfigPath => Path.Combine(AppContext.BaseDirectory, "settings.json");

    public static AppSettings Load()
    {
        try
        {
            if (File.Exists(ConfigPath))
            {
                var json = File.ReadAllText(ConfigPath);
                var loaded = JsonSerializer.Deserialize<AppSettings>(json);
                if (loaded != null)
                {
                    return loaded;
                }
            }
        }
        catch
        {
            // Fall through to defaults - a corrupt or unreadable settings
            // file shouldn't prevent the app from starting.
        }

        return new AppSettings();
    }

    public void Save()
    {
        var json = JsonSerializer.Serialize(this, new JsonSerializerOptions { WriteIndented = true });
        File.WriteAllText(ConfigPath, json);
    }
}
