#pragma once

#include "minicad/geometry/Mesh.hpp"

namespace minicad::primitives {

Mesh box(Vec3 size);

Mesh sphere(float radius, int segments, int rings);

Mesh cylinder(float radius, float height, int segments);

Mesh cone(float radius, float height, int segments);

Mesh torus(float majorRadius, float minorRadius, int segments, int sides);

}  // namespace minicad::primitives
