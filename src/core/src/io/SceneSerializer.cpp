#include "minicad/io/SceneSerializer.hpp"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>
#include <utility>

namespace minicad {

namespace {

constexpr int kMinSegments = 3;
constexpr int kMaxSegments = 1024;
constexpr std::size_t kMaxPolylinePoints = 1'000'000;
constexpr std::size_t kMaxMeshVertices = 10'000'000;
constexpr std::size_t kMaxMeshTriangles = 20'000'000;

struct MeshCounts {
    std::size_t vertices = 0;
    std::size_t triangles = 0;
};

std::ostream& operator<<(std::ostream& out, Vec3 v) { return out << v.x << ' ' << v.y << ' ' << v.z; }

class LineReader {
public:
    LineReader(std::istringstream& stream, int line) : stream_(stream), line_(line) {}

    template <typename T>
    T read(const char* what) {
        T value{};
        if (!(stream_ >> value)) {
            throw ParseError(line_, std::string("expected ") + what);
        }
        return value;
    }

    Vec3 readVec3(const char* what) {
        const float x = read<float>(what);
        const float y = read<float>(what);
        const float z = read<float>(what);
        return {x, y, z};
    }

    float readPositive(const char* what) {
        const float value = read<float>(what);
        if (!(value > 0.0f) || !std::isfinite(value)) {
            throw ParseError(line_, std::string(what) + " must be a positive number");
        }
        return value;
    }

    int readSegments(const char* what) {
        const int value = read<int>(what);
        if (value < kMinSegments || value > kMaxSegments) {
            throw ParseError(line_, std::string(what) + " must be between " + std::to_string(kMinSegments) + " and " +
                                        std::to_string(kMaxSegments));
        }
        return value;
    }

    void expectEnd() {
        std::string extra;
        if (stream_ >> extra) {
            throw ParseError(line_, "unexpected trailing text '" + extra + "'");
        }
    }

    int line() const { return line_; }

private:
    std::istringstream& stream_;
    int line_;
};

void writeShape(std::ostream& out, const Shape& shape) {
    std::visit(Overloaded{
                   [&out](const BoxShape& s) { out << "  box " << s.size << '\n'; },
                   [&out](const SphereShape& s) {
                       out << "  sphere " << s.radius << ' ' << s.segments << ' ' << s.rings << '\n';
                   },
                   [&out](const CylinderShape& s) {
                       out << "  cylinder " << s.radius << ' ' << s.height << ' ' << s.segments << '\n';
                   },
                   [&out](const ConeShape& s) {
                       out << "  cone " << s.radius << ' ' << s.height << ' ' << s.segments << '\n';
                   },
                   [&out](const TorusShape& s) {
                       out << "  torus " << s.majorRadius << ' ' << s.minorRadius << ' ' << s.segments << ' '
                           << s.sides << '\n';
                   },
                   [&out](const PolylineShape& s) {
                       out << "  polyline " << (s.closed ? 1 : 0) << ' ' << s.points.size();
                       for (const Vec3& p : s.points) {
                           out << ' ' << p;
                       }
                       out << '\n';
                   },
                   [&out](const MeshShape& s) {
                       out << "  mesh " << s.positions.size() << ' ' << s.indices.size() / 3 << '\n';
                       for (const Vec3& p : s.positions) {
                           out << "  v " << p << '\n';
                       }
                       for (std::size_t i = 0; i + 2 < s.indices.size(); i += 3) {
                           out << "  f " << s.indices[i] << ' ' << s.indices[i + 1] << ' ' << s.indices[i + 2] << '\n';
                       }
                   },
               },
               shape);
}

Shape readShape(const std::string& keyword, LineReader& reader) {
    if (keyword == "box") {
        const float x = reader.readPositive("box width");
        const float y = reader.readPositive("box depth");
        const float z = reader.readPositive("box height");
        return BoxShape{{x, y, z}};
    }
    if (keyword == "sphere") {
        SphereShape s;
        s.radius = reader.readPositive("sphere radius");
        s.segments = reader.readSegments("sphere segments");
        s.rings = reader.readSegments("sphere rings");
        return s;
    }
    if (keyword == "cylinder") {
        CylinderShape s;
        s.radius = reader.readPositive("cylinder radius");
        s.height = reader.readPositive("cylinder height");
        s.segments = reader.readSegments("cylinder segments");
        return s;
    }
    if (keyword == "cone") {
        ConeShape s;
        s.radius = reader.readPositive("cone radius");
        s.height = reader.readPositive("cone height");
        s.segments = reader.readSegments("cone segments");
        return s;
    }
    if (keyword == "torus") {
        TorusShape s;
        s.majorRadius = reader.readPositive("torus major radius");
        s.minorRadius = reader.readPositive("torus minor radius");
        s.segments = reader.readSegments("torus segments");
        s.sides = reader.readSegments("torus sides");
        return s;
    }

    PolylineShape s;
    s.closed = reader.read<int>("polyline closed flag") != 0;
    const auto count = reader.read<std::size_t>("polyline point count");
    if (count < 2 || count > kMaxPolylinePoints) {
        throw ParseError(reader.line(), "polyline needs at least 2 points");
    }
    s.points.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        s.points.push_back(reader.readVec3("polyline point"));
    }
    return s;
}

bool isShapeKeyword(const std::string& keyword) {
    return keyword == "box" || keyword == "sphere" || keyword == "cylinder" || keyword == "cone" ||
           keyword == "torus" || keyword == "polyline";
}

MeshCounts readMeshCounts(LineReader& reader) {
    MeshCounts counts;
    counts.vertices = reader.read<std::size_t>("mesh vertex count");
    counts.triangles = reader.read<std::size_t>("mesh triangle count");
    if (counts.vertices < 3 || counts.vertices > kMaxMeshVertices || counts.triangles < 1 ||
        counts.triangles > kMaxMeshTriangles) {
        throw ParseError(reader.line(), "mesh needs at least 3 vertices and 1 triangle");
    }
    return counts;
}

void readMeshVertex(LineReader& reader, MeshShape& mesh, const MeshCounts& counts) {
    if (mesh.positions.size() >= counts.vertices) {
        throw ParseError(reader.line(), "more mesh vertices than declared");
    }
    const Vec3 p = reader.readVec3("mesh vertex");
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
        throw ParseError(reader.line(), "mesh vertex must be finite");
    }
    mesh.positions.push_back(p);
}

void readMeshFace(LineReader& reader, MeshShape& mesh, const MeshCounts& counts) {
    if (mesh.indices.size() / 3 >= counts.triangles) {
        throw ParseError(reader.line(), "more mesh triangles than declared");
    }
    for (int corner = 0; corner < 3; ++corner) {
        const auto index = reader.read<std::size_t>("mesh face index");
        if (index >= counts.vertices) {
            throw ParseError(reader.line(), "mesh face index out of range");
        }
        mesh.indices.push_back(static_cast<std::uint32_t>(index));
    }
}

}  // namespace

ParseError::ParseError(int line, const std::string& message)
    : std::runtime_error("line " + std::to_string(line) + ": " + message), line_(line) {}

void writeScene(std::ostream& out, const Scene& scene) {
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "minicad " << kSceneFormatVersion << '\n';

    for (const Entity& e : scene.entities()) {
        out << "\nentity " << std::quoted(e.name) << '\n';
        out << "  color " << e.color << '\n';
        if (!e.texture.empty()) {
            out << "  texture " << std::quoted(e.texture) << '\n';
        }
        out << "  visible " << (e.visible ? 1 : 0) << '\n';
        out << "  position " << e.transform.position << '\n';
        out << "  rotation " << e.transform.rotationDegrees << '\n';
        out << "  scale " << e.transform.scale << '\n';
        writeShape(out, e.shape());
        out << "end\n";
    }
}

Scene readScene(std::istream& in) {
    Scene scene;
    std::optional<Entity> current;
    std::optional<Shape> currentShape;
    std::optional<MeshCounts> meshCounts;
    bool sawHeader = false;

    std::string text;
    int lineNumber = 0;
    while (std::getline(in, text)) {
        ++lineNumber;
        std::istringstream stream(text);
        stream.imbue(std::locale::classic());
        LineReader reader(stream, lineNumber);

        std::string keyword;
        if (!(stream >> keyword) || keyword.front() == '#') {
            continue;
        }

        if (!sawHeader) {
            const int version = keyword == "minicad" ? reader.read<int>("format version") : -1;
            if (version != kSceneFormatVersion) {
                throw ParseError(lineNumber, "not a MiniCad v" + std::to_string(kSceneFormatVersion) + " scene file");
            }
            reader.expectEnd();
            sawHeader = true;
            continue;
        }

        if (keyword == "entity") {
            if (current) {
                throw ParseError(lineNumber, "'entity' before the previous entity's 'end'");
            }
            std::string name;
            if (!(stream >> std::quoted(name))) {
                throw ParseError(lineNumber, "expected a quoted entity name");
            }
            reader.expectEnd();
            current.emplace();
            current->name = std::move(name);
            currentShape.reset();
            meshCounts.reset();
            continue;
        }

        if (!current) {
            throw ParseError(lineNumber, "'" + keyword + "' outside of an entity block");
        }

        if (keyword == "color") {
            current->color = reader.readVec3("color");
        } else if (keyword == "texture") {
            if (!(stream >> std::quoted(current->texture))) {
                throw ParseError(lineNumber, "expected a quoted texture path");
            }
            reader.expectEnd();
        } else if (keyword == "visible") {
            current->visible = reader.read<int>("visibility flag") != 0;
        } else if (keyword == "position") {
            current->transform.position = reader.readVec3("position");
        } else if (keyword == "rotation") {
            current->transform.rotationDegrees = reader.readVec3("rotation");
        } else if (keyword == "scale") {
            current->transform.scale = reader.readVec3("scale");
        } else if (isShapeKeyword(keyword)) {
            if (currentShape) {
                throw ParseError(lineNumber, "entity has more than one shape");
            }
            currentShape = readShape(keyword, reader);
        } else if (keyword == "mesh") {
            if (currentShape) {
                throw ParseError(lineNumber, "entity has more than one shape");
            }
            meshCounts = readMeshCounts(reader);
            MeshShape mesh;
            mesh.positions.reserve(meshCounts->vertices);
            mesh.indices.reserve(meshCounts->triangles * 3);
            currentShape = std::move(mesh);
        } else if ((keyword == "v" || keyword == "f") && meshCounts) {
            auto& mesh = std::get<MeshShape>(*currentShape);
            if (keyword == "v") {
                readMeshVertex(reader, mesh, *meshCounts);
            } else {
                readMeshFace(reader, mesh, *meshCounts);
            }
        } else if (keyword == "end") {
            if (!currentShape) {
                throw ParseError(lineNumber, "entity '" + current->name + "' has no shape");
            }
            if (meshCounts) {
                const auto& mesh = std::get<MeshShape>(*currentShape);
                if (mesh.positions.size() != meshCounts->vertices || mesh.indices.size() / 3 != meshCounts->triangles) {
                    throw ParseError(lineNumber, "mesh of entity '" + current->name +
                                                     "' has fewer vertices or triangles than declared");
                }
            }
            current->setShape(std::move(*currentShape));
            scene.add(std::move(*current));
            current.reset();
            currentShape.reset();
            meshCounts.reset();
        } else {
            throw ParseError(lineNumber, "unknown keyword '" + keyword + "'");
        }
        reader.expectEnd();
    }

    if (!sawHeader) {
        throw ParseError(lineNumber, "file is empty");
    }
    if (current) {
        throw ParseError(lineNumber, "missing 'end' for entity '" + current->name + "'");
    }
    return scene;
}

void saveScene(const std::filesystem::path& path, const Scene& scene) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("cannot open '" + path.string() + "' for writing");
    }
    writeScene(out, scene);
    out.flush();
    if (!out) {
        throw std::runtime_error("failed while writing '" + path.string() + "'");
    }
}

Scene loadScene(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot open '" + path.string() + "'");
    }
    return readScene(in);
}

}  // namespace minicad
