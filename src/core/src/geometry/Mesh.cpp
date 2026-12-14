#include "minicad/geometry/Mesh.hpp"

#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace minicad {

namespace {

constexpr float kWeldTolerance = 1e-5f;

std::vector<std::uint32_t> weldVertices(const std::vector<Vec3>& positions) {
    using Key = std::array<long long, 3>;
    std::map<Key, std::uint32_t> canonical;
    std::vector<std::uint32_t> remap(positions.size());

    for (std::size_t i = 0; i < positions.size(); ++i) {
        const Vec3 p = positions[i];
        const Key key{std::llround(p.x / kWeldTolerance), std::llround(p.y / kWeldTolerance),
                      std::llround(p.z / kWeldTolerance)};
        const auto [it, inserted] = canonical.try_emplace(key, static_cast<std::uint32_t>(i));
        remap[i] = it->second;
    }
    return remap;
}

}  // namespace

std::uint32_t Mesh::addVertex(Vec3 position, Vec3 normal) {
    positions.push_back(position);
    normals.push_back(normal);
    return static_cast<std::uint32_t>(positions.size() - 1);
}

void Mesh::addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    indices.push_back(a);
    indices.push_back(b);
    indices.push_back(c);
}

void Mesh::addQuad(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, Vec3 normal) {
    const std::uint32_t i0 = addVertex(p0, normal);
    const std::uint32_t i1 = addVertex(p1, normal);
    const std::uint32_t i2 = addVertex(p2, normal);
    const std::uint32_t i3 = addVertex(p3, normal);
    addTriangle(i0, i1, i2);
    addTriangle(i0, i2, i3);
}

void Mesh::reserve(std::size_t vertices, std::size_t triangles) {
    positions.reserve(vertices);
    normals.reserve(vertices);
    indices.reserve(triangles * 3);
}

Aabb Mesh::bounds() const {
    Aabb box;
    for (const Vec3& p : positions) {
        box.expand(p);
    }
    return box;
}

float Mesh::surfaceArea() const {
    double area = 0.0;
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        const Vec3 a = positions[indices[i]];
        const Vec3 b = positions[indices[i + 1]];
        const Vec3 c = positions[indices[i + 2]];
        area += 0.5 * static_cast<double>(length(cross(b - a, c - a)));
    }
    return static_cast<float>(area);
}

float Mesh::volume() const {
    double sixVolume = 0.0;
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        const Vec3 a = positions[indices[i]];
        const Vec3 b = positions[indices[i + 1]];
        const Vec3 c = positions[indices[i + 2]];
        sixVolume += static_cast<double>(dot(a, cross(b, c)));
    }
    return static_cast<float>(sixVolume / 6.0);
}

bool Mesh::isClosed() const {
    if (indices.empty()) {
        return false;
    }

    const std::vector<std::uint32_t> welded = weldVertices(positions);
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> directedEdges;

    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        const std::uint32_t a = welded[indices[i]];
        const std::uint32_t b = welded[indices[i + 1]];
        const std::uint32_t c = welded[indices[i + 2]];
        if (a == b || b == c || a == c) {
            continue;
        }
        ++directedEdges[{a, b}];
        ++directedEdges[{b, c}];
        ++directedEdges[{c, a}];
    }

    if (directedEdges.empty()) {
        return false;
    }

    for (const auto& [edge, count] : directedEdges) {
        if (count != 1) {
            return false;
        }
        const auto twin = directedEdges.find({edge.second, edge.first});
        if (twin == directedEdges.end() || twin->second != 1) {
            return false;
        }
    }
    return true;
}

WeldedMesh Mesh::weld() const {
    const std::vector<std::uint32_t> canonical = weldVertices(positions);
    std::vector<std::uint32_t> compact(positions.size(), 0);
    std::vector<bool> assigned(positions.size(), false);

    WeldedMesh result;
    const auto indexOf = [&](std::uint32_t original) {
        const std::uint32_t root = canonical[original];
        if (!assigned[root]) {
            assigned[root] = true;
            compact[root] = static_cast<std::uint32_t>(result.positions.size());
            result.positions.push_back(positions[root]);
        }
        return compact[root];
    };

    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        const std::uint32_t a = canonical[indices[i]];
        const std::uint32_t b = canonical[indices[i + 1]];
        const std::uint32_t c = canonical[indices[i + 2]];
        if (a == b || b == c || a == c) {
            continue;
        }
        result.indices.push_back(indexOf(a));
        result.indices.push_back(indexOf(b));
        result.indices.push_back(indexOf(c));
    }
    return result;
}

Mesh Mesh::transformed(const Mat4& matrix) const {
    Mesh result;
    result.indices = indices;
    result.positions.reserve(positions.size());
    result.normals.reserve(normals.size());

    const Mat4 normalMatrix = matrix.inverse().value_or(Mat4{}).transposed();
    for (const Vec3& p : positions) {
        result.positions.push_back(matrix.transformPoint(p));
    }
    for (const Vec3& n : normals) {
        result.normals.push_back(normalize(normalMatrix.transformVector(n)));
    }

    if (matrix.determinant3x3() < 0.0f) {
        for (std::size_t i = 0; i + 2 < result.indices.size(); i += 3) {
            std::swap(result.indices[i + 1], result.indices[i + 2]);
        }
    }
    return result;
}

}  // namespace minicad
