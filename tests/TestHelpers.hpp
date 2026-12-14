#pragma once

#include <gtest/gtest.h>

#include "minicad/math/Mat4.hpp"
#include "minicad/math/Vec.hpp"

namespace minicad::test {

inline ::testing::AssertionResult vecNear(const char* aExpr, const char* bExpr, const char*, Vec3 a, Vec3 b,
                                          float epsilon) {
    if (approxEqual(a, b, epsilon)) {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << aExpr << " = (" << a.x << ", " << a.y << ", " << a.z << ") vs " << bExpr
                                         << " = (" << b.x << ", " << b.y << ", " << b.z << "), epsilon " << epsilon;
}

inline ::testing::AssertionResult matNear(const char* aExpr, const char* bExpr, const char*, const Mat4& a,
                                          const Mat4& b, float epsilon) {
    if (approxEqual(a, b, epsilon)) {
        return ::testing::AssertionSuccess();
    }
    auto failure = ::testing::AssertionFailure();
    failure << aExpr << " differs from " << bExpr << ":\n";
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            failure << a(r, c) << '/' << b(r, c) << (c == 3 ? "\n" : "  ");
        }
    }
    return failure;
}

}  // namespace minicad::test

#define EXPECT_VEC3_NEAR(a, b, eps) EXPECT_PRED_FORMAT3(::minicad::test::vecNear, a, b, eps)
#define EXPECT_MAT4_NEAR(a, b, eps) EXPECT_PRED_FORMAT3(::minicad::test::matNear, a, b, eps)
