#pragma once

#include <vector>

#include "draft3d/tools/Tool.hpp"

namespace draft3d {

class SelectTool final : public Tool {
public:
    ToolKind kind() const override { return ToolKind::Select; }
    std::string hint() const override;

    void pointerDown(ToolContext& ctx, const PointerEvent& event) override;
    void pointerMove(ToolContext& ctx, const PointerEvent& event) override;
    void pointerUp(ToolContext& ctx, const PointerEvent& event) override;
    bool cancel(ToolContext& ctx) override;
    bool isBusy() const override { return dragAxis_ >= 0; }

    void buildOverlay(const ToolContext& ctx, Overlay& overlay) const override;

    static constexpr float kHandleLengthPixels = 110.0f;
    static constexpr float kHandleHitPixels = 9.0f;
    static constexpr float kPickPixels = 6.0f;

private:
    int hitHandle(const ToolContext& ctx, Vec2 pixel) const;
    float axisParameter(const ToolContext& ctx, Vec2 pixel) const;
    Vec3 gizmoOrigin(const ToolContext& ctx) const;

    int hoverAxis_ = -1;
    int dragAxis_ = -1;
    Vec3 dragOrigin_;
    float dragStartParam_ = 0.0f;
    float dragOffset_ = 0.0f;
    std::vector<Entity> dragStart_;
};

}  // namespace draft3d
