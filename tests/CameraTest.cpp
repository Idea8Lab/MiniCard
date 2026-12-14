#include "TestHelpers.hpp"
#include "minicad/view/OrbitCamera.hpp"

namespace minicad {
namespace {

constexpr Vec2 kViewport{1280.0f, 720.0f};

TEST(OrbitCameraTest, CenterRayPassesThroughTarget) {
    OrbitCamera camera;
    camera.target = {1, 2, 3};
    for (const auto projection : {Projection::Perspective, Projection::Orthographic}) {
        camera.projection = projection;
        const Ray ray = camera.rayThrough({kViewport.x / 2, kViewport.y / 2}, kViewport);
        const Vec3 toTarget = camera.target - ray.origin;
        EXPECT_NEAR(length(cross(toTarget, ray.direction)), 0.0f, 1e-3f);
        EXPECT_GT(dot(toTarget, ray.direction), 0.0f);
    }
}

TEST(OrbitCameraTest, ProjectInvertsRayThrough) {
    OrbitCamera camera;
    const Vec2 pixel{300.0f, 500.0f};
    const Ray ray = camera.rayThrough(pixel, kViewport);
    const auto projected = camera.project(ray.at(7.0f), kViewport);
    ASSERT_TRUE(projected.has_value());
    EXPECT_NEAR(projected->x, pixel.x, 0.05f);
    EXPECT_NEAR(projected->y, pixel.y, 0.05f);
}

TEST(OrbitCameraTest, StandardViewsLookAlongExpectedAxes) {
    OrbitCamera camera;
    camera.setView(StandardView::Top);
    EXPECT_VEC3_NEAR(camera.forward(), (Vec3{0, 0, -1}), 1e-5f);
    EXPECT_VEC3_NEAR(camera.right(), (Vec3{1, 0, 0}), 1e-5f);
    EXPECT_VEC3_NEAR(camera.up(), (Vec3{0, 1, 0}), 1e-5f);

    camera.setView(StandardView::Front);
    EXPECT_VEC3_NEAR(camera.forward(), (Vec3{0, 1, 0}), 1e-5f);
    EXPECT_VEC3_NEAR(camera.up(), (Vec3{0, 0, 1}), 1e-5f);

    camera.setView(StandardView::Right);
    EXPECT_VEC3_NEAR(camera.forward(), (Vec3{-1, 0, 0}), 1e-5f);
}

TEST(OrbitCameraTest, OrbitClampsPitch) {
    OrbitCamera camera;
    camera.orbit(0.0f, 10.0f);
    EXPECT_FLOAT_EQ(camera.pitch, kPi / 2.0f);
    camera.orbit(0.0f, -20.0f);
    EXPECT_FLOAT_EQ(camera.pitch, -kPi / 2.0f);
}

TEST(OrbitCameraTest, PanMovesTargetInScreenPlane) {
    OrbitCamera camera;
    camera.setView(StandardView::Front);
    const float unitsPerPixel = camera.worldUnitsPerPixel(kViewport.y);
    camera.pan(-100.0f, 0.0f, kViewport.y);
    EXPECT_VEC3_NEAR(camera.target, (Vec3{100.0f * unitsPerPixel, 0, 0}), 1e-4f);
}

TEST(OrbitCameraTest, FrameFitsBoundsInView) {
    OrbitCamera camera;
    const Aabb bounds{{-5, -5, 0}, {5, 5, 4}};
    camera.frame(bounds, kViewport);
    EXPECT_VEC3_NEAR(camera.target, bounds.center(), 1e-5f);

    for (int i = 0; i < 8; ++i) {
        const Vec3 corner{(i & 1) ? bounds.max.x : bounds.min.x, (i & 2) ? bounds.max.y : bounds.min.y,
                          (i & 4) ? bounds.max.z : bounds.min.z};
        const auto pixel = camera.project(corner, kViewport);
        ASSERT_TRUE(pixel.has_value());
        EXPECT_GE(pixel->x, 0.0f);
        EXPECT_LE(pixel->x, kViewport.x);
        EXPECT_GE(pixel->y, 0.0f);
        EXPECT_LE(pixel->y, kViewport.y);
    }
}

TEST(OrbitCameraTest, ZoomIsClamped) {
    OrbitCamera camera;
    camera.zoom(1e-9f);
    EXPECT_FLOAT_EQ(camera.distance, OrbitCamera::kMinDistance);
    camera.zoom(1e9f);
    EXPECT_FLOAT_EQ(camera.distance, OrbitCamera::kMaxDistance);
}

}  // namespace
}  // namespace minicad
