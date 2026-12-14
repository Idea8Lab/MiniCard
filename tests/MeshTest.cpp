#include <cmath>

#include "TestHelpers.hpp"
#include "minicad/geometry/Primitives.hpp"

namespace minicad {
namespace {

float polygonArea(float radius, int segments) {
    return 0.5f * static_cast<float>(segments) * radius * radius * std::sin(2.0f * kPi / static_cast<float>(segments));
}

TEST(PrimitivesTest, BoxHasExactVolumeAreaAndBounds) {
    const Mesh box = primitives::box({2, 3, 4});
    EXPECT_EQ(box.triangleCount(), 12u);
    EXPECT_NEAR(box.volume(), 24.0f, 1e-4f);
    EXPECT_NEAR(box.surfaceArea(), 2.0f * (6 + 8 + 12), 1e-4f);
    EXPECT_TRUE(box.isClosed());

    const Aabb b = box.bounds();
    EXPECT_VEC3_NEAR(b.min, (Vec3{-1, -1.5f, 0}), 1e-6f);
    EXPECT_VEC3_NEAR(b.max, (Vec3{1, 1.5f, 4}), 1e-6f);
}

TEST(PrimitivesTest, CylinderVolumeMatchesInscribedPrism) {
    const int segments = 32;
    const Mesh mesh = primitives::cylinder(1.5f, 2.0f, segments);
    EXPECT_TRUE(mesh.isClosed());
    EXPECT_NEAR(mesh.volume(), polygonArea(1.5f, segments) * 2.0f, 1e-3f);
}

TEST(PrimitivesTest, ConeVolumeIsOneThirdOfPrism) {
    const int segments = 40;
    const Mesh mesh = primitives::cone(1.0f, 3.0f, segments);
    EXPECT_TRUE(mesh.isClosed());
    EXPECT_NEAR(mesh.volume(), polygonArea(1.0f, segments) * 3.0f / 3.0f, 1e-3f);
}

TEST(PrimitivesTest, HighResolutionSphereApproachesAnalyticVolume) {
    const Mesh mesh = primitives::sphere(2.0f, 128, 64);
    EXPECT_TRUE(mesh.isClosed());
    const float exact = 4.0f / 3.0f * kPi * 8.0f;
    EXPECT_NEAR(mesh.volume(), exact, exact * 0.005f);
    EXPECT_NEAR(mesh.surfaceArea(), 4.0f * kPi * 4.0f, 4.0f * kPi * 4.0f * 0.005f);
}

TEST(PrimitivesTest, TorusVolumeMatchesPappusTheorem) {
    const Mesh mesh = primitives::torus(2.0f, 0.5f, 128, 64);
    EXPECT_TRUE(mesh.isClosed());
    const float exact = 2.0f * kPi * kPi * 2.0f * 0.25f;
    EXPECT_NEAR(mesh.volume(), exact, exact * 0.005f);
}

TEST(PrimitivesTest, AllNormalsAreUnitLength) {
    for (const Mesh& mesh : {primitives::box({1, 2, 3}), primitives::sphere(1, 16, 8), primitives::cylinder(1, 2, 12),
                             primitives::cone(1, 2, 12), primitives::torus(1, 0.3f, 16, 8)}) {
        ASSERT_EQ(mesh.normals.size(), mesh.positions.size());
        for (const Vec3& n : mesh.normals) {
            EXPECT_NEAR(length(n), 1.0f, 1e-4f);
        }
    }
}

TEST(PrimitivesTest, LowSegmentCountsAreClamped) {
    const Mesh mesh = primitives::cylinder(1, 1, 1);
    EXPECT_TRUE(mesh.isClosed());
    EXPECT_GT(mesh.volume(), 0.0f);
}

TEST(MeshTest, WeldMergesSharedCornersAndDropsDegenerateTriangles) {
    Mesh box = primitives::box({2, 3, 4});
    box.addTriangle(0, 0, 1);
    const WeldedMesh welded = box.weld();
    EXPECT_EQ(welded.positions.size(), 8u);
    EXPECT_EQ(welded.indices.size(), 36u);

    Mesh rebuilt;
    rebuilt.positions = welded.positions;
    rebuilt.indices = welded.indices;
    EXPECT_TRUE(rebuilt.isClosed());
    EXPECT_NEAR(rebuilt.volume(), 24.0f, 1e-4f);
}

TEST(MeshTest, OpenMeshIsNotClosed) {
    Mesh quad;
    quad.addQuad({0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1});
    EXPECT_FALSE(quad.isClosed());
    EXPECT_FALSE(Mesh{}.isClosed());
}

TEST(MeshTest, InconsistentWindingIsNotClosed) {
    Mesh box = primitives::box({1, 1, 1});
    std::swap(box.indices[1], box.indices[2]);
    EXPECT_FALSE(box.isClosed());
}

TEST(MeshTest, MirroredTransformKeepsOutwardWinding) {
    const Mesh box = primitives::box({1, 2, 3});
    const Mesh mirrored = box.transformed(Mat4::scale({-1, 1, 1}));
    EXPECT_NEAR(mirrored.volume(), 6.0f, 1e-4f);
    EXPECT_TRUE(mirrored.isClosed());
}

TEST(MeshTest, ScaledVolumeScalesByDeterminant) {
    const Mesh sphere = primitives::sphere(1, 32, 16);
    const Mesh scaled = sphere.transformed(Mat4::scale({2, 3, 0.5f}));
    EXPECT_NEAR(scaled.volume(), sphere.volume() * 3.0f, 1e-3f);
}

}  // namespace
}  // namespace minicad
