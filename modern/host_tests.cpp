// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0.1 — modified 2026-11-29.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include "branding.h"

namespace {
struct Child {
    PROCESS_INFORMATION process{};
    ~Child() {
        if (process.hProcess) {
            if (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT)
                TerminateProcess(process.hProcess, 99);
            CloseHandle(process.hProcess);
            CloseHandle(process.hThread);
        }
    }
    bool start(const std::wstring &arguments, const wchar_t *filename = L"DrempelsRedux.exe") {
        wchar_t path[32768]{};
        GetModuleFileNameW(nullptr, path, 32768);
        auto executable = std::filesystem::path(path).parent_path() / filename;
        std::wstring command = L"\"" + executable.wstring() + L"\" " + arguments;
        STARTUPINFOW startup{sizeof(startup)};
        return CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                              executable.parent_path().c_str(), &startup, &process) != FALSE;
    }
    DWORD wait(DWORD timeout) {
        auto start = GetTickCount64();
        DWORD status = STILL_ACTIVE;
        while (GetTickCount64() - start < timeout) {
            if (WaitForSingleObject(process.hProcess, 10) == WAIT_OBJECT_0) {
                GetExitCodeProcess(process.hProcess, &status);
                return status;
            }
            MSG message;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        return status;
    }
};
} // namespace
TEST_CASE("invalid preview handle exits cleanly instead of becoming wallpaper") {
    Child child;
    REQUIRE(child.start(L"/p 0"));
    CHECK(child.wait(5000) == 2);
}
TEST_CASE("application and screensaver identify as Drempels Redux v2.0.1") {
    wchar_t ownPath[32768]{};
    GetModuleFileNameW(nullptr, ownPath, 32768);
    auto folder = std::filesystem::path(ownPath).parent_path();
    for (const auto *filename : {L"DrempelsRedux.exe", L"DrempelsRedux.scr"}) {
        auto path = folder / filename;
        DWORD ignored = 0, size = GetFileVersionInfoSizeW(path.c_str(), &ignored);
        REQUIRE(size > 0);
        std::vector<BYTE> data(size);
        REQUIRE(GetFileVersionInfoW(path.c_str(), 0, size, data.data()) != FALSE);
        VS_FIXEDFILEINFO *fixed = nullptr;
        UINT bytes = 0;
        REQUIRE(VerQueryValueW(data.data(), L"\\", reinterpret_cast<void **>(&fixed), &bytes) != FALSE);
        REQUIRE(bytes >= sizeof(VS_FIXEDFILEINFO));
        CHECK(fixed->dwFileVersionMS == 0x00020000);
        CHECK(fixed->dwFileVersionLS == 0x00010000);
        wchar_t *product = nullptr;
        UINT length = 0;
        REQUIRE(VerQueryValueW(data.data(), L"\\StringFileInfo\\040904b0\\ProductName",
                               reinterpret_cast<void **>(&product), &length) != FALSE);
        CHECK(std::wstring(product) == REDUX_PRODUCT_NAME_W);
        wchar_t *copyright = nullptr;
        REQUIRE(VerQueryValueW(data.data(), L"\\StringFileInfo\\040904b0\\LegalCopyright",
                               reinterpret_cast<void **>(&copyright), &length) != FALSE);
        auto notice = std::wstring(copyright);
        CHECK(notice.find(L"2026 MorpheusUK") != std::wstring::npos);
        CHECK(notice.find(L"2000-2005 Ryan M. Geiss") != std::wstring::npos);
        CHECK(notice.find(L"subject to GNU GPL v3.0") != std::wstring::npos);
    }
}
TEST_CASE("screensaver exposes its Windows display name") {
    wchar_t ownPath[32768]{};
    GetModuleFileNameW(nullptr, ownPath, 32768);
    auto path = std::filesystem::path(ownPath).parent_path() / L"DrempelsRedux.scr";
    HMODULE module =
        LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    REQUIRE(module != nullptr);
    wchar_t description[128]{};
    int length = LoadStringW(module, 1, description, 128);
    FreeLibrary(module);
    REQUIRE(length > 0);
    CHECK(std::wstring(description) == L"Drempels Redux");
}
TEST_CASE("screensaver preview accepts a pointer sized parent and exits cleanly") {
    const wchar_t *executable = L"DrempelsRedux.exe";
    SUBCASE("direct application") {}
    SUBCASE("Windows screensaver launcher") { executable = L"DrempelsRedux.scr"; }
    HWND parent = CreateWindowExW(0, L"STATIC", L"Drempels Redux preview test", WS_OVERLAPPEDWINDOW, 0, 0,
                                  400, 300, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(parent != nullptr);
    Child child;
    bool started = child.start(
        L"/p " + std::to_wstring(reinterpret_cast<UINT_PTR>(parent)) + L" /gdi /smoke-test", executable);
    CHECK(started);
    if (started) {
        // A launcher that exits immediately breaks Windows' saver lifecycle.
        CHECK(child.wait(500) == STILL_ACTIVE);
        CHECK(child.wait(10000) == 0);
    }
    DestroyWindow(parent);
}

