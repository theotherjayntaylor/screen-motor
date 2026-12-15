using System.Drawing.Imaging;

namespace ScreenMotorTray;

/// <summary>
/// Loads the tray icon (your own app.ico next to the exe, if present,
/// otherwise a generated placeholder) and derives a dimmed variant of it
/// for when the Motor Controller is unreachable.
/// </summary>
public static class TrayIconFactory
{
    public static Icon LoadNormalIcon()
    {
        var path = Path.Combine(AppContext.BaseDirectory, "app.ico");
        if (File.Exists(path))
        {
            return new Icon(path);
        }

        return DrawPlaceholderIcon();
    }

    /// <summary>
    /// Renders a faded copy of the given icon. Only ever called once per
    /// icon at startup, so the two icons created here simply live for the
    /// app's whole lifetime - not worth the extra DestroyIcon bookkeeping
    /// that would matter if this ran repeatedly.
    /// </summary>
    public static Icon CreateDimmedIcon(Icon source)
    {
        using var sourceBitmap = source.ToBitmap();
        using var dimmedBitmap = new Bitmap(sourceBitmap.Width, sourceBitmap.Height);

        // Scales color channels down and cuts alpha roughly in half, which
        // reads as "faded out" against both light and dark tray backgrounds.
        var fadeMatrix = new ColorMatrix(new float[][]
        {
            new float[] { 0.35f, 0, 0, 0, 0 },
            new float[] { 0, 0.35f, 0, 0, 0 },
            new float[] { 0, 0, 0.35f, 0, 0 },
            new float[] { 0, 0, 0, 0.5f, 0 },
            new float[] { 0, 0, 0, 0, 1 },
        });

        using (var g = Graphics.FromImage(dimmedBitmap))
        using (var attributes = new ImageAttributes())
        {
            attributes.SetColorMatrix(fadeMatrix);
            var rect = new Rectangle(0, 0, sourceBitmap.Width, sourceBitmap.Height);
            g.DrawImage(sourceBitmap, rect, 0, 0, sourceBitmap.Width, sourceBitmap.Height, GraphicsUnit.Pixel, attributes);
        }

        return Icon.FromHandle(dimmedBitmap.GetHicon());
    }

    private static Icon DrawPlaceholderIcon()
    {
        using var bitmap = new Bitmap(32, 32);
        using (var g = Graphics.FromImage(bitmap))
        using (var brush = new SolidBrush(Color.SteelBlue))
        {
            g.Clear(Color.Transparent);
            g.FillEllipse(brush, 2, 2, 28, 28);
        }

        return Icon.FromHandle(bitmap.GetHicon());
    }
}
