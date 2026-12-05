using Avalonia.Media;
using Microsoft.Win32;
using System.Diagnostics;

namespace ShutterSight;

internal static class ThemePalette
{
    private static readonly Dictionary<string, string> DarkColors = new(StringComparer.OrdinalIgnoreCase)
    {
        ["#172033"] = "#EEF1F8",
        ["#F5F6FA"] = "#111522",
        ["#FFFFFF"] = "#1A2130",
        ["#E9EBF1"] = "#30394B",
        ["#ECEEF3"] = "#252D3D",
        ["#858D9D"] = "#AAB3C5",
        ["#70798B"] = "#AAB3C5",
        ["#9AA1AE"] = "#9CA7BC",
        ["#596274"] = "#D5DAE5",
        ["#F0EEFF"] = "#302B51",
        ["#ECEAFF"] = "#292644",
        ["#F5F3FF"] = "#292644",
        ["#171D2D"] = "#171D2D",
        ["#181D2A"] = "#181D2A",
        ["#2B3040"] = "#2B3040",
        ["#111522"] = "#111522",
        ["#242A3A"] = "#242A3A",
        ["#E6E9F1"] = "#E6E9F1",
        ["#DDE1EA"] = "#DDE1EA",
        ["#A2A9B8"] = "#A2A9B8",
        ["#8991A3"] = "#8991A3",
        ["#80889A"] = "#A0A9BC",
        ["#7B8495"] = "#A0A9BC",
        ["#A8ADBA"] = "#A8ADBA",
        ["#D7DCE7"] = "#D7DCE7",
        ["#778198"] = "#A0A9BC",
        ["#AEB8CE"] = "#C5CCE0",
        ["#302B51"] = "#302B51",
        ["#2B3347"] = "#2B3347"
    };

    private static readonly Dictionary<string, string> LightColors = new(StringComparer.OrdinalIgnoreCase)
    {
        ["#111522"] = "#F5F6FA",
        ["#181D2A"] = "#FFFFFF",
        ["#2B3040"] = "#E9EBF1",
        ["#242A3A"] = "#F1F2F7",
        ["#E6E9F1"] = "#172033",
        ["#DDE1EA"] = "#172033",
        ["#A2A9B8"] = "#596274",
        ["#8991A3"] = "#858D9D",
        ["#80889A"] = "#858D9D"
    };

    public static string Mode { get; private set; } = "System";
    public static bool IsDark { get; private set; }
    public static IBrush Surface => IsDark ? Brush.Parse("#1A2130") : Brushes.White;
    public static IBrush SurfaceHover => IsDark ? Brush.Parse("#252D3D") : Brush.Parse("#F7F7FB");
    public static IBrush AccentHover => Brush.Parse("#584BD4");

    public static IBrush Parse(string hex)
    {
        if (IsDark && DarkColors.TryGetValue(hex, out var dark)) return Brush.Parse(dark);
        if (!IsDark && LightColors.TryGetValue(hex, out var light)) return Brush.Parse(light);
        return Brush.Parse(hex);
    }

    public static void SetMode(string? mode)
    {
        Mode = mode is "Light" or "Dark" ? mode : "System";
        IsDark = Mode == "Dark" || (Mode == "System" && DetectSystemDark());
    }

    private static bool DetectSystemDark()
    {
        try
        {
            if (OperatingSystem.IsWindows())
            {
                var value = Registry.GetValue(
                    @"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize",
                    "AppsUseLightTheme", 1);
                return value is int light && light == 0;
            }
            if (OperatingSystem.IsMacOS())
            {
                using var process = Process.Start(new ProcessStartInfo("/usr/bin/defaults", "read -g AppleInterfaceStyle")
                {
                    UseShellExecute = false,
                    RedirectStandardOutput = true,
                    RedirectStandardError = true,
                    CreateNoWindow = true
                });
                if (process is null) return false;
                var output = process.StandardOutput.ReadToEnd();
                process.WaitForExit(1000);
                return output.Trim().Equals("Dark", StringComparison.OrdinalIgnoreCase);
            }
        }
        catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or UnauthorizedAccessException)
        {
        }
        return false;
    }
}
