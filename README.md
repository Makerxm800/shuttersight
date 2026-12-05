# ShutterSight

A polished, private C# photo viewer for Windows and macOS. Browse a local photo folder, search and sort your library, save favorites, and view photos with smooth navigation, rotation, and zoom. Your photos stay on your device.

## Download

Download the latest version from [GitHub Releases](https://github.com/Makerxm800/shuttersight/releases/latest):

- **Windows 10/11 (64-bit):** `ShutterSight-win-x64.zip` contains the standalone `ShutterSight.exe` and is also used by the in-app updater.
- **Mac with Apple silicon:** `ShutterSight-mac-arm64.zip`.
- **Mac with Intel:** `ShutterSight-mac-x64.zip`.

Unzip a Mac download and move `ShutterSight.app` to Applications or another writable folder. The current Mac release builds are not signed or notarized. On first launch, macOS may block the app: Control-click `ShutterSight.app`, choose **Open**, then confirm. This first-run warning will remain until the app is distributed with an Apple Developer ID signature and notarization.

## Features

- Browse a folder and its subfolders, add individual images, or scan connected local drives for photos (protected system folders are skipped; scan capped at 2,000 images per run).
- Settings for system-default, light, or dark theme; remembering the last folder; and including subfolders.
- Register as a Windows photo viewer, then choose file types in Windows Default apps.
- JPEG, PNG, BMP, GIF, TIFF, and TIF support.
- Search by filename; sort by recently modified, name, or oldest first.
- Save favorites locally in your user profile.
- Full-size viewer with next/previous navigation, rotate, and zoom.
- Keyboard shortcuts: **Ctrl+O** choose a folder, **Ctrl+F** search, **← / →** navigate, **+ / −** zoom, **Esc** close the viewer.
- Windows and macOS builds only; Mac packages are provided separately for Apple silicon and Intel.
- No ads, analytics, accounts, or photo uploads. Internet access is used only when you choose **Check for updates**.

## Updates

The **Check for updates** button queries the GitHub Releases API and selects the package for the current system and CPU architecture. This repository is currently private, so a standalone app cannot authenticate to that API; when the check is blocked, ShutterSight offers to open the releases page in your signed-in browser. The in-app updater can install a release only when its API/package is reachable. Making the repository public enables anonymous update checks, but also publishes the repository's source and history. Installation needs write access to the app folder; on macOS, launch ShutterSight from its `.app` bundle.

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

ShutterSight reads images from the folders you select and stores favorites and settings in your local user profile. It does not collect analytics or upload images. The app contacts GitHub only when you click **Check for updates** or choose to open the releases page.

## License

See [LICENSE](LICENSE).
