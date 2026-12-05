using Microsoft.Win32;
using System.Diagnostics;

namespace ShutterSight;

internal static class WindowsIntegration
{
    private const string ProgId = "ShutterSight.Image";
    private static readonly string[] Extensions = { ".jpg", ".jpeg", ".png", ".bmp", ".gif", ".tif", ".tiff" };

    public static string RegisterAsPhotoViewer()
    {
        if (!OperatingSystem.IsWindows())
            return "Windows default-app registration is available only on Windows.";
        var executable = Environment.ProcessPath;
        if (string.IsNullOrWhiteSpace(executable) || !File.Exists(executable))
            return "Could not find the running ShutterSight executable.";

        using (var progId = Registry.CurrentUser.CreateSubKey($@"Software\Classes\{ProgId}"))
        {
            progId.SetValue(null, "ShutterSight Photo");
            progId.SetValue("FriendlyTypeName", "ShutterSight Photo");
            using var icon = progId.CreateSubKey("DefaultIcon");
            icon.SetValue(null, $"{executable},0");
            using var command = progId.CreateSubKey(@"shell\open\command");
            command.SetValue(null, $"\"{executable}\" \"%1\"");
        }

        using (var capabilities = Registry.CurrentUser.CreateSubKey(@"Software\ShutterSight\Capabilities"))
        {
            capabilities.SetValue("ApplicationName", "ShutterSight");
            capabilities.SetValue("ApplicationDescription", "Private photo viewer for Windows");
            using var associations = capabilities.CreateSubKey("FileAssociations");
            foreach (var extension in Extensions) associations.SetValue(extension, ProgId);
        }

        using (var registered = Registry.CurrentUser.CreateSubKey(@"Software\RegisteredApplications"))
            registered.SetValue("ShutterSight", @"Software\ShutterSight\Capabilities");

        foreach (var extension in Extensions)
        {
            using var openWith = Registry.CurrentUser.CreateSubKey($@"Software\Classes\{extension}\OpenWithProgids");
            openWith.SetValue(ProgId, "");
        }

        try
        {
            Process.Start(new ProcessStartInfo("ms-settings:defaultapps") { UseShellExecute = true });
            return "ShutterSight is registered. In Windows Default apps, select ShutterSight and choose the image file types you want it to open.";
        }
        catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            return "ShutterSight is registered. Open Windows Settings → Apps → Default apps and select ShutterSight to choose your image file types.";
        }
    }

    public static void OpenReleasePage()
    {
        Process.Start(new ProcessStartInfo("https://github.com/Makerxm800/shuttersight/releases/latest") { UseShellExecute = true });
    }
}
