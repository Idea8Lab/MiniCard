#include "minicad/scene/Entity.hpp"

#include <atomic>
#include <utility>

#include "minicad/math/Quat.hpp"

namespace minicad {

namespace {

std::uint64_t nextRevision() {
    static std::atomic<std::uint64_t> counter{0};
    return ++counter;
}

}  // namespace

Mat4 Transform::matrix() const {
    const Vec3 radians{toRadians(rotationDegrees.x), toRadians(rotationDegrees.y), toRadians(rotationDegrees.z)};
    return Mat4::translation(position) * Quat::fromEulerXYZ(radians).toMat4() * Mat4::scale(scale);
}

Entity::Entity() : Entity("Entity", BoxShape{}) {}

Entity::Entity(std::string entityName, Shape entityShape) : name(std::move(entityName)) {
    setShape(std::move(entityShape));
}

void Entity::setShape(Shape newShape) {
    shape_ = std::move(newShape);
    mesh_ = buildMesh(shape_);
    revision_ = nextRevision();
}

Aabb Entity::localBounds() const {
    if (const auto* polyline = std::get_if<PolylineShape>(&shape_)) {
        Aabb box;
        for (const Vec3& p : polyline->points) {
            box.expand(p);
        }
        return box;
    }
    return mesh_.bounds();
}

Aabb Entity::worldBounds() const { return localBounds().transformed(transform.matrix()); }

std::vector<Vec3> Entity::worldPolylinePoints() const {
    std::vector<Vec3> points;
    if (const auto* polyline = std::get_if<PolylineShape>(&shape_)) {
        const Mat4 m = transform.matrix();
        points.reserve(polyline->points.size());
        for (const Vec3& p : polyline->points) {
            points.push_back(m.transformPoint(p));
        }
    }
    return points;
}

bool Entity::sameState(const Entity& other) const {
    return id == other.id && name == other.name && transform == other.transform && color == other.color &&
           texture == other.texture && visible == other.visible && shape_ == other.shape_;
}

}  // namespace minicad
