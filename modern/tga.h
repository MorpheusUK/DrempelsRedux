// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#pragma once
#include "engine.h"
#include <span>
namespace drempels {
// Decode true-colour TGA (raw or RLE), returning top-down opaque BGRA.
Image decodeTga(std::span<const uint8_t> bytes);
} // namespace drempels
