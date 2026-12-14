#pragma once

#include <optional>
#include <vector>

#include "draft3d/scene/Entity.hpp"

namespace draft3d {

class Scene;

class Selection {
public:
    const std::vector<EntityId>& ids() const { return ids_; }
    bool empty() const { return ids_.empty(); }
    std::size_t size() const { return ids_.size(); }
    bool contains(EntityId id) const;

    void clear() { ids_.clear(); }
    void set(EntityId id);
    void set(std::vector<EntityId> ids);
    void add(EntityId id);
    void remove(EntityId id);
    void toggle(EntityId id);
    void prune(const Scene& scene);

    std::optional<EntityId> single() const;

private:
    std::vector<EntityId> ids_;
};

}  // namespace draft3d
