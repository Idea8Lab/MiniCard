#pragma once

#include <limits>

#include "minicad/math/Mat4.hpp"
#include "minicad/math/Vec.hpp"

namespace minicad {

struct Ray {
    Vec3 origin;
    Vec3 direction{0.0f, 0.0f, -1.0f};

    constexpr Vec3 at(float t) const { return origin + direction * t; }
};

struct Plane {
    Vec3 normal{0.0f, 0.0f, 1.0f};
    float offset = 0.0f;

    static Plane fromPointNormal(Vec3 point, Vec3 normalDirection) {
        const Vec3 n = normalize(normalDirection);
        return {n, dot(n, point)};
    }

    constexpr float signedDistance(Vec3 point) const { return dot(normal, point) - offset; }
    constexpr Vec3 project(Vec3 point) const { return point - normal * signedDistance(point); }
};

struct Aabb {
    static constexpr float kInf = std::numeric_limits<float>::infinity();

    Vec3 min{kInf, kInf, kInf};
    Vec3 max{-kInf, -kInf, -kInf};

    constexpr bool isEmpty() const { return min.x > max.x || min.y > max.y || min.z > max.z; }

    constexpr void expand(Vec3 point) {
        min = cwiseMin(min, point);
        max = cwiseMax(max, point);
    }

    constexpr void expand(const Aabb& other) {
        if (!other.isEmpty()) {
            expand(other.min);
            expand(other.max);
        }
    }

    constexpr Vec3 center() const { return (min + max) * 0.5f; }
    constexpr Vec3 size() const { return isEmpty() ? Vec3{} : max - min; }

    constexpr bool contains(Vec3 p) const {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
    }

    Aabb transformed(const Mat4& m) const {
        if (isEmpty()) {
            return {};
        }
        Aabb result;
        for (int i = 0; i < 8; ++i) {
            const Vec3 corner{(i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z};
            result.expand(m.transformPoint(corner));
        }
        return result;
    }
};

}  // namespace minicad
