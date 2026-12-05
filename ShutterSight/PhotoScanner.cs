using System.IO;

namespace ShutterSight;

internal static class PhotoScanner
{
    private const int MaxPhotosPerScan = 2000;
    private static readonly HashSet<string> Extensions = new(StringComparer.OrdinalIgnoreCase)
        { ".jpg", ".jpeg", ".png", ".bmp", ".gif", ".tif", ".tiff" };
    private static readonly HashSet<string> ProtectedRootFolders = new(StringComparer.OrdinalIgnoreCase)
        { "$Recycle.Bin", "System Volume Information", "Windows", "Program Files", "Program Files (x86)", "ProgramData", "Recovery", "PerfLogs", "Library" };

    public static List<string> FindPhotos(CancellationToken cancellationToken, IProgress<string> progress)
    {
        var roots = GetRoots();
        var discovered = new List<string>();
        var directoriesVisited = 0;
        foreach (var root in roots)
        {
            cancellationToken.ThrowIfCancellationRequested();
            if (!Directory.Exists(root)) continue;
            var pending = new Stack<string>();
            pending.Push(root);
            while (pending.Count > 0 && discovered.Count < MaxPhotosPerScan)
            {
                cancellationToken.ThrowIfCancellationRequested();
                var directory = pending.Pop();
                directoriesVisited++;
                try
                {
                    foreach (var file in Directory.EnumerateFiles(directory, "*", new EnumerationOptions
                    {
                        IgnoreInaccessible = true,
                        RecurseSubdirectories = false,
                        AttributesToSkip = FileAttributes.ReparsePoint
                    }))
                    {
                        if (Extensions.Contains(System.IO.Path.GetExtension(file)))
                        {
                            discovered.Add(file);
                            if (discovered.Count >= MaxPhotosPerScan) break;
                        }
                    }

                    if (discovered.Count >= MaxPhotosPerScan) break;
                    foreach (var child in Directory.EnumerateDirectories(directory, "*", new EnumerationOptions
                    {
                        IgnoreInaccessible = true,
                        RecurseSubdirectories = false,
                        AttributesToSkip = FileAttributes.ReparsePoint
                    }))
                    {
                        cancellationToken.ThrowIfCancellationRequested();
                        if (string.Equals(directory, root, StringComparison.OrdinalIgnoreCase) &&
                            ProtectedRootFolders.Contains(System.IO.Path.GetFileName(child))) continue;
                        pending.Push(child);
                    }
                }
                catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or System.Security.SecurityException)
                {
                    // Continue past inaccessible or removable locations.
                }

                if (directoriesVisited % 80 == 0)
                    progress.Report($"Scanning {directory} · {discovered.Count:N0} images found");
            }
        }
        return discovered;
    }

    private static List<string> GetRoots()
    {
        if (OperatingSystem.IsWindows())
        {
            var roots = new List<string>();
            foreach (var drive in DriveInfo.GetDrives())
            {
                try
                {
                    if (drive.IsReady && drive.DriveType == DriveType.Fixed) roots.Add(drive.RootDirectory.FullName);
                }
                catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                {
                }
            }
            return roots;
        }

        var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        return string.IsNullOrWhiteSpace(home) ? new List<string>() : new List<string> { home };
    }
}
