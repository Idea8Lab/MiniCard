#include "draft3d/tools/SelectTool.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <utility>

#include "draft3d/math/Intersect.hpp"

namespace draft3d {

namespace {

constexpr std::array<Vec3, 3> kAxes{{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}};
constexpr std::array<Vec4, 3> kAxisColors{colors::kAxisX, colors::kAxisY, colors::kAxisZ};
constexpr std::array<const char*, 3> kAxisNames{"X", "Y", "Z"};
constexpr float kMinHandleScreenLength = 12.0f;

std::size_t axisIndex(int axis) { return static_cast<std::size_t>(axis); }

void addArrowHead(Overlay& overlay, Vec3 tip, Vec3 axis, float headLength, Vec4 color) {
    const Vec3 helper = std::abs(axis.z) < 0.9f ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize(cross(axis, helper));
    const Vec3 v = cross(axis, u);
    const Vec3 base = tip - axis * headLength;
    const float radius = headLength * 0.32f;

    constexpr int kSteps = 10;
    Vec3 previous = base + u * radius;
    for (int i = 1; i <= kSteps; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(kSteps);
        const Vec3 rim = base + (u * std::cos(angle) + v * std::sin(angle)) * radius;
        overlay.addLine(previous, rim, color, true);
        overlay.addLine(rim, tip, color, true);
        previous = rim;
    }
}

}  // namespace

std::string SelectTool::hint() const {
    if (dragAxis_ >= 0) {
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "Moving along %s: %.3f   (Esc to cancel)", kAxisNames[axisIndex(dragAxis_)],
                      static_cast<double>(dragOffset_));
        return buffer;
    }
    return "Click to select, Shift+click to add or remove. Drag an arrow to move the selection.";
}

Vec3 SelectTool::gizmoOrigin(const ToolContext& ctx) const {
    if (dragAxis_ >= 0) {
        return dragOrigin_ + kAxes[axisIndex(dragAxis_)] * dragOffset_;
    }
    const Aabb bounds = ctx.scene.bounds(ctx.selection.ids());
    return bounds.isEmpty() ? Vec3{} : bounds.center();
}

int SelectTool::hitHandle(const ToolContext& ctx, Vec2 pixel) const {
    if (ctx.selection.empty()) {
        return -1;
    }

    const Vec3 origin = gizmoOrigin(ctx);
    const float handleLength = ctx.pixelSize() * kHandleLengthPixels;
    const auto base = ctx.project(origin);
    if (!base) {
        return -1;
    }

    int best = -1;
    float bestDistance = kHandleHitPixels;
    for (int axis = 0; axis < 3; ++axis) {
        const auto tip = ctx.project(origin + kAxes[axisIndex(axis)] * handleLength);
        if (!tip || distance(*base, *tip) < kMinHandleScreenLength) {
            continue;
        }
        const float d = distancePointSegment(pixel, *base, *tip);
        if (d < bestDistance) {
            bestDistance = d;
            best = axis;
        }
    }
    return best;
}

float SelectTool::axisParameter(const ToolContext& ctx, Vec2 pixel) const {
    return closestRayLine(ctx.rayAt(pixel), dragOrigin_, kAxes[axisIndex(dragAxis_)]).lineS;
}

void SelectTool::pointerDown(ToolContext& ctx, const PointerEvent& event) {
    const int axis = hitHandle(ctx, event.position);
    if (axis >= 0) {
        dragOrigin_ = gizmoOrigin(ctx);
        dragAxis_ = axis;
        dragOffset_ = 0.0f;
        dragStartParam_ = axisParameter(ctx, event.position);
        dragStart_.clear();
        for (const EntityId id : ctx.selection.ids()) {
            if (const Entity* entity = ctx.scene.find(id)) {
                dragStart_.push_back(*entity);
            }
        }
        return;
    }

    const bool additive = event.shift || event.ctrl;
    const auto hit = ctx.scene.pick(ctx.rayAt(event.position), ctx.pixelSize() * kPickPixels);
    if (hit) {
        if (additive) {
            ctx.selection.toggle(hit->id);
        } else {
            ctx.selection.set(hit->id);
        }
    } else if (!additive) {
        ctx.selection.clear();
    }
}

void SelectTool::pointerMove(ToolContext& ctx, const PointerEvent& event) {
    if (dragAxis_ < 0) {
        hoverAxis_ = hitHandle(ctx, event.position);
        return;
    }

    dragOffset_ = ctx.workPlane.snap(axisParameter(ctx, event.position) - dragStartParam_);
    const Vec3 delta = kAxes[axisIndex(dragAxis_)] * dragOffset_;
    for (const Entity& start : dragStart_) {
        if (Entity* entity = ctx.scene.find(start.id)) {
            entity->transform.position = start.transform.position + delta;
        }
    }
}

void SelectTool::pointerUp(ToolContext& ctx, const PointerEvent&) {
    if (dragAxis_ < 0) {
        return;
    }

    std::vector<std::unique_ptr<Command>> changes;
    for (const Entity& start : dragStart_) {
        const Entity* entity = ctx.scene.find(start.id);
        if (entity != nullptr && !entity->sameState(start)) {
            changes.push_back(std::make_unique<ReplaceEntityCommand>(start, *entity, "Move " + entity->name));
        }
    }
    if (!changes.empty()) {
        const std::string label =
            changes.size() == 1 ? changes.front()->label() : "Move " + std::to_string(changes.size()) + " objects";
        ctx.history.record(std::make_unique<CompositeCommand>(label, std::move(changes)));
    }

    dragAxis_ = -1;
    dragOffset_ = 0.0f;
    dragStart_.clear();
}

bool SelectTool::cancel(ToolContext& ctx) {
    if (dragAxis_ < 0) {
        return false;
    }
    for (const Entity& start : dragStart_) {
        if (Entity* entity = ctx.scene.find(start.id)) {
            *entity = start;
        }
    }
    dragAxis_ = -1;
    dragOffset_ = 0.0f;
    dragStart_.clear();
    return true;
}

void SelectTool::buildOverlay(const ToolContext& ctx, Overlay& overlay) const {
    if (ctx.selection.empty()) {
        return;
    }

    for (const EntityId id : ctx.selection.ids()) {
        if (const Entity* entity = ctx.scene.find(id)) {
            overlay.addBox(entity->worldBounds(), Vec4{colors::kSelection, 0.45f});
        }
    }

    const Vec3 origin = gizmoOrigin(ctx);
    const float handleLength = ctx.pixelSize() * kHandleLengthPixels;

    if (dragAxis_ >= 0) {
        const Vec3 axis = kAxes[axisIndex(dragAxis_)];
        const Vec4 guide = kAxisColors[axisIndex(dragAxis_)];
        overlay.addLine(dragOrigin_ - axis * handleLength * 40.0f, dragOrigin_ + axis * handleLength * 40.0f,
                        Vec4{guide.xyz(), 0.35f});
    }

    for (int axis = 0; axis < 3; ++axis) {
        const bool active = axis == dragAxis_ || (dragAxis_ < 0 && axis == hoverAxis_);
        Vec4 color = active ? colors::kHighlight : kAxisColors[axisIndex(axis)];
        if (dragAxis_ >= 0 && axis != dragAxis_) {
            color.w = 0.25f;
        }
        const Vec3 direction = kAxes[axisIndex(axis)];
        const Vec3 tip = origin + direction * handleLength;
        overlay.addLine(origin, tip, color, true);
        addArrowHead(overlay, tip, direction, handleLength * 0.18f, color);
    }
}

}  // namespace draft3d
