# Development notes

[Back to the README](../README.md) · [Usage guide](USAGE.md) · [Licensing](../LICENSE.md)

## Build setup

The preset targets Visual Studio 2022, x64, Release, and uses C++20. Install the Desktop development with C++ workload and a Windows SDK. CMake 3.25 or newer is required for the preset file's schema version 6; the underlying CMake project declares 3.24 as its minimum for non-preset configuration. See the [CMake 3.25 release notes](https://cmake.org/cmake/help/v3.25/release/3.25.html).

The application compiles the source from a separate [darkmodelib checkout](https://github.com/ozone10/win32-darkmodelib). It expects `include/Darkmodelib.h` and `src/*.cpp`. The dependency is neither downloaded automatically nor modified by this build. Supply its location explicitly:

```powershell
cmake --preset windows-x64 -D DARKMODELIB_ROOT="C:/path/to/darkmodelib"
cmake --build --preset release
ctest --preset release --verbose
```

The shared preset currently contains the Redux developer's local dependency default. Override it on your machine rather than assuming that drive exists. The upstream dependency is not currently pinned to a commit, so retain the checkout used for any binary release and verify compatibility when updating it.

If CMake is not on PATH, use a Visual Studio Developer PowerShell or invoke the copy bundled under the Visual Studio installation's `Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin` directory. Use PowerShell's `&` operator with a quoted executable path. CTest is in the same directory.

Build presets use one MSBuild node and disable node reuse. This avoids worker-node startup hangs seen in the original restricted development environment. The modern application, engine, and darkmodelib use the static C++ runtime. The display implementation uses Windows-supplied DLLs, including the D3D shader compiler; no legacy DirectX 7 SDK is needed.

After moving or renaming a checkout, regenerate cached absolute paths:

```powershell
cmake --fresh --preset windows-x64 -D DARKMODELIB_ROOT="C:/path/to/darkmodelib"
```

The legacy source directories are not required. Historical paths mentioned in attribution describe provenance, not dependencies.

## Project structure

| Path | Responsibility |
| --- | --- |
| `modern/app.cpp` | Win32 host, settings, tray, WIC decoding, monitor detection, pacing, session/power handling |
| `modern/engine.cpp` and `.h` | Original seven animation equations, portable cubic rasterizer, texture transitions, floating-point motion-blur feedback |
| `modern/frame_rate.h` | FPS normalization and active-refresh capping |
| `modern/presenter.cpp` and `.h` | D3D11 upload/scaling and GDI fallback |
| `modern/desktop.cpp` and `.h` | WorkerW and layered Progman desktop hosting |
| `modern/screensaver.cpp` | Adjacent/system-directory SCR launcher and renderer process lifetime |
| `modern/tga.cpp` and `.h` | Bounded raw/RLE true-colour TGA decoding |
| `modern/app.rc`, `resource.h`, `version.rc`, `branding.h` | Native dialogs, icon, version and copyright metadata |
| `modern/app.manifest` | Native application identity, common controls, per-monitor DPI awareness |
| `modern/engine_tests.cpp`, `host_tests.cpp` | doctest suites run by CTest |
| `resources/` | Independent copies of the original icon, textures, and historical readme |
| `third_party/doctest/` | Vendored doctest 2.4.11 header and MIT notice |
| `installer/DrempelsRedux.iss` | Inno Setup 7 wizard |

The original motion-vector grid is bicubically interpolated on the CPU. D3D11 uploads the opaque, top-down BGRA output and scales it to the window. GDI is available as a fallback. Feedback buffers are application-owned; the modern build has no DirectDraw dependency or handwritten assembly.

Desktop hosting supports the older WorkerW arrangement and newer layered Progman arrangement. A separate hidden controller retains tray/session notifications when the render window is lost. It attempts to recreate and reattach the rendering window; if hosting is unavailable, it falls back to a normal window and retries.

The port removes historical integer quantization. Sampler optimizations are compared against a scalar reference. Motion-blur persistence is time-adjusted, with floating-point feedback to avoid byte-rounding drift at high FPS. Bit-for-bit equivalence with the original MMX renderer is not claimed.

## Distribution builds

Create a portable runtime folder:

```powershell
cmake --install build --config Release --prefix out/DrempelsRedux
```

Keep both executables, textures, documentation, and licence notices together. Install rules define the runtime payload and exclude test executables, logs, source trees, and intermediate build files.

To build the installation wizard, install Inno Setup 7, then run:

```powershell
cmake --build --preset installer
```

CMake discovers `ISCC.exe` under the standard Program Files locations for Inno Setup or Inno Setup 7. Override discovery if necessary:

```powershell
cmake --preset windows-x64 -D DARKMODELIB_ROOT="C:/path/to/darkmodelib" -D INNO_SETUP_COMPILER="C:/path/to/Inno Setup 7/ISCC.exe"
cmake --build --preset installer
```

The installer target first stages the current install-rule payload in `build/installer/staging/Release/`, then compiles `installer/DrempelsRedux.iss`. The resulting wizard is `build/installer/DrempelsRedux-2.0.1-Setup-x64.exe` for version 2.0.1.

The wizard uses `WizardStyle=modern dynamic`, the application icon, and a stable AppId for upgrades. It offers per-user or all-users installation and does not silently reuse the previous privilege mode. The optional screensaver task is always visible; both interactive and silent installation paths reject it in per-user mode. Only an all-users install may copy the launcher to the native Windows system directory and write the 64-bit HKLM installation-path entry. Uninstall removes those recorded items.

The adjacent launcher uses an absolute application path. A system-directory launcher can find the elevated installation through `HKLM\Software\MorpheusUK\DrempelsRedux\InstallDir`; it does not search PATH or HKCU. It waits for the actual rendering process so Windows can track screensaver configuration, preview, and playback lifetime.

Installer testing can use a disposable directory with `/CURRENTUSER /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOICONS /DIR=<test-directory>`. To exercise the per-user happy path, leave the `screensaver` task unchecked. A selected registration task in that mode should fail with the scope explanation. Normal sandbox restrictions may deny the HKCU uninstall key; distinguish that from an application or antivirus failure.

Never disable security software to build or test. If an installer resource edit is blocked, record the exact operation and security message rather than attempting a bypass.

When distributing binaries, provide Corresponding Source as required by GPL v3, including the applicable dependency source and build scripts. A local dependency path is not a public source offer. See [LICENSE.md](../LICENSE.md) and [COPYING](../COPYING). Preserve the original and third-party notices.

## Validation and known gaps

The most recent recorded development run, on 24 November 2026, passed **17 doctest cases and 2,727 assertions** across two CTest suites. This is a historical result, not an automated build-status badge; rerun tests for your checkout.

Renderer tests cover original floating-point interpolation, sampling/wrapping and scalar-reference agreement, deterministic seeded animation, small/odd frame sizes, feedback/resize/transition behaviour, invalid inputs, TGA decoding, active-refresh caps, and motion-blur response at 30/60/120 FPS. Host tests cover executable metadata, SCR display-name resources, invalid/pointer-sized preview handles, and both direct and launcher preview lifetimes.

Recorded visual/runtime checks include dark/light settings, About attribution, windowed and borderless fullscreen output, fullscreen taskbar coverage, return to windowed mode, desktop occlusion pausing, refresh-aware FPS controls, D3D11 presentation, GDI fallback, and the installer's visible screensaver checkbox and wrong-scope message.

A per-user install/uninstall test hash-verified all 26 then-current payload files and left the current Windows saver settings unchanged. Additional documentation changes the payload count. Actual elevated system-wide registration/unregistration was not performed by the agent.

Still requiring broader/manual acceptance testing:

- Real Explorer restart and desktop-host recovery.
- Physical sleep/wake and lock/unlock transitions.
- Monitor unplug/reconnect, DPI and refresh-rate changes across multiple displays.
- HDR desktop transitions; output remains SDR.
- Elevated installation, discovery in Windows Screen Saver Settings, and removal of the registered system launcher.

Avoid forcing disruptive acceptance tests on a working desktop without agreement. No performance result implies that these recovery paths were validated.

## Performance observations

Short post-optimization tests on a 2560 × 1440 monitor running at 120 Hz measured approximately **119.6 FPS** at 640 × 360 in fullscreen and desktop modes, using about **5.9 ms CPU rendering per frame**. These runs lasted about three seconds and do not establish sustained performance or transition-time performance.

For historical comparison, an earlier build measured approximately 8.5 ms at 640 × 360, 18.8 ms at 960 × 540, 32.7 ms at 1280 × 720, and 128 ms at native 2560 × 1440. Those figures predate sampler optimization and floating-point feedback and should not be presented as current benchmarks.

Use `/benchmark` for CPU timings and `/smoke-test /fps 120` for a bounded display test. The smoke test deliberately ignores desktop occlusion so the rendering path runs. `/capture FILE.png` saves the internal CPU frame rather than a screenshot of the fully composed desktop.


