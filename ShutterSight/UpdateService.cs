using System.Diagnostics;
using System.IO.Compression;
using System.Net.Http.Headers;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace ShutterSight;

internal sealed record UpdateCheckResult(string Version, bool IsUpdateAvailable, string Notes, string? DownloadUrl);

internal static class UpdateService
{
    private const string LatestReleaseUrl = "https://api.github.com/repos/Makerxm800/shuttersight/releases/latest";
    private static readonly HttpClient Client = CreateClient();

    private static HttpClient CreateClient()
    {
        var client = new HttpClient { Timeout = TimeSpan.FromSeconds(30) };
        client.DefaultRequestHeaders.UserAgent.Add(new ProductInfoHeaderValue("ShutterSight", "1.0"));
        client.DefaultRequestHeaders.Accept.Add(new MediaTypeWithQualityHeaderValue("application/vnd.github+json"));
        return client;
    }

    public static async Task<UpdateCheckResult?> CheckLatestAsync()
    {
        var assetSuffix = CurrentAssetSuffix();
        if (assetSuffix is null) return null;
        using var response = await Client.GetAsync(LatestReleaseUrl);
        if (!response.IsSuccessStatusCode) return null;
        await using var stream = await response.Content.ReadAsStreamAsync();
        var release = await JsonSerializer.DeserializeAsync<GitHubRelease>(stream);
        if (release is null || string.IsNullOrWhiteSpace(release.TagName)) return null;

        var remoteText = release.TagName.TrimStart('v', 'V');
        var currentText = Assembly.GetExecutingAssembly().GetName().Version?.ToString(3) ?? "1.0.0";
        var remoteOk = Version.TryParse(remoteText, out var remoteVersion);
        var currentOk = Version.TryParse(currentText, out var currentVersion);
        var updateAvailable = remoteOk && currentOk && remoteVersion! > currentVersion!;
        var asset = release.Assets?.FirstOrDefault(item =>
            item.Name.EndsWith(assetSuffix, StringComparison.OrdinalIgnoreCase) &&
            Uri.TryCreate(item.BrowserDownloadUrl, UriKind.Absolute, out var uri) && uri.Scheme == Uri.UriSchemeHttps);
        var notes = string.IsNullOrWhiteSpace(release.Body) ? "" : release.Body.Trim();
        if (notes.Length > 650) notes = notes[..650] + "…";
        return new UpdateCheckResult(release.TagName, updateAvailable, notes, asset?.BrowserDownloadUrl);
    }

    public static async Task DownloadAndInstallAsync(string downloadUrl)
    {
        if (!Uri.TryCreate(downloadUrl, UriKind.Absolute, out var uri) || uri.Scheme != Uri.UriSchemeHttps || !uri.Host.Equals("github.com", StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException("The release download URL is not a trusted GitHub link.");

        var root = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "ShutterSight-update-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        var archivePath = System.IO.Path.Combine(root, "package.zip");
        using (var response = await Client.GetAsync(uri, HttpCompletionOption.ResponseHeadersRead))
        {
            response.EnsureSuccessStatusCode();
            await using var source = await response.Content.ReadAsStreamAsync();
            await using var target = File.Create(archivePath);
            await source.CopyToAsync(target);
        }

        if (OperatingSystem.IsWindows())
            await PrepareWindowsUpdateAsync(root, archivePath);
        else if (OperatingSystem.IsMacOS())
            await PrepareMacUpdateAsync(root, archivePath);
        else
            throw new PlatformNotSupportedException("ShutterSight releases are available for Windows and macOS.");
    }

    private static async Task PrepareWindowsUpdateAsync(string root, string archivePath)
    {
        var currentExe = Environment.ProcessPath;
        if (string.IsNullOrWhiteSpace(currentExe) || !File.Exists(currentExe))
            throw new InvalidOperationException("Could not locate the running app executable.");
        var installDirectory = System.IO.Path.GetDirectoryName(currentExe)!;
        await EnsureWritableAsync(installDirectory);
        var stagedExe = System.IO.Path.Combine(root, "ShutterSight.exe");
        using (var archive = ZipFile.OpenRead(archivePath))
        {
            var entry = archive.Entries.FirstOrDefault(item => System.IO.Path.GetFileName(item.FullName).Equals("ShutterSight.exe", StringComparison.OrdinalIgnoreCase));
            if (entry is null || entry.Length < 1024) throw new InvalidDataException("The release archive does not contain a valid Windows app executable.");
            await using var input = entry.Open();
            await using var output = File.Create(stagedExe);
            await input.CopyToAsync(output);
        }
        var scriptPath = System.IO.Path.Combine(root, "install-update.cmd");
        var lines = new[]
        {
            "@echo off", "setlocal", "set /a tries=0", ":copyagain",
            $"copy /y \"{stagedExe}\" \"{currentExe}\" >nul", "if not errorlevel 1 goto launchapp",
            "set /a tries+=1", "if %tries% GEQ 10 goto finish", "timeout /t 2 /nobreak >nul", "goto copyagain",
            ":launchapp", $"start \"\" \"{currentExe}\"", ":finish",
            $"del /q \"{stagedExe}\" 2>nul", "del /q \"%~f0\" 2>nul"
        };
        await File.WriteAllTextAsync(scriptPath, string.Join("\r\n", lines), Encoding.Default);
        StartProcess("cmd.exe", "/c", $"\"{scriptPath}\"");
    }

    private static async Task PrepareMacUpdateAsync(string root, string archivePath)
    {
        var currentExe = Environment.ProcessPath;
        if (string.IsNullOrWhiteSpace(currentExe)) throw new InvalidOperationException("Could not locate the running app executable.");
        var currentBundle = FindAppBundle(currentExe) ?? throw new InvalidOperationException("ShutterSight must be launched from its .app bundle to install updates.");
        await EnsureWritableAsync(System.IO.Path.GetDirectoryName(currentBundle)!);

        var extract = System.IO.Path.Combine(root, "extracted");
        Directory.CreateDirectory(extract);
        var ditto = new ProcessStartInfo("/usr/bin/ditto") { UseShellExecute = false, CreateNoWindow = true };
        ditto.ArgumentList.Add("-x");
        ditto.ArgumentList.Add("-k");
        ditto.ArgumentList.Add(archivePath);
        ditto.ArgumentList.Add(extract);
        using (var process = Process.Start(ditto) ?? throw new InvalidOperationException("Could not start the macOS archive extractor."))
        {
            await process.WaitForExitAsync();
            if (process.ExitCode != 0) throw new InvalidDataException("The macOS update archive could not be unpacked.");
        }
        var stagedBundle = Directory.EnumerateDirectories(extract, "ShutterSight.app", SearchOption.AllDirectories).FirstOrDefault();
        if (stagedBundle is null || !File.Exists(System.IO.Path.Combine(stagedBundle, "Contents", "MacOS", "ShutterSight")))
            throw new InvalidDataException("The update archive does not contain a valid ShutterSight macOS app bundle.");

        var scriptPath = System.IO.Path.Combine(root, "install-update.sh");
        var nextBundle = currentBundle + ".new";
        var backupBundle = currentBundle + ".old";
        var script = string.Join("\n", new[]
        {
            "#!/bin/sh",
            $"APP_PID={Environment.ProcessId}",
            "while kill -0 \"$APP_PID\" 2>/dev/null; do sleep 1; done",
            $"rm -rf {ShellQuote(nextBundle)} {ShellQuote(backupBundle)}",
            $"ditto {ShellQuote(stagedBundle)} {ShellQuote(nextBundle)} || exit 1",
            $"mv {ShellQuote(currentBundle)} {ShellQuote(backupBundle)} || exit 1",
            $"mv {ShellQuote(nextBundle)} {ShellQuote(currentBundle)} || {{ mv {ShellQuote(backupBundle)} {ShellQuote(currentBundle)}; exit 1; }}",
            $"open {ShellQuote(currentBundle)}",
            $"rm -rf {ShellQuote(backupBundle)}"
        });
        await File.WriteAllTextAsync(scriptPath, script, new UTF8Encoding(false));
        if (OperatingSystem.IsMacOS())
            File.SetUnixFileMode(scriptPath, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        StartProcess("/bin/sh", scriptPath);
    }

    private static async Task EnsureWritableAsync(string directory)
    {
        var probe = System.IO.Path.Combine(directory, ".shuttersight-write-test-" + Guid.NewGuid().ToString("N"));
        try
        {
            await File.WriteAllTextAsync(probe, "test");
            File.Delete(probe);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new UnauthorizedAccessException("ShutterSight cannot update itself in this folder. Move it to a folder you can write to and try again.", ex);
        }
    }

    private static string? CurrentAssetSuffix()
    {
        if (OperatingSystem.IsWindows() && RuntimeInformation.ProcessArchitecture == Architecture.X64) return "win-x64.zip";
        if (OperatingSystem.IsMacOS() && RuntimeInformation.ProcessArchitecture == Architecture.Arm64) return "mac-arm64.zip";
        if (OperatingSystem.IsMacOS() && RuntimeInformation.ProcessArchitecture == Architecture.X64) return "mac-x64.zip";
        return null;
    }

    private static string? FindAppBundle(string executablePath)
    {
        for (var directory = new DirectoryInfo(System.IO.Path.GetDirectoryName(executablePath)!); directory is not null; directory = directory.Parent)
            if (directory.Name.EndsWith(".app", StringComparison.OrdinalIgnoreCase)) return directory.FullName;
        return null;
    }

    private static string ShellQuote(string value) => "'" + value.Replace("'", "'\\''", StringComparison.Ordinal) + "'";

    private static void StartProcess(string fileName, params string[] args)
    {
        var info = new ProcessStartInfo(fileName) { UseShellExecute = false, CreateNoWindow = true };
        foreach (var argument in args) info.ArgumentList.Add(argument);
        if (Process.Start(info) is null) throw new InvalidOperationException("The update installer could not be started.");
    }

    private sealed class GitHubRelease
    {
        [JsonPropertyName("tag_name")] public string? TagName { get; set; }
        [JsonPropertyName("body")] public string? Body { get; set; }
        [JsonPropertyName("assets")] public List<GitHubAsset>? Assets { get; set; }
    }

    private sealed class GitHubAsset
    {
        [JsonPropertyName("name")] public string Name { get; set; } = "";
        [JsonPropertyName("browser_download_url")] public string BrowserDownloadUrl { get; set; } = "";
    }
}
