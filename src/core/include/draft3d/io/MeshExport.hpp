#pragma once

#include <cstddef>
#include <filesystem>
#include <iosfwd>

#include "draft3d/scene/Scene.hpp"

namespace draft3d {

enum class ExportFormat { Obj, Stl };

void exportObj(std::ostream& out, const Scene& scene);
void exportStl(std::ostream& out, const Scene& scene);

void exportScene(const std::filesystem::path& path, const Scene& scene, ExportFormat format);

std::size_t exportableTriangleCount(const Scene& scene);

}  // namespace draft3d
