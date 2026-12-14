#include "draft3d/edit/CommandStack.hpp"

#include <utility>

namespace draft3d {

void CommandStack::execute(std::unique_ptr<Command> command, Scene& scene) {
    command->apply(scene);
    record(std::move(command));
}

void CommandStack::record(std::unique_ptr<Command> command) {
    if (cleanDepth_ > undo_.size()) {
        cleanDepth_ = kUnreachable;
    }
    redo_.clear();
    undo_.push_back(std::move(command));
}

bool CommandStack::undo(Scene& scene) {
    if (undo_.empty()) {
        return false;
    }
    std::unique_ptr<Command> command = std::move(undo_.back());
    undo_.pop_back();
    command->revert(scene);
    redo_.push_back(std::move(command));
    return true;
}

bool CommandStack::redo(Scene& scene) {
    if (redo_.empty()) {
        return false;
    }
    std::unique_ptr<Command> command = std::move(redo_.back());
    redo_.pop_back();
    command->apply(scene);
    undo_.push_back(std::move(command));
    return true;
}

std::string CommandStack::undoLabel() const { return undo_.empty() ? std::string{} : undo_.back()->label(); }

std::string CommandStack::redoLabel() const { return redo_.empty() ? std::string{} : redo_.back()->label(); }

void CommandStack::clear() {
    undo_.clear();
    redo_.clear();
    cleanDepth_ = 0;
}

}  // namespace draft3d
