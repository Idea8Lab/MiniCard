#include <sstream>

#include "TestHelpers.hpp"
#include "minicad/io/SceneSerializer.hpp"

namespace minicad {
namespace {

Scene sampleScene() {
    Scene scene;

    Entity box("Box \"main\" 1", BoxShape{{2.5f, 1.0f / 3.0f, 0.75f}});
    box.transform.position = {1.1f, -2.2f, 0.0f};
    box.transform.rotationDegrees = {0.0f, 15.0f, 33.3f};
    box.transform.scale = {1.0f, 2.0f, 0.5f};
    box.color = {0.1f, 0.2f, 0.3f};
    scene.add(box);

    Entity sphere("Sphere", SphereShape{0.7f, 20, 10});
    sphere.visible = false;
    sphere.texture = "maps/2k earth \"day\".jpg";
    scene.add(sphere);

    scene.add(Entity("Cylinder", CylinderShape{0.5f, 2.0f, 24}));
    scene.add(Entity("Cone", ConeShape{1.0f, 1.5f, 16}));
    scene.add(Entity("Torus", TorusShape{2.0f, 0.3f, 40, 12}));
    scene.add(Entity("Outline", PolylineShape{{{0, 0, 0}, {1, 0, 0}, {1, 1, 0.5f}}, true}));
    scene.add(Entity("Imported",
                     MeshShape{{{0, 0, 0}, {1.25f, 0, 0}, {0, 1, 0}, {0, 0, 0.1f}}, {0, 2, 1, 0, 1, 3, 0, 3, 2, 1, 2, 3}}));
    return scene;
}

Scene roundTrip(const Scene& scene) {
    std::stringstream buffer;
    writeScene(buffer, scene);
    return readScene(buffer);
}

Scene parse(const std::string& text) {
    std::istringstream in(text);
    return readScene(in);
}

TEST(SerializerTest, RoundTripPreservesEveryField) {
    const Scene original = sampleScene();
    const Scene loaded = roundTrip(original);

    ASSERT_EQ(loaded.size(), original.size());
    for (std::size_t i = 0; i < original.size(); ++i) {
        Entity expected = original.entities()[i];
        expected.id = loaded.entities()[i].id;
        EXPECT_TRUE(loaded.entities()[i].sameState(expected)) << "entity " << i << " (" << expected.name << ")";
    }
}

TEST(SerializerTest, IgnoresCommentsAndBlankLines) {
    const Scene scene = parse("# saved by hand\n\nminicad 1\n\n# a box\nentity \"A\"\n  box 1 2 3\nend\n");
    ASSERT_EQ(scene.size(), 1u);
    EXPECT_EQ(std::get<BoxShape>(scene.entities()[0].shape()).size, (Vec3{1, 2, 3}));
}

TEST(SerializerTest, RejectsWrongHeader) {
    EXPECT_THROW(parse("minicad 2\n"), ParseError);
    EXPECT_THROW(parse("solid cube\n"), ParseError);
    EXPECT_THROW(parse(""), ParseError);
}

TEST(SerializerTest, ReportsLineNumbers) {
    try {
        parse("minicad 1\nentity \"A\"\n  box 1 1 1\n  colour 1 0 0\nend\n");
        FAIL() << "expected a ParseError";
    } catch (const ParseError& error) {
        EXPECT_EQ(error.line(), 4);
        EXPECT_NE(std::string(error.what()).find("colour"), std::string::npos);
    }
}

TEST(SerializerTest, RejectsInvalidShapes) {
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  sphere -1 16 8\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  sphere 1 2 8\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  polyline 0 1 0 0 0\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  box 1 1\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  box 1 1 1 1\nend\n"), ParseError);
}

TEST(SerializerTest, RejectsStructuralErrors) {
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  box 1 1 1\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nbox 1 1 1\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\n  box 1 1 1\n  sphere 1 8 8\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"A\"\nentity \"B\"\n"), ParseError);
}

TEST(SerializerTest, RejectsMalformedMeshes) {
    const std::string head = "minicad 1\nentity \"M\"\n  mesh 3 1\n  v 0 0 0\n  v 1 0 0\n  v 0 1 0\n";
    EXPECT_NO_THROW(parse(head + "  f 0 1 2\nend\n"));
    EXPECT_THROW(parse(head + "  f 0 1 3\nend\n"), ParseError);
    EXPECT_THROW(parse(head + "end\n"), ParseError);
    EXPECT_THROW(parse(head + "  f 0 1 2\n  f 0 1 2\nend\n"), ParseError);
    EXPECT_THROW(parse(head + "  v 1 1 1\n  f 0 1 2\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"M\"\n  box 1 1 1\n  v 0 0 0\nend\n"), ParseError);
    EXPECT_THROW(parse("minicad 1\nentity \"M\"\n  mesh 2 1\nend\n"), ParseError);
}

}  // namespace
}  // namespace minicad
