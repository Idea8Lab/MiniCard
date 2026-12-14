#pragma once

#include <filesystem>
#include <iosfwd>
#include <stdexcept>
#include <string>
#include <string_view>

#include "minicad/scene/Scene.hpp"

namespace minicad {

inline constexpr std::string_view kSceneExtension = ".minicad";
inline constexpr int kSceneFormatVersion = 1;

class ParseError : public std::runtime_error {
public:
    ParseError(int line, const std::string& message);
    int line() const { return line_; }

private:
    int line_;
};

void writeScene(std::ostream& out, const Scene& scene);
Scene readScene(std::istream& in);

void saveScene(const std::filesystem::path& path, const Scene& scene);
Scene loadScene(const std::filesystem::path& path);

}  // namespace minicad
