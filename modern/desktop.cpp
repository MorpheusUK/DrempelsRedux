// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#include "desktop.h"

namespace {
struct Search {
    HWND host = nullptr;
};
BOOL CALLBACK findHost(HWND window, LPARAM param) {
    auto &result = *reinterpret_cast<Search *>(param);
    if (FindWindowExW(window, nullptr, L"SHELLDLL_DefView", nullptr)) {
        HWND worker = FindWindowExW(nullptr, window, L"WorkerW", nullptr);
        if (worker)
            result.host = worker;
    }
    return TRUE;
}
} // namespace
bool DesktopHost::attach(HWND window) {
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman)
        return false;
    DWORD_PTR ignored = 0;
    SendMessageTimeoutW(progman, 0x052c, 0xD, 1, SMTO_ABORTIFHUNG, 1000, &ignored);
    SendMessageTimeoutW(progman, 0x052c, 0, 0, SMTO_ABORTIFHUNG, 1000, &ignored);
    Search search;
    EnumWindows(findHost, reinterpret_cast<LPARAM>(&search));
    // Newer Windows 11 shells host the empty WorkerW as a Progman child.
    HWND child = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);
    while (child) {
        if (!FindWindowExW(child, nullptr, L"SHELLDLL_DefView", nullptr)) {
            search.host = child;
            break;
        }
        child = FindWindowExW(progman, child, L"WorkerW", nullptr);
    }
    icons_ = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
    raised_ = icons_ && (GetWindowLongPtrW(progman, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP);
    if (raised_)
        search.host = progman;
    if (!search.host)
        return false;
    SetWindowLongPtrW(window, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS);
    SetWindowLongPtrW(window, GWL_EXSTYLE,
                      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | (raised_ ? WS_EX_LAYERED : 0));
    if (raised_)
        SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
    SetLastError(0);
    HWND previous = SetParent(window, search.host);
    if (!previous && GetLastError())
        return false;
    parent_ = search.host;
    return healthy(window);
}
void DesktopHost::position(HWND window, const RECT &rect) {
    POINT point{rect.left, rect.top};
    MapWindowPoints(nullptr, parent_, &point, 1);
    SetWindowPos(window, raised_ ? icons_ : HWND_BOTTOM, point.x, point.y, rect.right - rect.left,
                 rect.bottom - rect.top, SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
bool DesktopHost::healthy(HWND window) const { return IsWindow(parent_) && GetParent(window) == parent_; }
void DesktopHost::detach(HWND window) {
    ShowWindow(window, SW_HIDE);
    SetParent(window, nullptr);
    parent_ = nullptr;
    SetWindowLongPtrW(window, GWL_EXSTYLE, WS_EX_APPWINDOW);
}
