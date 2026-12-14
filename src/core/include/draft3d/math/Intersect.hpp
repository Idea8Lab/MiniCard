#pragma once

#include <optional>

#include "draft3d/math/Geometry.hpp"

namespace draft3d {

struct TriangleHit {
    float t = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
};

struct RayLineClosest {
    float rayT = 0.0f;
    float lineS = 0.0f;
    float distance = 0.0f;
    bool parallel = false;
};

std::optional<float> intersectRayPlane(const Ray& ray, const Plane& plane);

std::optional<float> intersectRayAabb(const Ray& ray, const Aabb& box);

std::optional<TriangleHit> intersectRayTriangle(const Ray& ray, Vec3 a, Vec3 b, Vec3 c);

RayLineClosest closestRayLine(const Ray& ray, Vec3 linePoint, Vec3 lineDirection);

RayLineClosest closestRaySegment(const Ray& ray, Vec3 a, Vec3 b);

float distancePointSegment(Vec2 p, Vec2 a, Vec2 b);

}  // namespace draft3d
