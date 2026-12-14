#include "draft3d/tools/Tool.hpp"

#include <array>
#include <cmath>

#include "draft3d/tools/PolylineTool.hpp"
#include "draft3d/tools/PrimitiveTool.hpp"
#include "draft3d/tools/SelectTool.hpp"

namespace draft3d {

void Overlay::clear() {
    lines.clear();
    topLines.clear();
    preview.reset();
}

void Overlay::addLine(Vec3 a, Vec3 b, Vec4 color, bool onTop) {
    auto& target = onTop ? topLines : lines;
    target.push_back({a, color});
    target.push_back({b, color});
}

void Overlay::addPolyline(const std::vector<Vec3>& points, bool closed, Vec4 color, bool onTop) {
    for (std::size_t i = 1; i < points.size(); ++i) {
        addLine(points[i - 1], points[i], color, onTop);
    }
    if (closed && points.size() > 2) {
        addLine(points.back(), points.front(), color, onTop);
    }
}

void Overlay::addCircle(Vec3 center, float radius, Vec4 color, int segments) {
    Vec3 previous = center + Vec3{radius, 0.0f, 0.0f};
    for (int i = 1; i <= segments; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(segments);
        const Vec3 next = center + Vec3{radius * std::cos(angle), radius * std::sin(angle), 0.0f};
        addLine(previous, next, color);
        previous = next;
    }
}

void Overlay::addMarker(Vec3 point, float size, Vec4 color) {
    addLine(point - Vec3{size, 0, 0}, point + Vec3{size, 0, 0}, color, true);
    addLine(point - Vec3{0, size, 0}, point + Vec3{0, size, 0}, color, true);
    addLine(point - Vec3{0, 0, size}, point + Vec3{0, 0, size}, color, true);
}

void Overlay::addBox(const Aabb& box, Vec4 color, bool onTop) {
    if (box.isEmpty()) {
        return;
    }
    const auto corner = [&box](int i) {
        return Vec3{(i & 1) ? box.max.x : box.min.x, (i & 2) ? box.max.y : box.min.y, (i & 4) ? box.max.z : box.min.z};
    };
    constexpr std::array<std::array<int, 2>, 12> kEdges{{{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3},
                                                         {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}};
    for (const auto& edge : kEdges) {
        addLine(corner(edge[0]), corner(edge[1]), color, onTop);
    }
}

std::string_view toolName(ToolKind kind) {
    switch (kind) {
        case ToolKind::Select:
            return "Select";
        case ToolKind::Polyline:
            return "Polyline";
        case ToolKind::Box:
            return "Box";
        case ToolKind::Sphere:
            return "Sphere";
        case ToolKind::Cylinder:
            return "Cylinder";
        case ToolKind::Cone:
            return "Cone";
        case ToolKind::Torus:
            return "Torus";
    }
    return "Unknown";
}

std::unique_ptr<Tool> makeTool(ToolKind kind) {
    switch (kind) {
        case ToolKind::Select:
            return std::make_unique<SelectTool>();
        case ToolKind::Polyline:
            return std::make_unique<PolylineTool>();
        case ToolKind::Box:
        case ToolKind::Sphere:
        case ToolKind::Cylinder:
        case ToolKind::Cone:
        case ToolKind::Torus:
            return std::make_unique<PrimitiveTool>(kind);
    }
    return std::make_unique<SelectTool>();
}

Vec3 paletteColor(EntityId id) {
    static constexpr std::array<Vec3, 8> kPalette{{
        {0.36f, 0.62f, 0.88f},
        {0.90f, 0.55f, 0.36f},
        {0.48f, 0.76f, 0.52f},
        {0.80f, 0.48f, 0.72f},
        {0.92f, 0.78f, 0.40f},
        {0.45f, 0.76f, 0.78f},
        {0.72f, 0.66f, 0.92f},
        {0.86f, 0.42f, 0.46f},
    }};
    return kPalette[static_cast<std::size_t>(id % kPalette.size())];
}

}  // namespace draft3d
