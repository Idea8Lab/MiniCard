#include "draft3d/math/Intersect.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace draft3d {

namespace {

constexpr float kParallelEpsilon = 1e-9f;

}  // namespace

std::optional<float> intersectRayPlane(const Ray& ray, const Plane& plane) {
    const float denom = dot(plane.normal, ray.direction);
    if (std::abs(denom) < kParallelEpsilon) {
        return std::nullopt;
    }
    const float t = (plane.offset - dot(plane.normal, ray.origin)) / denom;
    if (t < 0.0f) {
        return std::nullopt;
    }
    return t;
}

std::optional<float> intersectRayAabb(const Ray& ray, const Aabb& box) {
    if (box.isEmpty()) {
        return std::nullopt;
    }

    float tMin = 0.0f;
    float tMax = std::numeric_limits<float>::max();

    for (int axis = 0; axis < 3; ++axis) {
        const float origin = ray.origin[axis];
        const float dir = ray.direction[axis];
        const float lo = box.min[axis];
        const float hi = box.max[axis];

        if (std::abs(dir) < kParallelEpsilon) {
            if (origin < lo || origin > hi) {
                return std::nullopt;
            }
            continue;
        }

        float t0 = (lo - origin) / dir;
        float t1 = (hi - origin) / dir;
        if (t0 > t1) {
            std::swap(t0, t1);
        }
        tMin = std::max(tMin, t0);
        tMax = std::min(tMax, t1);
        if (tMin > tMax) {
            return std::nullopt;
        }
    }
    return tMin;
}

std::optional<TriangleHit> intersectRayTriangle(const Ray& ray, Vec3 a, Vec3 b, Vec3 c) {
    const Vec3 edge1 = b - a;
    const Vec3 edge2 = c - a;
    const Vec3 p = cross(ray.direction, edge2);
    const float det = dot(edge1, p);
    if (std::abs(det) < 1e-12f) {
        return std::nullopt;
    }

    const float invDet = 1.0f / det;
    const Vec3 s = ray.origin - a;
    const float u = dot(s, p) * invDet;
    if (u < 0.0f || u > 1.0f) {
        return std::nullopt;
    }

    const Vec3 q = cross(s, edge1);
    const float v = dot(ray.direction, q) * invDet;
    if (v < 0.0f || u + v > 1.0f) {
        return std::nullopt;
    }

    const float t = dot(edge2, q) * invDet;
    if (t < 0.0f) {
        return std::nullopt;
    }
    return TriangleHit{t, u, v};
}

RayLineClosest closestRayLine(const Ray& ray, Vec3 linePoint, Vec3 lineDirection) {
    const Vec3 w = ray.origin - linePoint;
    const float a = dot(ray.direction, ray.direction);
    const float b = dot(ray.direction, lineDirection);
    const float c = dot(lineDirection, lineDirection);
    const float d = dot(ray.direction, w);
    const float e = dot(lineDirection, w);
    const float denom = a * c - b * b;

    RayLineClosest result;
    if (denom <= 1e-6f * a * c) {
        result.parallel = true;
        result.rayT = 0.0f;
        result.lineS = c > 0.0f ? e / c : 0.0f;
    } else {
        result.rayT = (b * e - c * d) / denom;
        result.lineS = (a * e - b * d) / denom;
        if (result.rayT < 0.0f) {
            result.rayT = 0.0f;
            result.lineS = c > 0.0f ? e / c : 0.0f;
        }
    }
    result.distance = distance(ray.at(result.rayT), linePoint + lineDirection * result.lineS);
    return result;
}

RayLineClosest closestRaySegment(const Ray& ray, Vec3 a, Vec3 b) {
    const Vec3 segment = b - a;
    RayLineClosest result = closestRayLine(ray, a, segment);
    if (result.lineS >= 0.0f && result.lineS <= 1.0f) {
        return result;
    }

    result.lineS = std::clamp(result.lineS, 0.0f, 1.0f);
    const Vec3 endpoint = a + segment * result.lineS;
    const float dirLengthSq = lengthSquared(ray.direction);
    result.rayT = dirLengthSq > 0.0f ? std::max(0.0f, dot(endpoint - ray.origin, ray.direction) / dirLengthSq) : 0.0f;
    result.distance = distance(ray.at(result.rayT), endpoint);
    return result;
}

float distancePointSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float lenSq = dot(ab, ab);
    if (lenSq <= 1e-12f) {
        return distance(p, a);
    }
    const float t = std::clamp(dot(p - a, ab) / lenSq, 0.0f, 1.0f);
    return distance(p, a + ab * t);
}

}  // namespace draft3d
