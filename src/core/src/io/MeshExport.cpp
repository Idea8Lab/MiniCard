#include "minicad/io/MeshExport.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <ostream>
#include <stdexcept>
#include <string>

namespace minicad {

namespace {

std::string objName(std::string name) {
    std::replace_if(name.begin(), name.end(), [](char c) { return c == ' ' || c == '\t'; }, '_');
    return name.empty() ? std::string("object") : name;
}

void writeU32(std::ostream& out, std::uint32_t value) {
    const std::array<char, 4> bytes{static_cast<char>(value & 0xFFu), static_cast<char>((value >> 8) & 0xFFu),
                                    static_cast<char>((value >> 16) & 0xFFu), static_cast<char>((value >> 24) & 0xFFu)};
    out.write(bytes.data(), bytes.size());
}

void writeF32(std::ostream& out, float value) { writeU32(out, std::bit_cast<std::uint32_t>(value)); }

void writeVec3(std::ostream& out, Vec3 v) {
    writeF32(out, v.x);
    writeF32(out, v.y);
    writeF32(out, v.z);
}

}  // namespace

std::size_t exportableTriangleCount(const Scene& scene) {
    std::size_t count = 0;
    for (const Entity& e : scene.entities()) {
        if (e.visible && isSolid(e.shape())) {
            count += e.mesh().triangleCount();
        }
    }
    return count;
}

void exportObj(std::ostream& out, const Scene& scene) {
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "# Exported by MiniCad\n";

    std::size_t vertexBase = 1;
    std::size_t normalBase = 1;

    for (const Entity& e : scene.entities()) {
        if (!e.visible) {
            continue;
        }
        out << "o " << objName(e.name) << '\n';

        if (const auto* polyline = std::get_if<PolylineShape>(&e.shape())) {
            const std::vector<Vec3> points = e.worldPolylinePoints();
            for (const Vec3& p : points) {
                out << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
            }
            out << 'l';
            for (std::size_t i = 0; i < points.size(); ++i) {
                out << ' ' << vertexBase + i;
            }
            if (polyline->closed && points.size() > 2) {
                out << ' ' << vertexBase;
            }
            out << '\n';
            vertexBase += points.size();
            continue;
        }

        const Mesh world = e.mesh().transformed(e.transform.matrix());
        for (const Vec3& p : world.positions) {
            out << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
        }
        for (const Vec3& n : world.normals) {
            out << "vn " << n.x << ' ' << n.y << ' ' << n.z << '\n';
        }
        for (std::size_t i = 0; i + 2 < world.indices.size(); i += 3) {
            out << 'f';
            for (std::size_t k = 0; k < 3; ++k) {
                const std::size_t index = world.indices[i + k];
                out << ' ' << vertexBase + index << "//" << normalBase + index;
            }
            out << '\n';
        }
        vertexBase += world.positions.size();
        normalBase += world.normals.size();
    }
}

void exportStl(std::ostream& out, const Scene& scene) {
    const std::size_t triangles = exportableTriangleCount(scene);
    if (triangles > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("scene has too many triangles for STL");
    }

    std::array<char, 80> header{};
    const std::string title = "MiniCad binary STL";
    std::copy(title.begin(), title.end(), header.begin());
    out.write(header.data(), header.size());
    writeU32(out, static_cast<std::uint32_t>(triangles));

    for (const Entity& e : scene.entities()) {
        if (!e.visible || !isSolid(e.shape())) {
            continue;
        }
        const Mesh world = e.mesh().transformed(e.transform.matrix());
        for (std::size_t i = 0; i + 2 < world.indices.size(); i += 3) {
            const Vec3 a = world.positions[world.indices[i]];
            const Vec3 b = world.positions[world.indices[i + 1]];
            const Vec3 c = world.positions[world.indices[i + 2]];
            writeVec3(out, normalize(cross(b - a, c - a)));
            writeVec3(out, a);
            writeVec3(out, b);
            writeVec3(out, c);
            const std::array<char, 2> attributes{};
            out.write(attributes.data(), attributes.size());
        }
    }
}

void exportScene(const std::filesystem::path& path, const Scene& scene, ExportFormat format) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("cannot open '" + path.string() + "' for writing");
    }
    if (format == ExportFormat::Obj) {
        exportObj(out, scene);
    } else {
        exportStl(out, scene);
    }
    out.flush();
    if (!out) {
        throw std::runtime_error("failed while writing '" + path.string() + "'");
    }
}

}  // namespace minicad
