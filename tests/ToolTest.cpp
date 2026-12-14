#include "TestHelpers.hpp"
#include "minicad/tools/PolylineTool.hpp"
#include "minicad/tools/PrimitiveTool.hpp"
#include "minicad/tools/SelectTool.hpp"

namespace minicad {
namespace {

constexpr Vec2 kViewport{1280.0f, 720.0f};

class ToolTest : public ::testing::Test {
protected:
    ToolTest() { camera.setView(StandardView::Iso); }

    Vec2 pixelOf(Vec3 world) const {
        const auto pixel = camera.project(world, kViewport);
        EXPECT_TRUE(pixel.has_value());
        return pixel.value_or(Vec2{});
    }

    void moveTo(Tool& tool, Vec3 world, bool shift = false) { tool.pointerMove(ctx, {pixelOf(world), shift}); }

    void click(Tool& tool, Vec3 world, bool shift = false) {
        const PointerEvent event{pixelOf(world), shift};
        tool.pointerMove(ctx, event);
        tool.pointerDown(ctx, event);
        tool.pointerUp(ctx, event);
    }

    const Entity& onlyEntity() const {
        EXPECT_EQ(scene.size(), 1u);
        return scene.entities().front();
    }

    Scene scene;
    CommandStack history;
    Selection selection;
    OrbitCamera camera;
    WorkPlane workPlane;
    ToolContext ctx{scene, history, selection, camera, workPlane, kViewport};
};

TEST_F(ToolTest, BoxFromThreeClicks) {
    PrimitiveTool tool(ToolKind::Box);
    click(tool, {0, 0, 0});
    click(tool, {2, 1, 0});
    EXPECT_TRUE(tool.isBusy());
    click(tool, {2, 1, 1.5f});

    const Entity& box = onlyEntity();
    ASSERT_TRUE(std::holds_alternative<BoxShape>(box.shape()));
    EXPECT_VEC3_NEAR(std::get<BoxShape>(box.shape()).size, (Vec3{2, 1, 1.5f}), 1e-4f);
    EXPECT_VEC3_NEAR(box.transform.position, (Vec3{1, 0.5f, 0}), 1e-4f);
    EXPECT_EQ(box.name, "Box 1");
    EXPECT_EQ(selection.single(), box.id);
    EXPECT_FALSE(tool.isBusy());
}

TEST_F(ToolTest, BoxBaseFromDragGesture) {
    PrimitiveTool tool(ToolKind::Box);
    const Vec2 start = pixelOf({-1, -1, 0});
    const Vec2 end = pixelOf({1, 2, 0});
    tool.pointerDown(ctx, {start});
    tool.pointerMove(ctx, {end});
    tool.pointerUp(ctx, {end});
    click(tool, {1, 2, 1});

    const auto& size = std::get<BoxShape>(onlyEntity().shape()).size;
    EXPECT_VEC3_NEAR(size, (Vec3{2, 3, 1}), 1e-4f);
}

TEST_F(ToolTest, ZeroAreaBaseIsIgnored) {
    PrimitiveTool tool(ToolKind::Box);
    click(tool, {1, 1, 0});
    click(tool, {1, 1, 0});
    EXPECT_TRUE(tool.isBusy());
    EXPECT_TRUE(scene.empty());
}

TEST_F(ToolTest, SphereSitsOnWorkPlane) {
    PrimitiveTool tool(ToolKind::Sphere);
    click(tool, {1, 1, 0});
    click(tool, {2.5f, 1, 0});

    const Entity& sphere = onlyEntity();
    EXPECT_NEAR(std::get<SphereShape>(sphere.shape()).radius, 1.5f, 1e-4f);
    EXPECT_VEC3_NEAR(sphere.transform.position, (Vec3{1, 1, 1.5f}), 1e-4f);
}

TEST_F(ToolTest, ConeWithNegativeHeightIsFlipped) {
    PrimitiveTool tool(ToolKind::Cone);
    click(tool, {0, 0, 0});
    click(tool, {1, 0, 0});
    click(tool, {1, 0, -2});

    const Entity& cone = onlyEntity();
    EXPECT_NEAR(std::get<ConeShape>(cone.shape()).height, 2.0f, 1e-4f);
    EXPECT_FLOAT_EQ(cone.transform.rotationDegrees.x, 180.0f);
    EXPECT_NEAR(cone.worldBounds().min.z, -2.0f, 1e-4f);
}

TEST_F(ToolTest, CancelResetsWithoutCreating) {
    PrimitiveTool tool(ToolKind::Cylinder);
    click(tool, {0, 0, 0});
    EXPECT_TRUE(tool.cancel(ctx));
    EXPECT_FALSE(tool.cancel(ctx));
    EXPECT_TRUE(scene.empty());
}

TEST_F(ToolTest, CreatedEntityIsUndoable) {
    PrimitiveTool tool(ToolKind::Sphere);
    click(tool, {0, 0, 0});
    click(tool, {1, 0, 0});
    ASSERT_EQ(scene.size(), 1u);
    history.undo(scene);
    EXPECT_TRUE(scene.empty());
}

TEST_F(ToolTest, PolylineFinishesOnConfirm) {
    PolylineTool tool;
    click(tool, {0, 0, 0});
    click(tool, {2, 0, 0});
    click(tool, {2, 2, 0});
    tool.confirm(ctx);

    const Entity& line = onlyEntity();
    const auto& shape = std::get<PolylineShape>(line.shape());
    EXPECT_FALSE(shape.closed);
    ASSERT_EQ(shape.points.size(), 3u);
    EXPECT_VEC3_NEAR(line.worldPolylinePoints()[2], (Vec3{2, 2, 0}), 1e-4f);
}

TEST_F(ToolTest, PolylineClosesOnFirstPoint) {
    PolylineTool tool;
    click(tool, {0, 0, 0});
    click(tool, {2, 0, 0});
    click(tool, {2, 2, 0});
    click(tool, {0, 0, 0});

    const auto& shape = std::get<PolylineShape>(onlyEntity().shape());
    EXPECT_TRUE(shape.closed);
    EXPECT_EQ(shape.points.size(), 3u);
}

TEST_F(ToolTest, PolylineFinishesOnRepeatedPoint) {
    PolylineTool tool;
    click(tool, {0, 0, 0});
    click(tool, {3, 0, 0});
    click(tool, {3, 0, 0});
    EXPECT_EQ(std::get<PolylineShape>(onlyEntity().shape()).points.size(), 2u);
}

TEST_F(ToolTest, SingleClickPolylineIsDiscardedOnConfirm) {
    PolylineTool tool;
    click(tool, {0, 0, 0});
    tool.confirm(ctx);
    EXPECT_TRUE(scene.empty());
    EXPECT_FALSE(tool.isBusy());
}

TEST_F(ToolTest, SelectClickAndShiftToggle) {
    const EntityId a = scene.add(Entity("A", BoxShape{{1, 1, 1}}));
    Entity bEntity("B", BoxShape{{1, 1, 1}});
    bEntity.transform.position = {4, 0, 0};
    const EntityId b = scene.add(bEntity);

    SelectTool tool;
    click(tool, {0, 0, 0.5f});
    EXPECT_EQ(selection.single(), a);

    click(tool, {4, 0, 0.5f}, true);
    EXPECT_EQ(selection.size(), 2u);

    click(tool, {0, 0, 0.5f}, true);
    EXPECT_EQ(selection.single(), b);

    click(tool, {-20, -20, 0});
    EXPECT_TRUE(selection.empty());
}

TEST_F(ToolTest, GizmoDragMovesSelectionAndIsUndoable) {
    const EntityId id = scene.add(Entity("A", BoxShape{{1, 1, 1}}));
    selection.set(id);

    SelectTool tool;
    const Vec3 origin = scene.bounds().center();
    const float handle = ctx.pixelSize() * SelectTool::kHandleLengthPixels;
    const Vec3 grab = origin + Vec3{handle * 0.6f, 0, 0};

    tool.pointerDown(ctx, {pixelOf(grab)});
    ASSERT_TRUE(tool.isBusy());
    moveTo(tool, grab + Vec3{2, 0, 0});
    tool.pointerUp(ctx, {pixelOf(grab + Vec3{2, 0, 0})});

    EXPECT_VEC3_NEAR(scene.find(id)->transform.position, (Vec3{2, 0, 0}), 1e-4f);
    EXPECT_EQ(history.undoLabel(), "Move A");

    history.undo(scene);
    EXPECT_VEC3_NEAR(scene.find(id)->transform.position, (Vec3{0, 0, 0}), 1e-6f);
}

TEST_F(ToolTest, GizmoDragCancelRestoresPosition) {
    const EntityId id = scene.add(Entity("A", BoxShape{{1, 1, 1}}));
    selection.set(id);

    SelectTool tool;
    const Vec3 origin = scene.bounds().center();
    const float handle = ctx.pixelSize() * SelectTool::kHandleLengthPixels;
    const Vec3 grab = origin + Vec3{0, handle * 0.6f, 0};

    tool.pointerDown(ctx, {pixelOf(grab)});
    moveTo(tool, grab + Vec3{0, 3, 0});
    EXPECT_NEAR(scene.find(id)->transform.position.y, 3.0f, 1e-4f);
    EXPECT_TRUE(tool.cancel(ctx));
    EXPECT_VEC3_NEAR(scene.find(id)->transform.position, (Vec3{0, 0, 0}), 1e-6f);
    EXPECT_FALSE(history.canUndo());
}

TEST_F(ToolTest, OverlayShowsPreviewWhileDrawing) {
    PrimitiveTool tool(ToolKind::Cylinder);
    click(tool, {0, 0, 0});
    click(tool, {1, 0, 0});
    moveTo(tool, {1, 0, 2});

    Overlay overlay;
    tool.buildOverlay(ctx, overlay);
    ASSERT_TRUE(overlay.preview.has_value());
    EXPECT_NEAR(std::get<CylinderShape>(overlay.preview->shape()).height, 2.0f, 1e-4f);
    EXPECT_FALSE(overlay.lines.empty());
}

}  // namespace
}  // namespace minicad
