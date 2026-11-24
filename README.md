# Drempels Redux v2.0

Native x64 Win32 modernization of Ryan M. Geiss's Drempels 1.5. The new application is built from `modern/`, with its icon and bundled textures in `resources/`. The legacy `drempels/` and `drempels_scr/` folders are optional historical references and can be removed without affecting building, testing, packaging, or running the modern application.

Modifications © 2026 MorpheusUK. All rights reserved, subject to GNU GPL v3.0. Originally created by Ryan M. Geiss; original Drempels © 2000–2005 Ryan M. Geiss. See [licensing and attribution](LICENSE.md) and the full GPL v3 text in [COPYING](COPYING).

The seven original animation behaviours are preserved in portable C++. Cubic interpolation, wrapped texture sampling, texture transitions, and motion-blur feedback run on the CPU. Direct3D 11 uploads and scales the result; GDI is the fallback. There is no DirectDraw dependency and no handwritten assembly in the modern build.

## Build and test

Requirements: Windows 11 x64, Visual Studio 2022 Desktop development with C++, a Windows SDK, and CMake 3.24 or newer. The provided preset uses the local darkmodelib checkout at `I:/darkmodelib` without modifying it.

```powershell
cmake --preset windows-x64
cmake --build --preset release
ctest --preset release --verbose
```

If CMake is not on PATH, this machine's copy is at:

```text
C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin
```

To select a different darkmodelib checkout:

```powershell
cmake --preset windows-x64 -D DARKMODELIB_ROOT=I:/darkmodelib
```

The build preset uses a single MSBuild node, which also avoids worker-node startup problems encountered in the restricted development environment. Both the application and darkmodelib use the static C++ runtime. The application depends on Windows-supplied DLLs, including the D3D shader compiler.

Outputs are `build/Release/DrempelsRedux.exe`, `DrempelsRedux.scr`, and the `textures` folder. Create a portable installation with:

```powershell
cmake --install build --config Release --prefix out/DrempelsRedux
```

Keep the screensaver launcher beside the executable. It launches that executable by absolute path. Installation does not change the selected Windows screensaver or configure automatic startup.

### Installation wizard

With Inno Setup 7 installed, build a per-user installation wizard using:

```powershell
cmake --preset windows-x64
cmake --build --preset installer
```

The compiler is discovered in `C:\Program Files\Inno Setup 7` or `C:\Program Files\Inno Setup`; a different location can be supplied with `-D INNO_SETUP_COMPILER="C:/path/to/ISCC.exe"` when configuring. The script is `installer/DrempelsRedux.iss`, using `WizardStyle=modern dynamic` and the application icon. The output is `build/installer/DrempelsRedux-2.0.0-Setup-x64.exe`.

The wizard installs the executable, adjacent screensaver launcher, 17 bundled textures, documentation, GPL text, and third-party licence notices. It creates Start menu shortcuts, offers an optional desktop shortcut, and supplies an uninstaller. Each launch offers a per-user installation without elevation or an all-users installation with elevation, rather than reusing the previous scope silently. The **Register the screensaver with Windows (requires all-users installation)** task is always visible. Selecting it in per-user mode displays instructions and prevents installation until the task is cleared or Setup is relaunched in all-users mode; silent installs enforce the same requirement. Registration installs a small launcher in the Windows system directory and an administrator-owned installation-path registry entry; uninstall removes both. The application and textures remain in the application folder. Per-user installs keep the adjacent launcher and shortcut but cannot add a system-directory entry to the Windows saver list. Installation does not select or enable a saver, change its timeout/password settings, or enable automatic startup. Tests, logs, source trees, and build libraries are excluded from the runtime installer. See `LICENSE.md` for Corresponding Source obligations when distributing binaries.

## Use

Launch `DrempelsRedux.exe`. Press **F1** for settings, or use the notification-area icon. Settings provide windowed, borderless fullscreen, and desktop-wallpaper modes; monitor selection; rendering resolution; 30/60/120 FPS; texture resolution; motion blur; texture-edge blending; and system/dark/light appearance through darkmodelib.

**120 FPS:** choose `120 FPS (display capped)` in the frame-rate setting. The monitor list and status text report the active Windows refresh rate and effective frame-rate limit. The limit uses the current display mode (including fractional modes such as 119.88 Hz), not the monitor's advertised maximum: a 60 Hz mode caps the request at 60 FPS; a 120 Hz mode permits 120 FPS; 240/350 Hz modes still cap this option at 120 FPS. Moving a window to another monitor follows that monitor, and Windows display-mode changes refresh the limit. The default remains 30 FPS. Press `F` to display measured FPS, the limit, and CPU timing in the title bar. V-sync remains enabled; the application does not change the refresh rate, enable tearing, or force FreeSync settings.

At 640 x 360 on the development machine's active 120 Hz display, short fullscreen and desktop tests measured approximately 119.6 FPS with 5.9 ms CPU rendering per frame. Higher internal resolutions and image transitions can reduce the achieved rate. Feedback blending retains floating-point precision so its elapsed-time response stays consistent at 30, 60, and 120 FPS.

The **About...** button in settings displays v2.0, both copyright notices, the GPL permissions and warranty notice, and a button to open the bundled licence. Both executable files also contain Windows product/version metadata for Drempels Redux v2.0 (file version 2.0.0.0).

On a 2560 x 1440 monitor, the default internal resolution is 640 x 360 in fullscreen/desktop mode, scaled by the GPU. Windowed rendering follows the client area's aspect ratio. Higher internal resolutions are available, but increase CPU use substantially. Native resolution is an explicit quality option, not the default. Source images can retain up to 2048 pixels on their longest dimension.

Textures: JPEG, BMP, PNG, TIFF (Windows Imaging Component), and raw/RLE true-colour TGA. The selected folder and numbered subfolders `1` through `9` form one shuffled texture collection. Unreadable files are skipped, and a built-in texture keeps the application usable with an empty folder. Folder changes, high/low sampling quality, zoom, and behaviour lock are supported; the old numbered-folder switching interface and overlay-specific controls are not carried into the new settings dialog.

Keyboard controls:

| Key | Action |
| --- | --- |
| F1 / H | Settings / keyboard help |
| F11 | Toggle borderless fullscreen |
| Esc | Leave fullscreen; otherwise exit |
| Space / R | Next texture / randomize behaviour and texture |
| P / T / B | Pause / lock texture / lock behaviour |
| Q | Toggle bilinear/nearest texture sampling |
| + / - | Increase/decrease motion blur |
| J / K | Zoom out/in |
| U / I | Slow down/speed up |
| F | Show CPU frame timing and texture name in window title |
| F5 | Refresh texture collection |

Desktop mode uses the tray icon rather than intercepting desktop clicks. It pauses behind fullscreen-sized applications on the chosen monitor, while locked, while suspended, or while the display is off. The wallpaper window is recreated if destroyed with its shell host; a separate hidden controller keeps notifications and tray controls alive. If attachment is unavailable, a normal window is used and desktop attachment is retried. The existing wallpaper and desktop colours are never replaced in the registry.

Settings are stored under `HKCU\Software\Drempels\Modern`, separately from the legacy application's settings. No administrator privileges are needed to run the application. Diagnostics go to `DrempelsRedux.log` beside the executable when writable.

Command-line options:

```text
/c                   Settings
/s                   Screensaver; exit on user input
/p HWND              Screensaver preview (also /p:HWND)
/windowed            Override saved mode for this launch
/fullscreen          Borderless fullscreen
/desktop             Animated desktop on the selected monitor
/gdi                 Force GDI presentation
/fps 30|60|120       Override requested frame rate for this launch (display capped)
/dark or /light      Override saved appearance for this launch
/smoke-test          Render for three seconds and exit; ignores desktop occlusion
/capture FILE.png    Save the internal CPU frame on smoke-test/benchmark completion
/benchmark           Measure CPU rendering at four resolutions, log results, and exit
```

`DrempelsRedux.scr` forwards Windows screensaver arguments; launching it without arguments opens configuration. The current implementation renders on the selected monitor, rather than independently on every connected display.

## Validation and limitations

The vendored test framework is **doctest 2.4.11**. `renderer_tests` checks sampling/wrapping, blending, transitions, deterministic animation, small/odd render dimensions, invalid inputs, TGA decoding, and agreement between Hermite interpolation and the original `fCubicInterp` polynomial. `host_tests` exercises invalid preview handles and a real pointer-sized preview parent. These tests protect the portable implementation; they do not establish bit-for-bit equivalence with the old MMX rasterizer.

Release checks on the development machine: both CTest suites pass; dark/light dialogs were visually inspected; Direct3D 11 desktop and forced-GDI windowed smoke tests each produced approximately 30 FPS. Representative CPU timings were 8.5 ms at 640 x 360, 18.8 ms at 960 x 540, 32.7 ms at 1280 x 720, and 128 ms at 2560 x 1440. These are short local measurements, not performance guarantees.

The desktop code detects both the older WorkerW arrangement and newer layered Progman arrangements. Windows shell internals are undocumented and may change. Real Explorer restarts, physical sleep/wake, lock/unlock, monitor unplugging, and HDR toggling remain manual acceptance checks; they were not forced on the user's working session. Output is ordinary SDR BGRA and relies on Windows composition on HDR desktops, rather than producing native HDR content.

## Attribution

Drempels was created by Ryan M. Geiss and released under the GNU GPL; its original notice is preserved in `modern/Drempels-notice.txt` and the modern renderer. The modern effect grid is derived from the historical `drempels/main.cpp` and its interpolation reference from `drempels/gpoly.cpp`; these paths describe provenance, not build dependencies. The port removes integer quantization and adjusts feedback persistence for elapsed time; exact pixel equality with the historical assembly renderer is not claimed.

darkmodelib is linked statically from the configured checkout; its MPL-2.0 and MIT notices are included in portable installations. doctest's MIT notice is in `third_party/doctest/LICENSE.txt` and included with installations. No darkmodelib demo, updater, web runtime, or third-party graphics runtime is shipped.
