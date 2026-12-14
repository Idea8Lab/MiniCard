#pragma once

#include <filesystem>

namespace minicad {

void saveFramebufferBmp(const std::filesystem::path& path, int width, int height);

}  // namespace minicad
