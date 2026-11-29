# Drempels Redux

**An animated wallpaper and screensaver for Windows 11.**

Drempels Redux brings Ryan M. Geiss's classic Drempels effects to modern Windows. It turns still images into flowing, psychedelic patterns that you can enjoy on your desktop, in a normal window, or as a fullscreen screensaver.

Version **2.0.1** is a native 64-bit Win32 application. It preserves the original animation behaviours while replacing the legacy assembly and DirectDraw display code with portable C++ and Direct3D 11.

## Features

- **Three display modes:** windowed, borderless fullscreen, and animated desktop wallpaper.
- **The original visual character:** seven animation behaviours, texture transitions, adjustable motion blur, zoom, and animation speed.
- **Your own images:** JPEG, PNG, BMP, TIFF, and true-colour TGA, with 17 bundled textures to get started.
- **Adjustable quality:** choose the internal rendering resolution and texture size independently of your monitor's resolution.
- **30, 60, or 120 FPS:** the requested rate is capped to the monitor's active Windows refresh rate.
- **A native interface:** light, dark, or Windows-following themes using [darkmodelib](https://github.com/ozone10/win32-darkmodelib).
- **Desktop pause handling:** pauses behind fullscreen-sized applications, while locked or suspended, and when the display is off.
- **Installer and portable builds:** optional Windows screensaver registration through the installer, plus a GDI display fallback.

## Requirements

- Windows 11, 64-bit x64.
- A Direct3D 11-capable graphics device is recommended. A GDI fallback is available.
- Administrator approval is needed only for an all-users installation and Windows screensaver registration. Ordinary use and per-user installation do not require it.

## Getting started

Check this repository's **Releases** section for published binary packages, or [build from source](#build-from-source).

### Installer

Run `DrempelsRedux-2.0.1-Setup-x64.exe` and choose a per-user or all-users installation.

To make Drempels Redux appear in Windows **Screen Saver Settings**, choose **Install for all users**, then select **Register the screensaver with Windows**. Registration makes it available for selection; it does not automatically enable it or change your timeout or password settings. Select and configure it yourself in Windows Screen Saver Settings after installation.

The registration checkbox is also visible in per-user mode, but selecting it requires restarting Setup in all-users mode. Uninstall removes the installed system launcher and its registration.

### Portable build

Extract the complete portable package and run `DrempelsRedux.exe`. Keep its `textures` and `licenses` folders, documentation, and adjacent `DrempelsRedux.scr` launcher together.

No installation is required. However, preferences are saved in the current user's Windows registry, so settings do not travel with the folder. The portable launcher is not automatically added to Windows' screensaver list.

### First launch

Press **F1** for settings. Choose a display mode, texture folder, monitor, rendering quality, and frame rate. In desktop mode, use the notification-area icon to open settings, pause playback, change modes, or exit.

| Key | Action |
| --- | --- |
| F1 / H | Settings / keyboard help |
| F11 | Toggle borderless fullscreen |
| Esc | Leave fullscreen, or exit when windowed |
| Space | Load another texture |
| P | Pause or resume |
| F | Show measured FPS and CPU frame timing in the window title |

See the [usage guide](docs/USAGE.md) for all controls, image formats, command-line options, and troubleshooting.

## Quality and frame rate

Start with the default **30 FPS** and low internal rendering resolution. Increase quality or frame rate to suit your hardware. The CPU creates the animation and the GPU scales it to the display, so a 1440p monitor does not require the effects to be rendered at native 1440p.

For a high-refresh display, select **120 FPS (display capped)**. A monitor running at 60 Hz limits it to 60 FPS; a 120 Hz mode allows 120 FPS; a 240 Hz or 350 Hz mode still limits this setting to 120 FPS. The settings dialog shows the detected Windows refresh rate and effective limit.

Higher rendering resolutions and texture transitions can reduce the achieved frame rate. V-sync stays enabled; Drempels Redux does not change Windows' refresh rate or force FreeSync settings.

## Build from source

Install these prerequisites:

- Visual Studio 2022 with **Desktop development with C++** and a Windows SDK.
- **CMake 3.25 or newer** for the supplied presets.
- Git and a checkout of [darkmodelib](https://github.com/ozone10/win32-darkmodelib).
- **Inno Setup 7** if you want to build the installation wizard.

From the Drempels Redux repository root, use a Developer PowerShell with CMake on `PATH`:

```powershell
# Fetch the dependency into a sibling folder, or use an existing checkout.
git clone https://github.com/ozone10/win32-darkmodelib.git ../darkmodelib

# Override the preset's developer-specific dependency path.
cmake --preset windows-x64 -D DARKMODELIB_ROOT="../darkmodelib"
cmake --build --preset release
ctest --preset release --verbose
```

The application is built into `build/Release/`. To assemble a portable distribution:

```powershell
cmake --install build --config Release --prefix out/DrempelsRedux
```

With Inno Setup 7 installed, build the wizard with:

```powershell
cmake --build --preset installer
```

The installer is written to `build/installer/`. See the [development notes](docs/DEVELOPMENT.md) for dependency overrides, project structure, packaging, tests, and validation details.

## Current limitations

- Rendering targets one selected monitor; it does not animate every connected display independently.
- Desktop wallpaper mode relies on undocumented Windows shell behaviour and may be affected by Windows updates.
- Output is SDR, including when Windows is using an HDR desktop.
- Some recovery paths, including physical display changes and sleep/wake, still need broader testing. See the [validation notes](docs/DEVELOPMENT.md#validation-and-known-gaps).

## Reporting a problem

Include the application version, Windows version, GPU, display resolution and refresh rate, display mode, and rendering/FPS settings. Describe the steps that reproduce the problem. If available, include relevant entries from `DrempelsRedux.log`, which is written beside the executable when that folder is writable.

## Licence and credits

Drempels Redux is free software under the **GNU General Public License, version 3 only (GPL-3.0-only)**. You may use, modify, and redistribute it under that licence. See [COPYING](COPYING) for the full terms and [LICENSE.md](LICENSE.md) for attribution and third-party notices.

- Redux modifications © 2026 **MorpheusUK**. All rights reserved, subject to the GPL permissions.
- Original Drempels © 2000–2005 **Ryan M. Geiss**. This is a modified continuation of his work.
- **darkmodelib** retains its MPL-2.0/MIT licensing; **doctest** retains its MIT licensing. Their notices are preserved.

## Warranty and liability

Drempels Redux is provided **as is, without warranty**, to the extent permitted by applicable law. This includes no implied warranty of merchantability or fitness for a particular purpose. The limitation of liability in sections 15–17 of the [GNU GPL v3](COPYING) applies, subject to applicable law and any written agreement.

This summary does not add restrictions to your GPL rights or override the full licence terms.

