#include "draft3d/edit/Commands.hpp"

#include <stdexcept>
#include <utility>

namespace draft3d {

AddEntityCommand::AddEntityCommand(Entity entity) : entity_(std::move(entity)) {
    if (entity_.id == kNoEntity) {
        throw std::invalid_argument("AddEntityCommand requires an entity with a reserved id");
    }
}

void AddEntityCommand::apply(Scene& scene) { scene.insert(index_.value_or(scene.size()), entity_); }

void AddEntityCommand::revert(Scene& scene) {
    index_ = scene.indexOf(entity_.id);
    if (auto removed = scene.remove(entity_.id)) {
        entity_ = std::move(*removed);
    }
}

std::string AddEntityCommand::label() const { return "Add " + entity_.name; }

RemoveEntityCommand::RemoveEntityCommand(EntityId id) : id_(id) {}

void RemoveEntityCommand::apply(Scene& scene) {
    const auto index = scene.indexOf(id_);
    if (!index) {
        throw std::logic_error("RemoveEntityCommand: entity " + std::to_string(id_) + " is not in the scene");
    }
    index_ = *index;
    removed_ = scene.remove(id_);
}

void RemoveEntityCommand::revert(Scene& scene) {
    if (removed_) {
        scene.insert(index_, *removed_);
    }
}

std::string RemoveEntityCommand::label() const { return removed_ ? "Delete " + removed_->name : "Delete"; }

ReplaceEntityCommand::ReplaceEntityCommand(Entity before, Entity after, std::string label)
    : before_(std::move(before)), after_(std::move(after)), label_(std::move(label)) {
    if (before_.id != after_.id) {
        throw std::invalid_argument("ReplaceEntityCommand requires both states to share an id");
    }
}

void ReplaceEntityCommand::apply(Scene& scene) {
    if (Entity* target = scene.find(after_.id)) {
        *target = after_;
    }
}

void ReplaceEntityCommand::revert(Scene& scene) {
    if (Entity* target = scene.find(before_.id)) {
        *target = before_;
    }
}

CompositeCommand::CompositeCommand(std::string label, std::vector<std::unique_ptr<Command>> children)
    : label_(std::move(label)), children_(std::move(children)) {}

void CompositeCommand::apply(Scene& scene) {
    for (auto& child : children_) {
        child->apply(scene);
    }
}

void CompositeCommand::revert(Scene& scene) {
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        (*it)->revert(scene);
    }
}

}  // namespace draft3d
