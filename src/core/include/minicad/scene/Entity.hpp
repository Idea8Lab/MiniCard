#pragma once

#include <cstdint>
#include <string>

#include "minicad/geometry/Mesh.hpp"
#include "minicad/scene/Shape.hpp"

namespace minicad {

using EntityId = std::uint64_t;
inline constexpr EntityId kNoEntity = 0;

struct Transform {
    Vec3 position;
    Vec3 rotationDegrees;
    Vec3 scale{1.0f, 1.0f, 1.0f};

    Mat4 matrix() const;

    friend bool operator==(const Transform&, const Transform&) = default;
};

class Entity {
public:
    Entity();
    Entity(std::string entityName, Shape entityShape);

    EntityId id = kNoEntity;
    std::string name;
    Transform transform;
    Vec3 color{0.72f, 0.74f, 0.78f};
    std::string texture;
    bool visible = true;

    const Shape& shape() const { return shape_; }
    void setShape(Shape newShape);

    const Mesh& mesh() const { return mesh_; }
    std::uint64_t revision() const { return revision_; }

    Aabb localBounds() const;
    Aabb worldBounds() const;
    std::vector<Vec3> worldPolylinePoints() const;

    bool sameState(const Entity& other) const;

private:
    Shape shape_;
    Mesh mesh_;
    std::uint64_t revision_ = 0;
};

}  // namespace minicad
