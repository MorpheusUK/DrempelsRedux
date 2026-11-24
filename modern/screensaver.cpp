// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
    std::vector<wchar_t> path(32768);
    DWORD length = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!length || length >= path.size())
        return 1;
    std::wstring executable(path.data(), length);
    executable.resize(executable.find_last_of(L"\\/") + 1);
    executable += L"DrempelsRedux.exe";
    // The optional System32 copy discovers the all-users installation through
    // its administrator-owned registry entry. Never search PATH or HKCU.
    if (GetFileAttributesW(executable.c_str()) == INVALID_FILE_ATTRIBUTES) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\MorpheusUK\\DrempelsRedux", 0,
                          KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS) {
            wchar_t directory[32768]{};
            DWORD bytes = sizeof(directory), type = 0;
            LONG result = RegQueryValueExW(key, L"InstallDir", nullptr, &type,
                                           reinterpret_cast<BYTE *>(directory), &bytes);
            RegCloseKey(key);
            if (result == ERROR_SUCCESS && type == REG_SZ && bytes >= sizeof(wchar_t) &&
                bytes <= sizeof(directory)) {
                directory[32767] = L'\0';
                std::wstring installed = directory;
                if (installed.size() >= 3 && installed[1] == L':' &&
                    (installed[2] == L'\\' || installed[2] == L'/')) {
                    if (installed.back() != L'\\')
                        installed += L'\\';
                    executable = installed + L"DrempelsRedux.exe";
                }
            }
        }
    }
    // Launch the adjacent executable by absolute path; never search PATH or
    // Windows.
    auto parameters = arguments && *arguments ? arguments : L"/c";
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask = SEE_MASK_NOASYNC | SEE_MASK_NOCLOSEPROCESS;
    info.lpFile = executable.c_str();
    info.lpParameters = parameters;
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) {
        MessageBoxW(nullptr,
                    L"Reinstall Drempels Redux, or place DrempelsRedux.scr alongside DrempelsRedux.exe.",
                    L"Drempels Redux screensaver", MB_OK | MB_ICONERROR);
        return 2;
    }
    // Windows tracks the .scr process. Keep it alive for configuration,
    // preview and saver playback until the actual rendering process exits.
    if (info.hProcess) {
        WaitForSingleObject(info.hProcess, INFINITE);
        CloseHandle(info.hProcess);
    }
    return 0;
}
