#include <random>

#include "TestHelpers.hpp"
#include "draft3d/math/Mat4.hpp"
#include "draft3d/math/Quat.hpp"

namespace draft3d {
namespace {

TEST(Vec3Test, CrossProductFollowsRightHandRule) {
    EXPECT_EQ(cross({1, 0, 0}, {0, 1, 0}), (Vec3{0, 0, 1}));
    EXPECT_EQ(cross({0, 1, 0}, {0, 0, 1}), (Vec3{1, 0, 0}));
    EXPECT_EQ(cross({0, 0, 1}, {1, 0, 0}), (Vec3{0, 1, 0}));
}

TEST(Vec3Test, NormalizeHandlesZeroVector) {
    EXPECT_EQ(normalize(Vec3{}), Vec3{});
    EXPECT_FLOAT_EQ(length(normalize(Vec3{3, 4, 12})), 1.0f);
}

TEST(Mat4Test, TranslationMovesPointsButNotVectors) {
    const Mat4 t = Mat4::translation({1, 2, 3});
    EXPECT_VEC3_NEAR(t.transformPoint({1, 1, 1}), (Vec3{2, 3, 4}), 1e-6f);
    EXPECT_VEC3_NEAR(t.transformVector({1, 1, 1}), (Vec3{1, 1, 1}), 1e-6f);
}

TEST(Mat4Test, RotationAboutZTurnsXIntoY) {
    const Mat4 r = Mat4::rotation({0, 0, 1}, kPi / 2.0f);
    EXPECT_VEC3_NEAR(r.transformVector({1, 0, 0}), (Vec3{0, 1, 0}), 1e-6f);
}

TEST(Mat4Test, InverseOfRandomAffineMatricesIsExact) {
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> dist(-3.0f, 3.0f);
    std::uniform_real_distribution<float> scaleDist(0.2f, 4.0f);

    for (int i = 0; i < 200; ++i) {
        const Mat4 m = Mat4::translation({dist(rng), dist(rng), dist(rng)}) *
                       Mat4::rotation({dist(rng), dist(rng), dist(rng) + 0.1f}, dist(rng)) *
                       Mat4::scale({scaleDist(rng), scaleDist(rng), scaleDist(rng)});
        const auto inv = m.inverse();
        ASSERT_TRUE(inv.has_value());
        EXPECT_MAT4_NEAR(m * *inv, Mat4::identity(), 1e-4f);
        EXPECT_MAT4_NEAR(*inv * m, Mat4::identity(), 1e-4f);
    }
}

TEST(Mat4Test, InverseNeedsPivotingWhenLeadingEntryIsZero) {
    Mat4 m;
    m(0, 0) = 0.0f;
    m(0, 1) = 1.0f;
    m(1, 0) = 1.0f;
    m(1, 1) = 0.0f;
    const auto inv = m.inverse();
    ASSERT_TRUE(inv.has_value());
    EXPECT_MAT4_NEAR(m * *inv, Mat4::identity(), 1e-6f);
}

TEST(Mat4Test, SingularMatrixHasNoInverse) {
    EXPECT_FALSE(Mat4::scale({1, 0, 1}).inverse().has_value());
}

TEST(Mat4Test, PerspectiveMapsNearAndFarToClipBounds) {
    const Mat4 p = Mat4::perspective(toRadians(60.0f), 1.5f, 0.1f, 100.0f);
    EXPECT_NEAR(p.transformPoint({0, 0, -0.1f}).z, -1.0f, 1e-4f);
    EXPECT_NEAR(p.transformPoint({0, 0, -100.0f}).z, 1.0f, 1e-4f);
}

TEST(Mat4Test, LookAtPlacesTargetOnNegativeZ) {
    const Mat4 v = Mat4::lookAt({5, 5, 5}, {0, 0, 0}, {0, 0, 1});
    const Vec3 target = v.transformPoint({0, 0, 0});
    EXPECT_NEAR(target.x, 0.0f, 1e-5f);
    EXPECT_NEAR(target.y, 0.0f, 1e-5f);
    EXPECT_NEAR(target.z, -length(Vec3{5, 5, 5}), 1e-4f);
}

TEST(QuatTest, MatchesAxisAngleMatrix) {
    const Vec3 axis = normalize(Vec3{1, 2, 3});
    const float angle = 1.1f;
    const Quat q = Quat::fromAxisAngle(axis, angle);
    EXPECT_MAT4_NEAR(q.toMat4(), Mat4::rotation(axis, angle), 1e-5f);
    EXPECT_VEC3_NEAR(q.rotate({0.3f, -2.0f, 1.0f}), Mat4::rotation(axis, angle).transformVector({0.3f, -2.0f, 1.0f}),
                     1e-5f);
}

TEST(QuatTest, EulerXyzAppliesXThenYThenZ) {
    const Vec3 euler{toRadians(30.0f), toRadians(-45.0f), toRadians(70.0f)};
    const Mat4 expected = Mat4::rotation({0, 0, 1}, euler.z) * Mat4::rotation({0, 1, 0}, euler.y) *
                          Mat4::rotation({1, 0, 0}, euler.x);
    EXPECT_MAT4_NEAR(Quat::fromEulerXYZ(euler).toMat4(), expected, 1e-5f);
}

TEST(QuatTest, EulerRoundTrip) {
    const Vec3 euler{toRadians(12.0f), toRadians(-33.0f), toRadians(141.0f)};
    EXPECT_VEC3_NEAR(Quat::fromEulerXYZ(euler).toEulerXYZ(), euler, 1e-5f);
}

TEST(QuatTest, EulerHandlesGimbalLock) {
    const Vec3 euler{0.0f, kPi / 2.0f, toRadians(25.0f)};
    const Quat q = Quat::fromEulerXYZ(euler);
    const Quat back = Quat::fromEulerXYZ(q.toEulerXYZ());
    EXPECT_MAT4_NEAR(q.toMat4(), back.toMat4(), 1e-4f);
}

TEST(QuatTest, SlerpHalfwayIsHalfTheAngle) {
    const Quat a;
    const Quat b = Quat::fromAxisAngle({0, 0, 1}, kPi / 2.0f);
    EXPECT_VEC3_NEAR(slerp(a, b, 0.5f).rotate({1, 0, 0}), normalize(Vec3{1, 1, 0}), 1e-5f);
}

}  // namespace
}  // namespace draft3d
