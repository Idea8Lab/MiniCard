#include <array>
#include <cmath>
#include <numbers>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "TestHelpers.hpp"
#include "minicad/io/AciColors.hpp"
#include "minicad/io/Dxf.hpp"

namespace minicad {
namespace {

using Groups = std::vector<std::pair<int, std::string>>;

std::string dxfText(const Groups& groups, const char* newline = "\n") {
    std::string text;
    for (const auto& [code, value] : groups) {
        text += std::to_string(code) + newline + value + newline;
    }
    return text;
}

Groups document(const Groups& entities, const Groups& tables = {}) {
    Groups groups;
    if (!tables.empty()) {
        groups.insert(groups.end(), {{0, "SECTION"}, {2, "TABLES"}, {0, "TABLE"}, {2, "LAYER"}});
        groups.insert(groups.end(), tables.begin(), tables.end());
        groups.insert(groups.end(), {{0, "ENDTAB"}, {0, "ENDSEC"}});
    }
    groups.insert(groups.end(), {{0, "SECTION"}, {2, "ENTITIES"}});
    groups.insert(groups.end(), entities.begin(), entities.end());
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "EOF"}});
    return groups;
}

DxfImportResult parse(const std::string& text) {
    std::istringstream in(text);
    return readDxf(in);
}

DxfImportResult parse(const Groups& entities, const Groups& tables = {}) {
    return parse(dxfText(document(entities, tables)));
}

int errorLine(const std::string& text) {
    try {
        parse(text);
    } catch (const DxfError& error) {
        return error.line();
    }
    return -1;
}

std::vector<Vec3> worldPoints(const Entity& entity) {
    EXPECT_TRUE(std::holds_alternative<PolylineShape>(entity.shape()));
    return entity.worldPolylinePoints();
}

TEST(AciColorsTest, MatchesTheStandardPalette) {
    EXPECT_VEC3_NEAR(aciToRgb(1), (Vec3{1, 0, 0}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(3), (Vec3{0, 1, 0}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(5), (Vec3{0, 0, 1}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(7), (Vec3{1, 1, 1}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(10), (Vec3{1, 0, 0}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(11), (Vec3{1, 0.5f, 0.5f}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(12), (Vec3{0.647f, 0, 0}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(30), (Vec3{1, 0.5f, 0}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(250), (Vec3{51.0f / 255.0f, 51.0f / 255.0f, 51.0f / 255.0f}), 1e-6f);
    EXPECT_VEC3_NEAR(aciToRgb(-3), aciToRgb(3), 0.0f);
}

TEST(AciColorsTest, NearestAciReproducesEveryPaletteColor) {
    for (int index = 1; index <= 255; ++index) {
        EXPECT_VEC3_NEAR(aciToRgb(nearestAci(aciToRgb(index))), aciToRgb(index), 0.0f) << "ACI " << index;
    }
    EXPECT_EQ(nearestAci({0.98f, 0.02f, 0.01f}), 1);
}

TEST(DxfImportTest, LineTakesLayerNameAndColor) {
    const auto result = parse(
        {{0, "LINE"}, {8, "Walls"}, {62, "3"}, {10, "1"}, {20, "2"}, {30, "3"}, {11, "4"}, {21, "6"}, {31, "3"}});

    ASSERT_EQ(result.entities.size(), 1u);
    const Entity& line = result.entities[0];
    EXPECT_EQ(line.name, "Walls");
    EXPECT_VEC3_NEAR(line.color, aciToRgb(3), 0.0f);
    const auto points = worldPoints(line);
    ASSERT_EQ(points.size(), 2u);
    EXPECT_VEC3_NEAR(points[0], (Vec3{1, 2, 3}), 1e-6f);
    EXPECT_VEC3_NEAR(points[1], (Vec3{4, 6, 3}), 1e-6f);
    EXPECT_VEC3_NEAR(line.transform.position, (Vec3{2.5f, 4, 3}), 1e-6f);
    EXPECT_EQ(result.report.convertedEntities, 1u);
}

TEST(DxfImportTest, LwPolylineBulgeBecomesArcAtElevation) {
    const auto result = parse({{0, "LWPOLYLINE"},
                               {90, "2"},
                               {70, "0"},
                               {38, "5"},
                               {10, "0"},
                               {20, "0"},
                               {42, "1"},
                               {10, "2"},
                               {20, "0"}});

    ASSERT_EQ(result.entities.size(), 1u);
    const auto points = worldPoints(result.entities[0]);
    ASSERT_EQ(points.size(), 33u);
    EXPECT_VEC3_NEAR(points.front(), (Vec3{0, 0, 5}), 1e-5f);
    EXPECT_VEC3_NEAR(points.back(), (Vec3{2, 0, 5}), 1e-5f);
    EXPECT_VEC3_NEAR(points[16], (Vec3{1, -1, 5}), 1e-5f);
    for (const Vec3& p : points) {
        EXPECT_NEAR(distance(p, Vec3{1, 0, 5}), 1.0f, 1e-5f);
    }
}

TEST(DxfImportTest, CircleWithNegativeExtrusionMirrorsX) {
    const auto result = parse({{0, "CIRCLE"},
                               {10, "2"},
                               {20, "3"},
                               {30, "1"},
                               {40, "1"},
                               {210, "0"},
                               {220, "0"},
                               {230, "-1"}});

    ASSERT_EQ(result.entities.size(), 1u);
    EXPECT_EQ(result.entities[0].name, "Circle");
    const auto& shape = std::get<PolylineShape>(result.entities[0].shape());
    EXPECT_TRUE(shape.closed);
    const auto points = worldPoints(result.entities[0]);
    ASSERT_EQ(points.size(), 64u);
    for (const Vec3& p : points) {
        EXPECT_NEAR(distance(p, Vec3{-2, 3, -1}), 1.0f, 1e-5f);
        EXPECT_NEAR(p.z, -1.0f, 1e-6f);
    }
}

TEST(DxfImportTest, ArcSweepsCounterClockwiseAcrossZero) {
    const auto result =
        parse({{0, "ARC"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "2"}, {50, "270"}, {51, "90"}});

    ASSERT_EQ(result.entities.size(), 1u);
    const auto points = worldPoints(result.entities[0]);
    ASSERT_EQ(points.size(), 33u);
    EXPECT_VEC3_NEAR(points.front(), (Vec3{0, -2, 0}), 1e-5f);
    EXPECT_VEC3_NEAR(points[16], (Vec3{2, 0, 0}), 1e-5f);
    EXPECT_VEC3_NEAR(points.back(), (Vec3{0, 2, 0}), 1e-5f);
    EXPECT_FALSE(std::get<PolylineShape>(result.entities[0].shape()).closed);
}

TEST(DxfImportTest, FullEllipseIsClosed) {
    const auto result = parse({{0, "ELLIPSE"},
                               {10, "0"},
                               {20, "0"},
                               {30, "0"},
                               {11, "2"},
                               {21, "0"},
                               {31, "0"},
                               {40, "0.5"},
                               {41, "0"},
                               {42, "6.283185307179586"}});

    ASSERT_EQ(result.entities.size(), 1u);
    EXPECT_TRUE(std::get<PolylineShape>(result.entities[0].shape()).closed);
    const Aabb bounds = result.entities[0].worldBounds();
    EXPECT_VEC3_NEAR(bounds.min, (Vec3{-2, -1, 0}), 1e-5f);
    EXPECT_VEC3_NEAR(bounds.max, (Vec3{2, 1, 0}), 1e-5f);
}

TEST(DxfImportTest, FacesAreMergedPerLayerAndColor) {
    const Groups quad{{0, "3DFACE"}, {8, "Roof"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"},
                      {12, "1"},     {22, "1"},   {32, "0"}, {13, "0"}, {23, "1"}, {33, "0"}};
    const Groups triangle{{0, "3DFACE"}, {8, "ROOF"}, {10, "1"}, {20, "0"}, {30, "0"}, {11, "2"}, {21, "0"},
                          {31, "0"},     {12, "1"},   {22, "1"}, {32, "0"}, {13, "1"}, {23, "1"}, {33, "0"}};
    const Groups other{{0, "3DFACE"}, {8, "Floor"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"},
                       {31, "0"},     {12, "0"},    {22, "1"}, {32, "0"}, {13, "0"}, {23, "1"}, {33, "0"}};
    Groups entities = quad;
    entities.insert(entities.end(), other.begin(), other.end());
    entities.insert(entities.end(), triangle.begin(), triangle.end());

    const auto result = parse(entities);
    ASSERT_EQ(result.entities.size(), 2u);
    EXPECT_EQ(result.entities[0].name, "Roof");
    EXPECT_EQ(result.entities[0].mesh().triangleCount(), 3u);
    EXPECT_EQ(std::get<MeshShape>(result.entities[0].shape()).positions.size(), 5u);
    EXPECT_EQ(result.entities[1].name, "Floor");
    EXPECT_EQ(result.entities[1].mesh().triangleCount(), 1u);
    EXPECT_EQ(result.report.convertedEntities, 3u);
}

TEST(DxfImportTest, PolyfaceMeshBecomesClosedSolid) {
    Groups entities{{0, "POLYLINE"}, {8, "Pyramid"}, {66, "1"}, {70, "64"}, {71, "5"}, {72, "5"}};
    const std::vector<std::array<const char*, 3>> corners{
        {"0", "0", "0"}, {"2", "0", "0"}, {"2", "2", "0"}, {"0", "2", "0"}, {"1", "1", "3"}};
    for (const auto& c : corners) {
        entities.insert(entities.end(), {{0, "VERTEX"}, {10, c[0]}, {20, c[1]}, {30, c[2]}, {70, "192"}});
    }
    entities.insert(entities.end(),
                    {{0, "VERTEX"}, {10, "0"}, {20, "0"}, {30, "0"}, {70, "128"}, {71, "1"}, {72, "-4"}, {73, "3"},
                     {74, "2"}});
    const std::vector<std::array<const char*, 3>> sides{{"1", "2", "5"}, {"2", "3", "5"}, {"3", "4", "5"},
                                                        {"4", "1", "5"}};
    for (const auto& s : sides) {
        entities.insert(entities.end(), {{0, "VERTEX"}, {10, "0"}, {20, "0"}, {30, "0"}, {70, "128"}, {71, s[0]},
                                         {72, s[1]}, {73, s[2]}});
    }
    entities.push_back({0, "SEQEND"});

    const auto result = parse(entities);
    ASSERT_EQ(result.entities.size(), 1u);
    const Entity& pyramid = result.entities[0];
    EXPECT_EQ(pyramid.name, "Pyramid");
    const Mesh world = pyramid.mesh().transformed(pyramid.transform.matrix());
    EXPECT_EQ(world.triangleCount(), 6u);
    EXPECT_TRUE(world.isClosed());
    EXPECT_NEAR(world.volume(), 4.0f, 1e-4f);
    EXPECT_TRUE(result.report.warnings.empty());
}

TEST(DxfImportTest, PolygonMeshIsTriangulatedGrid) {
    Groups entities{{0, "POLYLINE"}, {66, "1"}, {70, "16"}, {71, "3"}, {72, "3"}};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            entities.insert(entities.end(), {{0, "VERTEX"},
                                             {10, std::to_string(i)},
                                             {20, std::to_string(j)},
                                             {30, std::to_string(i * j)},
                                             {70, "64"}});
        }
    }
    entities.push_back({0, "SEQEND"});

    const auto result = parse(entities);
    ASSERT_EQ(result.entities.size(), 1u);
    EXPECT_EQ(result.entities[0].mesh().triangleCount(), 8u);
    EXPECT_EQ(std::get<MeshShape>(result.entities[0].shape()).positions.size(), 9u);
}

TEST(DxfImportTest, MismatchedPolygonMeshIsReportedNotFatal) {
    const auto result = parse({{0, "POLYLINE"}, {70, "16"}, {71, "3"}, {72, "3"}, {0, "VERTEX"}, {10, "0"},
                               {20, "0"},       {30, "0"},  {70, "64"}, {0, "SEQEND"}});
    EXPECT_TRUE(result.entities.empty());
    ASSERT_EQ(result.report.warnings.size(), 1u);
}

TEST(DxfImportTest, TwoDimensionalPolylineUsesElevationAndBulge) {
    const auto result = parse({{0, "POLYLINE"},
                               {66, "1"},
                               {10, "0"},
                               {20, "0"},
                               {30, "2"},
                               {70, "1"},
                               {0, "VERTEX"},
                               {10, "0"},
                               {20, "0"},
                               {42, "-1"},
                               {0, "VERTEX"},
                               {10, "2"},
                               {20, "0"},
                               {0, "VERTEX"},
                               {10, "2"},
                               {20, "-3"},
                               {0, "SEQEND"}});

    ASSERT_EQ(result.entities.size(), 1u);
    EXPECT_TRUE(std::get<PolylineShape>(result.entities[0].shape()).closed);
    const auto points = worldPoints(result.entities[0]);
    EXPECT_VEC3_NEAR(points[16], (Vec3{1, 1, 2}), 1e-5f);
    for (const Vec3& p : points) {
        EXPECT_NEAR(p.z, 2.0f, 1e-6f);
    }
}

TEST(DxfImportTest, ResolvesLayerAciAndTrueColors) {
    const Groups layers{{0, "LAYER"}, {2, "Walls"},  {70, "0"}, {62, "1"},  {0, "LAYER"},
                        {2, "Off"},   {70, "0"},     {62, "-5"}, {0, "LAYER"}, {2, "Frozen"},
                        {70, "1"},    {62, "2"},     {0, "LAYER"}, {2, "Tinted"}, {62, "7"}, {420, "16744448"}};
    const auto line = [](const char* layer, Groups extra) {
        Groups g{{0, "LINE"}, {8, layer}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}};
        g.insert(g.end(), extra.begin(), extra.end());
        return g;
    };
    Groups entities;
    for (const Groups& g : {line("walls", {}), line("Walls", {{62, "5"}}), line("Walls", {{420, "65280"}}),
                            line("Off", {}), line("Frozen", {}), line("Tinted", {}), line("Missing", {})}) {
        entities.insert(entities.end(), g.begin(), g.end());
    }

    const auto result = parse(entities, layers);
    ASSERT_EQ(result.entities.size(), 7u);
    EXPECT_VEC3_NEAR(result.entities[0].color, (Vec3{1, 0, 0}), 0.0f);
    EXPECT_VEC3_NEAR(result.entities[1].color, (Vec3{0, 0, 1}), 0.0f);
    EXPECT_VEC3_NEAR(result.entities[2].color, (Vec3{0, 1, 0}), 0.0f);
    EXPECT_FALSE(result.entities[3].visible);
    EXPECT_VEC3_NEAR(result.entities[3].color, (Vec3{0, 0, 1}), 0.0f);
    EXPECT_FALSE(result.entities[4].visible);
    EXPECT_VEC3_NEAR(result.entities[5].color, (Vec3{1, 128.0f / 255.0f, 0}), 1e-6f);
    EXPECT_TRUE(result.entities[6].visible);
    EXPECT_VEC3_NEAR(result.entities[6].color, aciToRgb(kAciWhite), 0.0f);
}

TEST(DxfImportTest, UnsupportedEntitiesAreCountedAndBlocksIgnored) {
    Groups groups{{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1032"}, {0, "ENDSEC"},
                  {0, "SECTION"}, {2, "BLOCKS"}, {0, "BLOCK"},    {2, "DOOR"},   {0, "LINE"},
                  {10, "0"},      {20, "0"},     {11, "1"},       {21, "1"},     {0, "ENDBLK"},
                  {0, "ENDSEC"}};
    const Groups body = document({{0, "TEXT"},
                                  {1, "Hello"},
                                  {999, "a comment"},
                                  {0, "INSERT"},
                                  {2, "DOOR"},
                                  {0, "TEXT"},
                                  {0, "LINE"},
                                  {10, "0"},
                                  {20, "0"},
                                  {11, "1"},
                                  {21, "0"}});
    groups.insert(groups.end(), body.begin(), body.end());

    const auto result = parse(dxfText(groups));
    EXPECT_EQ(result.entities.size(), 1u);
    EXPECT_EQ(result.report.skipped.at("TEXT"), 2u);
    EXPECT_EQ(result.report.skipped.at("INSERT"), 1u);
    EXPECT_EQ(result.report.skippedCount(), 3u);
    EXPECT_EQ(result.report.summary(1), "Imported 1 object from 1 DXF entities; skipped 1 INSERT, 2 TEXT");
}

TEST(DxfImportTest, AcceptsCrlfAndPaddedCodes) {
    const std::string text =
        "  0\r\nSECTION\r\n  2\r\nENTITIES\r\n  0\r\nLINE\r\n  8\r\nA \r\n 10\r\n0.5\r\n 20\r\n0\r\n 11\r\n1.5\r\n "
        "21\r\n0\r\n  0\r\nENDSEC\r\n  0\r\nEOF\r\n";
    const auto result = parse(text);
    ASSERT_EQ(result.entities.size(), 1u);
    EXPECT_EQ(result.entities[0].name, "A");
    EXPECT_VEC3_NEAR(worldPoints(result.entities[0])[1], (Vec3{1.5f, 0, 0}), 1e-6f);
}

TEST(DxfImportTest, ReportsErrorsWithLineNumbers) {
    EXPECT_EQ(errorLine("0\nSECTION\n2\nENTITIES\nabc\nLINE\n"), 5);
    EXPECT_EQ(errorLine("0\nSECTION\n2\nENTITIES\n0\nLINE\n10\nnot-a-number\n0\nENDSEC\n0\nEOF\n"), 8);
    EXPECT_EQ(errorLine("0\nSECTION\n2\n"), 3);
    EXPECT_EQ(errorLine("AutoCAD Binary DXF\r\n\x1a"), 1);
    EXPECT_EQ(errorLine(""), 1);
    EXPECT_EQ(errorLine("0\nLINE\n0\nEOF\n"), 1);
    EXPECT_EQ(errorLine("solid cube\n"), 1);
}

Scene exportScene() {
    Scene scene;
    Entity box("Block", BoxShape{{2, 1, 0.5f}});
    box.transform.position = {3, -1, 0.25f};
    box.transform.rotationDegrees = {0, 0, 30};
    box.color = {0.9f, 0.1f, 0.1f};
    scene.add(box);

    Entity ball("Ball 1", SphereShape{0.75f, 24, 12});
    ball.visible = false;
    ball.color = aciToRgb(140);
    scene.add(ball);

    Entity outline("Outline", PolylineShape{{{0, 0, 0}, {4, 0, 0}, {4, 3, 1}}, true});
    outline.transform.position = {-5, 2, 0};
    scene.add(outline);

    scene.add(Entity("Ball 1", MeshShape{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 2, 1, 0, 1, 3, 0, 3, 2, 1, 2, 3}}));
    return scene;
}

DxfImportResult roundTrip(const Scene& scene, std::string* text = nullptr) {
    std::stringstream buffer;
    writeDxf(buffer, scene);
    if (text) {
        *text = buffer.str();
    }
    return readDxf(buffer);
}

TEST(DxfExportTest, WritesR12PolyfaceAnd3dPolyline) {
    std::string text;
    roundTrip(exportScene(), &text);
    EXPECT_NE(text.find("AC1009"), std::string::npos);
    EXPECT_NE(text.find("CONTINUOUS"), std::string::npos);
    EXPECT_NE(text.find("POLYLINE\n  8\nBLOCK\n 66\n1"), std::string::npos);
    EXPECT_NE(text.find(" 70\n64\n 71\n8\n 72\n12\n"), std::string::npos);
    EXPECT_NE(text.find(" 70\n9\n"), std::string::npos);
    EXPECT_EQ(text.find("3DFACE"), std::string::npos);
    EXPECT_EQ(text.rfind("  0\nEOF\n"), text.size() - 8);
}

TEST(DxfExportTest, RoundTripKeepsGeometryColorAndVisibility) {
    const Scene original = exportScene();
    const auto result = roundTrip(original);

    ASSERT_EQ(result.entities.size(), original.size());
    EXPECT_TRUE(result.report.skipped.empty());
    EXPECT_TRUE(result.report.warnings.empty());

    const std::vector<std::string> names{"BLOCK", "BALL_1", "OUTLINE", "BALL_1_2"};
    for (std::size_t i = 0; i < original.size(); ++i) {
        const Entity& before = original.entities()[i];
        const Entity& after = result.entities[i];
        EXPECT_EQ(after.name, names[i]);
        EXPECT_EQ(after.visible, before.visible) << after.name;
        EXPECT_VEC3_NEAR(after.color, aciToRgb(nearestAci(before.color)), 0.0f);
        EXPECT_VEC3_NEAR(after.worldBounds().min, before.worldBounds().min, 1e-5f);
        EXPECT_VEC3_NEAR(after.worldBounds().max, before.worldBounds().max, 1e-5f);
    }

    const Mesh box = result.entities[0].mesh().transformed(result.entities[0].transform.matrix());
    EXPECT_NEAR(box.volume(), 1.0f, 1e-4f);
    EXPECT_TRUE(box.isClosed());
    EXPECT_EQ(std::get<MeshShape>(result.entities[0].shape()).positions.size(), 8u);

    const auto& outline = std::get<PolylineShape>(result.entities[2].shape());
    EXPECT_TRUE(outline.closed);
    const auto expected = original.entities()[2].worldPolylinePoints();
    const auto actual = result.entities[2].worldPolylinePoints();
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_VEC3_NEAR(actual[i], expected[i], 1e-6f);
    }
}

TEST(DxfExportTest, HugeMeshFallsBackToFaces) {
    MeshShape shape{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {}};
    for (int i = 0; i < 33000; ++i) {
        shape.indices.insert(shape.indices.end(), {0, 1, 2});
    }
    Scene scene;
    scene.add(Entity("Dense", std::move(shape)));

    std::string text;
    const auto result = roundTrip(scene, &text);
    EXPECT_EQ(text.find("POLYLINE"), std::string::npos);
    ASSERT_EQ(result.entities.size(), 1u);
    EXPECT_EQ(result.entities[0].mesh().triangleCount(), 33000u);
    EXPECT_EQ(result.report.convertedEntities, 33000u);
}

TEST(DxfExportTest, EmptySceneIsStillAValidDocument) {
    const auto result = roundTrip(Scene{});
    EXPECT_TRUE(result.entities.empty());
}

TEST(DxfTest, RecognizesExtensionCaseInsensitively) {
    EXPECT_TRUE(hasDxfExtension("plan.dxf"));
    EXPECT_TRUE(hasDxfExtension("PLAN.DXF"));
    EXPECT_FALSE(hasDxfExtension("plan.dwg"));
    EXPECT_FALSE(hasDxfExtension("dxf"));
}

}  // namespace
}  // namespace minicad
