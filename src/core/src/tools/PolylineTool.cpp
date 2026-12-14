#include "minicad/tools/PolylineTool.hpp"

#include <cstdio>
#include <memory>
#include <utility>

namespace minicad {

namespace {

constexpr float kSamePointTolerance = 1e-5f;

}  // namespace

std::string PolylineTool::hint() const {
    if (points_.empty()) {
        return "Click to place the first point.";
    }
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer),
                  "%zu points, length %.3f. Click to add, Enter or right-click to finish, click the first point to close.",
                  points_.size(), static_cast<double>(polylineLength(points_, false)));
    return buffer;
}

bool PolylineTool::nearFirstPoint(const ToolContext& ctx, Vec2 pixel) const {
    if (points_.size() < 3) {
        return false;
    }
    const auto first = ctx.project(points_.front());
    return first && distance(*first, pixel) <= kClosePixels;
}

void PolylineTool::pointerDown(ToolContext& ctx, const PointerEvent& event) {
    if (nearFirstPoint(ctx, event.position)) {
        finish(ctx, true);
        return;
    }

    const auto point = ctx.workPlane.pointUnder(ctx.rayAt(event.position));
    if (!point) {
        return;
    }

    if (!points_.empty() && distance(*point, points_.back()) < kSamePointTolerance) {
        if (points_.size() >= 2) {
            finish(ctx, false);
        }
        return;
    }
    points_.push_back(*point);
}

void PolylineTool::pointerMove(ToolContext& ctx, const PointerEvent& event) {
    hover_ = ctx.workPlane.pointUnder(ctx.rayAt(event.position));
    hoverClosesLoop_ = nearFirstPoint(ctx, event.position);
}

void PolylineTool::confirm(ToolContext& ctx) {
    if (points_.size() >= 2) {
        finish(ctx, false);
    } else {
        cancel(ctx);
    }
}

bool PolylineTool::cancel(ToolContext&) {
    if (points_.empty()) {
        return false;
    }
    points_.clear();
    return true;
}

void PolylineTool::finish(ToolContext& ctx, bool closed) {
    const Vec3 origin = points_.front();
    PolylineShape shape;
    shape.closed = closed;
    shape.points.reserve(points_.size());
    for (const Vec3& p : points_) {
        shape.points.push_back(p - origin);
    }

    Entity entity(ctx.scene.uniqueName("Polyline"), std::move(shape));
    entity.id = ctx.scene.reserveId();
    entity.transform.position = origin;
    entity.color = colors::kPolyline;

    const EntityId id = entity.id;
    ctx.history.execute(std::make_unique<AddEntityCommand>(std::move(entity)), ctx.scene);
    ctx.selection.set(id);
    points_.clear();
    hoverClosesLoop_ = false;
}

void PolylineTool::buildOverlay(const ToolContext& ctx, Overlay& overlay) const {
    const float markerSize = ctx.pixelSize() * 6.0f;

    overlay.addPolyline(points_, false, colors::kGuide, true);
    for (const Vec3& p : points_) {
        overlay.addMarker(p, markerSize * 0.6f, colors::kGuide);
    }

    if (!points_.empty() && hover_) {
        const Vec3 end = hoverClosesLoop_ ? points_.front() : *hover_;
        overlay.addLine(points_.back(), end, colors::kHighlight, true);
    }

    if (hoverClosesLoop_) {
        overlay.addMarker(points_.front(), markerSize * 1.6f, colors::kHighlight);
    } else if (hover_) {
        overlay.addMarker(*hover_, markerSize, colors::kSnap);
    }
}

}  // namespace minicad
