#include "TestHelpers.hpp"
#include "draft3d/math/Intersect.hpp"

namespace draft3d {
namespace {

TEST(IntersectTest, RayHitsPlaneInFront) {
    const Ray ray{{0, 0, 5}, {0, 0, -1}};
    const auto t = intersectRayPlane(ray, Plane::fromPointNormal({0, 0, 1}, {0, 0, 1}));
    ASSERT_TRUE(t.has_value());
    EXPECT_FLOAT_EQ(*t, 4.0f);
}

TEST(IntersectTest, RayMissesPlaneBehindOrParallel) {
    const Plane ground = Plane::fromPointNormal({0, 0, 0}, {0, 0, 1});
    EXPECT_FALSE(intersectRayPlane({{0, 0, 5}, {0, 0, 1}}, ground).has_value());
    EXPECT_FALSE(intersectRayPlane({{0, 0, 5}, {1, 0, 0}}, ground).has_value());
}

TEST(IntersectTest, RayAabbEntryDistance) {
    const Aabb box{{-1, -1, -1}, {1, 1, 1}};
    const auto t = intersectRayAabb({{-5, 0, 0}, {1, 0, 0}}, box);
    ASSERT_TRUE(t.has_value());
    EXPECT_FLOAT_EQ(*t, 4.0f);
}

TEST(IntersectTest, RayAabbFromInsideReturnsZero) {
    const Aabb box{{-1, -1, -1}, {1, 1, 1}};
    const auto t = intersectRayAabb({{0, 0, 0}, {0, 1, 0}}, box);
    ASSERT_TRUE(t.has_value());
    EXPECT_FLOAT_EQ(*t, 0.0f);
}

TEST(IntersectTest, AxisAlignedRayOutsideSlabMisses) {
    const Aabb box{{-1, -1, -1}, {1, 1, 1}};
    EXPECT_FALSE(intersectRayAabb({{-5, 2, 0}, {1, 0, 0}}, box).has_value());
    EXPECT_FALSE(intersectRayAabb({{-5, 0, 0}, {-1, 0, 0}}, box).has_value());
}

TEST(IntersectTest, RayTriangleReportsBarycentrics) {
    const auto hit = intersectRayTriangle({{0.25f, 0.25f, 1}, {0, 0, -1}}, {0, 0, 0}, {1, 0, 0}, {0, 1, 0});
    ASSERT_TRUE(hit.has_value());
    EXPECT_FLOAT_EQ(hit->t, 1.0f);
    EXPECT_FLOAT_EQ(hit->u, 0.25f);
    EXPECT_FLOAT_EQ(hit->v, 0.25f);
}

TEST(IntersectTest, RayTriangleIsTwoSidedAndRejectsOutside) {
    EXPECT_TRUE(intersectRayTriangle({{0.2f, 0.2f, -1}, {0, 0, 1}}, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}).has_value());
    EXPECT_FALSE(intersectRayTriangle({{0.8f, 0.8f, 1}, {0, 0, -1}}, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}).has_value());
}

TEST(IntersectTest, ClosestPointsBetweenSkewLines) {
    const Ray ray{{0, -5, 1}, {0, 1, 0}};
    const auto closest = closestRayLine(ray, {-3, 0, 0}, {1, 0, 0});
    EXPECT_FALSE(closest.parallel);
    EXPECT_NEAR(closest.rayT, 5.0f, 1e-5f);
    EXPECT_NEAR(closest.lineS, 3.0f, 1e-5f);
    EXPECT_NEAR(closest.distance, 1.0f, 1e-5f);
}

TEST(IntersectTest, ClosestRaySegmentClampsToEndpoint) {
    const Ray ray{{5, 0, 1}, {0, 0, -1}};
    const auto closest = closestRaySegment(ray, {0, 0, 0}, {2, 0, 0});
    EXPECT_FLOAT_EQ(closest.lineS, 1.0f);
    EXPECT_NEAR(closest.distance, 3.0f, 1e-5f);
}

TEST(IntersectTest, PointSegmentDistance2D) {
    EXPECT_FLOAT_EQ(distancePointSegment({1, 1}, {0, 0}, {2, 0}), 1.0f);
    EXPECT_FLOAT_EQ(distancePointSegment({-3, 4}, {0, 0}, {2, 0}), 5.0f);
}

}  // namespace
}  // namespace draft3d
