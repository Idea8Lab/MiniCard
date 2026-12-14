#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "draft3d/scene/Entity.hpp"

namespace draft3d {

struct PickHit {
    EntityId id = kNoEntity;
    float t = 0.0f;
    Vec3 point;
};

class Scene {
public:
    EntityId reserveId() { return nextId_++; }

    EntityId add(Entity entity);
    void insert(std::size_t index, Entity entity);
    std::optional<Entity> remove(EntityId id);
    void clear();

    Entity* find(EntityId id);
    const Entity* find(EntityId id) const;
    std::optional<std::size_t> indexOf(EntityId id) const;

    const std::vector<Entity>& entities() const { return entities_; }
    std::size_t size() const { return entities_.size(); }
    bool empty() const { return entities_.empty(); }

    Aabb bounds() const;
    Aabb bounds(std::span<const EntityId> ids) const;

    std::optional<PickHit> pick(const Ray& ray, float lineTolerance) const;

    std::string uniqueName(std::string_view base) const;

private:
    std::vector<Entity> entities_;
    EntityId nextId_ = 1;
};

}  // namespace draft3d
