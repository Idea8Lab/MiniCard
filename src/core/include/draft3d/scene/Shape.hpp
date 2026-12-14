#pragma once

#include <string_view>
#include <variant>
#include <vector>

#include "draft3d/geometry/Mesh.hpp"

namespace draft3d {

struct BoxShape {
    Vec3 size{1.0f, 1.0f, 1.0f};
    friend bool operator==(const BoxShape&, const BoxShape&) = default;
};

struct SphereShape {
    float radius = 0.5f;
    int segments = 48;
    int rings = 24;
    friend bool operator==(const SphereShape&, const SphereShape&) = default;
};

struct CylinderShape {
    float radius = 0.5f;
    float height = 1.0f;
    int segments = 48;
    friend bool operator==(const CylinderShape&, const CylinderShape&) = default;
};

struct ConeShape {
    float radius = 0.5f;
    float height = 1.0f;
    int segments = 48;
    friend bool operator==(const ConeShape&, const ConeShape&) = default;
};

struct TorusShape {
    float majorRadius = 1.0f;
    float minorRadius = 0.25f;
    int segments = 64;
    int sides = 24;
    friend bool operator==(const TorusShape&, const TorusShape&) = default;
};

struct PolylineShape {
    std::vector<Vec3> points;
    bool closed = false;
    friend bool operator==(const PolylineShape&, const PolylineShape&) = default;
};

using Shape = std::variant<BoxShape, SphereShape, CylinderShape, ConeShape, TorusShape, PolylineShape>;

template <class... Fns>
struct Overloaded : Fns... {
    using Fns::operator()...;
};

Mesh buildMesh(const Shape& shape);

std::string_view shapeKindName(const Shape& shape);

bool isSolid(const Shape& shape);

float polylineLength(const std::vector<Vec3>& points, bool closed);

}  // namespace draft3d
