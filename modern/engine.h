// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#pragma once
#include <cstdint>
#include <array>
#include <random>
#include <vector>

namespace drempels {
float cubic(float a, float b, float da, float db, float t, float length);
struct Image {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels; // opaque BGRA, top-down
    bool valid() const { return width > 0 && height > 0 && pixels.size() == size_t(width) * height; }
};
struct Cell {
    float u = 0, dudy = 0, r = 0, drdy = 0, v = 0, dvdy = 0, s = 0, dsdy = 0;
};
class Engine {
  public:
    explicit Engine(uint32_t seed = std::random_device{}());
    void resize(int width, int height);
    void randomize();
    void setTexture(Image image, bool transition = true);
    void render(float deltaSeconds);
    const std::vector<uint32_t> &pixels() const { return frame_; }
    int width() const { return FXW2; }
    int height() const { return FXH2; }
    float aspect = 16.0f / 9.0f;
    float master_zoom = 1.0f;
    float anim_speed = 1.0f;
    int motion_blur = 7;
    bool highQuality = true, freezeBehaviour = false;
    static uint32_t sample(const Image &image, float u, float v, bool bilinear);

  private:
    void buildGrid(float dt);
    int FXW2 = 640, FXH2 = 360;
    static constexpr int UVCELLSX = 36, UVCELLSY = 28;
    Cell cell[UVCELLSX][UVCELLSY]{};
    Image texture_, previousTexture_;
    std::vector<uint32_t> frame_;
    std::vector<std::array<float, 3>> feedback_;
    std::mt19937 rng_;
    float fade_ = 1, fAnimTime = 0, coeffTime_ = 0;
    float warp_factor = .22f, rotational_speed = .05f, mode_focus_exponent = 2.9f;
    float mode_switch_speed_multiplier = 1;
    int speed_scale = 10, tex_scale = 10;
    float fRandStart1 = 0, fRandStart2 = 0, fRandStart3 = 0, fRandStart4 = 0;
    float warp_w[4]{}, warp_uscale[4]{}, warp_vscale[4]{}, warp_phase[4]{};
};
Image makeFallbackTexture(int size = 256);
void blendEdges(Image &image, float fraction = .07f);
} // namespace drempels
