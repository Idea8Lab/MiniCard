#include "draft3d/geometry/Primitives.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace draft3d::primitives {

namespace {

constexpr Vec3 kUp{0.0f, 0.0f, 1.0f};
constexpr Vec3 kDown{0.0f, 0.0f, -1.0f};

float angleAt(int index, int count) {
    return 2.0f * kPi * static_cast<float>(index % count) / static_cast<float>(count);
}

std::size_t toSize(int value) { return static_cast<std::size_t>(std::max(value, 0)); }

void addCap(Mesh& mesh, float radius, float z, int segments, bool facingUp) {
    const Vec3 normal = facingUp ? kUp : kDown;
    const std::uint32_t center = mesh.addVertex({0.0f, 0.0f, z}, normal);
    const auto firstRim = static_cast<std::uint32_t>(mesh.vertexCount());
    for (int j = 0; j < segments; ++j) {
        const float phi = angleAt(j, segments);
        mesh.addVertex({radius * std::cos(phi), radius * std::sin(phi), z}, normal);
    }
    for (int j = 0; j < segments; ++j) {
        const std::uint32_t a = firstRim + static_cast<std::uint32_t>(j);
        const std::uint32_t b = firstRim + static_cast<std::uint32_t>((j + 1) % segments);
        if (facingUp) {
            mesh.addTriangle(center, a, b);
        } else {
            mesh.addTriangle(center, b, a);
        }
    }
}

}  // namespace

Mesh box(Vec3 size) {
    const float hx = size.x * 0.5f;
    const float hy = size.y * 0.5f;
    const float h = size.z;

    Mesh mesh;
    mesh.reserve(24, 12);
    mesh.addQuad({-hx, -hy, h}, {hx, -hy, h}, {hx, hy, h}, {-hx, hy, h}, kUp);
    mesh.addQuad({-hx, -hy, 0}, {-hx, hy, 0}, {hx, hy, 0}, {hx, -hy, 0}, kDown);
    mesh.addQuad({hx, -hy, 0}, {hx, hy, 0}, {hx, hy, h}, {hx, -hy, h}, {1, 0, 0});
    mesh.addQuad({-hx, hy, 0}, {-hx, -hy, 0}, {-hx, -hy, h}, {-hx, hy, h}, {-1, 0, 0});
    mesh.addQuad({hx, hy, 0}, {-hx, hy, 0}, {-hx, hy, h}, {hx, hy, h}, {0, 1, 0});
    mesh.addQuad({-hx, -hy, 0}, {hx, -hy, 0}, {hx, -hy, h}, {-hx, -hy, h}, {0, -1, 0});
    return mesh;
}

Mesh sphere(float radius, int segments, int rings) {
    segments = std::max(segments, 3);
    rings = std::max(rings, 2);

    Mesh mesh;
    mesh.reserve(toSize((rings + 1) * (segments + 1)), toSize(2 * rings * segments));

    for (int i = 0; i <= rings; ++i) {
        const float theta = kPi * static_cast<float>(i) / static_cast<float>(rings);
        const float sinTheta = i == rings ? 0.0f : std::sin(theta);
        const float cosTheta = std::cos(theta);
        for (int j = 0; j <= segments; ++j) {
            const float phi = angleAt(j, segments);
            const Vec3 n{sinTheta * std::cos(phi), sinTheta * std::sin(phi), cosTheta};
            mesh.addVertex(n * radius, n);
        }
    }

    const auto stride = static_cast<std::uint32_t>(segments + 1);
    for (int i = 0; i < rings; ++i) {
        for (int j = 0; j < segments; ++j) {
            const auto row = static_cast<std::uint32_t>(i);
            const auto col = static_cast<std::uint32_t>(j);
            const std::uint32_t a = row * stride + col;
            const std::uint32_t b = (row + 1) * stride + col;
            const std::uint32_t c = (row + 1) * stride + col + 1;
            const std::uint32_t d = row * stride + col + 1;
            if (i != rings - 1) {
                mesh.addTriangle(a, b, c);
            }
            if (i != 0) {
                mesh.addTriangle(a, c, d);
            }
        }
    }
    return mesh;
}

Mesh cylinder(float radius, float height, int segments) {
    segments = std::max(segments, 3);

    Mesh mesh;
    mesh.reserve(toSize(2 * (segments + 1) + 2 * (segments + 1)), toSize(4 * segments));

    const auto sideStart = static_cast<std::uint32_t>(mesh.vertexCount());
    for (int j = 0; j <= segments; ++j) {
        const float phi = angleAt(j, segments);
        const Vec3 n{std::cos(phi), std::sin(phi), 0.0f};
        mesh.addVertex({n.x * radius, n.y * radius, 0.0f}, n);
        mesh.addVertex({n.x * radius, n.y * radius, height}, n);
    }
    for (int j = 0; j < segments; ++j) {
        const std::uint32_t b0 = sideStart + static_cast<std::uint32_t>(2 * j);
        const std::uint32_t t0 = b0 + 1;
        const std::uint32_t b1 = b0 + 2;
        const std::uint32_t t1 = b0 + 3;
        mesh.addTriangle(b0, b1, t1);
        mesh.addTriangle(b0, t1, t0);
    }

    addCap(mesh, radius, height, segments, true);
    addCap(mesh, radius, 0.0f, segments, false);
    return mesh;
}

Mesh cone(float radius, float height, int segments) {
    segments = std::max(segments, 3);

    Mesh mesh;
    mesh.reserve(toSize(2 * (segments + 1) + segments + 1), toSize(2 * segments));

    const float slant = std::sqrt(radius * radius + height * height);
    const float nr = slant > 0.0f ? height / slant : 0.0f;
    const float nz = slant > 0.0f ? radius / slant : 1.0f;

    const auto sideStart = static_cast<std::uint32_t>(mesh.vertexCount());
    for (int j = 0; j <= segments; ++j) {
        const float phi = angleAt(j, segments);
        const float mid = phi + kPi / static_cast<float>(segments);
        mesh.addVertex({radius * std::cos(phi), radius * std::sin(phi), 0.0f},
                       {nr * std::cos(phi), nr * std::sin(phi), nz});
        mesh.addVertex({0.0f, 0.0f, height}, {nr * std::cos(mid), nr * std::sin(mid), nz});
    }
    for (int j = 0; j < segments; ++j) {
        const std::uint32_t base = sideStart + static_cast<std::uint32_t>(2 * j);
        mesh.addTriangle(base, base + 2, base + 1);
    }

    addCap(mesh, radius, 0.0f, segments, false);
    return mesh;
}

Mesh torus(float majorRadius, float minorRadius, int segments, int sides) {
    segments = std::max(segments, 3);
    sides = std::max(sides, 3);

    Mesh mesh;
    mesh.reserve(toSize((segments + 1) * (sides + 1)), toSize(2 * segments * sides));

    for (int i = 0; i <= segments; ++i) {
        const float u = angleAt(i, segments);
        const float cu = std::cos(u);
        const float su = std::sin(u);
        for (int j = 0; j <= sides; ++j) {
            const float v = angleAt(j, sides);
            const float cv = std::cos(v);
            const float sv = std::sin(v);
            const float ring = majorRadius + minorRadius * cv;
            mesh.addVertex({ring * cu, ring * su, minorRadius * sv}, {cv * cu, cv * su, sv});
        }
    }

    const auto stride = static_cast<std::uint32_t>(sides + 1);
    for (int i = 0; i < segments; ++i) {
        for (int j = 0; j < sides; ++j) {
            const auto row = static_cast<std::uint32_t>(i);
            const auto col = static_cast<std::uint32_t>(j);
            const std::uint32_t a = row * stride + col;
            const std::uint32_t b = (row + 1) * stride + col;
            const std::uint32_t c = (row + 1) * stride + col + 1;
            const std::uint32_t d = row * stride + col + 1;
            mesh.addTriangle(a, b, c);
            mesh.addTriangle(a, c, d);
        }
    }
    return mesh;
}

}  // namespace draft3d::primitives
