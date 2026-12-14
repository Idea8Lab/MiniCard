#pragma once

#include <optional>

#include "minicad/tools/Tool.hpp"

namespace minicad {

class PrimitiveTool final : public Tool {
public:
    explicit PrimitiveTool(ToolKind kind);

    ToolKind kind() const override { return kind_; }
    std::string hint() const override;

    void pointerDown(ToolContext& ctx, const PointerEvent& event) override;
    void pointerMove(ToolContext& ctx, const PointerEvent& event) override;
    void pointerUp(ToolContext& ctx, const PointerEvent& event) override;
    bool cancel(ToolContext& ctx) override;
    bool isBusy() const override { return step_ != Step::PlaceAnchor; }

    void buildOverlay(const ToolContext& ctx, Overlay& overlay) const override;

    std::optional<Entity> previewEntity() const;

    static constexpr float kMinSize = 1e-3f;
    static constexpr float kDragThresholdPixels = 6.0f;

private:
    enum class Step { PlaceAnchor, DefineBase, DefineHeight };

    bool needsHeight() const { return kind_ != ToolKind::Sphere; }
    bool baseIsValid() const;
    float baseRadius() const;
    float measureHeight(const ToolContext& ctx, Vec2 pixel) const;
    void finishBase(ToolContext& ctx, Vec2 pixel);
    void commit(ToolContext& ctx);

    ToolKind kind_;
    Step step_ = Step::PlaceAnchor;
    Vec3 anchor_;
    Vec3 base_;
    float height_ = 0.0f;
    std::optional<Vec3> hover_;
    Vec2 downPixel_;
    Vec2 heightPixel_;
};

}  // namespace minicad
