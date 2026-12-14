#pragma once

#include "minicad/math/Vec.hpp"

namespace minicad {

inline constexpr int kAciByBlock = 0;
inline constexpr int kAciByLayer = 256;
inline constexpr int kAciWhite = 7;

Vec3 aciToRgb(int index);
int nearestAci(Vec3 rgb);

}  // namespace minicad
