// SPDX-FileCopyrightText: 2026 The Finans contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "roomprobe.h"

#include <QByteArray>
#include <QSize>

#include <algorithm>
#include <cmath>

namespace {

struct Rgb
{
    float r, g, b;
};

Rgb mix(Rgb a, Rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

// A lamp: a soft-edged patch around (u, v), both 0-1 across the panorama.
float lamp(float u, float v, float cu, float cv, float halfU, float halfV)
{
    const float du = std::abs(u - cu) / halfU;
    const float dv = std::abs(v - cv) / halfV;
    const float d = std::max(du, dv);
    return std::clamp((1.2f - d) / 0.4f, 0.0f, 1.0f);
}

} // namespace

RoomProbe::RoomProbe(QQuick3DObject *parent)
    : QQuick3DTextureData(parent)
{
    constexpr int width = 256;
    constexpr int height = 128;
    const Rgb zenith{0.3f, 0.31f, 0.34f};
    const Rgb wall{0.24f, 0.25f, 0.28f};
    const Rgb table{0.18f, 0.135f, 0.1f};
    const Rgb floor{0.07f, 0.05f, 0.04f};

    QByteArray data(width * height * 4 * qsizetype(sizeof(float)), Qt::Uninitialized);
    auto *out = reinterpret_cast<float *>(data.data());
    // The first row of the data is the bottom of the panorama.
    for (int y = 0; y < height; ++y) {
        const float v = 1.0f - (y + 0.5f) / height;
        for (int x = 0; x < width; ++x) {
            const float u = (x + 0.5f) / width;
            Rgb c = v < 0.5f ? mix(zenith, wall, v / 0.5f) : mix(table, floor, (v - 0.5f) / 0.5f);
            // Lamps above, all the way round, so a turning piece always
            // catches one: a long one high up and three lower ones. None
            // at about 52 degrees up (v near 0.21): that is what a flat top
            // mirrors, seen from the board's camera, and it would wash out
            // all of it.
            const float light = 24.0f * lamp(u, v, 0.2f, 0.08f, 0.14f, 0.04f) + 18.0f * lamp(u, v, 0.45f, 0.34f, 0.04f, 0.04f)
                + 18.0f * lamp(u, v, 0.7f, 0.33f, 0.06f, 0.035f) + 14.0f * lamp(u, v, 0.92f, 0.36f, 0.03f, 0.04f);
            c = {c.r + light, c.g + light * 0.97f, c.b + light * 0.92f};
            *out++ = c.r;
            *out++ = c.g;
            *out++ = c.b;
            *out++ = 1.0f;
        }
    }
    setSize(QSize(width, height));
    setFormat(QQuick3DTextureData::RGBA32F);
    setHasTransparency(false);
    setTextureData(data);
}
