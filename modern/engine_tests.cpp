// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "engine.h"
#include "tga.h"
#include "frame_rate.h"
#include <algorithm>
#include <limits>
using namespace drempels;

TEST_CASE("frame rate honors the active Windows refresh rather than advertised maximum") {
    CHECK(effectiveFrameRate(120, 120) == 120);
    CHECK(effectiveFrameRate(120, 60) == 60);
    CHECK(effectiveFrameRate(120, 75) == 75);
    CHECK(effectiveFrameRate(120, 119.88) == doctest::Approx(119.88));
    CHECK(effectiveFrameRate(120, 240) == 120);
    CHECK(effectiveFrameRate(120, 350) == 120);
    CHECK(effectiveFrameRate(60, 120) == 60);
    CHECK(effectiveFrameRate(30, 120) == 30);
    CHECK(effectiveFrameRate(30, 24) == 24);
    CHECK(effectiveFrameRate(120, 0) == 60);
    CHECK(effectiveFrameRate(120, std::numeric_limits<double>::quiet_NaN()) == 60);
    CHECK(effectiveFrameRate(120, std::numeric_limits<double>::infinity()) == 60);
    CHECK(normalizeFrameRate(30) == 30);
    CHECK(normalizeFrameRate(60) == 60);
    CHECK(normalizeFrameRate(120) == 120);
    CHECK(normalizeFrameRate(350) == 120);
}

TEST_CASE("portable interpolation agrees with the original floating point polynomial") {
    // Independent reference: fCubicInterp from the 2005 gpoly.cpp, before integer quantization.
    for (float length : {1.f, 7.f, 20.f})
        for (float left : {-2.f, .4f, 3.f})
            for (float right : {-1.f, .8f, 5.f}) {
                float leftSlope = .17f, rightSlope = -.23f;
                double f0 = length * length * length, f1 = length * length,
                       f2 = right - left - leftSlope * length;
                double f3 = 3 * length * length, f4 = 2 * length, f5 = rightSlope - leftSlope;
                double quadratic = (f5 * f0 - f2 * f3) / (f4 * f0 - f3 * f1);
                double third = (f2 - f1 * quadratic) / f0;
                for (int step = 0; step <= 20; step++) {
                    double x = length * step / 20.;
                    double reference = left + x * (leftSlope + x * (quadratic + x * third));
                    CHECK(cubic(left, right, leftSlope, rightSlope, float(step) / 20, length) ==
                          doctest::Approx(reference).epsilon(.0001));
                }
            }
}

TEST_CASE("texture sampling wraps at positive and negative boundaries") {
    Image image{2, 2, {0xff000000, 0xff0000ff, 0xff00ff00, 0xffff0000}};
    CHECK(Engine::sample(image, 0, 0, false) == 0xff000000);
    CHECK(Engine::sample(image, 1, 1, false) == 0xff000000);
    CHECK(Engine::sample(image, -.5f, 0, false) == 0xff0000ff);
    CHECK(Engine::sample(image, 0, -.5f, false) == 0xff00ff00);
    CHECK(Engine::sample(image, .25f, 0, true) == 0xff000080);
    CHECK(Engine::sample(image, .75f, 0, true) == 0xff000080);
    CHECK(Engine::sample(image, 0, 0, true) == 0xff000000);
}
TEST_CASE("optimized sampling preserves the original scalar channel arithmetic") {
    std::mt19937 random(5678);
    auto referenceMix = [](uint32_t a, uint32_t b, float weight) {
        uint32_t result = 0xff000000;
        for (int shift = 0; shift < 24; shift += 8) {
            float value = float((a >> shift) & 255) * (1 - weight) + float((b >> shift) & 255) * weight;
            result |= uint32_t(std::clamp(value, 0.f, 255.f) + .5f) << shift;
        }
        return result;
    };
    Image image{7, 5, std::vector<uint32_t>(35)};
    for (auto &pixel : image.pixels)
        pixel = random() | 0xff000000;
    for (int iteration = 0; iteration < 2000; iteration++) {
        float u = (int(random() % 6001) - 3000) / 1000.f, v = (int(random() % 6001) - 3000) / 1000.f;
        float wrappedU = (u - std::floor(u)) * image.width, wrappedV = (v - std::floor(v)) * image.height;
        int x = std::min(int(wrappedU), image.width - 1), y = std::min(int(wrappedV), image.height - 1);
        int nextX = (x + 1) % image.width, nextY = (y + 1) % image.height;
        auto at = [&](int xx, int yy) { return image.pixels[size_t(yy) * image.width + xx]; };
        auto expected =
            referenceMix(referenceMix(at(x, y), at(nextX, y), wrappedU - x),
                         referenceMix(at(x, nextY), at(nextX, nextY), wrappedU - x), wrappedV - y);
        CHECK(Engine::sample(image, u, v, true) == expected);
    }
}
TEST_CASE("single pixel and invalid textures are safe") {
    Image one{1, 1, {0xff123456}};
    CHECK(Engine::sample(one, -100.25f, 200.5f, true) == 0xff123456);
    CHECK(Engine::sample({}, 0, 0, true) == 0xff000000);
    CHECK(Engine::sample(one, std::numeric_limits<float>::infinity(), 0, true) == 0xff000000);
    Engine engine(1);
    CHECK_THROWS_AS(engine.setTexture({}), std::invalid_argument);
}
TEST_CASE("solid textures remain solid through interpolation and unusual "
          "dimensions") {
    Engine engine(42);
    engine.motion_blur = 0;
    engine.setTexture(Image{1, 1, {0xff2468ab}}, false);
    for (auto [w, h] : {std::pair{1, 1}, std::pair{17, 13}, std::pair{640, 360}}) {
        engine.resize(w, h);
        engine.render(1.f / 30);
        CHECK(engine.pixels().size() == size_t(w) * h);
        CHECK(std::all_of(engine.pixels().begin(), engine.pixels().end(),
                          [](auto p) { return p == 0xff2468ab; }));
    }
}
TEST_CASE("seeded animation is reproducible and evolves") {
    Engine a(1234), b(1234);
    a.resize(96, 54);
    b.resize(96, 54);
    for (int i = 0; i < 12; i++) {
        a.render(1.f / 30);
        b.render(1.f / 30);
    }
    CHECK(a.pixels() == b.pixels());
    auto previous = a.pixels();
    a.render(1.f / 30);
    CHECK(a.pixels() != previous);
    CHECK(std::all_of(a.pixels().begin(), a.pixels().end(), [](auto p) { return (p >> 24) == 255; }));
}
TEST_CASE("feedback fades predictably and resize clears history") {
    Engine a(2);
    a.resize(32, 18);
    a.motion_blur = 7;
    a.setTexture(Image{1, 1, {0xffffffff}}, false);
    a.render(1.f / 30);
    auto first = a.pixels()[0] & 255;
    a.render(1.f / 30);
    CHECK((a.pixels()[0] & 255) > first);
    a.resize(32, 18);
    a.render(1.f / 30);
    CHECK((a.pixels()[0] & 255) == first);
}
TEST_CASE("motion blur has the same elapsed time response at 30 60 and 120 FPS") {
    auto renderWhite = [](int fps) {
        Engine engine(123);
        engine.resize(32, 18);
        engine.motion_blur = 7;
        engine.setTexture(Image{1, 1, {0xffffffff}}, false);
        for (int frame = 0; frame < fps; frame++)
            engine.render(1.f / fps);
        return int(engine.pixels()[0] & 255);
    };
    int slow = renderWhite(30), medium = renderWhite(60), fast = renderWhite(120);
    CHECK(std::abs(slow - medium) <= 1);
    CHECK(std::abs(slow - fast) <= 1);
    float blur = .97f * std::pow(.7f, .27f);
    int expected = int(255 * (1 - std::pow(blur, 30.f)) + .5f);
    CHECK(std::abs(slow - expected) <= 1);
    CHECK(std::abs(fast - expected) <= 1);
}
TEST_CASE("texture transition reaches new image without stale feedback") {
    Engine a(5);
    a.resize(32, 18);
    a.motion_blur = 0;
    a.setTexture(Image{1, 1, {0xff000000}}, false);
    a.render(.1f);
    a.setTexture(Image{1, 1, {0xffffffff}}, true);
    a.render(.1f);
    CHECK((a.pixels()[0] & 255) > 0);
    CHECK((a.pixels()[0] & 255) < 255);
    for (int i = 0; i < 51; i++)
        a.render(.1f);
    CHECK(a.pixels()[0] == 0xffffffff);
}
TEST_CASE("seam blending joins opposite edges without changing a solid image") {
    auto solid = Image{4, 4, std::vector<uint32_t>(16, 0xff123456)};
    blendEdges(solid, .5f);
    CHECK(std::all_of(solid.pixels.begin(), solid.pixels.end(), [](auto p) { return p == 0xff123456; }));
    auto image = makeFallbackTexture(32);
    blendEdges(image, .1f);
    for (int x = 0; x < 32; x++)
        CHECK(image.pixels[x] == image.pixels[31 * 32 + x]);
    for (int y = 0; y < 32; y++)
        CHECK(image.pixels[y * 32] == image.pixels[y * 32 + 31]);
}
TEST_CASE("reject dimensions and nonfinite animation inputs") {
    Engine a(0);
    CHECK_THROWS_AS(a.resize(0, 360), std::invalid_argument);
    CHECK_THROWS_AS(a.resize(8000, 8000), std::invalid_argument);
    CHECK_THROWS_AS(a.render(-1), std::invalid_argument);
    CHECK_THROWS_AS(a.render(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    a.master_zoom = 0;
    CHECK_THROWS_AS(a.render(.03f), std::invalid_argument);
}
TEST_CASE("TGA decoder handles raw, RLE and origin flags") {
    std::vector<uint8_t> bytes(18, 0);
    bytes[2] = 2;
    bytes[12] = 2;
    bytes[14] = 1;
    bytes[16] = 24;
    bytes[17] = 0x20;
    bytes.insert(bytes.end(), {1, 2, 3, 4, 5, 6});
    auto image = decodeTga(bytes);
    REQUIRE(image.valid());
    CHECK(image.pixels == std::vector<uint32_t>{0xff030201, 0xff060504});
    bytes[17] = 0x30;
    image = decodeTga(bytes);
    CHECK(image.pixels == std::vector<uint32_t>{0xff060504, 0xff030201});
    bytes.resize(18);
    bytes[2] = 10;
    bytes[17] = 0x20;
    bytes.insert(bytes.end(), {0x81, 1, 2, 3});
    image = decodeTga(bytes);
    REQUIRE(image.valid());
    CHECK(image.pixels == std::vector<uint32_t>{0xff030201, 0xff030201});
    bytes[18] = 0x82;
    CHECK_FALSE(decodeTga(bytes).valid());
    bytes.resize(19);
    CHECK_FALSE(decodeTga(bytes).valid());
    bytes.resize(10);
    CHECK_FALSE(decodeTga(bytes).valid());
}
