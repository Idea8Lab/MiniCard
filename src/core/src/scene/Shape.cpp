#include "draft3d/scene/Shape.hpp"

#include "draft3d/geometry/Primitives.hpp"

namespace draft3d {

Mesh buildMesh(const Shape& shape) {
    return std::visit(
        Overloaded{
            [](const BoxShape& s) { return primitives::box(s.size); },
            [](const SphereShape& s) { return primitives::sphere(s.radius, s.segments, s.rings); },
            [](const CylinderShape& s) { return primitives::cylinder(s.radius, s.height, s.segments); },
            [](const ConeShape& s) { return primitives::cone(s.radius, s.height, s.segments); },
            [](const TorusShape& s) { return primitives::torus(s.majorRadius, s.minorRadius, s.segments, s.sides); },
            [](const PolylineShape&) { return Mesh{}; },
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

}  // namespace draft3d
