namespace ScreenMotorTray;

/// <summary>
/// Owns the tray icon, its left-click-only persistent menu, and the
/// once-a-second status poll. This is the whole app - there's no main
/// window.
/// </summary>
public sealed class TrayApplicationContext : ApplicationContext
{
    private readonly AppSettings _settings;
    private readonly MotorApiClient _api;
    private readonly Icon _normalIcon;
    private readonly Icon _dimmedIcon;
    private readonly NotifyIcon _notifyIcon;
    private readonly ContextMenuStrip _menu;
    private readonly System.Windows.Forms.Timer _pollTimer;

    private bool _pollInFlight;
    private bool? _lastReachable;

    public TrayApplicationContext()
    {
        _settings = AppSettings.Load();
        _api = new MotorApiClient(TimeSpan.FromSeconds(1.5)) { BaseAddress = _settings.IpAddress };

        _normalIcon = TrayIconFactory.LoadNormalIcon();
        _dimmedIcon = TrayIconFactory.CreateDimmedIcon(_normalIcon);

        _menu = BuildMenu();

        _notifyIcon = new NotifyIcon
        {
            Icon = _normalIcon,
            Text = "Screen Motor",
            Visible = true,
        };
        _notifyIcon.MouseUp += OnNotifyIconMouseUp;

        _pollTimer = new System.Windows.Forms.Timer { Interval = 1000 };
        _pollTimer.Tick += async (_, _) => await PollStatusAsync();
        _pollTimer.Start();
    }

    private ContextMenuStrip BuildMenu()
    {
        var menu = new ContextMenuStrip();

        // Clicking a command should leave the menu open (repeat clicks on
        // Up/Down/Stop are the whole point), but clicking away from it
        // should still dismiss it normally - so only cancel the one close
        // reason that corresponds to "a menu item was clicked".
        menu.Closing += (_, e) =>
        {
            if (e.CloseReason == ToolStripDropDownCloseReason.ItemClicked)
            {
                e.Cancel = true;
            }
        };

        var up = new ToolStripMenuItem("Up");
        up.Click += async (_, _) => await _api.SendCommandAsync("up");

        var down = new ToolStripMenuItem("Down");
        down.Click += async (_, _) => await _api.SendCommandAsync("down");

        var stop = new ToolStripMenuItem("Stop");
        stop.Click += async (_, _) => await _api.SendCommandAsync("stop");

        var settings = new ToolStripMenuItem("Settings...");
        settings.Click += (_, _) => OpenSettings();

        var exit = new ToolStripMenuItem("Exit");
        exit.Click += (_, _) => ExitApplication();

        menu.Items.Add(up);
        menu.Items.Add(down);
        menu.Items.Add(stop);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add(settings);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add(exit);

        return menu;
    }

    private void OnNotifyIconMouseUp(object? sender, MouseEventArgs e)
    {
        if (e.Button != MouseButtons.Left) return;

        if (_menu.Visible)
        {
            _menu.Close();
        }
        else
        {
            _menu.Show(Cursor.Position);
        }
    }

    private void OpenSettings()
    {
        _menu.Close();

        using var form = new SettingsForm(_settings.IpAddress);
        if (form.ShowDialog() == DialogResult.OK && !string.IsNullOrWhiteSpace(form.IpAddress))
        {
            _settings.IpAddress = form.IpAddress;
            _settings.Save();
            _api.BaseAddress = _settings.IpAddress;
        }
    }

    private void ExitApplication()
    {
        _menu.Close();
        _pollTimer.Stop();
        _notifyIcon.Visible = false;
        Application.Exit();
    }

    private async Task PollStatusAsync()
    {
        // Skip this tick rather than let polls queue up behind a slow or
        // unreachable device.
        if (_pollInFlight) return;
        _pollInFlight = true;

        try
        {
            var status = await _api.GetStatusAsync();
            bool reachable = status is not null;

            if (_lastReachable != reachable)
            {
                _notifyIcon.Icon = reachable ? _normalIcon : _dimmedIcon;
                _lastReachable = reachable;
            }

            _notifyIcon.Text = reachable
                ? Truncate($"Screen Motor: {status!.State}", 63)
                : "Screen Motor: unreachable";
        }
        finally
        {
            _pollInFlight = false;
        }
    }

    private static string Truncate(string value, int maxLength) =>
        value.Length <= maxLength ? value : value[..maxLength];
}
