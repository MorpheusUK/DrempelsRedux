# Usage guide

[Back to the README](../README.md)

## Display modes

**Windowed** runs the animation in a normal resizable window. **Borderless fullscreen** fills the selected monitor without changing its display resolution. **Desktop wallpaper** places the animation behind the desktop icons; use the tray icon for controls.

The settings dialog is opened with **F1**. Its **About...** button shows the version, attribution, licence summary, and a button to open the bundled GPL text.

Desktop mode pauses when a fullscreen-sized application covers the selected monitor, while the session is locked, during suspension, or when the display is off. The application attempts to recreate its render window after losing its Windows shell host. If attachment is unavailable, it falls back to a normal window and retries. It does not replace the saved Windows wallpaper or desktop colours.

## Images and quality

Supported files are JPEG, PNG, BMP, TIFF, and 24/32-bit true-colour TGA, including raw and RLE TGA. JPEG/BMP/PNG/TIFF decoding uses Windows Imaging Component. Unreadable images are skipped; a built-in texture is used if no readable image is available at startup.

The selected texture folder and its numbered subfolders `1` through `9` form one shuffled collection. The old numbered-folder switching interface is not present in Redux.

The maximum texture dimension can be set to 256, 512, 1024, or 2048 pixels. Larger textures preserve more source detail. Edge blending can reduce visible seams when a source image wraps.

The internal frame can be 640, 960, or 1280 pixels wide, or use native display resolution, subject to renderer size limits. Height follows the display area's aspect ratio. Fullscreen/desktop mode on a 2560 × 1440 display defaults to 640 × 360; windowed rendering follows the client area.

Higher quality settings increase CPU use. For 120 FPS, start at 640 pixels wide. The FPS setting is a requested limit, not a guarantee that every frame will meet its deadline.

## Refresh-rate-aware pacing

Choose 30, 60, or 120 FPS. The default is 30. The monitor list shows the active Windows refresh rate; the status text shows the effective limit.

The cap follows the active mode rather than the display's maximum advertised capability. Fractional rates such as 119.88 Hz are retained. Windowed/preview rendering follows the monitor hosting the window; fullscreen/desktop rendering follows the chosen monitor. Windows display-mode changes refresh the limit.

V-sync is enabled. No application setting changes the monitor's refresh rate, enables tearing, or forces FreeSync. Motion-blur feedback uses floating-point precision and elapsed time to avoid frame-rate-dependent rounding drift.

## Keyboard controls

| Key | Action |
| --- | --- |
| F1 / H | Settings / keyboard help |
| F11 | Toggle borderless fullscreen |
| Esc | Leave fullscreen; otherwise exit |
| Space / R | Next texture / randomize behaviour and texture |
| P / T / B | Pause / lock texture / lock behaviour |
| Q | Toggle bilinear and nearest-neighbour texture sampling |
| + / - | Increase/decrease motion blur |
| J / K | Zoom out/in |
| U / I | Slow down/speed up |
| F | Show measured FPS, effective limit, CPU frame timing, and texture name in the title |
| F5 | Refresh the texture collection |

## Command-line options

Arguments may be combined. For example:

```powershell
.\DrempelsRedux.exe /fullscreen /fps 120
.\DrempelsRedux.exe /windowed /gdi
```

| Option | Purpose |
| --- | --- |
| `/c` | Open settings |
| `/s` | Run as a screensaver; exit on user input |
| `/p HWND` or `/p:HWND` | Embed a Windows screensaver preview |
| `/windowed` | Override the saved mode for this launch |
| `/fullscreen` | Use borderless fullscreen |
| `/desktop` | Use animated desktop mode |
| `/gdi` | Force GDI presentation |
| `/fps 30`, `/fps 60`, `/fps 120` | Override the requested, display-capped FPS for this launch |
| `/dark` or `/light` | Override the saved appearance for this launch |
| `/smoke-test` | Render for about three seconds and exit; ignores desktop occlusion |
| `/capture FILE.png` | Save the internal CPU frame when a smoke test or benchmark completes |
| `/benchmark` | Measure CPU rendering at four resolutions, write results to the log, and exit |

The adjacent `DrempelsRedux.scr` launches the application by absolute path and waits for it to exit. Running the launcher without arguments opens settings. The optional system-directory copy locates the all-users installation through its administrator-owned registry entry.

## Settings and diagnostics

Preferences are stored in `HKCU\Software\Drempels\Modern` for compatibility with earlier Redux builds. They are shared by installed and portable copies for the same Windows user. The portable package is therefore installation-free, but not a self-contained settings profile.

`DrempelsRedux.log` is written beside the executable when writable. A protected installation directory may prevent a log from being created.

If an old texture folder no longer exists, choose a new one in settings. If desktop hosting fails, use windowed/fullscreen mode and report the Windows version. To isolate presentation issues, try `/gdi`. For slow animation, lower internal rendering resolution first, then reduce texture size or FPS.

## Windows screensaver registration

Choose **Install for all users** in the wizard, then select **Register the screensaver with Windows**. Administrator approval is required for the system-directory launcher and HKLM installation-path entry. A per-user installation cannot perform this registration; Setup explains the requirement rather than silently skipping it.

Registration does not select or enable the saver, alter its timeout, change password/security settings, or configure startup. Select Drempels Redux in Windows Screen Saver Settings yourself. Uninstall removes the installed system launcher and path entry. The application currently renders on one selected monitor.

