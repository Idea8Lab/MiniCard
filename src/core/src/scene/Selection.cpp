#include "draft3d/scene/Selection.hpp"

#include <algorithm>
#include <utility>

#include "draft3d/scene/Scene.hpp"

namespace draft3d {

bool Selection::contains(EntityId id) const { return std::find(ids_.begin(), ids_.end(), id) != ids_.end(); }

void Selection::set(EntityId id) { ids_.assign(1, id); }

void Selection::set(std::vector<EntityId> ids) { ids_ = std::move(ids); }

void Selection::add(EntityId id) {
    if (!contains(id)) {
        ids_.push_back(id);
    }
}

void Selection::remove(EntityId id) { std::erase(ids_, id); }

void Selection::toggle(EntityId id) {
    if (contains(id)) {
        remove(id);
    } else {
        add(id);
    }
}

void Selection::prune(const Scene& scene) {
    std::erase_if(ids_, [&scene](EntityId id) { return scene.find(id) == nullptr; });
}

std::optional<EntityId> Selection::single() const {
    if (ids_.size() == 1) {
        return ids_.front();
    }
    return std::nullopt;
}

}  // namespace draft3d
