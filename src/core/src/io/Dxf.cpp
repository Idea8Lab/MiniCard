#include "minicad/io/Dxf.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <istream>
#include <locale>
#include <numbers>
#include <ostream>
#include <set>
#include <sstream>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

#include "minicad/io/AciColors.hpp"

namespace minicad {

namespace {

constexpr int kCircleSegments = 64;
constexpr std::size_t kMaxPolyfaceCount = 32767;
constexpr std::size_t kMaxLayerNameLength = 31;
constexpr double kPointEpsilon = 1e-9;
constexpr double kArbitraryAxisLimit = 1.0 / 64.0;
constexpr double kTwoPi = 2.0 * std::numbers::pi;

constexpr long kPolylineClosed = 1;
constexpr long kPolyline3d = 8;
constexpr long kPolygonMesh = 16;
constexpr long kPolygonMeshClosedN = 32;
constexpr long kPolyface = 64;
constexpr long kVertexSplineFrame = 16;
constexpr long kVertexPolyfaceOrMesh = 64;
constexpr long kVertexPolyface = 128;
constexpr long kVertex3dPolyline = 32;
constexpr long kLayerFrozen = 1;
constexpr long kLwPolylineClosed = 1;

struct DVec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

DVec3 operator+(DVec3 a, DVec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
DVec3 operator-(DVec3 a, DVec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
DVec3 operator*(DVec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
DVec3 cross(DVec3 a, DVec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(DVec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

DVec3 normalize(DVec3 v) {
    const double len = length(v);
    return len > 0.0 ? v * (1.0 / len) : DVec3{};
}

bool nearlyEqual(DVec3 a, DVec3 b) { return length(a - b) <= kPointEpsilon * std::max(1.0, length(a)); }

Vec3 toVec3(DVec3 v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }

std::string_view trim(std::string_view text) {
    const auto isSpace = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

std::string upper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

struct Group {
    int code = 0;
    std::string value;
    int line = 0;
};

double parseReal(const Group& group) {
    std::istringstream stream(group.value);
    stream.imbue(std::locale::classic());
    double value = 0.0;
    if (!(stream >> value) || !std::isfinite(value)) {
        throw DxfError(group.line,
                       "group " + std::to_string(group.code) + " expects a number, found '" + group.value + "'");
    }
    return value;
}

long parseInteger(const Group& group) {
    long value = 0;
    const char* begin = group.value.data();
    const char* end = begin + group.value.size();
    const auto [ptr, error] = std::from_chars(begin, end, value);
    if (error != std::errc{} || ptr != end) {
        throw DxfError(group.line,
                       "group " + std::to_string(group.code) + " expects an integer, found '" + group.value + "'");
    }
    return value;
}

struct Record {
    std::string type;
    int line = 0;
    std::vector<Group> groups;

    const Group* find(int code) const {
        const auto it = std::find_if(groups.begin(), groups.end(), [code](const Group& g) { return g.code == code; });
        return it == groups.end() ? nullptr : &*it;
    }

    double real(int code, double fallback) const {
        const Group* g = find(code);
        return g ? parseReal(*g) : fallback;
    }

    long integer(int code, long fallback) const {
        const Group* g = find(code);
        return g ? parseInteger(*g) : fallback;
    }

    std::string text(int code, std::string fallback) const {
        const Group* g = find(code);
        return g ? g->value : std::move(fallback);
    }

    DVec3 point(int code, DVec3 fallback = {}) const {
        return {real(code, fallback.x), real(code + 10, fallback.y), real(code + 20, fallback.z)};
    }

    DVec3 extrusion() const { return point(210, {0.0, 0.0, 1.0}); }
};

std::vector<Group> readGroups(std::istream& in) {
    std::vector<Group> groups;
    std::string codeLine;
    std::string valueLine;
    int line = 0;

    while (std::getline(in, codeLine)) {
        ++line;
        if (line == 1) {
            if (codeLine.starts_with("AutoCAD Binary DXF")) {
                throw DxfError(1, "binary DXF is not supported; save the drawing as ASCII DXF");
            }
            if (codeLine.starts_with("\xEF\xBB\xBF")) {
                codeLine.erase(0, 3);
            }
        }

        const std::string_view codeText = trim(codeLine);
        int code = 0;
        const auto [ptr, error] = std::from_chars(codeText.data(), codeText.data() + codeText.size(), code);
        if (codeText.empty() || error != std::errc{} || ptr != codeText.data() + codeText.size()) {
            throw DxfError(line, "expected a group code, found '" + std::string(codeText.substr(0, 40)) + "'");
        }
        if (!std::getline(in, valueLine)) {
            throw DxfError(line, "group code " + std::to_string(code) + " has no value");
        }
        ++line;
        if (code == 999) {
            continue;
        }
        groups.push_back({code, std::string(trim(valueLine)), line});
        if (code == 0 && groups.back().value == "EOF") {
            break;
        }
    }
    return groups;
}

std::vector<Record> splitRecords(std::vector<Group> groups) {
    if (groups.empty()) {
        throw DxfError(1, "file is empty");
    }
    if (groups.front().code != 0) {
        throw DxfError(groups.front().line - 1, "a DXF file must start with a 0 group");
    }
    std::vector<Record> records;
    for (Group& g : groups) {
        if (g.code == 0) {
            records.push_back({std::move(g.value), g.line, {}});
        } else {
            records.back().groups.push_back(std::move(g));
        }
    }
    return records;
}

Vec3 trueColor(long value) {
    const auto channel = [value](int shift) { return static_cast<float>((value >> shift) & 0xFF) / 255.0f; };
    return {channel(16), channel(8), channel(0)};
}

struct Layer {
    Vec3 color = aciToRgb(kAciWhite);
    bool visible = true;
};

using LayerTable = std::map<std::string, Layer>;

Layer parseLayer(const Record& record) {
    const long aci = record.integer(62, kAciWhite);
    Layer layer;
    if (const Group* g = record.find(420)) {
        layer.color = trueColor(parseInteger(*g));
    } else {
        layer.color = aciToRgb(static_cast<int>(aci));
    }
    layer.visible = aci >= 0 && (record.integer(70, 0) & kLayerFrozen) == 0;
    return layer;
}

struct Style {
    std::string layer;
    Vec3 color;
    bool visible = true;
};

Style resolveStyle(const Record& record, const LayerTable& layers) {
    Style style;
    style.layer = record.text(8, "0");
    const auto it = layers.find(upper(style.layer));
    const Layer layer = it != layers.end() ? it->second : Layer{};
    style.visible = layer.visible && record.integer(60, 0) == 0;

    if (const Group* g = record.find(420)) {
        style.color = trueColor(parseInteger(*g));
    } else {
        const long aci = record.integer(62, kAciByLayer);
        style.color = (aci == kAciByLayer || aci == kAciByBlock) ? layer.color : aciToRgb(static_cast<int>(aci));
    }
    return style;
}

DVec3 ocsToWcs(DVec3 p, DVec3 extrusion) {
    DVec3 az = normalize(extrusion);
    if (length(az) == 0.0 || (az.x == 0.0 && az.y == 0.0 && az.z > 0.0)) {
        return p;
    }
    const bool nearZ = std::abs(az.x) < kArbitraryAxisLimit && std::abs(az.y) < kArbitraryAxisLimit;
    const DVec3 ax = normalize(cross(nearZ ? DVec3{0.0, 1.0, 0.0} : DVec3{0.0, 0.0, 1.0}, az));
    const DVec3 ay = normalize(cross(az, ax));
    return ax * p.x + ay * p.y + az * p.z;
}

int arcSegments(double sweep) {
    return std::max(2, static_cast<int>(std::ceil(std::abs(sweep) / kTwoPi * kCircleSegments)));
}

void appendBulgeArc(std::vector<DVec3>& out, DVec3 from, DVec3 to, double bulge) {
    const double dx = to.x - from.x;
    const double dy = to.y - from.y;
    const double chord = std::hypot(dx, dy);
    if (std::abs(bulge) < 1e-12 || chord < kPointEpsilon) {
        return;
    }
    const double sweep = 4.0 * std::atan(bulge);
    const double offset = chord * (1.0 - bulge * bulge) / (4.0 * bulge);
    const double cx = (from.x + to.x) * 0.5 - dy / chord * offset;
    const double cy = (from.y + to.y) * 0.5 + dx / chord * offset;
    const double radius = std::hypot(from.x - cx, from.y - cy);
    const double start = std::atan2(from.y - cy, from.x - cx);
    const int segments = arcSegments(sweep);
    for (int i = 1; i < segments; ++i) {
        const double angle = start + sweep * static_cast<double>(i) / static_cast<double>(segments);
        out.push_back({cx + radius * std::cos(angle), cy + radius * std::sin(angle), from.z});
    }
}

struct BulgeVertex {
    DVec3 point;
    double bulge = 0.0;
};

std::vector<DVec3> tessellateBulges(const std::vector<BulgeVertex>& vertices, bool closed, DVec3 extrusion) {
    std::vector<DVec3> ocs;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        ocs.push_back(vertices[i].point);
        if (i + 1 < vertices.size() || closed) {
            appendBulgeArc(ocs, vertices[i].point, vertices[(i + 1) % vertices.size()].point, vertices[i].bulge);
        }
    }
    for (DVec3& p : ocs) {
        p = ocsToWcs(p, extrusion);
    }
    return ocs;
}

std::vector<DVec3> arcPoints(DVec3 center, double radius, double startRadians, double sweep, bool closed,
                             DVec3 extrusion) {
    const int segments = closed ? kCircleSegments : arcSegments(sweep);
    const int count = closed ? segments : segments + 1;
    std::vector<DVec3> points;
    points.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const double angle = startRadians + sweep * static_cast<double>(i) / static_cast<double>(segments);
        points.push_back(
            ocsToWcs({center.x + radius * std::cos(angle), center.y + radius * std::sin(angle), center.z}, extrusion));
    }
    return points;
}

DVec3 basePoint(const std::vector<DVec3>& points) {
    DVec3 lo = points.front();
    DVec3 hi = points.front();
    for (const DVec3& p : points) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    return {(lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, lo.z};
}

struct FaceGroup {
    Style style;
    std::vector<DVec3> positions;
    std::vector<std::uint32_t> indices;
    std::size_t sourceCount = 0;
};

class Importer {
public:
    explicit Importer(const LayerTable& layers) : layers_(layers) {}

    void importEntities(const std::vector<Record>& records, std::size_t& i) {
        while (i < records.size() && records[i].type != "ENDSEC" && records[i].type != "EOF") {
            const Record& record = records[i];
            if (record.type == "POLYLINE") {
                std::vector<const Record*> vertices;
                ++i;
                while (i < records.size() && records[i].type == "VERTEX") {
                    vertices.push_back(&records[i]);
                    ++i;
                }
                if (i < records.size() && records[i].type == "SEQEND") {
                    ++i;
                }
                importPolyline(record, vertices);
                continue;
            }

            if (record.type == "LINE") {
                importLine(record);
            } else if (record.type == "LWPOLYLINE") {
                importLwPolyline(record);
            } else if (record.type == "CIRCLE") {
                importCircle(record);
            } else if (record.type == "ARC") {
                importArc(record);
            } else if (record.type == "ELLIPSE") {
                importEllipse(record);
            } else if (record.type == "3DFACE") {
                importFace(record);
            } else {
                ++result_.report.skipped[record.type];
            }
            ++i;
        }
    }

    DxfImportResult finish() {
        for (FaceGroup& group : faceGroups_) {
            addMesh(group.style, "Faces", group.positions, group.indices, group.sourceCount);
        }
        faceGroups_.clear();
        return std::move(result_);
    }

private:
    void warn(const Record& record, const std::string& message) {
        result_.report.warnings.push_back("line " + std::to_string(record.line) + ": " + record.type + " " +
                                          message);
    }

    static std::string objectName(const Style& style, std::string_view kind) {
        return style.layer == "0" || style.layer.empty() ? std::string(kind) : style.layer;
    }

    Entity makeEntity(const Style& style, std::string_view kind, Shape shape, DVec3 base) const {
        Entity entity(objectName(style, kind), std::move(shape));
        entity.transform.position = toVec3(base);
        entity.color = style.color;
        entity.visible = style.visible;
        return entity;
    }

    void addPolyline(const Record& record, std::string_view kind, std::vector<DVec3> points, bool closed) {
        const Style style = resolveStyle(record, layers_);
        std::vector<DVec3> clean;
        for (const DVec3& p : points) {
            if (clean.empty() || !nearlyEqual(clean.back(), p)) {
                clean.push_back(p);
            }
        }
        if (clean.size() > 2 && nearlyEqual(clean.front(), clean.back())) {
            clean.pop_back();
            closed = true;
        }
        if (clean.size() < 2) {
            warn(record, "has fewer than two distinct points and was ignored");
            return;
        }

        const DVec3 base = basePoint(clean);
        PolylineShape shape;
        shape.closed = closed && clean.size() > 2;
        shape.points.reserve(clean.size());
        for (const DVec3& p : clean) {
            shape.points.push_back(toVec3(p - base));
        }
        result_.entities.push_back(makeEntity(style, kind, std::move(shape), base));
        ++result_.report.convertedEntities;
    }

    void addMesh(const Style& style, std::string_view kind, const std::vector<DVec3>& positions,
                 const std::vector<std::uint32_t>& indices, std::size_t sourceCount) {
        if (positions.empty() || indices.empty()) {
            return;
        }
        const DVec3 base = basePoint(positions);
        Mesh raw;
        raw.positions.reserve(positions.size());
        for (const DVec3& p : positions) {
            raw.positions.push_back(toVec3(p - base));
        }
        raw.indices = indices;
        WeldedMesh welded = raw.weld();
        if (welded.indices.empty()) {
            result_.report.warnings.push_back(std::string(kind) + " on layer " + style.layer +
                                              " has only degenerate faces and was ignored");
            return;
        }
        result_.entities.push_back(
            makeEntity(style, kind, MeshShape{std::move(welded.positions), std::move(welded.indices)}, base));
        result_.report.convertedEntities += sourceCount;
    }

    void importLine(const Record& record) {
        addPolyline(record, "Line", {record.point(10), record.point(11)}, false);
    }

    void importLwPolyline(const Record& record) {
        const double elevation = record.real(38, 0.0);
        std::vector<BulgeVertex> vertices;
        for (const Group& g : record.groups) {
            if (g.code == 10) {
                vertices.push_back({{parseReal(g), 0.0, elevation}, 0.0});
            } else if (g.code == 20 && !vertices.empty()) {
                vertices.back().point.y = parseReal(g);
            } else if (g.code == 42 && !vertices.empty()) {
                vertices.back().bulge = parseReal(g);
            }
        }
        const bool closed = (record.integer(70, 0) & kLwPolylineClosed) != 0;
        addPolyline(record, "Polyline", tessellateBulges(vertices, closed, record.extrusion()), closed);
    }

    void importCircle(const Record& record) {
        const double radius = record.real(40, 0.0);
        if (radius <= 0.0) {
            warn(record, "has a non-positive radius and was ignored");
            return;
        }
        addPolyline(record, "Circle", arcPoints(record.point(10), radius, 0.0, kTwoPi, true, record.extrusion()), true);
    }

    void importArc(const Record& record) {
        const double radius = record.real(40, 0.0);
        if (radius <= 0.0) {
            warn(record, "has a non-positive radius and was ignored");
            return;
        }
        const double start = record.real(50, 0.0);
        double end = record.real(51, 360.0);
        while (end <= start) {
            end += 360.0;
        }
        const double toRadians = std::numbers::pi / 180.0;
        addPolyline(record, "Arc",
                    arcPoints(record.point(10), radius, start * toRadians, (end - start) * toRadians, false,
                              record.extrusion()),
                    false);
    }

    void importEllipse(const Record& record) {
        const DVec3 center = record.point(10);
        const DVec3 major = record.point(11);
        const double ratio = record.real(40, 1.0);
        const DVec3 normal = normalize(record.extrusion());
        if (length(major) <= 0.0 || ratio <= 0.0 || length(normal) == 0.0) {
            warn(record, "has a degenerate axis and was ignored");
            return;
        }
        const DVec3 minor = normalize(cross(normal, major)) * (length(major) * ratio);
        const double start = record.real(41, 0.0);
        double end = record.real(42, kTwoPi);
        while (end <= start) {
            end += kTwoPi;
        }
        const bool closed = std::abs(end - start - kTwoPi) < 1e-9;
        const int segments = closed ? kCircleSegments : arcSegments(end - start);
        const int count = closed ? segments : segments + 1;
        std::vector<DVec3> points;
        for (int i = 0; i < count; ++i) {
            const double t = start + (end - start) * static_cast<double>(i) / static_cast<double>(segments);
            points.push_back(center + major * std::cos(t) + minor * std::sin(t));
        }
        addPolyline(record, "Ellipse", std::move(points), closed);
    }

    void importFace(const Record& record) {
        const Style style = resolveStyle(record, layers_);
        const auto key = std::make_tuple(upper(style.layer), style.color.x, style.color.y, style.color.z, style.visible);
        auto [it, inserted] = faceGroupIndex_.try_emplace(key, faceGroups_.size());
        if (inserted) {
            faceGroups_.push_back({style, {}, {}, 0});
        }
        FaceGroup& group = faceGroups_[it->second];

        const std::array<DVec3, 4> corners{record.point(10), record.point(11), record.point(12), record.point(13)};
        const auto first = static_cast<std::uint32_t>(group.positions.size());
        group.positions.insert(group.positions.end(), corners.begin(), corners.end());
        group.indices.insert(group.indices.end(), {first, first + 1, first + 2});
        if (!nearlyEqual(corners[2], corners[3])) {
            group.indices.insert(group.indices.end(), {first, first + 2, first + 3});
        }
        ++group.sourceCount;
    }

    static void addQuad(std::vector<std::uint32_t>& indices, std::uint32_t a, std::uint32_t b, std::uint32_t c,
                        std::uint32_t d) {
        indices.insert(indices.end(), {a, b, c, a, c, d});
    }

    void importPolyline(const Record& record, const std::vector<const Record*>& vertices) {
        const long flags = record.integer(70, 0);
        if ((flags & kPolyface) != 0) {
            importPolyface(record, vertices);
        } else if ((flags & kPolygonMesh) != 0) {
            importPolygonMesh(record, vertices, flags);
        } else {
            importPolylineCurve(record, vertices, flags);
        }
    }

    void importPolyface(const Record& record, const std::vector<const Record*>& vertices) {
        std::vector<DVec3> positions;
        std::vector<std::uint32_t> indices;
        std::size_t badFaces = 0;
        for (const Record* vertex : vertices) {
            const long vertexFlags = vertex->integer(70, 0);
            if ((vertexFlags & kVertexPolyface) == 0) {
                continue;
            }
            if ((vertexFlags & kVertexPolyfaceOrMesh) != 0) {
                positions.push_back(vertex->point(10));
                continue;
            }
            std::vector<std::uint32_t> face;
            bool valid = true;
            for (int code = 71; code <= 74; ++code) {
                const long index = std::abs(vertex->integer(code, 0));
                if (index == 0) {
                    continue;
                }
                if (static_cast<std::size_t>(index) > positions.size()) {
                    valid = false;
                    break;
                }
                face.push_back(static_cast<std::uint32_t>(index - 1));
            }
            if (!valid || face.size() < 3) {
                ++badFaces;
                continue;
            }
            for (std::size_t k = 1; k + 1 < face.size(); ++k) {
                indices.insert(indices.end(), {face[0], face[k], face[k + 1]});
            }
        }
        if (badFaces > 0) {
            warn(record, "polyface mesh has " + std::to_string(badFaces) + " invalid faces that were dropped");
        }
        if (indices.empty()) {
            warn(record, "polyface mesh has no faces and was ignored");
            return;
        }
        addMesh(resolveStyle(record, layers_), "Mesh", positions, indices, 1);
    }

    void importPolygonMesh(const Record& record, const std::vector<const Record*>& vertices, long flags) {
        const long m = record.integer(71, 0);
        const long n = record.integer(72, 0);
        std::vector<DVec3> positions;
        for (const Record* vertex : vertices) {
            if ((vertex->integer(70, 0) & kVertexSplineFrame) == 0) {
                positions.push_back(vertex->point(10));
            }
        }
        if (m < 2 || n < 2 || positions.size() != static_cast<std::size_t>(m * n)) {
            warn(record, "polygon mesh has " + std::to_string(positions.size()) + " vertices but declares " +
                             std::to_string(m) + " x " + std::to_string(n) + "; ignored");
            return;
        }
        const bool closedM = (flags & kPolylineClosed) != 0;
        const bool closedN = (flags & kPolygonMeshClosedN) != 0;
        const auto at = [n](long i, long j) { return static_cast<std::uint32_t>(i * n + j); };
        std::vector<std::uint32_t> indices;
        for (long i = 0; i < (closedM ? m : m - 1); ++i) {
            for (long j = 0; j < (closedN ? n : n - 1); ++j) {
                const long i1 = (i + 1) % m;
                const long j1 = (j + 1) % n;
                addQuad(indices, at(i, j), at(i1, j), at(i1, j1), at(i, j1));
            }
        }
        addMesh(resolveStyle(record, layers_), "Mesh", positions, indices, 1);
    }

    void importPolylineCurve(const Record& record, const std::vector<const Record*>& vertices, long flags) {
        const bool closed = (flags & kPolylineClosed) != 0;
        if ((flags & kPolyline3d) != 0) {
            std::vector<DVec3> points;
            for (const Record* vertex : vertices) {
                const long vertexFlags = vertex->integer(70, kVertex3dPolyline);
                if ((vertexFlags & kVertexSplineFrame) == 0) {
                    points.push_back(vertex->point(10));
                }
            }
            addPolyline(record, "Polyline", std::move(points), closed);
            return;
        }

        const double elevation = record.point(10).z;
        std::vector<BulgeVertex> bulgeVertices;
        for (const Record* vertex : vertices) {
            if ((vertex->integer(70, 0) & kVertexSplineFrame) != 0) {
                continue;
            }
            const DVec3 p = vertex->point(10);
            bulgeVertices.push_back({{p.x, p.y, elevation}, vertex->real(42, 0.0)});
        }
        addPolyline(record, "Polyline", tessellateBulges(bulgeVertices, closed, record.extrusion()), closed);
    }

    const LayerTable& layers_;
    DxfImportResult result_;
    std::vector<FaceGroup> faceGroups_;
    std::map<std::tuple<std::string, float, float, float, bool>, std::size_t> faceGroupIndex_;
};

std::size_t skipSection(const std::vector<Record>& records, std::size_t i) {
    while (i < records.size() && records[i].type != "ENDSEC" && records[i].type != "EOF") {
        ++i;
    }
    return i;
}

class DxfWriter {
public:
    explicit DxfWriter(std::ostream& out) : out_(out) {
        out_.imbue(std::locale::classic());
        number_.imbue(std::locale::classic());
    }

    void text(int code, std::string_view value) { out_ << std::setw(3) << code << '\n' << value << '\n'; }

    void integer(int code, long value) { out_ << std::setw(3) << code << '\n' << value << '\n'; }

    void real(int code, float value) { out_ << std::setw(3) << code << '\n' << format(value) << '\n'; }

    void point(int code, Vec3 p) {
        real(code, p.x);
        real(code + 10, p.y);
        real(code + 20, p.z);
    }

private:
    std::string format(float value) {
        if (value == 0.0f) {
            return "0.0";
        }
        for (int precision = 6; precision <= 9; ++precision) {
            number_.str({});
            number_ << std::setprecision(precision) << value;
            std::istringstream back(number_.str());
            back.imbue(std::locale::classic());
            float parsed = 0.0f;
            if (back >> parsed && parsed == value) {
                break;
            }
        }
        return number_.str();
    }

    std::ostream& out_;
    std::ostringstream number_;
};

std::string layerNameFor(const std::string& name, std::set<std::string>& taken) {
    std::string base;
    for (const char c : name) {
        const auto uc = static_cast<unsigned char>(c);
        base += (std::isalnum(uc) != 0 || c == '_' || c == '-' || c == '$') ? static_cast<char>(std::toupper(uc)) : '_';
    }
    if (base.empty()) {
        base = "OBJECT";
    }
    base.resize(std::min(base.size(), kMaxLayerNameLength));

    std::string candidate = base;
    for (int n = 2; taken.contains(candidate); ++n) {
        const std::string suffix = "_" + std::to_string(n);
        candidate = base.substr(0, kMaxLayerNameLength - suffix.size()) + suffix;
    }
    taken.insert(candidate);
    return candidate;
}

void writeHeader(DxfWriter& dxf, const Scene& scene) {
    const Aabb bounds = scene.bounds();
    const bool hasBounds = !bounds.isEmpty();
    dxf.text(0, "SECTION");
    dxf.text(2, "HEADER");
    dxf.text(9, "$ACADVER");
    dxf.text(1, "AC1009");
    dxf.text(9, "$INSBASE");
    dxf.point(10, {});
    dxf.text(9, "$EXTMIN");
    dxf.point(10, hasBounds ? bounds.min : Vec3{});
    dxf.text(9, "$EXTMAX");
    dxf.point(10, hasBounds ? bounds.max : Vec3{});
    dxf.text(0, "ENDSEC");
}

void writeTables(DxfWriter& dxf, const Scene& scene, const std::vector<std::string>& layerNames) {
    dxf.text(0, "SECTION");
    dxf.text(2, "TABLES");

    dxf.text(0, "TABLE");
    dxf.text(2, "LTYPE");
    dxf.integer(70, 1);
    dxf.text(0, "LTYPE");
    dxf.text(2, "CONTINUOUS");
    dxf.integer(70, 0);
    dxf.text(3, "Solid line");
    dxf.integer(72, 65);
    dxf.integer(73, 0);
    dxf.real(40, 0.0f);
    dxf.text(0, "ENDTAB");

    dxf.text(0, "TABLE");
    dxf.text(2, "LAYER");
    dxf.integer(70, static_cast<long>(scene.size() + 1));
    const auto writeLayer = [&dxf](std::string_view name, int aci) {
        dxf.text(0, "LAYER");
        dxf.text(2, name);
        dxf.integer(70, 0);
        dxf.integer(62, aci);
        dxf.text(6, "CONTINUOUS");
    };
    writeLayer("0", kAciWhite);
    for (std::size_t i = 0; i < scene.size(); ++i) {
        const Entity& e = scene.entities()[i];
        const int aci = nearestAci(e.color);
        writeLayer(layerNames[i], e.visible ? aci : -aci);
    }
    dxf.text(0, "ENDTAB");
    dxf.text(0, "ENDSEC");
}

void writePolyfaceMesh(DxfWriter& dxf, const std::string& layer, const WeldedMesh& mesh) {
    dxf.text(0, "POLYLINE");
    dxf.text(8, layer);
    dxf.integer(66, 1);
    dxf.point(10, {});
    dxf.integer(70, kPolyface);
    dxf.integer(71, static_cast<long>(mesh.positions.size()));
    dxf.integer(72, static_cast<long>(mesh.indices.size() / 3));
    for (const Vec3& p : mesh.positions) {
        dxf.text(0, "VERTEX");
        dxf.text(8, layer);
        dxf.point(10, p);
        dxf.integer(70, kVertexPolyface | kVertexPolyfaceOrMesh);
    }
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        dxf.text(0, "VERTEX");
        dxf.text(8, layer);
        dxf.point(10, {});
        dxf.integer(70, kVertexPolyface);
        dxf.integer(71, static_cast<long>(mesh.indices[i]) + 1);
        dxf.integer(72, static_cast<long>(mesh.indices[i + 1]) + 1);
        dxf.integer(73, static_cast<long>(mesh.indices[i + 2]) + 1);
    }
    dxf.text(0, "SEQEND");
    dxf.text(8, layer);
}

void writeFaces(DxfWriter& dxf, const std::string& layer, const WeldedMesh& mesh) {
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3 a = mesh.positions[mesh.indices[i]];
        const Vec3 b = mesh.positions[mesh.indices[i + 1]];
        const Vec3 c = mesh.positions[mesh.indices[i + 2]];
        dxf.text(0, "3DFACE");
        dxf.text(8, layer);
        dxf.point(10, a);
        dxf.point(11, b);
        dxf.point(12, c);
        dxf.point(13, c);
    }
}

void write3dPolyline(DxfWriter& dxf, const std::string& layer, const std::vector<Vec3>& points, bool closed) {
    dxf.text(0, "POLYLINE");
    dxf.text(8, layer);
    dxf.integer(66, 1);
    dxf.point(10, {});
    dxf.integer(70, kPolyline3d | (closed ? kPolylineClosed : 0));
    for (const Vec3& p : points) {
        dxf.text(0, "VERTEX");
        dxf.text(8, layer);
        dxf.point(10, p);
        dxf.integer(70, kVertex3dPolyline);
    }
    dxf.text(0, "SEQEND");
    dxf.text(8, layer);
}

}  // namespace

DxfError::DxfError(int line, const std::string& message)
    : std::runtime_error("DXF line " + std::to_string(line) + ": " + message), line_(line) {}

std::size_t DxfImportReport::skippedCount() const {
    std::size_t total = 0;
    for (const auto& [type, count] : skipped) {
        total += count;
    }
    return total;
}

std::string DxfImportReport::summary(std::size_t objectCount) const {
    std::string text = "Imported " + std::to_string(objectCount) + (objectCount == 1 ? " object" : " objects") +
                       " from " + std::to_string(convertedEntities) + " DXF entities";
    if (!skipped.empty()) {
        text += "; skipped";
        bool first = true;
        for (const auto& [type, count] : skipped) {
            text += (first ? " " : ", ") + std::to_string(count) + ' ' + type;
            first = false;
        }
    }
    if (!warnings.empty()) {
        text += "; " + std::to_string(warnings.size()) + (warnings.size() == 1 ? " warning" : " warnings");
    }
    return text;
}

DxfImportResult readDxf(std::istream& in) {
    const std::vector<Record> records = splitRecords(readGroups(in));
    if (std::none_of(records.begin(), records.end(), [](const Record& r) { return r.type == "SECTION"; })) {
        throw DxfError(records.front().line - 1, "no SECTION found; this is not a DXF file");
    }

    LayerTable layers;
    std::vector<std::pair<std::size_t, std::size_t>> entitySections;
    for (std::size_t i = 0; i < records.size() && records[i].type != "EOF";) {
        if (records[i].type != "SECTION") {
            ++i;
            continue;
        }
        const std::string name = records[i].text(2, "");
        const std::size_t begin = ++i;
        i = skipSection(records, i);
        if (name == "TABLES") {
            for (std::size_t k = begin; k < i; ++k) {
                if (records[k].type == "LAYER") {
                    layers[upper(records[k].text(2, "0"))] = parseLayer(records[k]);
                }
            }
        } else if (name == "ENTITIES") {
            entitySections.emplace_back(begin, i);
        }
        if (i < records.size() && records[i].type == "ENDSEC") {
            ++i;
        }
    }

    Importer importer(layers);
    for (const auto& [begin, end] : entitySections) {
        std::size_t i = begin;
        importer.importEntities(records, i);
    }
    return importer.finish();
}

DxfImportResult importDxf(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot open '" + path.string() + "'");
    }
    return readDxf(in);
}

void writeDxf(std::ostream& out, const Scene& scene) {
    DxfWriter dxf(out);

    std::set<std::string> taken{"0"};
    std::vector<std::string> layerNames;
    layerNames.reserve(scene.size());
    for (const Entity& e : scene.entities()) {
        layerNames.push_back(layerNameFor(e.name, taken));
    }

    writeHeader(dxf, scene);
    writeTables(dxf, scene, layerNames);
    dxf.text(0, "SECTION");
    dxf.text(2, "BLOCKS");
    dxf.text(0, "ENDSEC");

    dxf.text(0, "SECTION");
    dxf.text(2, "ENTITIES");
    for (std::size_t i = 0; i < scene.size(); ++i) {
        const Entity& e = scene.entities()[i];
        if (const auto* polyline = std::get_if<PolylineShape>(&e.shape())) {
            write3dPolyline(dxf, layerNames[i], e.worldPolylinePoints(), polyline->closed);
            continue;
        }
        const WeldedMesh mesh = e.mesh().transformed(e.transform.matrix()).weld();
        if (mesh.indices.empty()) {
            continue;
        }
        if (mesh.positions.size() <= kMaxPolyfaceCount && mesh.indices.size() / 3 <= kMaxPolyfaceCount) {
            writePolyfaceMesh(dxf, layerNames[i], mesh);
        } else {
            writeFaces(dxf, layerNames[i], mesh);
        }
    }
    dxf.text(0, "ENDSEC");
    dxf.text(0, "EOF");
}

void exportDxf(const std::filesystem::path& path, const Scene& scene) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("cannot open '" + path.string() + "' for writing");
    }
    writeDxf(out, scene);
    out.flush();
    if (!out) {
        throw std::runtime_error("failed while writing '" + path.string() + "'");
    }
}

bool hasDxfExtension(const std::filesystem::path& path) {
    return upper(path.extension().string()) == upper(kDxfExtension);
}

}  // namespace minicad
