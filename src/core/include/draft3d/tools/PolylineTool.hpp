#pragma once

#include <optional>
#include <vector>

#include "draft3d/tools/Tool.hpp"

namespace draft3d {

class PolylineTool final : public Tool {
public:
    ToolKind kind() const override { return ToolKind::Polyline; }
    std::string hint() const override;

    void pointerDown(ToolContext& ctx, const PointerEvent& event) override;
    void pointerMove(ToolContext& ctx, const PointerEvent& event) override;
    void pointerUp(ToolContext&, const PointerEvent&) override {}
    void confirm(ToolContext& ctx) override;
    bool cancel(ToolContext& ctx) override;
    bool isBusy() const override { return !points_.empty(); }

    void buildOverlay(const ToolContext& ctx, Overlay& overlay) const override;

    const std::vector<Vec3>& points() const { return points_; }

    static constexpr float kClosePixels = 10.0f;

private:
    bool nearFirstPoint(const ToolContext& ctx, Vec2 pixel) const;
    void finish(ToolContext& ctx, bool closed);

    std::vector<Vec3> points_;
    std::optional<Vec3> hover_;
    bool hoverClosesLoop_ = false;
};

}  // namespace draft3d
