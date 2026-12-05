using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Layout;
using Avalonia.Media;

namespace ShutterSight;

internal sealed class SettingsWindow : Window
{
    private readonly UserSettings _settings;
    private readonly CheckBox _rememberFolder;
    private readonly CheckBox _includeSubfolders;
    private readonly TextBlock _status = new();
    private readonly Action _saveSettings;
    private readonly Action _scanComputer;

    public SettingsWindow(UserSettings settings, Action saveSettings, Action scanComputer, bool scanRunning)
    {
        _settings = settings;
        _saveSettings = saveSettings;
        _scanComputer = scanComputer;
        Title = "ShutterSight settings";
        Width = 620;
        Height = 700;
        MinWidth = 560;
        MinHeight = 600;
        CanResize = true;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        Background = Brush.Parse("#F5F6FA");

        _rememberFolder = new CheckBox
        {
            Content = "Remember the last folder I opened",
            IsChecked = settings.RememberLastFolder,
            Foreground = Brush.Parse("#172033"),
            FontSize = 13,
            Margin = new Thickness(0, 0, 0, 9)
        };
        _includeSubfolders = new CheckBox
        {
            Content = "Include subfolders when opening a folder",
            IsChecked = settings.IncludeSubfolders,
            Foreground = Brush.Parse("#172033"),
            FontSize = 13
        };

        var body = new StackPanel { Spacing = 15 };
        body.Children.Add(new TextBlock { Text = "Settings", FontSize = 27, FontWeight = FontWeight.Bold, Foreground = Brush.Parse("#172033") });
        body.Children.Add(new TextBlock { Text = "Adjust how ShutterSight finds and opens your photos.", FontSize = 13, Foreground = Brush.Parse("#858D9D") });
        body.Children.Add(Section("LIBRARY"));
        body.Children.Add(_rememberFolder);
        body.Children.Add(_includeSubfolders);

        body.Children.Add(Section(OperatingSystem.IsWindows() ? "FIND PHOTOS ACROSS YOUR PC" : "FIND PHOTOS ON THIS MAC"));
        body.Children.Add(new TextBlock
        {
            Text = OperatingSystem.IsWindows()
                ? "Scan connected local drives for supported image files. Windows and other protected system folders are skipped. Scans stop after 2,000 matches to keep the gallery responsive; ShutterSight never changes your photos."
                : "Scan your user folder for supported images. Protected folders are skipped. Scans stop after 2,000 matches to keep the gallery responsive; ShutterSight never changes your photos.",
            TextWrapping = TextWrapping.Wrap,
            FontSize = 12,
            Foreground = Brush.Parse("#70798B")
        });
        var scan = ActionButton(scanRunning ? "Cancel current scan" : OperatingSystem.IsWindows() ? "Scan this PC for photos" : "Scan this Mac for photos", primary: true);
        scan.Click += (_, _) =>
        {
            _scanComputer();
            Close();
        };
        body.Children.Add(scan);

        if (OperatingSystem.IsWindows())
        {
            body.Children.Add(Section("WINDOWS DEFAULT APP"));
            body.Children.Add(new TextBlock
            {
                Text = "Register ShutterSight as a photo viewer, then choose the image types it should open in Windows Default apps. Windows requires you to confirm those file associations.",
                TextWrapping = TextWrapping.Wrap,
                FontSize = 12,
                Foreground = Brush.Parse("#70798B")
            });
            var defaultApp = ActionButton("Set up as a Windows photo viewer");
            defaultApp.Click += (_, _) => _status.Text = WindowsIntegration.RegisterAsPhotoViewer();
            body.Children.Add(defaultApp);
        }
        else
        {
            body.Children.Add(Section("MAC DEFAULT APP"));
            body.Children.Add(new TextBlock
            {
                Text = "This build does not register macOS file associations yet. Open photos with ShutterSight using Add photos; Windows default-app registration is available on Windows.",
                TextWrapping = TextWrapping.Wrap,
                FontSize = 12,
                Foreground = Brush.Parse("#70798B")
            });
        }

        body.Children.Add(Section("UPDATES"));
        body.Children.Add(new TextBlock
        {
            Text = "This app's GitHub repository is private, so an unauthenticated app cannot query its release API. Use the signed-in browser to view releases, or make the repository public to enable automatic update checks.",
            TextWrapping = TextWrapping.Wrap,
            FontSize = 12,
            Foreground = Brush.Parse("#70798B")
        });
        var releasePage = ActionButton("Open ShutterSight releases in browser");
        releasePage.Click += (_, _) => WindowsIntegration.OpenReleasePage();
        body.Children.Add(releasePage);

        _status.TextWrapping = TextWrapping.Wrap;
        _status.Foreground = Brush.Parse("#6558E8");
        _status.FontSize = 11;
        body.Children.Add(_status);

        var save = ActionButton("Save settings", primary: true);
        save.HorizontalAlignment = HorizontalAlignment.Right;
        save.Margin = new Thickness(0, 4, 0, 0);
        save.Click += (_, _) =>
        {
            _settings.RememberLastFolder = _rememberFolder.IsChecked == true;
            _settings.IncludeSubfolders = _includeSubfolders.IsChecked == true;
            _saveSettings();
            Close();
        };
        body.Children.Add(save);
        Content = new Border
        {
            Background = Brushes.White,
            CornerRadius = new CornerRadius(14),
            Padding = new Thickness(28),
            Margin = new Thickness(17),
            Child = new ScrollViewer { VerticalScrollBarVisibility = Avalonia.Controls.Primitives.ScrollBarVisibility.Auto, Content = body }
        };
    }

    private static Border Section(string title) => new()
    {
        BorderBrush = Brush.Parse("#E9EBF1"),
        BorderThickness = new Thickness(0, 0, 0, 1),
        Padding = new Thickness(0, 12, 0, 8),
        Margin = new Thickness(0, 2, 0, 0),
        Child = new TextBlock { Text = title, FontSize = 10, FontWeight = FontWeight.Bold, Foreground = Brush.Parse("#7B8495") }
    };

    private static Button ActionButton(string text, bool primary = false) => new()
    {
        Content = text,
        Padding = new Thickness(14, 10),
        Background = primary ? Brush.Parse("#6558E8") : Brushes.White,
        Foreground = primary ? Brushes.White : Brush.Parse("#172033"),
        BorderBrush = primary ? Brush.Parse("#6558E8") : Brush.Parse("#E9EBF1"),
        BorderThickness = new Thickness(1),
        CornerRadius = new CornerRadius(9),
        FontSize = 12,
        FontWeight = FontWeight.SemiBold,
        HorizontalAlignment = HorizontalAlignment.Left,
        Cursor = new Cursor(StandardCursorType.Hand)
    };
}
