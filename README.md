# ShutterSight 📷

![ShutterSight — a free, modern image viewer for Windows, macOS and Linux](docs/screenshots/hero.png)

**A free and private photo viewer — clean, lightweight, no tracking, no data collection.**

ShutterSight opens your photos big and front-and-center, the way a default
image viewer should: a slim toolbar, previous/next through the whole folder,
a thumbnail filmstrip, zoom, rotate, slideshow and full screen. It has its
own look — deep slate with a warm amber accent and Shutter Sans, an
original typeface drawn from scratch just for ShutterSight, the same on
every platform — and one promise: your photos
never leave your device.

- 💰 **Completely free, forever** — for everyone, under the MIT license
- 🔒 **100% private** — no ads, no tracking, no accounts; the only network
  use is an update check you start yourself
- ⚡ **Lightweight and fast** — a small native app (C++ / Qt 6), not a browser in a box
- 🖥️ **Windows (64-bit and 32-bit), macOS (Apple silicon + Intel) and Linux** —
  one codebase, native on every platform, including older low-end laptops

## Screenshots

| Dark theme | Dark theme + photo info |
| --- | --- |
| ![ShutterSight in dark theme](docs/screenshots/viewer-dark.png) | ![ShutterSight in dark theme with the info panel open](docs/screenshots/viewer-dark-info.png) |

| Light theme | Settings (gear popup) |
| --- | --- |
| ![ShutterSight in light theme](docs/screenshots/viewer-light.png) | ![ShutterSight settings — Appearance, Style · Optional, updates](docs/screenshots/settings.png) |

| Crimson style | Showcase video |
| --- | --- |
| ![ShutterSight in the Crimson style](docs/screenshots/viewer-crimson.png) | [▶ Watch ShutterSight browse, zoom, open Settings and go full screen](docs/shuttersight-showcase.mp4) |

| Empty state — drag photos in to start |
| --- |
| ![ShutterSight empty state — drag photos in to start](docs/screenshots/empty-state.png) |

## Features

- **Open anything, any way** — open an image, open a folder, drag & drop
  photos (or a whole folder) into the window, or double-click a photo in your
  file manager: ShutterSight takes the file from the command line, so it can
  be your default image viewer.
- **Browse the whole folder** — opening one photo makes its folder browsable.
  Previous/next buttons, arrow keys, mouse-wheel stepping, swipe, and a
  thumbnail **filmstrip** along the bottom (thumbnails load in the background,
  so big folders never freeze the window).
- **Zoom and pan** — fit-to-window, actual size (100%), zoom in/out buttons,
  `Ctrl` + mouse wheel zooming at the cursor, double-click to toggle, and
  drag to pan when zoomed in.
- **Rotate and flip** — rotate left/right and flip horizontally for viewing
  (your file on disk is never modified).
- **Slideshow** — plays through the folder at an interval you choose.
- **Full screen** — one key, nothing but the photo.
- **Photo info** — dimensions, format, file size, modified date and path,
  plus copy-image, show-in-folder and move-to-trash actions.
- **Animated GIFs play** — and pause with the space bar.
- **Corrupt files don't take the app down** — a broken or missing photo
  shows a clear message in the window and previous/next keep working;
  no modal dialogs stacking up, no open-then-close.
- **EXIF orientation is honoured** — portrait phone photos open upright.
- **Settings like his other apps** — a small circular gear button opens
  Settings as a popup over the viewer (close with the X, Escape, or
  clicking outside; never a tab, never a second window). Appearance is
  **Dark / Light / Device** first, then **Style · Optional** — Amber
  Slate (the original look) plus Ocean, Meadow, Sunset, Crimson, Violet,
  Graphite, Ice and Rose, each with dark and light variants, exactly one
  selected, borders and the outside window frame following the theme.
  Canvas background, slideshow interval, wrap-around, filmstrip,
  animations, mouse-wheel behaviour and remembered window size/position
  apply instantly and persist locally.
- **Smooth animations** — photos slide/fade between each other and toolbar
  buttons respond with a soft highlight (can be turned off in Settings).
- **Silent in-app update** — *Help → Check for updates* (or the button in
  Settings) asks GitHub's official API for the latest release. If a newer
  version exists, ShutterSight downloads the exact build for your
  platform and architecture (never a wrong-architecture file), verifies
  its size and SHA-256 checksum, shows progress, updates this copy in
  place and restarts — settings stay, a portable copy stays portable.
  Where a silent replace isn't possible (macOS disk image, unwritable
  folder) it says so plainly and offers the release page. Checking on
  startup is an opt-in setting, off by default.
- **Its own typeface** — Shutter Sans was drawn from scratch for
  ShutterSight (Regular, SemiBold and Bold; source in
  `tools/make_shutter_sans.py`) and is bundled with the app, so it looks
  original and the same on Windows, macOS and Linux instead of using each
  system's default font.

## Supported formats

PNG, JPEG, BMP, GIF (including animation), WebP, TIFF, SVG, ICO, AVIF,
HEIC/HEIF, JPEG XL, and the Netpbm/X11 formats (PBM, PGM, PPM, XBM, XPM) —
whatever the Qt image plugins on your platform provide.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| `←` / `→` | Previous / next photo |
| `Home` / `End` | First / last photo |
| `+` / `-` | Zoom in / out |
| `0` | Fit to window |
| `1` | Actual size (100%) |
| `Ctrl+L` / `Ctrl+R` | Rotate left / right |
| `H` | Flip horizontally |
| `Space` | Slideshow play/pause (or pause an animated GIF) |
| `F` or `F11` | Full screen |
| `Esc` | Leave full screen / stop slideshow |
| `I` | Photo info panel |
| `T` | Show/hide filmstrip |
| `Ctrl+O` | Open image |
| `Ctrl+Shift+O` | Open folder |
| `Ctrl+C` | Copy image |
| `Delete` | Move photo to trash (asks first) |

Double-click toggles between fit-to-window and zoomed-in. Drag to pan when
zoomed; swipe left/right in fit view to change photo.

## Download

Grab the latest build for your platform from the
[Releases page](https://github.com/Makerxm800/shuttersight/releases):

- **Windows 64-bit** — `ShutterSight-windows-x64.zip`, unzip and run
  `ShutterSight.exe`. Everything it needs is in the zip, including the
  Microsoft C++ runtime — no separate redistributable install.
- **Windows 32-bit** — `ShutterSight-windows-x86.zip` for older / low-end
  laptops, likewise self-contained.
- **macOS** — `ShutterSight-macos.dmg` (universal: Apple silicon + Intel),
  drag the app to Applications
  (unsigned build: first launch may need Control-click → Open)
- **Linux** — `ShutterSight-linux-x64.tar.gz`, Qt bundled in the package
  (common X11/OpenGL system libraries still required); extract and run
  `./ShutterSight`

To make ShutterSight your default viewer, right-click any photo →
*Open with* → ShutterSight → *Always* (Windows: Settings → Apps → Default
apps; macOS: Get Info → Open with → Change All).

Every code push is built, tested and startup-smoke-tested for Windows x64, Windows x86, macOS and Linux by
[GitHub Actions](.github/workflows/build.yml), which also captures fresh UI
screenshots. Pushing a `v*` tag publishes a release with all four packages.

## Build from source

You need CMake 3.21+, a C++17 compiler, and Qt 6 (Widgets + Network;
the
`qtimageformats` module adds WebP/TIFF/AVIF/HEIC support). The 32-bit Windows
build uses Qt 5.15 instead, since Qt 6 has no official 32-bit Windows
binaries — the same source builds cleanly against both.

```bash
git clone https://github.com/Makerxm800/shuttersight.git
cd shuttersight
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure   # run the unit tests
./build/ShutterSight                          # run it (ShutterSight.exe on Windows)
```

On Ubuntu/Debian: `sudo apt install qt6-base-dev qt6-image-formats-plugins cmake g++`.
On Windows/macOS, install Qt with the official installer or
[aqtinstall](https://github.com/miurahr/aqtinstall) and point CMake at it with
`-DCMAKE_PREFIX_PATH=<qt-dir>`.

## Privacy

ShutterSight does not collect, store, or share any of your data. There are no
analytics, no ads, and no accounts. Your photos and your settings stay on
your device.

The app makes exactly one kind of network request, and only when you ask:
**Check for updates** queries GitHub's official API
(`api.github.com/repos/Makerxm800/shuttersight/releases/latest`) to see
whether a newer release exists, and — only when you choose Download and
install — downloads that release's package for your platform from GitHub,
verifies it, and updates this copy in place. It sends no information
about you or your photos. Checking automatically on startup is an opt-in
setting and is off by default. Everything else works fully offline.

## Contributing

Issues and pull requests are welcome. Please keep changes in the spirit of
the app: clean, lightweight, private, and free for everyone. Run the tests
(`ctest`) before opening a pull request — CI builds Windows x64, Windows x86, macOS and Linux
and must stay green with zero warnings.

## License

Free for everyone under the [MIT License](LICENSE). Use it, share it, build
on it.

The bundled **Shutter Sans** typeface is an original work created for
ShutterSight — every letter drawn from scratch, not based on any existing
font. It is free to use and redistribute; see
[assets/fonts/LICENSE.txt](assets/fonts/LICENSE.txt).

---

Made with ❤️ — your photos stay yours.
