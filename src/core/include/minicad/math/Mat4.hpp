#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "minicad/math/Vec.hpp"

namespace minicad {

class Mat4 {
public:
    constexpr Mat4() = default;

    static constexpr Mat4 identity() { return Mat4{}; }
    static Mat4 translation(Vec3 offset);
    static Mat4 scale(Vec3 factors);
    static Mat4 rotation(Vec3 axis, float angleRadians);
    static Mat4 perspective(float fovYRadians, float aspect, float nearPlane, float farPlane);
    static Mat4 orthographic(float left, float right, float bottom, float top, float nearPlane, float farPlane);
    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up);
    static Mat4 view(Vec3 eye, Vec3 right, Vec3 up, Vec3 forward);

    constexpr float operator()(int row, int col) const { return m_[index(row, col)]; }
    constexpr float& operator()(int row, int col) { return m_[index(row, col)]; }

    const float* data() const { return m_.data(); }

    Mat4 operator*(const Mat4& other) const;
    Vec4 operator*(Vec4 v) const;

    Vec3 transformPoint(Vec3 point) const;
    Vec3 transformVector(Vec3 vector) const;

    Mat4 transposed() const;
    std::optional<Mat4> inverse() const;
    float determinant3x3() const;

    friend bool operator==(const Mat4&, const Mat4&) = default;

private:
    static constexpr std::size_t index(int row, int col) { return static_cast<std::size_t>(col * 4 + row); }

    std::array<float, 16> m_{1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                             0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
};

bool approxEqual(const Mat4& a, const Mat4& b, float epsilon = 1e-5f);

}  // namespace minicad
