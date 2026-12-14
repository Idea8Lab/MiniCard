#include <memory>

#include "TestHelpers.hpp"
#include "draft3d/edit/CommandStack.hpp"

namespace draft3d {
namespace {

Entity reservedBox(Scene& scene, std::string name) {
    Entity e(std::move(name), BoxShape{});
    e.id = scene.reserveId();
    return e;
}

TEST(CommandStackTest, AddUndoRedo) {
    Scene scene;
    CommandStack history;
    Entity box = reservedBox(scene, "Box 1");
    const EntityId id = box.id;

    history.execute(std::make_unique<AddEntityCommand>(box), scene);
    EXPECT_EQ(scene.size(), 1u);
    EXPECT_EQ(history.undoLabel(), "Add Box 1");

    ASSERT_TRUE(history.undo(scene));
    EXPECT_TRUE(scene.empty());
    EXPECT_TRUE(history.canRedo());

    ASSERT_TRUE(history.redo(scene));
    ASSERT_NE(scene.find(id), nullptr);
    EXPECT_FALSE(history.redo(scene));
}

TEST(CommandStackTest, RemoveRestoresOriginalPosition) {
    Scene scene;
    CommandStack history;
    scene.add(Entity("A", BoxShape{}));
    const EntityId b = scene.add(Entity("B", BoxShape{}));
    scene.add(Entity("C", BoxShape{}));

    history.execute(std::make_unique<RemoveEntityCommand>(b), scene);
    EXPECT_EQ(scene.size(), 2u);
    EXPECT_EQ(history.undoLabel(), "Delete B");

    history.undo(scene);
    EXPECT_EQ(scene.indexOf(b), 1u);
}

TEST(CommandStackTest, ReplaceSwapsStates) {
    Scene scene;
    CommandStack history;
    const EntityId id = scene.add(Entity("A", BoxShape{}));

    Entity before = *scene.find(id);
    Entity after = before;
    after.transform.position = {3, 0, 0};
    after.setShape(SphereShape{});
    history.execute(std::make_unique<ReplaceEntityCommand>(before, after, "Edit A"), scene);
    EXPECT_TRUE(std::holds_alternative<SphereShape>(scene.find(id)->shape()));

    history.undo(scene);
    EXPECT_TRUE(scene.find(id)->sameState(before));
}

TEST(CommandStackTest, NewCommandClearsRedo) {
    Scene scene;
    CommandStack history;
    history.execute(std::make_unique<AddEntityCommand>(reservedBox(scene, "A")), scene);
    history.undo(scene);
    history.execute(std::make_unique<AddEntityCommand>(reservedBox(scene, "B")), scene);
    EXPECT_FALSE(history.canRedo());
    EXPECT_EQ(history.undoDepth(), 1u);
}

TEST(CommandStackTest, CompositeRevertsInReverseOrder) {
    Scene scene;
    CommandStack history;
    Entity a = reservedBox(scene, "A");
    std::vector<std::unique_ptr<Command>> children;
    children.push_back(std::make_unique<AddEntityCommand>(a));
    children.push_back(std::make_unique<RemoveEntityCommand>(a.id));

    history.execute(std::make_unique<CompositeCommand>("Add then delete", std::move(children)), scene);
    EXPECT_TRUE(scene.empty());
    history.undo(scene);
    EXPECT_TRUE(scene.empty());
}

TEST(CommandStackTest, DirtyTrackingFollowsSavePoint) {
    Scene scene;
    CommandStack history;
    EXPECT_FALSE(history.isDirty());

    history.execute(std::make_unique<AddEntityCommand>(reservedBox(scene, "A")), scene);
    EXPECT_TRUE(history.isDirty());
    history.markClean();
    EXPECT_FALSE(history.isDirty());

    history.undo(scene);
    EXPECT_TRUE(history.isDirty());
    history.redo(scene);
    EXPECT_FALSE(history.isDirty());

    history.undo(scene);
    history.execute(std::make_unique<AddEntityCommand>(reservedBox(scene, "B")), scene);
    EXPECT_TRUE(history.isDirty());
    history.undo(scene);
    EXPECT_TRUE(history.isDirty());
}

TEST(CommandTest, AddRequiresReservedId) {
    EXPECT_THROW(AddEntityCommand(Entity("A", BoxShape{})), std::invalid_argument);
}

}  // namespace
}  // namespace draft3d
