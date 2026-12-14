#include "draft3d/edit/WorkPlane.hpp"

#include <cmath>

#include "draft3d/math/Intersect.hpp"

namespace draft3d {

namespace {

constexpr float kMaxPickDistance = 1e5f;

}  // namespace

float WorkPlane::snap(float value) const {
    if (!snapToGrid || gridStep <= 0.0f) {
        return value;
    }
    return std::round(value / gridStep) * gridStep;
}

Vec3 WorkPlane::snap(Vec3 point) const { return {snap(point.x), snap(point.y), elevation}; }

std::optional<Vec3> WorkPlane::pointUnder(const Ray& ray) const {
    const auto t = intersectRayPlane(ray, plane());
    if (!t) {
        return std::nullopt;
    }
    const Vec3 hit = ray.at(*t);
    if (distance(hit, ray.origin) > kMaxPickDistance) {
        return std::nullopt;
    }
    return snap(hit);
}

}  // namespace draft3d
