#include "minicad/io/AciColors.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace minicad {

namespace {

constexpr std::array<float, 5> kAciValues{1.0f, 0.647f, 0.498f, 0.298f, 0.149f};
constexpr std::array<float, 6> kAciGrays{51.0f, 91.0f, 132.0f, 173.0f, 214.0f, 255.0f};
constexpr std::array<Vec3, 10> kAciStandard{{
    {0.0f, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f},
    {1.0f, 1.0f, 0.0f},
    {0.0f, 1.0f, 0.0f},
    {0.0f, 1.0f, 1.0f},
    {0.0f, 0.0f, 1.0f},
    {1.0f, 0.0f, 1.0f},
    {1.0f, 1.0f, 1.0f},
    {128.0f / 255.0f, 128.0f / 255.0f, 128.0f / 255.0f},
    {192.0f / 255.0f, 192.0f / 255.0f, 192.0f / 255.0f},
}};

Vec3 hsvToRgb(float hueDegrees, float saturation, float value) {
    const float h = std::fmod(hueDegrees, 360.0f) / 60.0f;
    const int sector = static_cast<int>(h);
    const float f = h - static_cast<float>(sector);
    const float p = value * (1.0f - saturation);
    const float q = value * (1.0f - saturation * f);
    const float t = value * (1.0f - saturation * (1.0f - f));
    switch (sector) {
        case 0:
            return {value, t, p};
        case 1:
            return {q, value, p};
        case 2:
            return {p, value, t};
        case 3:
            return {p, q, value};
        case 4:
            return {t, p, value};
        default:
            return {value, p, q};
    }
}

}  // namespace

Vec3 aciToRgb(int index) {
    index = std::abs(index);
    if (index >= 1 && index <= 9) {
        return kAciStandard[static_cast<std::size_t>(index)];
    }
    if (index >= 10 && index <= 249) {
        const int hueStep = (index - 10) / 10;
        const int sub = (index - 10) % 10;
        const float saturation = sub % 2 == 0 ? 1.0f : 0.5f;
        return hsvToRgb(static_cast<float>(hueStep) * 15.0f, saturation, kAciValues[static_cast<std::size_t>(sub / 2)]);
    }
    if (index >= 250 && index <= 255) {
        const float gray = kAciGrays[static_cast<std::size_t>(index - 250)] / 255.0f;
        return {gray, gray, gray};
    }
    return kAciStandard[kAciWhite];
}

int nearestAci(Vec3 rgb) {
    int best = kAciWhite;
    float bestDistance = std::numeric_limits<float>::max();
    for (int index = 1; index <= 255; ++index) {
        const float distance = lengthSquared(aciToRgb(index) - rgb);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = index;
        }
    }
    return best;
}

}  // namespace minicad
