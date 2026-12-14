#include "minicad/tools/PrimitiveTool.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <utility>

#include "minicad/math/Intersect.hpp"

namespace minicad {

namespace {

constexpr float kTopDownThreshold = 0.985f;

std::string format(const char* pattern, float a, float b = 0.0f) {
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), pattern, static_cast<double>(a), static_cast<double>(b));
    return buffer;
}

}  // namespace

PrimitiveTool::PrimitiveTool(ToolKind kind) : kind_(kind) {
    if (kind == ToolKind::Select || kind == ToolKind::Polyline) {
        throw std::invalid_argument("PrimitiveTool only creates solid primitives");
    }
}

std::string PrimitiveTool::hint() const {
    const bool isBox = kind_ == ToolKind::Box;
    switch (step_) {
        case Step::PlaceAnchor:
            return isBox ? "Click to place the first corner of the base."
                         : "Click to place the center of the " + std::string(toolName(kind_)) + ".";
        case Step::DefineBase:
            if (isBox) {
                return format("Click the opposite corner   (%.3f x %.3f)", std::abs(base_.x - anchor_.x),
                              std::abs(base_.y - anchor_.y));
            }
            return format(kind_ == ToolKind::Torus ? "Click to set the ring radius   (R = %.3f)"
                                                   : "Click to set the radius   (r = %.3f)",
                          baseRadius());
        case Step::DefineHeight:
            if (kind_ == ToolKind::Torus) {
                return format("Move up or down, click to set the tube radius   (r = %.3f)",
                              std::clamp(std::abs(height_), kMinSize, baseRadius()));
            }
            return format("Move up or down, click to set the height   (h = %.3f)", height_);
    }
    return {};
}

float PrimitiveTool::baseRadius() const {
    return length(Vec3{base_.x - anchor_.x, base_.y - anchor_.y, 0.0f});
}

bool PrimitiveTool::baseIsValid() const {
    if (kind_ == ToolKind::Box) {
        return std::abs(base_.x - anchor_.x) > kMinSize && std::abs(base_.y - anchor_.y) > kMinSize;
    }
    return baseRadius() > kMinSize;
}

float PrimitiveTool::measureHeight(const ToolContext& ctx, Vec2 pixel) const {
    const Ray ray = ctx.rayAt(pixel);
    if (std::abs(ray.direction.z) > kTopDownThreshold) {
        return ctx.workPlane.snap((heightPixel_.y - pixel.y) * ctx.pixelSize());
    }
    return ctx.workPlane.snap(closestRayLine(ray, base_, {0.0f, 0.0f, 1.0f}).lineS);
}

std::optional<Entity> PrimitiveTool::previewEntity() const {
    if (step_ == Step::PlaceAnchor) {
        return std::nullopt;
    }

    const float radius = baseRadius();
    const bool hasHeight = step_ == Step::DefineHeight && std::abs(height_) > kMinSize;
    Shape shape;
    Transform transform;
    transform.position = anchor_;

    switch (kind_) {
        case ToolKind::Box: {
            if (!hasHeight || !baseIsValid()) {
                return std::nullopt;
            }
            shape = BoxShape{{std::abs(base_.x - anchor_.x), std::abs(base_.y - anchor_.y), std::abs(height_)}};
            transform.position = {(anchor_.x + base_.x) * 0.5f, (anchor_.y + base_.y) * 0.5f,
                                  anchor_.z + std::min(0.0f, height_)};
            break;
        }
        case ToolKind::Sphere:
            if (radius <= kMinSize) {
                return std::nullopt;
            }
            shape = SphereShape{radius};
            transform.position.z += radius;
            break;
        case ToolKind::Cylinder:
            if (!hasHeight || radius <= kMinSize) {
                return std::nullopt;
            }
            shape = CylinderShape{radius, std::abs(height_)};
            transform.position.z += std::min(0.0f, height_);
            break;
        case ToolKind::Cone:
            if (!hasHeight || radius <= kMinSize) {
                return std::nullopt;
            }
            shape = ConeShape{radius, std::abs(height_)};
            if (height_ < 0.0f) {
                transform.rotationDegrees.x = 180.0f;
            }
            break;
        case ToolKind::Torus: {
            if (!hasHeight || radius <= kMinSize) {
                return std::nullopt;
            }
            const float tube = std::clamp(std::abs(height_), kMinSize, radius);
            shape = TorusShape{radius, tube};
            transform.position.z += tube;
            break;
        }
        case ToolKind::Select:
        case ToolKind::Polyline:
            return std::nullopt;
    }

    Entity entity(std::string(toolName(kind_)), std::move(shape));
    entity.transform = transform;
    return entity;
}

void PrimitiveTool::pointerDown(ToolContext& ctx, const PointerEvent& event) {
    const auto point = ctx.workPlane.pointUnder(ctx.rayAt(event.position));
    downPixel_ = event.position;

    switch (step_) {
        case Step::PlaceAnchor:
            if (point) {
                anchor_ = *point;
                base_ = *point;
                height_ = 0.0f;
                step_ = Step::DefineBase;
            }
            break;
        case Step::DefineBase:
            if (point) {
                base_ = *point;
            }
            if (baseIsValid()) {
                finishBase(ctx, event.position);
            }
            break;
        case Step::DefineHeight:
            height_ = measureHeight(ctx, event.position);
            commit(ctx);
            break;
    }
}

void PrimitiveTool::pointerMove(ToolContext& ctx, const PointerEvent& event) {
    hover_ = ctx.workPlane.pointUnder(ctx.rayAt(event.position));
    if (step_ == Step::DefineBase && hover_) {
        base_ = *hover_;
    } else if (step_ == Step::DefineHeight) {
        height_ = measureHeight(ctx, event.position);
    }
}

void PrimitiveTool::pointerUp(ToolContext& ctx, const PointerEvent& event) {
    const bool dragged = distance(event.position, downPixel_) > kDragThresholdPixels;
    if (step_ == Step::DefineBase && dragged && baseIsValid()) {
        finishBase(ctx, event.position);
    }
}

void PrimitiveTool::finishBase(ToolContext& ctx, Vec2 pixel) {
    if (!needsHeight()) {
        commit(ctx);
        return;
    }
    step_ = Step::DefineHeight;
    heightPixel_ = pixel;
    height_ = 0.0f;
}

void PrimitiveTool::commit(ToolContext& ctx) {
    std::optional<Entity> entity = previewEntity();
    if (!entity) {
        return;
    }
    entity->id = ctx.scene.reserveId();
    entity->name = ctx.scene.uniqueName(shapeKindName(entity->shape()));
    entity->color = paletteColor(entity->id);

    const EntityId id = entity->id;
    ctx.history.execute(std::make_unique<AddEntityCommand>(std::move(*entity)), ctx.scene);
    ctx.selection.set(id);

    step_ = Step::PlaceAnchor;
    height_ = 0.0f;
}

bool PrimitiveTool::cancel(ToolContext&) {
    if (step_ == Step::PlaceAnchor) {
        return false;
    }
    step_ = Step::PlaceAnchor;
    height_ = 0.0f;
    return true;
}

void PrimitiveTool::buildOverlay(const ToolContext& ctx, Overlay& overlay) const {
    const float markerSize = ctx.pixelSize() * 7.0f;

    if (step_ == Step::PlaceAnchor) {
        if (hover_) {
            overlay.addMarker(*hover_, markerSize, colors::kSnap);
        }
        return;
    }

    if (kind_ == ToolKind::Box) {
        const float z = anchor_.z;
        overlay.addPolyline({anchor_, {base_.x, anchor_.y, z}, {base_.x, base_.y, z}, {anchor_.x, base_.y, z}}, true,
                            colors::kGuide);
    } else {
        overlay.addCircle(anchor_, baseRadius(), colors::kGuide);
        overlay.addLine(anchor_, base_, colors::kGuide);
    }
    overlay.addMarker(anchor_, markerSize, colors::kSnap);
    overlay.addMarker(base_, markerSize, colors::kSnap);

    if (step_ == Step::DefineHeight) {
        overlay.addLine(base_, base_ + Vec3{0.0f, 0.0f, height_}, colors::kHighlight, true);
    }

    overlay.preview = previewEntity();
}

}  // namespace minicad
