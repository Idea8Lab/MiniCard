#include "TestHelpers.hpp"
#include "draft3d/scene/Scene.hpp"
#include "draft3d/scene/Selection.hpp"

namespace draft3d {
namespace {

Entity makeBox(std::string name, Vec3 position, Vec3 size = {1, 1, 1}) {
    Entity e(std::move(name), BoxShape{size});
    e.transform.position = position;
    return e;
}

TEST(SceneTest, AddAssignsIncreasingIds) {
    Scene scene;
    const EntityId a = scene.add(makeBox("A", {}));
    const EntityId b = scene.add(makeBox("B", {}));
    EXPECT_NE(a, kNoEntity);
    EXPECT_GT(b, a);
    EXPECT_EQ(scene.size(), 2u);
    EXPECT_EQ(scene.find(b)->name, "B");
}

TEST(SceneTest, InsertRejectsDuplicateIds) {
    Scene scene;
    Entity e = makeBox("A", {});
    e.id = 7;
    scene.insert(0, e);
    EXPECT_THROW(scene.insert(0, e), std::invalid_argument);
    EXPECT_GT(scene.reserveId(), 7u);
}

TEST(SceneTest, RemoveReturnsEntityAndKeepsOrder) {
    Scene scene;
    const EntityId a = scene.add(makeBox("A", {}));
    const EntityId b = scene.add(makeBox("B", {}));
    const EntityId c = scene.add(makeBox("C", {}));

    const auto removed = scene.remove(b);
    ASSERT_TRUE(removed.has_value());
    EXPECT_EQ(removed->name, "B");
    EXPECT_EQ(scene.indexOf(a), 0u);
    EXPECT_EQ(scene.indexOf(c), 1u);
    EXPECT_FALSE(scene.remove(b).has_value());
}

TEST(SceneTest, PickReturnsNearestEntity) {
    Scene scene;
    const EntityId near = scene.add(makeBox("Near", {0, 0, 0}));
    scene.add(makeBox("Far", {0, 5, 0}));

    const auto hit = scene.pick({{0, -10, 0.5f}, {0, 1, 0}}, 0.01f);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->id, near);
    EXPECT_NEAR(hit->point.y, -0.5f, 1e-4f);
}

TEST(SceneTest, PickRespectsRotationAndScale) {
    Scene scene;
    Entity slab = makeBox("Slab", {0, 0, 0}, {4, 0.2f, 1});
    slab.transform.rotationDegrees = {0, 0, 90};
    slab.transform.scale = {1, 1, 2};
    const EntityId id = scene.add(slab);

    EXPECT_FALSE(scene.pick({{1.5f, -10, 0.5f}, {0, 1, 0}}, 0.01f).has_value());
    const auto hit = scene.pick({{0, -10, 1.8f}, {0, 1, 0}}, 0.01f);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->id, id);
    EXPECT_NEAR(hit->point.y, -2.0f, 1e-3f);
}

TEST(SceneTest, PickSkipsHiddenEntities) {
    Scene scene;
    Entity e = makeBox("Hidden", {});
    e.visible = false;
    scene.add(e);
    EXPECT_FALSE(scene.pick({{0, -10, 0.5f}, {0, 1, 0}}, 0.01f).has_value());
}

TEST(SceneTest, PickPolylineWithinTolerance) {
    Scene scene;
    Entity line("Line", PolylineShape{{{0, 0, 0}, {4, 0, 0}}, false});
    line.transform.position = {0, 0, 1};
    const EntityId id = scene.add(line);

    const auto hit = scene.pick({{2, 0.05f, 10}, {0, 0, -1}}, 0.1f);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->id, id);
    EXPECT_NEAR(hit->t, 9.0f, 1e-3f);
    EXPECT_FALSE(scene.pick({{2, 0.5f, 10}, {0, 0, -1}}, 0.1f).has_value());
}

TEST(SceneTest, BoundsCoverWorldGeometry) {
    Scene scene;
    const EntityId a = scene.add(makeBox("A", {0, 0, 0}, {2, 2, 2}));
    scene.add(makeBox("B", {10, 0, 0}, {2, 2, 2}));

    const Aabb all = scene.bounds();
    EXPECT_VEC3_NEAR(all.min, (Vec3{-1, -1, 0}), 1e-5f);
    EXPECT_VEC3_NEAR(all.max, (Vec3{11, 1, 2}), 1e-5f);

    const EntityId only[] = {a};
    EXPECT_VEC3_NEAR(scene.bounds(only).max, (Vec3{1, 1, 2}), 1e-5f);
}

TEST(SceneTest, UniqueNameSkipsTakenNumbers) {
    Scene scene;
    scene.add(makeBox("Box 1", {}));
    scene.add(makeBox("Box 3", {}));
    EXPECT_EQ(scene.uniqueName("Box"), "Box 2");
    EXPECT_EQ(scene.uniqueName("Sphere"), "Sphere 1");
}

TEST(EntityTest, SetShapeRebuildsMeshAndBumpsRevision) {
    Entity e("E", BoxShape{{1, 1, 1}});
    const auto revision = e.revision();
    e.setShape(SphereShape{2.0f, 16, 8});
    EXPECT_NE(e.revision(), revision);
    EXPECT_NEAR(e.localBounds().max.z, 2.0f, 1e-5f);
}

TEST(SelectionTest, ToggleAndPrune) {
    Scene scene;
    const EntityId a = scene.add(makeBox("A", {}));
    Selection selection;
    selection.toggle(a);
    selection.toggle(99);
    EXPECT_EQ(selection.size(), 2u);
    selection.prune(scene);
    EXPECT_EQ(selection.single(), a);
    selection.toggle(a);
    EXPECT_TRUE(selection.empty());
}

}  // namespace
}  // namespace draft3d
