using System.Net.Http;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace ScreenMotorTray;

public class MotorStatus
{
    [JsonPropertyName("state")]
    public string State { get; set; } = "unknown";

    [JsonPropertyName("wifi_connected")]
    public bool WifiConnected { get; set; }

    [JsonPropertyName("bluetooth_connected")]
    public bool BluetoothConnected { get; set; }
}

/// <summary>
/// Thin wrapper around the Motor Controller's HTTP API. Every call swallows
/// its own exceptions (timeout, unreachable host, bad JSON) and reports
/// failure through its return value - callers never need to handle network
/// exceptions themselves.
/// </summary>
public class MotorApiClient
{
    private readonly HttpClient _http;

    public string BaseAddress { get; set; } = "";

    public MotorApiClient(TimeSpan timeout)
    {
        _http = new HttpClient { Timeout = timeout };
    }

    public async Task<bool> SendCommandAsync(string path)
    {
        if (string.IsNullOrWhiteSpace(BaseAddress)) return false;

        try
        {
            using var response = await _http.PostAsync($"http://{BaseAddress}/{path}", content: null);
            return response.IsSuccessStatusCode;
        }
        catch
        {
            return false;
        }
    }

    public async Task<MotorStatus?> GetStatusAsync()
    {
        if (string.IsNullOrWhiteSpace(BaseAddress)) return null;

        try
        {
            using var response = await _http.GetAsync($"http://{BaseAddress}/status");
            if (!response.IsSuccessStatusCode) return null;

            var json = await response.Content.ReadAsStringAsync();
            return JsonSerializer.Deserialize<MotorStatus>(json);
        }
        catch
        {
            return null;
        }
    }
}
