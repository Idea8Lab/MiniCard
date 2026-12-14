#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "minicad/math/Geometry.hpp"

namespace minicad {

struct WeldedMesh {
    std::vector<Vec3> positions;
    std::vector<std::uint32_t> indices;
};

struct Mesh {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<std::uint32_t> indices;

    std::size_t vertexCount() const { return positions.size(); }
    std::size_t triangleCount() const { return indices.size() / 3; }
    bool empty() const { return indices.empty(); }

    std::uint32_t addVertex(Vec3 position, Vec3 normal);
    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c);
    void addQuad(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, Vec3 normal);
    void reserve(std::size_t vertices, std::size_t triangles);

    Aabb bounds() const;
    float surfaceArea() const;
    float volume() const;
    bool isClosed() const;

    Mesh transformed(const Mat4& matrix) const;
    WeldedMesh weld() const;
};

}  // namespace minicad
