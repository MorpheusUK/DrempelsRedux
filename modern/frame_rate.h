// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 MorpheusUK. Subject to GNU GPL v3.0; see COPYING.
#pragma once
#include <algorithm>
#include <cmath>

namespace drempels {
inline int normalizeFrameRate(int requested) { return requested >= 90 ? 120 : requested >= 45 ? 60 : 30; }
inline double effectiveFrameRate(int requested, double activeRefreshHz) {
    if (!std::isfinite(activeRefreshHz) || activeRefreshHz < 1 || activeRefreshHz > 1000)
        activeRefreshHz = 60;
    return std::min(double(normalizeFrameRate(requested)), activeRefreshHz);
}
} // namespace drempels
