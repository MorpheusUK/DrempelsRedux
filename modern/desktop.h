// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#pragma once
#include <windows.h>
class DesktopHost {
  public:
    bool attach(HWND window);
    bool healthy(HWND window) const;
    void detach(HWND window);
    void position(HWND window, const RECT &monitor);

  private:
    HWND parent_ = nullptr;
    HWND icons_ = nullptr;
    bool raised_ = false;
};
