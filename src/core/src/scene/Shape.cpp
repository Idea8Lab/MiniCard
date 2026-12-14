#include "minicad/scene/Shape.hpp"

#include "minicad/geometry/Primitives.hpp"

namespace minicad {

namespace {

Mesh flatShadedMesh(const MeshShape& shape) {
    Mesh mesh;
    mesh.reserve(shape.indices.size(), shape.indices.size() / 3);
    for (std::size_t i = 0; i + 2 < shape.indices.size(); i += 3) {
        const Vec3 a = shape.positions[shape.indices[i]];
        const Vec3 b = shape.positions[shape.indices[i + 1]];
        const Vec3 c = shape.positions[shape.indices[i + 2]];
        Vec3 normal = normalize(cross(b - a, c - a));
        if (lengthSquared(normal) == 0.0f) {
            normal = {0.0f, 0.0f, 1.0f};
        }
        const std::uint32_t first = mesh.addVertex(a, normal);
        mesh.addVertex(b, normal);
        mesh.addVertex(c, normal);
        mesh.addTriangle(first, first + 1, first + 2);
    }
    return mesh;
}

}  // namespace

Mesh buildMesh(const Shape& shape) {
    return std::visit(
        Overloaded{
            [](const BoxShape& s) { return primitives::box(s.size); },
            [](const SphereShape& s) { return primitives::sphere(s.radius, s.segments, s.rings); },
            [](const CylinderShape& s) { return primitives::cylinder(s.radius, s.height, s.segments); },
            [](const ConeShape& s) { return primitives::cone(s.radius, s.height, s.segments); },
            [](const TorusShape& s) { return primitives::torus(s.majorRadius, s.minorRadius, s.segments, s.sides); },
            [](const PolylineShape&) { return Mesh{}; },
            [](const MeshShape& s) { return flatShadedMesh(s); },
        },
        shape);
}

std::string_view shapeKindName(const Shape& shape) {
    return std::visit(Overloaded{
                          [](const BoxShape&) { return std::string_view{"Box"}; },
                          [](const SphereShape&) { return std::string_view{"Sphere"}; },
                          [](const CylinderShape&) { return std::string_view{"Cylinder"}; },
                          [](const ConeShape&) { return std::string_view{"Cone"}; },
                          [](const TorusShape&) { return std::string_view{"Torus"}; },
                          [](const PolylineShape&) { return std::string_view{"Polyline"}; },
                          [](const MeshShape&) { return std::string_view{"Mesh"}; },
                      },
                      shape);
}

bool isSolid(const Shape& shape) { return !std::holds_alternative<PolylineShape>(shape); }

float polylineLength(const std::vector<Vec3>& points, bool closed) {
    float total = 0.0f;
    for (std::size_t i = 1; i < points.size(); ++i) {
        total += distance(points[i - 1], points[i]);
    }
    if (closed && points.size() > 2) {
        total += distance(points.back(), points.front());
    }
    return total;
}

}  // namespace minicad
