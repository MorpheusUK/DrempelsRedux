// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

/*
 *  This source file is part of Drempels, a program that falls
 *  under the Gnu Public License (GPL) open-source license.
 *  Use and distribution of this code is regulated by law under
 *  this license.  For license details, visit:
 *    http://www.gnu.org/copyleft/gpl.html
 *
 *  The Drempels open-source project is accessible at
 *  sourceforge.net; the direct URL is:
 *    http://sourceforge.net/projects/drempels/
 *
 *  Drempels was originally created by Ryan M. Geiss in 2001
 *  and was open-sourced in February 2005.  The original
 *  Drempels homepage is available here:
 *    http://www.geisswerks.com/drempels/
 *
 */

// Portable floating-point rasterization and frame ownership for native x64.
#include "engine.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace drempels {
void Engine::randomize() {

    fRandStart1 = 6.28f * (rng_() % 4096) / 4096.0f;
    fRandStart2 = 6.28f * (rng_() % 4096) / 4096.0f;
    fRandStart3 = 6.28f * (rng_() % 4096) / 4096.0f;
    fRandStart4 = 6.28f * (rng_() % 4096) / 4096.0f;

    // randomize rotational direction
    if (rng_() % 2)
        rotational_speed *= -1.0f;

    // randomize warping parameters
    for (int i = 0; i < 4; i++) {
        warp_w[i] = 0.02f + 0.015f * (rng_() % 4096) / 4096.0f;
        warp_uscale[i] = 0.23f + 0.120f * (rng_() % 4096) / 4096.0f;
        warp_vscale[i] = 0.23f + 0.120f * (rng_() % 4096) / 4096.0f;
        warp_phase[i] = 6.28f * (rng_() % 4096) / 4096.0f;
        if (rng_() % 2)
            warp_w[i] *= -1;
        if (rng_() % 2)
            warp_uscale[i] *= -1;
        if (rng_() % 2)
            warp_vscale[i] *= -1;
        if (rng_() % 2)
            warp_phase[i] *= -1;
    }
}

Engine::Engine(uint32_t seed) : rng_(seed) {
    randomize();
    resize(640, 360);
    setTexture(makeFallbackTexture(), false);
}
void Engine::buildGrid(float dt) {
    fAnimTime += dt * anim_speed * .75f;
    if (!freezeBehaviour)
        coeffTime_ += dt * anim_speed * .75f;
    float intframe2 = fAnimTime * 22.5f;
    float scale = 0.45f + 0.1f * sinf(intframe2 * 0.01f);

    float rot = fAnimTime * rotational_speed * 6.28f;

    float ut, vt;
    int i, j;

    memset(cell, 0, sizeof(cell));

#define NUM_MODES 7

    float t[NUM_MODES];
    t[0] =
        powf(0.50f + 0.50f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.1216f + fRandStart1), 1.0f);
    t[1] =
        powf(0.48f + 0.48f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.0625f + fRandStart2), 2.0f);
    t[2] =
        powf(0.45f + 0.45f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.0253f + fRandStart3), 12.0f);
    t[3] =
        powf(0.50f + 0.50f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.0916f + fRandStart4), 2.0f);
    t[4] =
        powf(0.50f + 0.50f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.0625f + fRandStart1), 2.0f);
    t[5] =
        powf(0.70f + 0.50f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.0466f + fRandStart2), 1.0f);
    t[6] =
        powf(0.50f + 0.50f * sinf(coeffTime_ * mode_switch_speed_multiplier * 0.0587f + fRandStart3), 2.0f);
    // t[(intframe/120) % NUM_MODES] += 20.0f;

    // normalize
    float sum = 0.0f;
    for (i = 0; i < NUM_MODES; i++)
        sum += t[i] * t[i];
    float mag = 1.0f / sqrtf(sum);
    for (i = 0; i < NUM_MODES; i++)
        t[i] *= mag;

    // keep top dog at 1.0, and scale all others down by raising to some exponent
    for (i = 0; i < NUM_MODES; i++)
        t[i] = powf(t[i], mode_focus_exponent);

    // bias t[1] by bass (stomach)
    // t[1] += max(0, (bass - 1.1f)*2.5f);

    // bias t[2] by treble (crazy)
    // t[2] += max(0, (treb - 1.1f)*1.5f);

    // give bias to original drempels effect
    t[0] += 0.2f;

    // re-normalize
    sum = 0.0f;
    for (i = 0; i < NUM_MODES; i++)
        sum += t[i] * t[i];
    mag = 1.0f / sqrtf(sum);

    for (i = 0; i < NUM_MODES; i++)
        t[i] *= mag;

    // orig: 1.0-4.5... now: 1.0 + 1.15*[0.0...3.0]
    float fscale1 =
        1.0f +
        1.15f * (powf(2.0f, 1.0f + 0.5f * sinf(fAnimTime * 0.892f) + 0.5f * sinf(fAnimTime * 0.624f)) - 1.0f);
    float fscale2 =
        4.0f + 1.0f * sinf(fRandStart3 + fAnimTime * 0.517f) + 1.0f * sinf(fRandStart4 + fAnimTime * 0.976f);
    float fscale3 =
        4.0f + 1.0f * sinf(fRandStart1 + fAnimTime * 0.654f) + 1.0f * sinf(fRandStart1 + fAnimTime * 1.044f);
    float fscale4 =
        4.0f + 1.0f * sinf(fRandStart2 + fAnimTime * 0.517f) + 1.0f * sinf(fRandStart3 + fAnimTime * 0.976f);
    float fscale5 =
        4.0f + 1.0f * sinf(fRandStart4 + fAnimTime * 0.654f) + 1.0f * sinf(fRandStart2 + fAnimTime * 1.044f);

    float t3_uc =
        0.3f * sinf(0.217f * (fAnimTime + fRandStart1)) + 0.2f * sinf(0.185f * (fAnimTime + fRandStart2));
    float t3_vc =
        0.3f * cosf(0.249f * (fAnimTime + fRandStart3)) + 0.2f * cosf(0.153f * (fAnimTime + fRandStart4));
    float t3_rot =
        3.3f * cosf(0.1290f * (fAnimTime + fRandStart2)) + 2.2f * cosf(0.1039f * (fAnimTime + fRandStart3));
    float cosf_t3_rot = cosf(t3_rot);
    float sinf_t3_rot = sinf(t3_rot);
    float t4_uc =
        0.2f * sinf(0.207f * (fAnimTime + fRandStart2)) + 0.2f * sinf(0.145f * (fAnimTime + fRandStart4));
    float t4_vc =
        0.2f * cosf(0.219f * (fAnimTime + fRandStart1)) + 0.2f * cosf(0.163f * (fAnimTime + fRandStart3));
    float t4_rot =
        0.61f * cosf(0.1230f * (fAnimTime + fRandStart4)) + 0.43f * cosf(0.1009f * (fAnimTime + fRandStart1));
    float cosf_t4_rot = cosf(t4_rot);
    float sinf_t4_rot = sinf(t4_rot);

    float u_delta = 0.05f; // 1.0f/((UVCELLSX-4)/2) * 0.05f; //0.01f;
    float v_delta = 0.05f; // 1.0f/((UVCELLSY-4)/2) * 0.05f; //0.01f;

    float u_offset = 0.5f; // + gXC/(float)FXW*4.0f;
    float v_offset = 0.5f; // + gYC/(float)FXH*4.0f;

    for (i = 0; i < UVCELLSX; i++)
        for (j = 0; j < UVCELLSY; j++) {
            float base_u = (i / 2 * 2) / (float)(UVCELLSX - 2) - u_offset;
            float base_v = (j / 2 * 2) / (float)(UVCELLSY - 2) - v_offset;
            if (i & 1)
                base_u += u_delta;
            if (j & 1)
                base_v += v_delta;
            base_v *= -1.0f;

            cell[i][j].u = cell[i][j].v = 0;
            // correct for aspect ratio:
            base_u *= aspect;

            //------------------------------ v1.0 code
            {
                float u = base_u;
                float v = base_v;
                u += warp_factor * 0.65f *
                     sinf(intframe2 * warp_w[0] +
                          (base_u * warp_uscale[0] + base_v * warp_vscale[0]) * 6.28f + warp_phase[0]);
                v += warp_factor * 0.65f *
                     sinf(intframe2 * warp_w[1] +
                          (base_u * warp_uscale[1] - base_v * warp_vscale[1]) * 6.28f + warp_phase[1]);
                u += warp_factor * 0.35f *
                     sinf(intframe2 * warp_w[2] +
                          (base_u * warp_uscale[2] - base_v * warp_vscale[2]) * 6.28f + warp_phase[2]);
                v += warp_factor * 0.35f *
                     sinf(intframe2 * warp_w[3] +
                          (base_u * warp_uscale[3] + base_v * warp_vscale[3]) * 6.28f + warp_phase[3]);
                u /= scale;
                v /= scale;

                ut = u;
                vt = v;
                u = ut * cosf(rot) - vt * sinf(rot);
                v = ut * sinf(rot) + vt * cosf(rot);

                // NOTE: THIS MULTIPLIER WAS --2.7-- IN THE ORIGINAL DREMPELS 1.0!!!
                u += 2.0f * sinf(intframe2 * 0.00613f);
                v += 2.0f * cosf(intframe2 * 0.0138f);

                cell[i][j].u += u * t[0];
                cell[i][j].v += v * t[0];
            }
            //------------------------------ v1.0 code

            {
                // stomach
                float u = base_u;
                float v = base_v;

                float rad = sqrtf(u * u + v * v);
                float ang = atan2f(u, v);

                rad *= 1.0f + 0.3f * sinf(fAnimTime * 0.53f + ang * 1.0f + fRandStart2);
                ang += 0.9f * sinf(fAnimTime * 0.45f + rad * 4.2f + fRandStart3);

                u = rad * cosf(ang) * 1.7f;
                v = rad * sinf(ang) * 1.7f;

                cell[i][j].u += u * t[1];
                cell[i][j].v += v * t[1];
            }

            {
                // crazy
                float u = base_u;
                float v = base_v;

                float rad = sqrtf(u * u + v * v);
                float ang = atan2f(u, v);

                rad *= 1.0f + 0.3f * sinf(fAnimTime * 1.59f + ang * 20.4f + fRandStart3);
                ang += 1.8f * sinf(fAnimTime * 1.35f + rad * 22.1f + fRandStart4);

                u = rad * cosf(ang);
                v = rad * sinf(ang);

                cell[i][j].u += u * t[2];
                cell[i][j].v += v * t[2];
            }

            {
                // rotation
                // float u = (i/(float)UVCELLSX)*1.6f - 0.5f - t3_uc;
                // float v = (j/(float)UVCELLSY)*1.6f - 0.5f - t3_vc;
                float u = base_u * 1.6f - t3_uc;
                float v = base_v * 1.6f - t3_vc;
                float u2 = u * cosf_t3_rot - v * sinf_t3_rot + t3_uc;
                float v2 = u * sinf_t3_rot + v * cosf_t3_rot + t3_vc;

                cell[i][j].u += u2 * t[3];
                cell[i][j].v += v2 * t[3];
            }

            {
                // zoom out & minor rotate (to keep it interesting, if isolated)
                // float u = i/(float)UVCELLSX - 0.5f - t4_uc;
                // float v = j/(float)UVCELLSY - 0.5f - t4_vc;
                float u = base_u - t4_uc;
                float v = base_v - t4_vc;

                u = u * fscale1 + t4_uc - t3_uc;
                v = v * fscale1 + t4_vc - t3_uc;

                float u2 = u * cosf_t4_rot - v * sinf_t4_rot + t3_uc;
                float v2 = u * sinf_t4_rot + v * cosf_t4_rot + t3_vc;

                cell[i][j].u += u2 * t[4];
                cell[i][j].v += v2 * t[4];
            }

            {
                // SWIRLIES!
                float u = base_u * 1.4f;
                float v = base_v * 1.4f;
                float offset = 0; //((u+2.0f)*(v-2.0f) + u*u + v*v)*50.0f;

                float u2 = u + 0.03f * sinf(u * (fscale2 + 2.0f) + v * (fscale3 + 2.0f) + fRandStart4 +
                                            fAnimTime * 1.13f + 3.0f + offset);
                float v2 = v + 0.03f * cosf(u * (fscale4 + 2.0f) - v * (fscale5 + 2.0f) + fRandStart2 +
                                            fAnimTime * 1.03f - 7.0f + offset);
                u2 += 0.024f * sinf(u * (fscale3 * -0.1f) + v * (fscale5 * 0.9f) + fRandStart3 +
                                    fAnimTime * 0.53f - 3.0f);
                v2 += 0.024f * cosf(u * (fscale2 * 0.9f) + v * (fscale4 * -0.1f) + fRandStart1 +
                                    fAnimTime * 0.58f + 2.0f);

                cell[i][j].u += u2 * 1.25f * t[5];
                cell[i][j].v += v2 * 1.25f * t[5];
            }

            {
                // tunnel
                float u = base_u * 1.4f - t4_vc;
                float v = base_v * 1.4f - t4_uc;

                float rad = sqrtf(u * u + v * v);
                float ang = atan2f(u, v);

                u = rad + 3.0f * sinf(fAnimTime * 0.133f + fRandStart1) + t4_vc;
                v = rad * 0.5f * 0.1f * cosf(ang + fAnimTime * 0.079f + fRandStart4) + t4_uc;

                cell[i][j].u += u * t[6];
                cell[i][j].v += v * t[6];
            }
        }

    float inv_master_zoom = 1.0f / (master_zoom * 1.8f);
    inv_master_zoom *= powf(4.0f, 1.0f - tex_scale * 0.1f);
    float int_scalar = 1.0f;
    for (j = 0; j < UVCELLSY; j++)
        for (i = 0; i < UVCELLSX; i++) {
            cell[i][j].u *= inv_master_zoom;
            cell[i][j].v *= inv_master_zoom;
            cell[i][j].u += 0.5f;
            cell[i][j].v += 0.5f;
            cell[i][j].u *= int_scalar;
            cell[i][j].v *= int_scalar;
        }

    for (j = 0; j < UVCELLSY; j++)
        for (i = 0; i < UVCELLSX - 1; i += 2) {
            cell[i][j].r = (cell[i + 1][j].u - cell[i][j].u) / (u_delta * FXW2);
            cell[i][j].s = (cell[i + 1][j].v - cell[i][j].v) / (v_delta * FXW2);
        }

    for (j = 0; j < UVCELLSY - 1; j += 2)
        for (i = 0; i < UVCELLSX; i += 2) {
            cell[i][j].dudy = (cell[i][j + 1].u - cell[i][j].u) / (u_delta * FXH2);
            cell[i][j].dvdy = (cell[i][j + 1].v - cell[i][j].v) / (v_delta * FXH2);
            cell[i][j].drdy = (cell[i][j + 1].r - cell[i][j].r) / (u_delta * FXH2);
            cell[i][j].dsdy = (cell[i][j + 1].s - cell[i][j].s) / (v_delta * FXH2);
        }
}

// Cubic Hermite interpolation retains the original endpoint derivatives.
float cubic(float a, float b, float da, float db, float t, float length) {
    const float t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * a + (t3 - 2 * t2 + t) * da * length + (-2 * t3 + 3 * t2) * b +
           (t3 - t2) * db * length;
}
static uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t result = 0xff000000;
    for (int shift = 0; shift < 24; shift += 8) {
        float c = float((a >> shift) & 255) * (1 - t) + float((b >> shift) & 255) * t;
        // Every caller supplies a weight in [0,1], so this convex combination
        // already lies in [0,255]. Avoid nine redundant clamps per texture sample.
        result |= uint32_t(c + .5f) << shift;
    }
    return result;
}
uint32_t Engine::sample(const Image &image, float u, float v, bool bilinear) {
    if (!image.valid() || !std::isfinite(u) || !std::isfinite(v))
        return 0xff000000;
    u = (u - std::floor(u)) * image.width;
    v = (v - std::floor(v)) * image.height;
    int x = std::min(int(u), image.width - 1), y = std::min(int(v), image.height - 1);
    auto at = [&](int xx, int yy) { return image.pixels[size_t(yy) * image.width + xx]; };
    if (!bilinear)
        return at(x, y) | 0xff000000;
    int nx = x + 1 == image.width ? 0 : x + 1, ny = y + 1 == image.height ? 0 : y + 1;
    return mix(mix(at(x, y), at(nx, y), u - x), mix(at(x, ny), at(nx, ny), u - x), v - y);
}
void Engine::resize(int w, int h) {
    if (w < 1 || h < 1 || w > 7680 || h > 4320)
        throw std::invalid_argument("Invalid rendering dimensions");
    FXW2 = w;
    FXH2 = h;
    frame_.assign(size_t(w) * h, 0xff000000);
    feedback_.assign(size_t(w) * h, {});
}
void Engine::setTexture(Image image, bool transition) {
    if (!image.valid())
        throw std::invalid_argument("Invalid texture");
    previousTexture_ = std::move(texture_);
    texture_ = std::move(image);
    fade_ = transition && previousTexture_.valid() ? 0.f : 1.f;
}
void Engine::render(float dt) {
    if (!std::isfinite(dt) || dt < 0 || !std::isfinite(aspect) || aspect <= 0 ||
        !std::isfinite(master_zoom) || master_zoom <= 0 || !std::isfinite(anim_speed) || anim_speed < 0)
        throw std::invalid_argument("Invalid animation parameters");
    dt = std::min(dt, .1f);
    buildGrid(dt);
    fade_ = std::min(1.f, fade_ + dt / 5.f);
    if (fade_ == 1.f)
        previousTexture_ = {};
    const float blur = motion_blur <= 0 ? 0.f : .97f * std::pow(std::min(motion_blur, 10) * .1f, .27f);
    // Keep the selected persistence independent of the selected frame rate.
    const float history = blur > 0 ? std::pow(blur, dt * 30.f) : 0.f;
    for (int cy = 0; cy < UVCELLSY - 2; cy += 2)
        for (int cx = 0; cx < UVCELLSX - 2; cx += 2) {
            int x0 = cx * FXW2 / (UVCELLSX - 2), x1 = (cx + 2) * FXW2 / (UVCELLSX - 2);
            int y0 = cy * FXH2 / (UVCELLSY - 2), y1 = (cy + 2) * FXH2 / (UVCELLSY - 2);
            const Cell &a = cell[cx][cy], &b = cell[cx + 2][cy], &c = cell[cx][cy + 2],
                       &d = cell[cx + 2][cy + 2];
            for (int y = y0; y < y1; y++) {
                float ty = float(y - y0) / (y1 - y0), dy = float(y1 - y0), dx = float(x1 - x0);
                float ul = cubic(a.u, c.u, a.dudy, c.dudy, ty, dy),
                      ur = cubic(b.u, d.u, b.dudy, d.dudy, ty, dy);
                float vl = cubic(a.v, c.v, a.dvdy, c.dvdy, ty, dy),
                      vr = cubic(b.v, d.v, b.dvdy, d.dvdy, ty, dy);
                float rl = cubic(a.r, c.r, a.drdy, c.drdy, ty, dy),
                      rr = cubic(b.r, d.r, b.drdy, d.drdy, ty, dy);
                float sl = cubic(a.s, c.s, a.dsdy, c.dsdy, ty, dy),
                      sr = cubic(b.s, d.s, b.dsdy, d.dsdy, ty, dy);
                for (int x = x0; x < x1; x++) {
                    float tx = float(x - x0) / dx;
                    float u = cubic(ul, ur, rl, rr, tx, dx), v = cubic(vl, vr, sl, sr, tx, dx);
                    uint32_t pixel = sample(texture_, u, v, highQuality);
                    if (fade_ < 1)
                        pixel = mix(sample(previousTexture_, u, v, highQuality), pixel, fade_);
                    size_t pos = size_t(y) * FXW2 + x;
                    // Keep feedback at floating-point precision. Rounding it to
                    // bytes each frame changes persistence/brightness at 120 FPS.
                    uint32_t output = 0xff000000;
                    for (int channel = 0; channel < 3; channel++) {
                        int shift = channel * 8;
                        float value =
                            float((pixel >> shift) & 255) * (1 - history) + feedback_[pos][channel] * history;
                        feedback_[pos][channel] = value;
                        output |= uint32_t(value + .5f) << shift;
                    }
                    frame_[pos] = output;
                }
            }
        }
}
Image makeFallbackTexture(int size) {
    if (size < 1 || size > 4096)
        throw std::invalid_argument("Invalid texture size");
    Image image{size, size, std::vector<uint32_t>(size_t(size) * size)};
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float u = float(x) / size * 6.2831853f, v = float(y) / size * 6.2831853f;
            auto channel = [](float z) { return uint32_t(127.5f + 127.5f * std::sin(z)); };
            image.pixels[size_t(y) * size + x] = 0xff000000 | channel(u + std::sin(v)) |
                                                 (channel(v + std::cos(u)) << 8) | (channel(u + v) << 16);
        }
    return image;
}
void blendEdges(Image &image, float fraction) {
    if (!image.valid() || !std::isfinite(fraction) || fraction <= 0)
        return;
    fraction = std::min(fraction, .5f);
    Image original = image;
    int nx = int(image.width * fraction), ny = int(image.height * fraction);
    for (int y = 0; y < image.height; y++)
        for (int x = 0; x < nx; x++) {
            size_t a = size_t(y) * image.width + x, b = size_t(y) * image.width + image.width - 1 - x;
            float weight = .5f * (1 - float(x) / nx);
            image.pixels[a] = mix(original.pixels[a], original.pixels[b], weight);
            image.pixels[b] = mix(original.pixels[b], original.pixels[a], weight);
        }
    original = image;
    for (int y = 0; y < ny; y++)
        for (int x = 0; x < image.width; x++) {
            size_t a = size_t(y) * image.width + x, b = size_t(image.height - 1 - y) * image.width + x;
            float weight = .5f * (1 - float(y) / ny);
            image.pixels[a] = mix(original.pixels[a], original.pixels[b], weight);
            image.pixels[b] = mix(original.pixels[b], original.pixels[a], weight);
        }
}
} // namespace drempels
