#include "draft3d/math/Quat.hpp"

#include <algorithm>
#include <cmath>

namespace draft3d {

Quat Quat::fromAxisAngle(Vec3 axis, float angleRadians) {
    const Vec3 a = normalize(axis);
    const float half = angleRadians * 0.5f;
    const float s = std::sin(half);
    return {a.x * s, a.y * s, a.z * s, std::cos(half)};
}

Quat Quat::fromEulerXYZ(Vec3 anglesRadians) {
    const Quat qx = fromAxisAngle({1.0f, 0.0f, 0.0f}, anglesRadians.x);
    const Quat qy = fromAxisAngle({0.0f, 1.0f, 0.0f}, anglesRadians.y);
    const Quat qz = fromAxisAngle({0.0f, 0.0f, 1.0f}, anglesRadians.z);
    return (qz * qy * qx).normalized();
}

Vec3 Quat::toEulerXYZ() const {
    const Mat4 m = toMat4();
    const float sinY = std::clamp(-m(2, 0), -1.0f, 1.0f);
    const float angleY = std::asin(sinY);

    if (std::abs(sinY) < 0.99999f) {
        return {std::atan2(m(2, 1), m(2, 2)), angleY, std::atan2(m(1, 0), m(0, 0))};
    }
    return {0.0f, angleY, std::atan2(-m(0, 1), m(1, 1))};
}

Mat4 Quat::toMat4() const {
    const Quat q = normalized();
    const float xx = q.x * q.x;
    const float yy = q.y * q.y;
    const float zz = q.z * q.z;
    const float xy = q.x * q.y;
    const float xz = q.x * q.z;
    const float yz = q.y * q.z;
    const float wx = q.w * q.x;
    const float wy = q.w * q.y;
    const float wz = q.w * q.z;

    Mat4 m;
    m(0, 0) = 1.0f - 2.0f * (yy + zz);
    m(0, 1) = 2.0f * (xy - wz);
    m(0, 2) = 2.0f * (xz + wy);
    m(1, 0) = 2.0f * (xy + wz);
    m(1, 1) = 1.0f - 2.0f * (xx + zz);
    m(1, 2) = 2.0f * (yz - wx);
    m(2, 0) = 2.0f * (xz - wy);
    m(2, 1) = 2.0f * (yz + wx);
    m(2, 2) = 1.0f - 2.0f * (xx + yy);
    return m;
}

Quat Quat::operator*(const Quat& o) const {
    return {w * o.x + x * o.w + y * o.z - z * o.y,
            w * o.y - x * o.z + y * o.w + z * o.x,
            w * o.z + x * o.y - y * o.x + z * o.w,
            w * o.w - x * o.x - y * o.y - z * o.z};
}

Vec3 Quat::rotate(Vec3 v) const {
    const Vec3 u{x, y, z};
    const Vec3 t = cross(u, v) * 2.0f;
    return v + t * w + cross(u, t);
}

Quat Quat::normalized() const {
    const float n = std::sqrt(dot(*this));
    if (n < 1e-12f) {
        return {};
    }
    return {x / n, y / n, z / n, w / n};
}

Quat slerp(const Quat& a, const Quat& b, float t) {
    Quat end = b;
    float cosTheta = a.dot(b);
    if (cosTheta < 0.0f) {
        end = {-b.x, -b.y, -b.z, -b.w};
        cosTheta = -cosTheta;
    }

    if (cosTheta > 0.9995f) {
        return Quat{a.x + (end.x - a.x) * t, a.y + (end.y - a.y) * t, a.z + (end.z - a.z) * t,
                    a.w + (end.w - a.w) * t}
            .normalized();
    }

    const float theta = std::acos(cosTheta);
    const float sinTheta = std::sin(theta);
    const float wa = std::sin((1.0f - t) * theta) / sinTheta;
    const float wb = std::sin(t * theta) / sinTheta;
    return {a.x * wa + end.x * wb, a.y * wa + end.y * wb, a.z * wa + end.z * wb, a.w * wa + end.w * wb};
}

}  // namespace draft3d
