using Avalonia.Media.Imaging;
using System.IO;

namespace ShutterSight;

internal sealed class PhotoItem
{
    public PhotoItem(string path, Bitmap preview, bool isFavorite)
    {
        Path = path;
        Preview = preview;
        IsFavorite = isFavorite;
        Name = System.IO.Path.GetFileNameWithoutExtension(path);
        var info = new FileInfo(path);
        Details = $"{FormatSize(info.Length)}  ·  {info.LastWriteTime:MMM d, yyyy}";
        ModifiedAt = info.LastWriteTime;
    }

    public string Path { get; }
    public string Name { get; }
    public string Details { get; }
    public DateTime ModifiedAt { get; }
    public Bitmap Preview { get; }
    public bool IsFavorite { get; set; }

    private static string FormatSize(long bytes) => bytes switch
    {
        < 1024 => $"{bytes} B",
        < 1024 * 1024 => $"{bytes / 1024d:0.#} KB",
        _ => $"{bytes / (1024d * 1024d):0.#} MB"
    };
}
