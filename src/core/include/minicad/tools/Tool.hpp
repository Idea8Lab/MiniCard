#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "minicad/edit/CommandStack.hpp"
#include "minicad/edit/WorkPlane.hpp"
#include "minicad/scene/Scene.hpp"
#include "minicad/scene/Selection.hpp"
#include "minicad/view/OrbitCamera.hpp"

namespace minicad {

struct LineVertex {
    Vec3 position;
    Vec4 color;
};

namespace colors {
inline constexpr Vec4 kAxisX{0.93f, 0.33f, 0.36f, 1.0f};
inline constexpr Vec4 kAxisY{0.47f, 0.80f, 0.33f, 1.0f};
inline constexpr Vec4 kAxisZ{0.35f, 0.56f, 0.96f, 1.0f};
inline constexpr Vec4 kHighlight{1.0f, 0.82f, 0.25f, 1.0f};
inline constexpr Vec4 kGuide{0.55f, 0.78f, 1.0f, 0.95f};
inline constexpr Vec4 kSnap{1.0f, 1.0f, 1.0f, 0.95f};
inline constexpr Vec3 kSelection{1.0f, 0.62f, 0.18f};
inline constexpr Vec3 kPolyline{0.95f, 0.85f, 0.55f};
}  // namespace colors

struct Overlay {
    std::vector<LineVertex> lines;
    std::vector<LineVertex> topLines;
    std::optional<Entity> preview;

    void clear();
    void addLine(Vec3 a, Vec3 b, Vec4 color, bool onTop = false);
    void addPolyline(const std::vector<Vec3>& points, bool closed, Vec4 color, bool onTop = false);
    void addCircle(Vec3 center, float radius, Vec4 color, int segments = 64);
    void addMarker(Vec3 point, float size, Vec4 color);
    void addBox(const Aabb& box, Vec4 color, bool onTop = false);
};

struct PointerEvent {
    Vec2 position;
    bool shift = false;
    bool ctrl = false;
};

struct ToolContext {
    Scene& scene;
    CommandStack& history;
    Selection& selection;
    const OrbitCamera& camera;
    const WorkPlane& workPlane;
    Vec2 viewportSize;

    Ray rayAt(Vec2 pixel) const { return camera.rayThrough(pixel, viewportSize); }
    float pixelSize() const { return camera.worldUnitsPerPixel(viewportSize.y); }
    std::optional<Vec2> project(Vec3 world) const { return camera.project(world, viewportSize); }
};

enum class ToolKind { Select, Polyline, Box, Sphere, Cylinder, Cone, Torus };

std::string_view toolName(ToolKind kind);

class Tool {
public:
    virtual ~Tool() = default;

    virtual ToolKind kind() const = 0;
    virtual std::string hint() const = 0;

    virtual void pointerDown(ToolContext& ctx, const PointerEvent& event) = 0;
    virtual void pointerMove(ToolContext& ctx, const PointerEvent& event) = 0;
    virtual void pointerUp(ToolContext& ctx, const PointerEvent& event) = 0;

    virtual void confirm(ToolContext&) {}
    virtual bool cancel(ToolContext&) { return false; }
    virtual bool isBusy() const { return false; }

    virtual void buildOverlay(const ToolContext& ctx, Overlay& overlay) const = 0;
};

std::unique_ptr<Tool> makeTool(ToolKind kind);

Vec3 paletteColor(EntityId id);

}  // namespace minicad
