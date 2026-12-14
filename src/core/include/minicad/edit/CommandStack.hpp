#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "minicad/edit/Commands.hpp"

namespace minicad {

class CommandStack {
public:
    void execute(std::unique_ptr<Command> command, Scene& scene);
    void record(std::unique_ptr<Command> command);

    bool undo(Scene& scene);
    bool redo(Scene& scene);

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::string undoLabel() const;
    std::string redoLabel() const;
    std::size_t undoDepth() const { return undo_.size(); }

    void clear();
    void markClean() { cleanDepth_ = undo_.size(); }
    bool isDirty() const { return cleanDepth_ != undo_.size(); }

private:
    static constexpr std::size_t kUnreachable = std::numeric_limits<std::size_t>::max();

    std::vector<std::unique_ptr<Command>> undo_;
    std::vector<std::unique_ptr<Command>> redo_;
    std::size_t cleanDepth_ = 0;
};

}  // namespace minicad
