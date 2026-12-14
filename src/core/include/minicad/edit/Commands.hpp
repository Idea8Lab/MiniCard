#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "minicad/scene/Scene.hpp"

namespace minicad {

class Command {
public:
    virtual ~Command() = default;

    virtual void apply(Scene& scene) = 0;
    virtual void revert(Scene& scene) = 0;
    virtual std::string label() const = 0;
};

class AddEntityCommand final : public Command {
public:
    explicit AddEntityCommand(Entity entity);

    void apply(Scene& scene) override;
    void revert(Scene& scene) override;
    std::string label() const override;

    EntityId entityId() const { return entity_.id; }

private:
    Entity entity_;
    std::optional<std::size_t> index_;
};

class RemoveEntityCommand final : public Command {
public:
    explicit RemoveEntityCommand(EntityId id);

    void apply(Scene& scene) override;
    void revert(Scene& scene) override;
    std::string label() const override;

private:
    EntityId id_;
    std::optional<Entity> removed_;
    std::size_t index_ = 0;
};

class ReplaceEntityCommand final : public Command {
public:
    ReplaceEntityCommand(Entity before, Entity after, std::string label);

    void apply(Scene& scene) override;
    void revert(Scene& scene) override;
    std::string label() const override { return label_; }

private:
    Entity before_;
    Entity after_;
    std::string label_;
};

class CompositeCommand final : public Command {
public:
    CompositeCommand(std::string label, std::vector<std::unique_ptr<Command>> children);

    void apply(Scene& scene) override;
    void revert(Scene& scene) override;
    std::string label() const override { return label_; }

    bool empty() const { return children_.empty(); }

private:
    std::string label_;
    std::vector<std::unique_ptr<Command>> children_;
};

}  // namespace minicad
