#pragma once

#include <optional>

#include "minicad/math/Geometry.hpp"

namespace minicad {

enum class StandardView { Top, Bottom, Front, Back, Right, Left, Iso };

enum class Projection { Perspective, Orthographic };

class OrbitCamera {
public:
    Vec3 target;
    float distance = 14.0f;
    float yaw = toRadians(-55.0f);
    float pitch = toRadians(30.0f);
    float fovY = toRadians(45.0f);
    Projection projection = Projection::Perspective;

    Vec3 eye() const;
    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;

    Mat4 viewMatrix() const;
    Mat4 projectionMatrix(float aspect) const;
    Mat4 viewProjection(Vec2 viewportSize) const;

    void orbit(float deltaYaw, float deltaPitch);
    void pan(float deltaXPixels, float deltaYPixels, float viewportHeight);
    void zoom(float factor);
    void setView(StandardView view);
    void frame(const Aabb& bounds, Vec2 viewportSize);

    Ray rayThrough(Vec2 pixel, Vec2 viewportSize) const;
    std::optional<Vec2> project(Vec3 world, Vec2 viewportSize) const;
    float worldUnitsPerPixel(float viewportHeight) const;

    static constexpr float kMinDistance = 0.05f;
    static constexpr float kMaxDistance = 5000.0f;
};

}  // namespace minicad
