#pragma once

#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "minicad/scene/Scene.hpp"

namespace minicad {

inline constexpr const char* kDxfExtension = ".dxf";

class DxfError : public std::runtime_error {
public:
    DxfError(int line, const std::string& message);
    int line() const { return line_; }

private:
    int line_;
};

struct DxfImportReport {
    std::size_t convertedEntities = 0;
    std::map<std::string, std::size_t> skipped;
    std::vector<std::string> warnings;

    std::size_t skippedCount() const;
    std::string summary(std::size_t objectCount) const;
};

struct DxfImportResult {
    std::vector<Entity> entities;
    DxfImportReport report;
};

DxfImportResult readDxf(std::istream& in);
DxfImportResult importDxf(const std::filesystem::path& path);

void writeDxf(std::ostream& out, const Scene& scene);
void exportDxf(const std::filesystem::path& path, const Scene& scene);

bool hasDxfExtension(const std::filesystem::path& path);

}  // namespace minicad
