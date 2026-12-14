#pragma once

#include "minicad/math/Mat4.hpp"
#include "minicad/math/Vec.hpp"

namespace minicad {

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    static Quat fromAxisAngle(Vec3 axis, float angleRadians);
    static Quat fromEulerXYZ(Vec3 anglesRadians);

    Vec3 toEulerXYZ() const;
    Mat4 toMat4() const;

    Quat operator*(const Quat& other) const;
    Vec3 rotate(Vec3 v) const;

    Quat conjugate() const { return {-x, -y, -z, w}; }
    Quat normalized() const;
    float dot(const Quat& other) const { return x * other.x + y * other.y + z * other.z + w * other.w; }
};

Quat slerp(const Quat& a, const Quat& b, float t);

}  // namespace minicad
