namespace ScreenMotorTray;

/// <summary>
/// Hand-built (no designer) dialog for editing the Motor Controller's IP
/// address. Small enough that a visual designer wouldn't save much.
/// </summary>
public class SettingsForm : Form
{
    private readonly TextBox _ipTextBox;

    public string IpAddress => _ipTextBox.Text.Trim();

    public SettingsForm(string currentIpAddress)
    {
        Text = "Screen Motor Settings";
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = false;
        ShowInTaskbar = false;
        StartPosition = FormStartPosition.CenterScreen;
        ClientSize = new Size(320, 110);

        var label = new Label
        {
            Text = "Motor Controller IP address:",
            AutoSize = true,
            Location = new Point(12, 15),
        };

        _ipTextBox = new TextBox
        {
            Text = currentIpAddress,
            Location = new Point(12, 38),
            Width = 296,
        };

        var saveButton = new Button
        {
            Text = "Save",
            DialogResult = DialogResult.OK,
            Location = new Point(152, 72),
            Width = 75,
        };

        var cancelButton = new Button
        {
            Text = "Cancel",
            DialogResult = DialogResult.Cancel,
            Location = new Point(233, 72),
            Width = 75,
        };

        Controls.Add(label);
        Controls.Add(_ipTextBox);
        Controls.Add(saveButton);
        Controls.Add(cancelButton);

        AcceptButton = saveButton;
        CancelButton = cancelButton;
    }
}
