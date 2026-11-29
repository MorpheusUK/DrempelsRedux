// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0.1 — modified 2026-11-29.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

// Drempels Win32 host. Original effect equations: Ryan M. Geiss, GPL.
#include "desktop.h"
#include "engine.h"
#include "frame_rate.h"
#include "presenter.h"
#include "resource.h"
#include "tga.h"
#include <Darkmodelib.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <commctrl.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <shellapi.h>
#include <shobjidl.h>
#include <string>
#include <vector>
#include <wincodec.h>
#include <windows.h>
#include <windowsx.h>
#include <wrl/client.h>
#include <wtsapi32.h>
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
namespace {
constexpr wchar_t regPath[] = L"Software\\Drempels\\Modern";
constexpr UINT trayMessage = WM_APP + 1;
enum class Mode { windowed, fullscreen, desktop, preview };
struct Settings {
    std::wstring folder;
    int quality = 0, fps = 30, textureSize = 1024, theme = 0, mode = 0, monitor = 0, blur = 7, interval = 20;
    bool seamless = false;
} settings;
struct Monitor {
    HMONITOR handle;
    RECT rect;
    std::wstring name;
    double refreshHz = 60;
};
std::vector<Monitor> monitors;
ComPtr<IWICImagingFactory> imaging;
HWND window = nullptr, settingsWindow = nullptr, controller = nullptr;
std::unique_ptr<drempels::Engine> engine;
Presenter presenter;
DesktopHost desktop;
Mode mode = Mode::windowed;
bool forceGdi = false, paused = false, locked = false, displayOff = false, suspended = false;
bool saver = false, smoke = false, showFps = false, textureLocked = false;
bool trayAdded = false, reconfigure = false, quit = false;
bool explicitClose = false;
bool retryDesktop = false;
UINT taskbarCreated = 0;
DWORD initialInput = 0;
Clock::time_point lastFrame, lastTexture, startTime;
std::vector<fs::path> images;
std::mt19937 randomGenerator{std::random_device{}()};
std::wstring imageName;
fs::path capturePath;
std::ofstream logFile;
void log(const std::string &message) {
    if (logFile) {
        logFile << message << '\n';
        logFile.flush();
    }
}
fs::path executableFolder() {
    std::vector<wchar_t> path(32768);
    DWORD n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    return fs::path(std::wstring(path.data(), n)).parent_path();
}
void readSettings() {
    settings.folder = (executableFolder() / L"textures").wstring();
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, regPath, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return;
    auto value = [&](const wchar_t *name, int &result, int low, int high) {
        DWORD v = 0, size = sizeof(v);
        if (RegGetValueW(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS)
            result = std::clamp(int(v), low, high);
    };
    value(L"Quality", settings.quality, 0, 3);
    value(L"FPS", settings.fps, 30, 120);
    settings.fps = drempels::normalizeFrameRate(settings.fps);
    value(L"TextureSize", settings.textureSize, 256, 2048);
    value(L"Theme", settings.theme, 0, 2);
    value(L"Mode", settings.mode, 0, 2);
    value(L"Monitor", settings.monitor, 0, 32);
    value(L"Blur", settings.blur, 0, 10);
    value(L"Interval", settings.interval, 5, 3600);
    int seamless = 0;
    value(L"Seamless", seamless, 0, 1);
    settings.seamless = seamless != 0;
    wchar_t folder[32768]{};
    DWORD bytes = sizeof(folder);
    if (RegGetValueW(key, nullptr, L"Folder", RRF_RT_REG_SZ, nullptr, folder, &bytes) == ERROR_SUCCESS &&
        folder[0])
        settings.folder = folder;
    RegCloseKey(key);
}
void saveSettings() {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, regPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS)
        return;
    auto value = [&](const wchar_t *name, int v) {
        DWORD data = DWORD(v);
        RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&data), sizeof(data));
    };
    value(L"Quality", settings.quality);
    value(L"FPS", settings.fps);
    value(L"TextureSize", settings.textureSize);
    value(L"Theme", settings.theme);
    value(L"Mode", settings.mode);
    value(L"Monitor", settings.monitor);
    value(L"Blur", settings.blur);
    value(L"Interval", settings.interval);
    value(L"Seamless", settings.seamless);
    RegSetValueExW(key, L"Folder", 0, REG_SZ, reinterpret_cast<const BYTE *>(settings.folder.c_str()),
                   DWORD((settings.folder.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
}
double displayRefresh(const wchar_t *deviceName) {
    DEVMODEW displayMode{};
    displayMode.dmSize = sizeof(displayMode);
    double refresh = 60;
    if (EnumDisplaySettingsExW(deviceName, ENUM_CURRENT_SETTINGS, &displayMode, 0) &&
        displayMode.dmDisplayFrequency > 1)
        refresh = displayMode.dmDisplayFrequency;
    // Active display paths expose fractional modes such as 119.88 Hz.
    for (int attempt = 0; attempt < 3; attempt++) {
        UINT32 pathCount = 0, modeCount = 0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS)
            break;
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
        LONG result = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount,
                                         modes.data(), nullptr);
        if (result == ERROR_INSUFFICIENT_BUFFER)
            continue;
        if (result != ERROR_SUCCESS)
            break;
        bool found = false;
        for (UINT32 index = 0; index < pathCount; index++) {
            const auto &path = paths[index];
            DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
            source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            source.header.size = sizeof(source);
            source.header.adapterId = path.sourceInfo.adapterId;
            source.header.id = path.sourceInfo.id;
            if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS ||
                _wcsicmp(source.viewGdiDeviceName, deviceName) != 0)
                continue;
            auto rate = path.targetInfo.refreshRate;
            if (rate.Numerator && rate.Denominator) {
                double hz = double(rate.Numerator) / rate.Denominator;
                // Cloned targets can run at different refresh rates: use the slower one.
                refresh = found ? std::min(refresh, hz) : hz;
                found = true;
            }
        }
        if (found)
            return refresh;
        break;
    }
    return refresh;
}
BOOL CALLBACK enumerateMonitor(HMONITOR handle, HDC, LPRECT, LPARAM) {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(handle, &info)) {
        std::wstring name = info.szDevice;
        double hz = displayRefresh(info.szDevice);
        name += L" (" + std::to_wstring(info.rcMonitor.right - info.rcMonitor.left) + L" x " +
                std::to_wstring(info.rcMonitor.bottom - info.rcMonitor.top) + L", " +
                std::to_wstring(int(std::lround(hz))) + L" Hz)";
        monitors.push_back({handle, info.rcMonitor, name, hz});
    }
    return TRUE;
}
void refreshMonitors() {
    monitors.clear();
    EnumDisplayMonitors(nullptr, nullptr, enumerateMonitor, 0);
    if (monitors.empty())
        monitors.push_back({nullptr,
                            {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)},
                            L"Primary display"});
    settings.monitor = std::clamp(settings.monitor, 0, int(monitors.size()) - 1);
}
double activeRefresh() {
    if (window && (mode == Mode::windowed || mode == Mode::preview)) {
        auto handle = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        for (const auto &monitor : monitors)
            if (monitor.handle == handle)
                return monitor.refreshHz;
    }
    return monitors[settings.monitor].refreshHz;
}
void updateFrameRateStatus(HWND hwnd) {
    int monitor = int(SendDlgItemMessageW(hwnd, IDC_MONITOR, CB_GETCURSEL, 0, 0));
    int selection = int(SendDlgItemMessageW(hwnd, IDC_FPS, CB_GETCURSEL, 0, 0));
    if (monitor < 0 || monitor >= int(monitors.size()))
        return;
    int requested = selection == 2 ? 120 : selection == 1 ? 60 : 30;
    wchar_t text[128]{};
    swprintf_s(text, L"Windows: %.2f Hz\nEffective limit: %.2f FPS", monitors[monitor].refreshHz,
               drempels::effectiveFrameRate(requested, monitors[monitor].refreshHz));
    SetDlgItemTextW(hwnd, IDC_STATUS, text);
}
void applyTheme(HWND hwnd) {
    if (!hwnd)
        return;
    HIGHCONTRASTW contrast{sizeof(contrast)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0);
    if (contrast.dwFlags & HCF_HIGHCONTRASTON)
        dmlib::setDarkModeConfigEx(3);
    else if (settings.theme == 0)
        dmlib::setDarkModeConfig();
    else
        dmlib::setDarkModeConfigEx(settings.theme == 1 ? 1u : 0u);
    dmlib::setDefaultColors(true);
    dmlib::setDarkWndNotifySafeEx(hwnd, false, true);
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}
void enumerateImages() {
    images.clear();
    std::error_code error;
    auto add = [&](const fs::path &folder) {
        for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, error), end;
             it != end; it.increment(error)) {
            if (error) {
                error.clear();
                break;
            }
            if (!it->is_regular_file(error))
                continue;
            auto ext = it->path().extension().wstring();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](wchar_t c) { return wchar_t(towlower(c)); });
            if (ext == L".jpg" || ext == L".jpeg" || ext == L".bmp" || ext == L".png" || ext == L".tif" ||
                ext == L".tiff" || ext == L".tga")
                images.push_back(it->path());
        }
        error.clear();
    };
    add(settings.folder);
    for (int i = 1; i <= 9; i++)
        add(fs::path(settings.folder) / std::to_wstring(i));
    std::shuffle(images.begin(), images.end(), randomGenerator);
    log("Texture files: " + std::to_string(images.size()));
}
drempels::Image loadImage(const fs::path &path) {
    auto extension = path.extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](wchar_t c) { return wchar_t(towlower(c)); });
    if (extension == L".tga") {
        std::error_code error;
        auto size = fs::file_size(path, error);
        if (error || size > 100 * 1024 * 1024)
            return {};
        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> bytes(size);
        if (!file.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(size)))
            return {};
        auto decoded = drempels::decodeTga(bytes);
        if (!decoded.valid())
            return {};
        float scale = std::min(1.f, float(settings.textureSize) / std::max(decoded.width, decoded.height));
        int w = std::max(1, int(decoded.width * scale)), h = std::max(1, int(decoded.height * scale));
        drempels::Image resized{w, h, std::vector<uint32_t>(size_t(w) * h)};
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                resized.pixels[size_t(h - 1 - y) * w + x] =
                    drempels::Engine::sample(decoded, float(x) / w, float(y) / h, true);
        if (settings.seamless)
            drempels::blendEdges(resized);
        return resized;
    }
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(imaging->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)))
        return {};
    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 65536 || h > 65536 || uint64_t(w) * h > 268435456)
        return {};
    UINT maximum = UINT(settings.textureSize);
    float scale = std::min(1.f, float(maximum) / std::max(w, h));
    UINT tw = std::max(1u, UINT(w * scale)), th = std::max(1u, UINT(h * scale));
    ComPtr<IWICBitmapSource> source = frame;
    if (tw != w || th != h) {
        if (FAILED(imaging->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(frame.Get(), tw, th, WICBitmapInterpolationModeFant)))
            return {};
        source = scaler;
    }
    if (FAILED(imaging->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom)))
        return {};
    drempels::Image image{int(tw), int(th), std::vector<uint32_t>(size_t(tw) * th)};
    if (FAILED(converter->CopyPixels(nullptr, tw * 4, tw * th * 4,
                                     reinterpret_cast<BYTE *>(image.pixels.data()))))
        return {};
    for (auto &pixel : image.pixels)
        pixel |= 0xff000000;
    // The original texture buffers were bottom-up. Retain that sampling
    // orientation.
    for (UINT y = 0; y < th / 2; y++)
        for (UINT x = 0; x < tw; x++)
            std::swap(image.pixels[size_t(y) * tw + x], image.pixels[size_t(th - 1 - y) * tw + x]);
    if (settings.seamless)
        drempels::blendEdges(image);
    return image;
}
void nextTexture(bool transition = true) {
    static size_t index = 0;
    for (size_t attempt = 0; attempt < images.size(); attempt++) {
        const auto &path = images[(index++) % images.size()];
        auto image = loadImage(path);
        if (image.valid()) {
            engine->setTexture(std::move(image), transition);
            imageName = path.filename().wstring();
            lastTexture = Clock::now();
            return;
        }
    }
    if (!transition)
        engine->setTexture(drempels::makeFallbackTexture(), false);
    imageName = L"Built-in texture (no readable images)";
    lastTexture = Clock::now();
}
void saveCapture(const fs::path &path) {
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> properties;
    if (FAILED(imaging->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) ||
        FAILED(imaging->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, &properties)) || FAILED(frame->Initialize(properties.Get()))) {
        log("PNG capture failed");
        return;
    }
    frame->SetSize(engine->width(), engine->height());
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    if (FAILED(frame->SetPixelFormat(&format)) || format != GUID_WICPixelFormat32bppBGRA)
        return;
    HRESULT hr =
        frame->WritePixels(engine->height(), engine->width() * 4, UINT(engine->pixels().size() * 4),
                           reinterpret_cast<BYTE *>(const_cast<uint32_t *>(engine->pixels().data())));
    if (SUCCEEDED(hr))
        hr = frame->Commit();
    if (SUCCEEDED(hr))
        hr = encoder->Commit();
    log(SUCCEEDED(hr) ? "PNG captured" : "PNG write failed");
}
void sizeEngine() {
    RECT rect{};
    if (!window || !GetClientRect(window, &rect))
        return;
    int w = std::max(1L, rect.right), h = std::max(1L, rect.bottom);
    engine->aspect = float(w) / h;
    int target = settings.quality == 0 ? 640 : settings.quality == 1 ? 960 : settings.quality == 2 ? 1280 : w;
    target = std::min(target, 7680);
    int height = std::clamp(int(std::lround(target / engine->aspect)), 1, 4320);
    if (target != engine->width() || height != engine->height())
        engine->resize(target, height);
}
void placeWindow() {
    if (retryDesktop)
        mode = Mode::desktop;
    const RECT rect = monitors[settings.monitor].rect;
    if (mode == Mode::desktop) {
        if (!desktop.healthy(window) && !desktop.attach(window)) {
            log("Desktop host unavailable; using a normal window");
            mode = Mode::windowed;
            retryDesktop = true;
            // Keep controls usable if the shell is temporarily unavailable.
        }
    }
    if (mode == Mode::desktop) {
        retryDesktop = false;
        desktop.position(window, rect);
    } else if (mode == Mode::fullscreen) {
        SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(window, HWND_TOPMOST, rect.left, rect.top, rect.right - rect.left,
                     rect.bottom - rect.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else if (mode == Mode::windowed) {
        SetWindowLongPtrW(window, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowLongPtrW(window, GWL_EXSTYLE, WS_EX_APPWINDOW);
        int w = std::min(1000L, rect.right - rect.left), h = std::min(650L, rect.bottom - rect.top);
        SetWindowPos(window, HWND_NOTOPMOST, rect.left + 40, rect.top + 40, w, h,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    sizeEngine();
}
bool hiddenByFullscreen() {
    if (mode != Mode::desktop)
        return false;
    HWND foreground = GetForegroundWindow();
    if (!foreground || foreground == window || foreground == settingsWindow)
        return false;
    wchar_t name[64]{};
    GetClassNameW(foreground, name, 64);
    if (wcscmp(name, L"Progman") == 0 || wcscmp(name, L"WorkerW") == 0 || wcscmp(name, L"Shell_TrayWnd") == 0)
        return false;
    if (IsIconic(foreground) || !IsWindowVisible(foreground))
        return false;
    RECT r{};
    GetWindowRect(foreground, &r);
    const RECT m = monitors[settings.monitor].rect;
    return r.left <= m.left && r.top <= m.top && r.right >= m.right && r.bottom >= m.bottom;
}
void tray(bool add) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = controller;
    data.uID = 1;
    if (add) {
        data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        data.uCallbackMessage = trayMessage;
        data.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_DREMPELS));
        wcscpy_s(data.szTip, L"Drempels Redux v2.0.1 — right-click for controls");
        trayAdded = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
    } else {
        Shell_NotifyIconW(NIM_DELETE, &data);
        trayAdded = false;
    }
}
void showSettings(HWND owner);
void trayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"Settings...");
    AppendMenuW(menu, MF_STRING, 2, paused ? L"Resume" : L"Pause");
    AppendMenuW(menu, MF_STRING, 3, L"Next texture");
    AppendMenuW(menu, MF_STRING, 4, L"Windowed");
    AppendMenuW(menu, MF_STRING, 5, L"Fullscreen");
    AppendMenuW(menu, MF_STRING, 6, L"Desktop wallpaper");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 7, L"Exit");
    POINT point;
    GetCursorPos(&point);
    SetForegroundWindow(window);
    int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, window, nullptr);
    DestroyMenu(menu);
    if (command == 1)
        showSettings(window);
    if (command == 2)
        paused = !paused;
    if (command == 3)
        nextTexture();
    if (command >= 4 && command <= 6) {
        retryDesktop = false;
        if (mode == Mode::desktop)
            desktop.detach(window);
        mode = Mode(command - 4);
        placeWindow();
        presenter.initialize(window, forceGdi);
    }
    if (command == 7)
        SendMessageW(window, WM_CLOSE, 0, 0);
    PostMessageW(window, WM_NULL, 0, 0);
}
INT_PTR CALLBACK aboutProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NOTIFY) {
        const auto *notification = reinterpret_cast<const NMHDR *>(lp);
        if (notification && notification->idFrom == IDC_WEBSITE_LINK &&
            (notification->code == NM_CLICK || notification->code == NM_RETURN)) {
            constexpr wchar_t website[] = L"https://github.com/MorpheusUK/DrempelsRedux";
            if (reinterpret_cast<INT_PTR>(
                    ShellExecuteW(hwnd, L"open", website, nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
                MessageBoxW(hwnd, L"Unable to open the website in your default browser.", L"Drempels Redux",
                            MB_OK | MB_ICONINFORMATION);
            return TRUE;
        }
    }
    if (message == WM_INITDIALOG) {
        // Keep the label as ordinary dialog text; only the URL is interactive.
        const auto font = SendMessageW(GetDlgItem(hwnd, IDC_WEBSITE_LABEL), WM_GETFONT, 0, 0);
        SendDlgItemMessageW(hwnd, IDC_WEBSITE_LINK, WM_SETFONT, font, TRUE);
        applyTheme(hwnd);
        return TRUE;
    }
    if (message == WM_SETTINGCHANGE) {
        if (settings.theme == 0)
            dmlib::handleSettingChange(lp);
        applyTheme(hwnd);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(hwnd, LOWORD(wp));
            return TRUE;
        }
        if (LOWORD(wp) == IDC_LICENSE) {
            auto licence = executableFolder() / L"COPYING";
            if (reinterpret_cast<INT_PTR>(
                    ShellExecuteW(hwnd, L"open", licence.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
                MessageBoxW(
                    hwnd,
                    L"The full GNU GPL v3.0 text is in COPYING beside the application. See also LICENSE.md.",
                    L"Drempels Redux licence", MB_OK | MB_ICONINFORMATION);
            return TRUE;
        }
    }
    return FALSE;
}
INT_PTR CALLBACK settingsProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto combo = [&](int id, const std::vector<std::wstring> &entries, int selected) {
        HWND control = GetDlgItem(hwnd, id);
        for (auto &text : entries)
            SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
        SendMessageW(control, CB_SETCURSEL, selected, 0);
    };
    if (message == WM_INITDIALOG) {
        settingsWindow = hwnd;
        SetDlgItemTextW(hwnd, IDC_FOLDER, settings.folder.c_str());
        combo(IDC_MODE, {L"Windowed", L"Borderless fullscreen", L"Desktop wallpaper"}, settings.mode);
        std::vector<std::wstring> names;
        for (auto &monitor : monitors)
            names.push_back(monitor.name);
        combo(IDC_MONITOR, names, settings.monitor);
        combo(IDC_QUALITY,
              {L"Low — 640 pixels wide", L"Medium — 960 pixels wide", L"High — 1280 pixels wide",
               L"Native display resolution"},
              settings.quality);
        combo(IDC_FPS, {L"30 FPS (lower power)", L"60 FPS", L"120 FPS (display capped)"},
              settings.fps == 120  ? 2
              : settings.fps == 60 ? 1
                                   : 0);
        combo(IDC_TEXTURE_SIZE, {L"256 — original style", L"512", L"1024", L"2048"},
              settings.textureSize >= 2048   ? 3
              : settings.textureSize >= 1024 ? 2
              : settings.textureSize >= 512  ? 1
                                             : 0);
        combo(IDC_THEME, {L"Follow Windows", L"Dark", L"Light"}, settings.theme);
        SetDlgItemInt(hwnd, IDC_BLUR, settings.blur, FALSE);
        SetDlgItemInt(hwnd, IDC_INTERVAL, settings.interval, FALSE);
        CheckDlgButton(hwnd, IDC_SEAMLESS, settings.seamless ? BST_CHECKED : BST_UNCHECKED);
        applyTheme(hwnd);
        updateFrameRateStatus(hwnd);
        return TRUE;
    }
    if (message == WM_SETTINGCHANGE) {
        if (settings.theme == 0)
            dmlib::handleSettingChange(lp);
        applyTheme(hwnd);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        if ((LOWORD(wp) == IDC_FPS || LOWORD(wp) == IDC_MONITOR) && HIWORD(wp) == CBN_SELCHANGE)
            updateFrameRateStatus(hwnd);
        if (LOWORD(wp) == IDC_ABOUT) {
            DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_ABOUT), hwnd, aboutProc, 0);
            return TRUE;
        }
        if (LOWORD(wp) == IDC_THEME && HIWORD(wp) == CBN_SELCHANGE) {
            int previous = settings.theme;
            settings.theme = int(SendDlgItemMessageW(hwnd, IDC_THEME, CB_GETCURSEL, 0, 0));
            applyTheme(hwnd);
            settings.theme = previous;
        }
        if (LOWORD(wp) == IDC_BROWSE) {
            ComPtr<IFileOpenDialog> dialog;
            if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                           IID_PPV_ARGS(&dialog)))) {
                DWORD options;
                dialog->GetOptions(&options);
                dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
                if (SUCCEEDED(dialog->Show(hwnd))) {
                    ComPtr<IShellItem> item;
                    PWSTR path = nullptr;
                    if (SUCCEEDED(dialog->GetResult(&item)) &&
                        SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                        SetDlgItemTextW(hwnd, IDC_FOLDER, path);
                        CoTaskMemFree(path);
                    }
                }
            }
            return TRUE;
        }
        if (LOWORD(wp) == IDOK) {
            wchar_t path[32768]{};
            GetDlgItemTextW(hwnd, IDC_FOLDER, path, 32768);
            std::error_code error;
            if (!fs::is_directory(path, error)) {
                MessageBoxW(hwnd, L"Choose an existing texture folder.", L"Drempels Redux",
                            MB_OK | MB_ICONINFORMATION);
                return TRUE;
            }
            auto selection = [&](int id) { return int(SendDlgItemMessageW(hwnd, id, CB_GETCURSEL, 0, 0)); };
            settings.folder = path;
            settings.mode = selection(IDC_MODE);
            settings.monitor = selection(IDC_MONITOR);
            settings.quality = selection(IDC_QUALITY);
            settings.fps = selection(IDC_FPS) == 2 ? 120 : selection(IDC_FPS) == 1 ? 60 : 30;
            settings.textureSize = 256 << selection(IDC_TEXTURE_SIZE);
            settings.theme = selection(IDC_THEME);
            settings.blur = std::clamp(int(GetDlgItemInt(hwnd, IDC_BLUR, nullptr, FALSE)), 0, 10);
            settings.interval = std::clamp(int(GetDlgItemInt(hwnd, IDC_INTERVAL, nullptr, FALSE)), 5, 3600);
            settings.seamless = IsDlgButtonChecked(hwnd, IDC_SEAMLESS) == BST_CHECKED;
            saveSettings();
            EndDialog(hwnd, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(hwnd, IDCANCEL);
            return TRUE;
        }
    }
    if (message == WM_DPICHANGED) {
        auto rect = reinterpret_cast<RECT *>(lp);
        SetWindowPos(hwnd, nullptr, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top,
                     SWP_NOZORDER);
        return TRUE;
    }
    return FALSE;
}
void showSettings(HWND owner) {
    if (settingsWindow) {
        SetForegroundWindow(settingsWindow);
        return;
    }
    if (controller)
        owner = controller;
    bool wasPaused = paused;
    paused = true;
    if (window) {
        EnableWindow(window, FALSE);
        if (mode == Mode::fullscreen)
            SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    INT_PTR result =
        DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner, settingsProc, 0);
    settingsWindow = nullptr;
    paused = wasPaused;
    applyTheme(owner);
    if (window) {
        EnableWindow(window, TRUE);
        applyTheme(window);
    }
    if (result == IDOK && engine) {
        engine->motion_blur = settings.blur;
        enumerateImages();
        nextTexture(false);
        if (!saver && mode != Mode::preview) {
            retryDesktop = false;
            if (mode == Mode::desktop)
                desktop.detach(window);
            mode = Mode(settings.mode);
            placeWindow();
            presenter.initialize(window, forceGdi);
        } else
            sizeEngine();
    }
    lastFrame = Clock::now();
    lastTexture = lastFrame;
    if (window && mode == Mode::fullscreen)
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
}
LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (taskbarCreated && message == taskbarCreated) {
        if (!saver && mode != Mode::preview)
            tray(true);
        reconfigure = true;
        return 0;
    }
    switch (message) {
    case WM_ACTIVATEAPP:
        if (mode == Mode::fullscreen && !saver)
            SetWindowPos(hwnd, wp ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        return 0;
    case WM_SETCURSOR:
        if (saver && LOWORD(lp) == HTCLIENT) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;
    case WM_SETTINGCHANGE:
        if (settings.theme == 0)
            dmlib::handleSettingChange(lp);
        applyTheme(hwnd);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        if (engine && !presenter.usesGpu())
            presenter.paintGdi(dc, *engine);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (engine && hwnd == window && wp != SIZE_MINIMIZED)
            sizeEngine();
        return 0;
    case WM_DISPLAYCHANGE:
        reconfigure = true;
        return 0;
    case WM_DPICHANGED:
        if (mode == Mode::windowed) {
            auto r = reinterpret_cast<RECT *>(lp);
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER);
        } else
            reconfigure = true;
        return 0;
    case WM_WTSSESSION_CHANGE:
        if (wp == WTS_SESSION_LOCK)
            locked = true;
        else if (wp == WTS_SESSION_UNLOCK) {
            locked = false;
            reconfigure = true;
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMSUSPEND)
            suspended = true;
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) {
            suspended = false;
            reconfigure = true;
        }
        if (wp == PBT_POWERSETTINGCHANGE) {
            auto setting = reinterpret_cast<POWERBROADCAST_SETTING *>(lp);
            if (setting->PowerSetting == GUID_CONSOLE_DISPLAY_STATE && setting->DataLength >= sizeof(DWORD))
                displayOff = *reinterpret_cast<DWORD *>(setting->Data) == 0;
        }
        return TRUE;
    case WM_CONTEXTMENU:
        if (!saver && mode != Mode::preview)
            trayMenu();
        return 0;
    case trayMessage:
        if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU)
            trayMenu();
        else if (lp == WM_LBUTTONDBLCLK)
            showSettings(hwnd);
        return 0;
    case WM_KEYDOWN:
        if (saver) {
            SendMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        if (wp == VK_ESCAPE) {
            if (mode == Mode::fullscreen) {
                mode = Mode::windowed;
                placeWindow();
            } else
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        if (wp == VK_F1) {
            showSettings(hwnd);
            return 0;
        }
        if (wp == VK_F5) {
            enumerateImages();
            return 0;
        }
        if (wp == VK_F11) {
            if (mode == Mode::desktop)
                desktop.detach(window);
            retryDesktop = false;
            mode = mode == Mode::fullscreen ? Mode::windowed : Mode::fullscreen;
            placeWindow();
            return 0;
        }
        if (wp == VK_SPACE)
            nextTexture();
        if (wp == 'P')
            paused = !paused;
        if (wp == 'R') {
            engine->randomize();
            nextTexture();
        }
        if (wp == 'B')
            engine->freezeBehaviour = !engine->freezeBehaviour;
        if (wp == 'T')
            textureLocked = !textureLocked;
        if (wp == 'Q')
            engine->highQuality = !engine->highQuality;
        if (wp == 'F')
            showFps = !showFps;
        if (wp == 'J')
            engine->master_zoom = std::max(.1f, engine->master_zoom / 1.1f);
        if (wp == 'K')
            engine->master_zoom = std::min(10.f, engine->master_zoom * 1.1f);
        if (wp == 'U')
            engine->anim_speed = std::max(.1f, engine->anim_speed / 1.1f);
        if (wp == 'I')
            engine->anim_speed = std::min(10.f, engine->anim_speed * 1.1f);
        if (wp == VK_OEM_PLUS)
            engine->motion_blur = std::min(10, engine->motion_blur + 1);
        if (wp == VK_OEM_MINUS)
            engine->motion_blur = std::max(0, engine->motion_blur - 1);
        if (wp == 'H')
            MessageBoxW(hwnd,
                        L"F1: Settings   F11: Fullscreen   Esc: Exit\nSpace: Next texture   "
                        L"R: Randomize\nP: Pause   T: Lock texture   B: Lock behaviour\nQ: "
                        L"Sampling quality   +/-: Motion blur\nJ/K: Zoom   U/I: Speed   F: "
                        L"FPS in title\nF5: Refresh texture list\n\nDesktop mode: use the "
                        L"tray icon to control Drempels Redux.",
                        L"Drempels Redux controls", MB_OK);
        return 0;
    case WM_CLOSE:
        explicitClose = true;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (mode == Mode::desktop && !explicitClose) {
            window = nullptr;
            reconfigure = true;
            log("Desktop render window destroyed; scheduling recreation");
            return 0;
        }
        if (trayAdded)
            tray(false);
        quit = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
LRESULT CALLBACK controllerProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_APP + 2) {
        showSettings(controller);
        return 0;
    }
    if ((taskbarCreated && message == taskbarCreated) || message == WM_DISPLAYCHANGE ||
        message == WM_SETTINGCHANGE || message == WM_POWERBROADCAST || message == WM_WTSSESSION_CHANGE ||
        message == trayMessage) {
        if (window)
            return windowProc(window, message, wp, lp);
        reconfigure = true;
        return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
int run(HINSTANCE instance) {
    readSettings();
    refreshMonitors();
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool configure = false, benchmark = false;
    HWND previewParent = nullptr;
    mode = Mode(settings.mode);
    for (int i = 1; i < argc; i++) {
        std::wstring argument = argv[i];
        std::transform(argument.begin(), argument.end(), argument.begin(),
                       [](wchar_t c) { return wchar_t(towlower(c)); });
        if (argument == L"/c" || argument.starts_with(L"/c:"))
            configure = true;
        else if (argument == L"/s") {
            saver = true;
            mode = Mode::fullscreen;
        } else if (argument == L"/p" && i + 1 < argc) {
            mode = Mode::preview;
            previewParent = reinterpret_cast<HWND>(_wcstoui64(argv[++i], nullptr, 10));
        } else if (argument.starts_with(L"/p:")) {
            mode = Mode::preview;
            previewParent = reinterpret_cast<HWND>(_wcstoui64(argument.c_str() + 3, nullptr, 10));
        } else if (argument == L"/desktop")
            mode = Mode::desktop;
        else if (argument == L"/windowed")
            mode = Mode::windowed;
        else if (argument == L"/fullscreen")
            mode = Mode::fullscreen;
        else if (argument == L"/gdi")
            forceGdi = true;
        else if (argument == L"/fps" && i + 1 < argc)
            settings.fps = drempels::normalizeFrameRate(_wtoi(argv[++i]));
        else if (argument == L"/dark")
            settings.theme = 1;
        else if (argument == L"/light")
            settings.theme = 2;
        else if (argument == L"/smoke-test")
            smoke = true;
        else if (argument == L"/benchmark")
            benchmark = true;
        else if (argument == L"/capture" && i + 1 < argc)
            capturePath = argv[++i];
    }
    LocalFree(argv);
    if (mode == Mode::preview && !IsWindow(previewParent))
        return 2;
    if (FAILED(
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&imaging))))
        return 3;
    dmlib::initDarkMode();
    if (configure) {
        showSettings(nullptr);
        return 0;
    }
    // A screensaver or preview can coexist with desktop mode; avoid duplicate
    // interactive instances.
    HANDLE instanceMutex = nullptr;
    if (!saver && mode != Mode::preview && !benchmark && !smoke) {
        instanceMutex = CreateMutexW(nullptr, FALSE, L"Local\\DrempelsRedux.Interactive");
        if (instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND existing = FindWindowW(L"DrempelsReduxController", nullptr);
            if (existing)
                PostMessageW(existing, WM_APP + 2, 0, 0);
            CloseHandle(instanceMutex);
            return 0;
        }
    }
    engine = std::make_unique<drempels::Engine>(benchmark ? 1234u : randomGenerator());
    engine->motion_blur = settings.blur;
    enumerateImages();
    nextTexture(false);
    if (benchmark) {
        for (int width : {640, 960, 1280, 2560}) {
            engine->resize(width, width * 9 / 16);
            engine->aspect = 16.f / 9;
            for (int i = 0; i < 3; i++)
                engine->render(1.f / 30);
            auto start = Clock::now();
            for (int i = 0; i < 12; i++)
                engine->render(1.f / 30);
            double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count() / 12;
            log(std::to_string(width) + "x" + std::to_string(engine->height()) + ": " + std::to_string(ms) +
                " ms CPU/frame");
        }
        if (!capturePath.empty())
            saveCapture(capturePath);
        return 0;
    }
    WNDCLASSEXW cls{sizeof(cls)};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_DREMPELS));
    cls.lpszClassName = L"DrempelsReduxWindow";
    if (!RegisterClassExW(&cls))
        return 4;
    WNDCLASSEXW controlClass = cls;
    controlClass.lpfnWndProc = controllerProc;
    controlClass.lpszClassName = L"DrempelsReduxController";
    RegisterClassExW(&controlClass);
    controller = CreateWindowExW(WS_EX_TOOLWINDOW, controlClass.lpszClassName, L"Drempels Redux controller",
                                 WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    window =
        CreateWindowExW(WS_EX_APPWINDOW, cls.lpszClassName, L"Drempels Redux v2.0.1 — F1 settings • H help",
                        mode == Mode::preview ? WS_CHILD : WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                        960, 600, previewParent, nullptr, instance, nullptr);
    if (!window)
        return 5;
    if (mode == Mode::preview) {
        RECT r;
        GetClientRect(previewParent, &r);
        SetWindowPos(window, nullptr, 0, 0, r.right, r.bottom, SWP_NOZORDER | SWP_SHOWWINDOW);
        sizeEngine();
    } else
        placeWindow();
    log("Mode=" + std::to_string(int(mode)) + " monitor=" + std::to_string(settings.monitor) +
        " render=" + std::to_string(engine->width()) + "x" + std::to_string(engine->height()));
    applyTheme(window);
    presenter.initialize(window, forceGdi);
    log(presenter.usesGpu() ? "Presentation: Direct3D 11" : "Presentation: GDI");
    log("Requested FPS=" + std::to_string(settings.fps) + " active Hz=" + std::to_string(activeRefresh()) +
        " effective FPS=" + std::to_string(drempels::effectiveFrameRate(settings.fps, activeRefresh())));
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (!saver && mode != Mode::preview)
        tray(true);
    WTSRegisterSessionNotification(controller, NOTIFY_FOR_THIS_SESSION);
    HPOWERNOTIFY power = RegisterPowerSettingNotification(controller, &GUID_CONSOLE_DISPLAY_STATE,
                                                          DEVICE_NOTIFY_WINDOW_HANDLE);
    LASTINPUTINFO input{sizeof(input)};
    GetLastInputInfo(&input);
    initialInput = input.dwTime;
    startTime = lastFrame = lastTexture = Clock::now();
    auto lastHealth = startTime;
    auto nextFrame = startTime;
    HANDLE timer =
        CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer)
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    MSG message{};
    double accumulatedRender = 0;
    unsigned frames = 0;
    auto fpsStart = startTime;
    unsigned fpsFrames = 0;
    double measuredFps = 0;
    while (!quit) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                quit = true;
                break;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (quit)
            break;
        auto now = Clock::now();
        if (now - lastHealth > std::chrono::seconds(1)) {
            if (retryDesktop && FindWindowW(L"Progman", nullptr))
                reconfigure = true;
            if (mode == Mode::desktop && !desktop.healthy(window))
                reconfigure = true;
            if (mode == Mode::preview && !IsWindow(previewParent)) {
                DestroyWindow(window);
                continue;
            }
            lastHealth = now;
        }
        if (reconfigure) {
            reconfigure = false;
            refreshMonitors();
            if (!window)
                window = CreateWindowExW(WS_EX_TOOLWINDOW, cls.lpszClassName, L"Drempels Redux", WS_POPUP, 0,
                                         0, 640, 360, nullptr, nullptr, instance, nullptr);
            if (!window) {
                log("Could not recreate rendering window");
                quit = true;
                break;
            }
            placeWindow();
            presenter.initialize(window, forceGdi);
        }
        if (saver && now - startTime > std::chrono::milliseconds(700)) {
            input.cbSize = sizeof(input);
            GetLastInputInfo(&input);
            if (input.dwTime != initialInput) {
                SendMessageW(window, WM_CLOSE, 0, 0);
                continue;
            }
        }
        bool idle = paused || locked || displayOff || suspended || IsIconic(window) ||
                    (!smoke && hiddenByFullscreen());
        if (now >= nextFrame && !idle) {
            float dt = std::min(.1f, std::chrono::duration<float>(now - lastFrame).count());
            if (!textureLocked && now - lastTexture > std::chrono::seconds(settings.interval))
                nextTexture();
            auto renderStart = Clock::now();
            engine->render(dt);
            accumulatedRender +=
                std::chrono::duration<double, std::milli>(Clock::now() - renderStart).count();
            frames++;
            fpsFrames++;
            presenter.present(*engine);
            auto finished = Clock::now();
            double sampleSeconds = std::chrono::duration<double>(finished - fpsStart).count();
            if (sampleSeconds >= 1) {
                measuredFps = fpsFrames / sampleSeconds;
                fpsFrames = 0;
                fpsStart = finished;
            }
            if (showFps && frames % 30 == 0) {
                auto title =
                    L"Drempels Redux v2.0.1 — " + std::to_wstring(engine->width()) + L" x " +
                    std::to_wstring(engine->height()) + L" — " +
                    std::to_wstring(int(std::lround(measuredFps))) + L" FPS (limit " +
                    std::to_wstring(
                        int(std::lround(drempels::effectiveFrameRate(settings.fps, activeRefresh())))) +
                    L") — CPU " + std::to_wstring(accumulatedRender / frames) + L" ms/frame — " + imageName;
                SetWindowTextW(window, title.c_str());
            }
            lastFrame = now;
            auto interval = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(
                1.0 / drempels::effectiveFrameRate(settings.fps, activeRefresh())));
            nextFrame += interval;
            // Present can already have waited for vblank. Do not add a mandatory
            // sleep when the next frame is due, or replay a long backlog.
            if (nextFrame < finished - interval)
                nextFrame = finished;
        } else if (idle) {
            lastTexture += now - lastFrame;
            lastFrame = now;
            nextFrame = now + std::chrono::milliseconds(200);
            fpsFrames = 0;
            fpsStart = now;
            measuredFps = 0;
        }
        if (smoke && now - startTime > std::chrono::seconds(3)) {
            if (!capturePath.empty())
                saveCapture(capturePath);
            log("Smoke test completed; frames=" + std::to_string(frames) + " average CPU ms=" +
                std::to_string(frames ? accumulatedRender / frames : 0) + " measured FPS=" +
                std::to_string(frames / std::chrono::duration<double>(Clock::now() - startTime).count()));
            SendMessageW(window, WM_CLOSE, 0, 0);
            continue;
        }
        auto wait = std::chrono::duration_cast<std::chrono::microseconds>(nextFrame - Clock::now());
        if (wait.count() <= 0)
            continue;
        if (timer) {
            LARGE_INTEGER due;
            due.QuadPart = -wait.count() * 10;
            SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
            MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        } else
            MsgWaitForMultipleObjectsEx(0, nullptr, DWORD(wait.count() / 1000), QS_ALLINPUT,
                                        MWMO_INPUTAVAILABLE);
    }
    if (timer)
        CloseHandle(timer);
    if (power)
        UnregisterPowerSettingNotification(power);
    WTSUnRegisterSessionNotification(controller);
    DestroyWindow(controller);
    if (instanceMutex)
        CloseHandle(instanceMutex);
    return 0;
}
} // namespace
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr))
        return 1;
    INITCOMMONCONTROLSEX controls{sizeof(controls),
                                  ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_LINK_CLASS};
    InitCommonControlsEx(&controls);
    // Diagnostics are optional and remain alongside a writable portable
    // installation.
    logFile.open(executableFolder() / L"DrempelsRedux.log", std::ios::trunc);
    int result = 0;
    try {
        result = run(instance);
    } catch (const std::exception &error) {
        log(error.what());
        MessageBoxA(nullptr, error.what(), "Drempels Redux", MB_OK | MB_ICONERROR);
        result = 10;
    }
    engine.reset();
    imaging.Reset();
    CoUninitialize();
    return result;
}

