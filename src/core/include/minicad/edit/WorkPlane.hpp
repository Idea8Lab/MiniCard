#pragma once

#include <optional>

#include "minicad/math/Geometry.hpp"

namespace minicad {

struct WorkPlane {
    float elevation = 0.0f;
    float gridStep = 0.5f;
    bool snapToGrid = true;

    Plane plane() const { return Plane::fromPointNormal({0.0f, 0.0f, elevation}, {0.0f, 0.0f, 1.0f}); }

    float snap(float value) const;
    Vec3 snap(Vec3 point) const;

    std::optional<Vec3> pointUnder(const Ray& ray) const;
};

}  // namespace minicad
