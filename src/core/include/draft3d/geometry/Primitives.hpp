#pragma once

#include "draft3d/geometry/Mesh.hpp"

namespace draft3d::primitives {

Mesh box(Vec3 size);

Mesh sphere(float radius, int segments, int rings);

Mesh cylinder(float radius, float height, int segments);

Mesh cone(float radius, float height, int segments);

Mesh torus(float majorRadius, float minorRadius, int segments, int sides);

}  // namespace draft3d::primitives
