<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="./docs/assets/hero-banner-dark.svg" />
    <source media="(prefers-color-scheme: light)" srcset="./docs/assets/hero-banner-light.svg" />
    <img alt="mpv for VideoLAN" src="./docs/assets/hero-banner-dark.svg" width="100%" />
  </picture>

  <h1>mpv for VideoLAN (<code>vlc-mpv</code>)</h1>
  <p><strong>Authentic VLC 3.x Qt desktop interface powered by the libmpv playback engine, built for Windows x64.</strong></p>

  <p>
    <a href="https://github.com/edwinjosephshiju/vlc-mpv/releases/tag/20270101"><img src="https://img.shields.io/github/v/release/edwinjosephshiju/vlc-mpv?include_prereleases&style=flat-square&color=8b2fa0&label=release" alt="Release" /></a>
    <img src="https://img.shields.io/badge/platform-Windows%20x64-6b21a8?style=flat-square" alt="Windows x64" />
    <img src="https://img.shields.io/badge/VLC%20UI-3.0.25-7e22ce?style=flat-square" alt="VLC UI 3.0.25" />
    <img src="https://img.shields.io/badge/libmpv-0.42.0-581c87?style=flat-square" alt="libmpv 0.42.0" />
    <a href="./installer/LICENSE.txt"><img src="https://img.shields.io/badge/license-GPLv2%2B-4c1d95?style=flat-square" alt="License GPLv2+" /></a>
  </p>

  <p>
    <a href="#quick-start">Quick Start</a> •
    <a href="#preview">Preview</a> •
    <a href="#features">Features</a> •
    <a href="#architecture">Architecture</a> •
    <a href="#build-from-source">Build from Source</a> •
    <a href="#keyboard-shortcuts">Shortcuts</a>
  </p>
</div>

`vlc-mpv` keeps VLC 3.0.25's familiar Qt menus, Effects & Filters, fullscreen controller, preferences dialog, and keyboard shortcuts intact while replacing VLC's backend with `libmpv` 0.42.0 through a self-contained C/C++ compatibility shim.

## Preview

<p align="center">
  <a href="./docs/assets/promo.mp4">
    <img src="./docs/assets/promo.gif" alt="mpv for VideoLAN promo video — VLC 3.0.25 Qt UI powered by libmpv 0.42.0" width="100%" />
  </a>
  <br />
  <sub><strong>15-second Promo</strong> — click to watch/download the HD MP4 (<a href="./docs/assets/promo.mp4">1280×720 @ 30 fps</a>)</sub>
</p>

<table>
  <tr>
    <td align="center" width="50%">
      <img src="./docs/assets/prefs-mpv-engine.png" alt="Integrated mpv Engine tab in Simple Preferences" />
      <br /><sub><strong>Integrated Preferences</strong> — 7th <em>mpv Engine</em> tab alongside VLC's 6 panels</sub>
    </td>
    <td align="center" width="50%">
      <img src="./docs/assets/glsl-shaders.png" alt="GLSL Shaders manager inside Plugins and extensions" />
      <br /><sub><strong>GLSL Shaders Manager</strong> — inside <em>Tools → Plugins and extensions</em></sub>
    </td>
  </tr>
  <tr>
    <td align="center" colspan="2">
      <img src="./docs/assets/codec-info.png" alt="Live Codec Information populated from libmpv" width="68%" />
      <br /><sub><strong>Live Media & Codec Information</strong> — stream metadata, decoders, and container stats read directly from <code>libmpv</code></sub>
    </td>
  </tr>
</table>

## Quick Start

### Option 1 — Standalone Windows Installer (Recommended)

No MSYS2 or developer tools required. The installer bundles `vlc-mpv.exe`, Qt5 plugins, `libmpv-2.dll`, and all 150 runtime DLLs.

1. Download **`vlc-mpv-0.1-win64.exe`** (68.4 MB) from the [latest release (`20270101`)](https://github.com/edwinjosephshiju/vlc-mpv/releases/tag/20270101).
2. Run the setup wizard and choose optional shortcuts, Explorer context menu (*Play with mpv for VideoLAN*), and `Open with` file associations.
3. Launch **mpv for VideoLAN** from the Start Menu or Desktop.

> [!NOTE]
> Installer SHA-256: `5ed297e497ef955b441bb25ffa8ebe019b7c95b809eb3acdb862e891335c7d36`

### Option 2 — Build from Source

Prerequisites: **Windows 10/11 (64-bit)** and **MSYS2** (`C:\msys64`) with UCRT64 packages installed:

```bash
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-qt5-base \
  mingw-w64-ucrt-x86_64-qt5-svg \
  mingw-w64-ucrt-x86_64-mpv \
  mingw-w64-ucrt-x86_64-nsis
```

Clone, configure, build, and run:

```powershell
git clone https://github.com/edwinjosephshiju/vlc-mpv.git
cd vlc-mpv

$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
cmake -B build -G Ninja
cmake --build build -j 8

# Launch with MSYS2 runtime on PATH
.\launch.bat
```

## Features

| Area | What You Get |
| :--- | :--- |
| **VLC 3.x UI/UX** | Original Qt 5 menus (`Media`, `Playback`, `Audio`, `Video`, `Subtitle`, `Tools`, `View`, `Help`), Effects & Filters, purple-cone icons, and true edge-to-edge video fullscreen with floating controller |
| **NVIDIA RTX VSR & HDR** | Automatic DXGI GPU detection; enables `d3d11vpp` RTX Video Super Resolution (smart-scaled to display) and optional RTX Video HDR under `Video → RTX / mpv Rendering` |
| **Unified Preferences** | Everyday mpv options integrated into VLC's 6 Simple panels (dead VLC-only stubs hidden), a 7th **`mpv Engine`** tab with the mpv logo (`Ctrl+Alt+P`), and a populated **`All` (Advanced)** tree |
| **GLSL Shaders** | Checkable `.glsl` / `.hook` shader manager inside `Tools → Plugins and extensions` with live reload, persistent config (`mpv-glsl-shaders`), and a catalog linking Anime4K, ArtCNN, FSRCNNX, KrigBilateral, SSimSuperRes, SSimDownscaler, RAVU, and Adaptive Sharpen |
| **Media, Codec & Stats** | `Ctrl+I` / `Ctrl+J` show live stream metadata, container/decoder details, active GLSL shaders, RTX VSR status, and ticking playback statistics directly from `libmpv` |
| **Continue Watching** | Saves playback position automatically and shows VLC's native resume prompt banner on reopen |
| **OSD & Themes** | Native `libmpv` OSD bars on seek, volume, mute, and speed changes; Light / Dark palette via VLC's built-in `Use a dark palette` checkbox plus optional `Follow Windows system theme` |
| **Tools & Diagnostics** | `Tools → mpv Tools` provides OSD Stats Overlay (`Shift+I`), Live Stats Window (`Ctrl+Shift+I`), Command Console (`` ` ``), and `Open mpv.conf...` |

## Upstream Versions

| Component | Version | Reference |
| :--- | :--- | :--- |
| VLC Qt UI Source | `3.0.25` | `3.0.x` branch (commit `75cd676`) |
| mpv Source | `0.42.0` | `MPV_VERSION: 0.42.0-UNKNOWN` (commit `26d96d4`) |
| Bundled `libmpv` | `0.42.0-2` | MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-mpv` |
| Bundled Qt 5 | `5.15.19+kde+r96-4` | MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-qt5-base` |
| Installer Compiler | `3.13-3` | MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-nsis` |

## Architecture

Instead of linking against `libvlc`, `vlc-mpv` compiles VLC's Qt interface directly against a lightweight compatibility shim that translates VLC variables, configuration calls, input events, and menu actions into `libmpv` commands and properties.

```mermaid
flowchart LR
    UI["VLC 3.0.25 Qt UI (ui/)"] --> SHIM["VLC Core Shim (shim/src/vlc_core_shim.cpp)"]
    APP["App Features & Shortcuts (src/)"] --> SHIM
    APP --> ENG["MpvEngine (shim/src/mpv_engine.cpp)"]
    SHIM --> ENG
    ENG --> LIBMPV["libmpv 0.42.0 (d3d11 / gpu-next)"]
    LIBMPV --> GPU["DXGI GPU / NVIDIA RTX VSR / GLSL Shaders"]
    SHIM --> CFG["%APPDATA%/vlc-mpv (vlc-mpv.ini & shaders/)"]
```

<details>
<summary><strong>Repository Structure</strong></summary>

```text
vlc-mpv/
├── CMakeLists.txt                   # CMake + Ninja build (excludes ui/qt.cpp & vlm)
├── launch.bat                       # Runs build/vlc-mpv.exe with MSYS2 on PATH
├── audio_filter/equalizer_presets.h # Equalizer preset table from VLC 3.x
├── docs/assets/                     # README hero SVGs and verified screenshots
├── installer/
│   ├── vlc-mpv.nsi                  # NSIS MUI2 installer & uninstaller script
│   ├── build_installer.ps1          # Bundles DLLs/plugins, smoke-tests, compiles installer
│   ├── LICENSE.txt                  # GPLv2 license text
│   └── README.txt                   # Bundled installer readme
├── share/icons/                     # Purple-cone icons & embedded vlc-mpv.ico
├── shim/
│   ├── include/                     # VLC-API compatibility headers
│   └── src/
│       ├── vlc_core_shim.cpp        # Object/var/config store + All Preferences tree
│       └── mpv_engine.{hpp,cpp}     # libmpv backend, RTX VSR, OSD, metadata, GLSL shaders
├── src/
│   ├── main.cpp                     # Application entry point & AppUserModelID setup
│   ├── app_features.{hpp,cpp}       # Theme, VLC 3.x shortcuts, Video/Audio/Tools menu hooks
│   └── mpv_features_dialog.{hpp,cpp}# mpv Engine tab, Live Stats, Console, GLSL Shaders tab
└── ui/                              # Copied VLC 3.0.25 Qt interface (modules/gui/qt/)
```

</details>

## Keyboard Shortcuts

<details>
<summary><strong>Expand VLC 3.x + mpv Shortcut Reference</strong></summary>

| Shortcut | Action |
| :--- | :--- |
| `F` / Double-Click | Toggle video fullscreen (VLC floating controller) |
| `Esc` / `F11` | Exit fullscreen / Toggle interface fullscreen |
| `Space` | Play / Pause |
| `Left` / `Right` | Seek −5 s / +5 s (with native mpv OSD bar) |
| `Shift` / `Alt` / `Ctrl` / `Ctrl+Alt` + `Left`/`Right` | Jump ±3 s / ±10 s / ±60 s / ±300 s |
| `Up` / `Down` (or Mouse Wheel) | Volume +5% / −5% (with native mpv OSD bar) |
| `M` | Mute / Unmute |
| `+` / `-` / `=` / `]` / `[` | Speed faster / slower / 1.0x / fine ±0.1x |
| `S` / `Shift+S` | Stop / Take snapshot |
| `N` / `P` (`+Shift`) | Next / Previous item (or chapter) |
| `E` / `T` / `L` / `R` | Frame step / Show time OSD / Cycle loop / Toggle random |
| `B` / `Shift+A` | Cycle audio track / audio device |
| `V` / `Shift+V` / `Alt+V` | Cycle / Toggle / Reverse subtitle track |
| `J` / `K` and `G` / `H` | Audio delay ±50 ms and Subtitle delay ±50 ms |
| `A` / `C` / `O` / `D` / `Z` | Cycle aspect ratio / crop / autoscale / deinterlace / zoom |
| `Alt+1` / `2` / `3` / `4` | Zoom 1:4 / 1:2 / 1:1 / 2:1 |
| `Alt+R` / `C` / `D` / `F` (`+Shift`) | Pixel crop / uncrop top / bottom / left / right |
| `Ctrl+P` / `Ctrl+Alt+P` | Preferences (Interface) / Preferences (**mpv Engine** tab) |
| `Ctrl+I` / `Ctrl+J` / `Ctrl+E` | Media Info / Codec Info / Effects & Filters |
| `Ctrl+Alt+V` / `Ctrl+D` | Toggle NVIDIA RTX VSR / Toggle Dark Mode |
| `Shift+I` / `Ctrl+Shift+I` / `` ` `` | mpv OSD Stats / Live Stats Window / Command Console |

</details>

## Building the Windows Installer

After building `build/vlc-mpv.exe`, generate a standalone `dist/` folder and NSIS `.exe` installer:

```powershell
.\installer\build_installer.ps1 -Version "1.0.0"
```

The script resolves all UCRT64 DLL dependencies recursively via `ldd`, copies required Qt5 plugins, writes `qt.conf`, generates the purple-cone MUI2 bitmaps, smoke-tests `dist\vlc-mpv.exe` with MSYS2 stripped from `PATH`, and outputs `installer\output\vlc-mpv-1.0.0-win64.exe`.

## Configuration & User Data

| Path | Purpose |
| :--- | :--- |
| `%APPDATA%\vlc-mpv\vlc-mpv.ini` | Player preferences, theme, RTX VSR, and active GLSL shaders |
| `%APPDATA%\vlc-mpv\vlc-qt-interface.ini` | Window layout and Continue Watching timestamps |
| `%APPDATA%\vlc-mpv\mpv.conf` | Optional custom `mpv` config (editable via `Tools → mpv Tools → Open mpv.conf...`) |
| `%APPDATA%\vlc-mpv\shaders\` | Drop `.glsl` / `.hook` shaders here to toggle them in `Tools → Plugins and extensions` |

> [!TIP]
> The `Addons Manager` and `Active Extensions` tabs inside `Tools → Plugins and extensions` are intentionally preserved for future Lua/JS extension support (such as `uosc`, `thumbfast`, `autoload`, and `sponsorblock`).

## License & Attribution

Licensed under the **GNU General Public License v2 or later (GPLv2+)** — see [installer/LICENSE.txt](./installer/LICENSE.txt).

Built on the open-source work of [VideoLAN (VLC)](https://www.videolan.org/) and [mpv](https://mpv.io/).
