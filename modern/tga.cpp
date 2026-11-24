// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#include "tga.h"
#include <algorithm>
namespace drempels {
Image decodeTga(std::span<const uint8_t> bytes) {
    if (bytes.size() < 18 || bytes[1] != 0 || (bytes[2] != 2 && bytes[2] != 10) ||
        (bytes[16] != 24 && bytes[16] != 32))
        return {};
    int w = bytes[12] | (bytes[13] << 8), h = bytes[14] | (bytes[15] << 8), stride = bytes[16] / 8;
    if (!w || !h || w > 8192 || h > 8192 || uint64_t(w) * h > 16777216 || (bytes[17] & 0xC0))
        return {};
    size_t pos = 18 + bytes[0], pixel = 0, total = size_t(w) * h;
    if (pos > bytes.size())
        return {};
    Image image{w, h, std::vector<uint32_t>(total)};
    auto readPixel = [&](uint32_t &color) {
        if (pos + stride > bytes.size())
            return false;
        color = 0xff000000u | bytes[pos] | (uint32_t(bytes[pos + 1]) << 8) | (uint32_t(bytes[pos + 2]) << 16);
        pos += stride;
        return true;
    };
    auto put = [&](uint32_t color) {
        int x = int(pixel % w), y = int(pixel / w);
        if (bytes[17] & 0x10)
            x = w - 1 - x;
        if (!(bytes[17] & 0x20))
            y = h - 1 - y;
        image.pixels[size_t(y) * w + x] = color;
        pixel++;
    };
    while (pixel < total) {
        unsigned count = 1;
        bool repeat = false;
        if (bytes[2] == 10) {
            if (pos >= bytes.size())
                return {};
            uint8_t packet = bytes[pos++];
            repeat = (packet & 128) != 0;
            count = (packet & 127) + 1;
        }
        if (count > total - pixel)
            return {};
        uint32_t color = 0;
        if (repeat && !readPixel(color))
            return {};
        for (unsigned i = 0; i < count; i++) {
            if (!repeat && !readPixel(color))
                return {};
            put(color);
        }
    }
    return image;
}
} // namespace drempels
