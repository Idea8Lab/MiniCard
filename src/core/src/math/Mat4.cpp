#include "minicad/math/Mat4.hpp"

#include <cmath>
#include <utility>

namespace minicad {

Mat4 Mat4::translation(Vec3 offset) {
    Mat4 m;
    m(0, 3) = offset.x;
    m(1, 3) = offset.y;
    m(2, 3) = offset.z;
    return m;
}

Mat4 Mat4::scale(Vec3 factors) {
    Mat4 m;
    m(0, 0) = factors.x;
    m(1, 1) = factors.y;
    m(2, 2) = factors.z;
    return m;
}

Mat4 Mat4::rotation(Vec3 axis, float angleRadians) {
    const Vec3 a = normalize(axis);
    const float c = std::cos(angleRadians);
    const float s = std::sin(angleRadians);
    const float t = 1.0f - c;

    Mat4 m;
    m(0, 0) = t * a.x * a.x + c;
    m(0, 1) = t * a.x * a.y - s * a.z;
    m(0, 2) = t * a.x * a.z + s * a.y;
    m(1, 0) = t * a.x * a.y + s * a.z;
    m(1, 1) = t * a.y * a.y + c;
    m(1, 2) = t * a.y * a.z - s * a.x;
    m(2, 0) = t * a.x * a.z - s * a.y;
    m(2, 1) = t * a.y * a.z + s * a.x;
    m(2, 2) = t * a.z * a.z + c;
    return m;
}

Mat4 Mat4::perspective(float fovYRadians, float aspect, float nearPlane, float farPlane) {
    const float f = 1.0f / std::tan(fovYRadians * 0.5f);
    Mat4 m;
    m(0, 0) = f / aspect;
    m(1, 1) = f;
    m(2, 2) = (farPlane + nearPlane) / (nearPlane - farPlane);
    m(2, 3) = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);
    m(3, 2) = -1.0f;
    m(3, 3) = 0.0f;
    return m;
}

Mat4 Mat4::orthographic(float left, float right, float bottom, float top, float nearPlane, float farPlane) {
    Mat4 m;
    m(0, 0) = 2.0f / (right - left);
    m(1, 1) = 2.0f / (top - bottom);
    m(2, 2) = -2.0f / (farPlane - nearPlane);
    m(0, 3) = -(right + left) / (right - left);
    m(1, 3) = -(top + bottom) / (top - bottom);
    m(2, 3) = -(farPlane + nearPlane) / (farPlane - nearPlane);
    return m;
}

Mat4 Mat4::view(Vec3 eye, Vec3 right, Vec3 up, Vec3 forward) {
    Mat4 m;
    m(0, 0) = right.x;
    m(0, 1) = right.y;
    m(0, 2) = right.z;
    m(1, 0) = up.x;
    m(1, 1) = up.y;
    m(1, 2) = up.z;
    m(2, 0) = -forward.x;
    m(2, 1) = -forward.y;
    m(2, 2) = -forward.z;
    m(0, 3) = -dot(right, eye);
    m(1, 3) = -dot(up, eye);
    m(2, 3) = dot(forward, eye);
    return m;
}

Mat4 Mat4::lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 forward = normalize(target - eye);
    const Vec3 right = normalize(cross(forward, up));
    const Vec3 trueUp = cross(right, forward);
    return view(eye, right, trueUp, forward);
}

Mat4 Mat4::operator*(const Mat4& other) const {
    Mat4 result;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += (*this)(row, k) * other(k, col);
            }
            result(row, col) = sum;
        }
    }
    return result;
}

Vec4 Mat4::operator*(Vec4 v) const {
    const auto& m = *this;
    return {m(0, 0) * v.x + m(0, 1) * v.y + m(0, 2) * v.z + m(0, 3) * v.w,
            m(1, 0) * v.x + m(1, 1) * v.y + m(1, 2) * v.z + m(1, 3) * v.w,
            m(2, 0) * v.x + m(2, 1) * v.y + m(2, 2) * v.z + m(2, 3) * v.w,
            m(3, 0) * v.x + m(3, 1) * v.y + m(3, 2) * v.z + m(3, 3) * v.w};
}

Vec3 Mat4::transformPoint(Vec3 point) const {
    const Vec4 r = (*this) * Vec4{point, 1.0f};
    if (std::abs(r.w) > 1e-12f && r.w != 1.0f) {
        return r.xyz() / r.w;
    }
    return r.xyz();
}

Vec3 Mat4::transformVector(Vec3 vector) const { return ((*this) * Vec4{vector, 0.0f}).xyz(); }

Mat4 Mat4::transposed() const {
    Mat4 result;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            result(row, col) = (*this)(col, row);
        }
    }
    return result;
}

std::optional<Mat4> Mat4::inverse() const {
    std::array<std::array<double, 8>, 4> a{};
    for (std::size_t r = 0; r < 4; ++r) {
        for (std::size_t c = 0; c < 4; ++c) {
            a[r][c] = static_cast<double>((*this)(static_cast<int>(r), static_cast<int>(c)));
            a[r][c + 4] = r == c ? 1.0 : 0.0;
        }
    }

    for (std::size_t col = 0; col < 4; ++col) {
        std::size_t pivot = col;
        double best = std::abs(a[col][col]);
        for (std::size_t r = col + 1; r < 4; ++r) {
            if (std::abs(a[r][col]) > best) {
                best = std::abs(a[r][col]);
                pivot = r;
            }
        }
        if (best < 1e-12) {
            return std::nullopt;
        }
        std::swap(a[col], a[pivot]);

        const double invPivot = 1.0 / a[col][col];
        for (double& value : a[col]) {
            value *= invPivot;
        }
        for (std::size_t r = 0; r < 4; ++r) {
            if (r == col || a[r][col] == 0.0) {
                continue;
            }
            const double factor = a[r][col];
            for (std::size_t k = 0; k < 8; ++k) {
                a[r][k] -= factor * a[col][k];
            }
        }
    }

    Mat4 result;
    for (std::size_t r = 0; r < 4; ++r) {
        for (std::size_t c = 0; c < 4; ++c) {
            result(static_cast<int>(r), static_cast<int>(c)) = static_cast<float>(a[r][c + 4]);
        }
    }
    return result;
}

float Mat4::determinant3x3() const {
    const auto& m = *this;
    return m(0, 0) * (m(1, 1) * m(2, 2) - m(1, 2) * m(2, 1)) - m(0, 1) * (m(1, 0) * m(2, 2) - m(1, 2) * m(2, 0)) +
           m(0, 2) * (m(1, 0) * m(2, 1) - m(1, 1) * m(2, 0));
}

bool approxEqual(const Mat4& a, const Mat4& b, float epsilon) {
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            if (!approxEqual(a(row, col), b(row, col), epsilon)) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace minicad
