#include "minicad/view/OrbitCamera.hpp"

#include <algorithm>
#include <cmath>

namespace minicad {

namespace {

constexpr float kHalfPi = kPi * 0.5f;

float aspectOf(Vec2 viewportSize) { return viewportSize.y > 0.0f ? viewportSize.x / viewportSize.y : 1.0f; }

}  // namespace

Vec3 OrbitCamera::eye() const {
    const float cp = std::cos(pitch);
    return target + Vec3{cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch)} * distance;
}

Vec3 OrbitCamera::forward() const { return normalize(target - eye()); }

Vec3 OrbitCamera::right() const { return {-std::sin(yaw), std::cos(yaw), 0.0f}; }

Vec3 OrbitCamera::up() const { return cross(right(), forward()); }

Mat4 OrbitCamera::viewMatrix() const { return Mat4::view(eye(), right(), up(), forward()); }

Mat4 OrbitCamera::projectionMatrix(float aspect) const {
    if (projection == Projection::Orthographic) {
        const float halfHeight = distance * std::tan(fovY * 0.5f);
        const float halfWidth = halfHeight * aspect;
        return Mat4::orthographic(-halfWidth, halfWidth, -halfHeight, halfHeight, -distance * 50.0f, distance * 50.0f);
    }
    const float nearPlane = std::max(0.01f, distance * 0.01f);
    const float farPlane = distance * 200.0f + 100.0f;
    return Mat4::perspective(fovY, aspect, nearPlane, farPlane);
}

Mat4 OrbitCamera::viewProjection(Vec2 viewportSize) const {
    return projectionMatrix(aspectOf(viewportSize)) * viewMatrix();
}

void OrbitCamera::orbit(float deltaYaw, float deltaPitch) {
    yaw = std::remainder(yaw + deltaYaw, 2.0f * kPi);
    pitch = std::clamp(pitch + deltaPitch, -kHalfPi, kHalfPi);
}

void OrbitCamera::pan(float deltaXPixels, float deltaYPixels, float viewportHeight) {
    const float scale = worldUnitsPerPixel(viewportHeight);
    target += (right() * -deltaXPixels + up() * deltaYPixels) * scale;
}

void OrbitCamera::zoom(float factor) { distance = std::clamp(distance * factor, kMinDistance, kMaxDistance); }

void OrbitCamera::setView(StandardView view) {
    switch (view) {
        case StandardView::Top:
            yaw = -kHalfPi;
            pitch = kHalfPi;
            break;
        case StandardView::Bottom:
            yaw = -kHalfPi;
            pitch = -kHalfPi;
            break;
        case StandardView::Front:
            yaw = -kHalfPi;
            pitch = 0.0f;
            break;
        case StandardView::Back:
            yaw = kHalfPi;
            pitch = 0.0f;
            break;
        case StandardView::Right:
            yaw = 0.0f;
            pitch = 0.0f;
            break;
        case StandardView::Left:
            yaw = kPi;
            pitch = 0.0f;
            break;
        case StandardView::Iso:
            yaw = -kPi * 0.25f;
            pitch = std::atan(1.0f / std::sqrt(2.0f));
            break;
    }
}

void OrbitCamera::frame(const Aabb& bounds, Vec2 viewportSize) {
    if (bounds.isEmpty()) {
        target = {};
        distance = 14.0f;
        return;
    }
    target = bounds.center();
    const float radius = std::max(length(bounds.size()) * 0.5f, 0.25f);
    const float aspect = aspectOf(viewportSize);
    const float halfFovX = std::atan(std::tan(fovY * 0.5f) * aspect);
    const float limitingHalfFov = std::min(fovY * 0.5f, halfFovX);
    distance = std::clamp(radius / std::sin(limitingHalfFov) * 1.05f, kMinDistance, kMaxDistance);
}

Ray OrbitCamera::rayThrough(Vec2 pixel, Vec2 viewportSize) const {
    const float ndcX = 2.0f * pixel.x / viewportSize.x - 1.0f;
    const float ndcY = 1.0f - 2.0f * pixel.y / viewportSize.y;

    const auto inverse = viewProjection(viewportSize).inverse();
    if (!inverse) {
        return {eye(), forward()};
    }
    const Vec3 nearPoint = inverse->transformPoint({ndcX, ndcY, -1.0f});
    const Vec3 farPoint = inverse->transformPoint({ndcX, ndcY, 1.0f});
    return {nearPoint, normalize(farPoint - nearPoint)};
}

std::optional<Vec2> OrbitCamera::project(Vec3 world, Vec2 viewportSize) const {
    const Vec4 clip = viewProjection(viewportSize) * Vec4{world, 1.0f};
    if (clip.w <= 1e-6f) {
        return std::nullopt;
    }
    const float ndcX = clip.x / clip.w;
    const float ndcY = clip.y / clip.w;
    return Vec2{(ndcX + 1.0f) * 0.5f * viewportSize.x, (1.0f - ndcY) * 0.5f * viewportSize.y};
}

float OrbitCamera::worldUnitsPerPixel(float viewportHeight) const {
    if (viewportHeight <= 0.0f) {
        return 0.0f;
    }
    return 2.0f * distance * std::tan(fovY * 0.5f) / viewportHeight;
}

}  // namespace minicad
