# ShutterSight

A polished, private C# photo viewer for Windows and macOS. Browse a local photo folder, search and sort your library, save favorites, and view photos with smooth navigation, rotation, and zoom. Your photos stay on your device.

## Download

Download the latest version from [GitHub Releases](https://github.com/Makerxm800/shuttersight/releases/latest):

- **Windows 10/11 (64-bit):** `ShutterSight-win-x64.zip` contains the standalone `ShutterSight.exe` and is also used by the in-app updater.
- **Mac with Apple silicon:** `ShutterSight-mac-arm64.zip`.
- **Mac with Intel:** `ShutterSight-mac-x64.zip`.

Unzip a Mac download and move `ShutterSight.app` to Applications or another writable folder. The current Mac release builds are not signed or notarized. On first launch, macOS may block the app: Control-click `ShutterSight.app`, choose **Open**, then confirm. This first-run warning will remain until the app is distributed with an Apple Developer ID signature and notarization.

## Features

- Browse a folder and its subfolders, or add individual images.
- JPEG, PNG, BMP, GIF, TIFF, and TIF support.
- Search by filename; sort by recently modified, name, or oldest first.
- Save favorites locally in your user profile.
- Full-size viewer with next/previous navigation, rotate, and zoom.
- Keyboard shortcuts: **Ctrl+O** choose a folder, **Ctrl+F** search, **← / →** navigate, **+ / −** zoom, **Esc** close the viewer.
- Windows and macOS builds only; Mac packages are provided separately for Apple silicon and Intel.
- No ads, analytics, accounts, or photo uploads. Internet access is used only when you choose **Check for updates**.

## Updates

Choose **Check for updates** in the app to query this repository's latest GitHub release. ShutterSight checks for the package matching the current system and CPU architecture. If a newer release is available, it can download and install the Windows executable or replace the Mac app bundle, then restart. Installation needs write access to the folder containing the app. On macOS, launch ShutterSight from its `.app` bundle for in-app updates to work.

## Build from source

Requirements: .NET 8 SDK and internet access to restore the Avalonia packages.

Windows x64:

```powershell
dotnet publish .\ShutterSight\ShutterSight.csproj -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true
```

macOS (run on a Mac):

```bash
dotnet publish ShutterSight/ShutterSight.csproj -c Release -r osx-arm64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true
# For an Intel Mac, use -r osx-x64 instead.
```

GitHub Actions builds Windows x64 plus both Mac architectures on pushes and pull requests. Publishing a `v*` tag creates a GitHub release with all three packages.

## Privacy

ShutterSight reads images from the folders you select and stores favorites in your local user profile. It does not collect analytics or upload images. The updater contacts the public GitHub Releases API only when you click **Check for updates**; downloads are from this repository's releases.

## License

See [LICENSE](LICENSE).
