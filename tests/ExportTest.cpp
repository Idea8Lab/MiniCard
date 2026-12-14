#include <cstdint>
#include <cstring>
#include <sstream>

#include "TestHelpers.hpp"
#include "draft3d/io/MeshExport.hpp"

namespace draft3d {
namespace {

std::size_t countLinesStartingWith(const std::string& text, const std::string& prefix) {
    std::istringstream in(text);
    std::size_t count = 0;
    for (std::string line; std::getline(in, line);) {
        if (line.rfind(prefix, 0) == 0) {
            ++count;
        }
    }
    return count;
}

Scene exportScene() {
    Scene scene;
    Entity box("My Box", BoxShape{{1, 1, 1}});
    box.transform.position = {10, 0, 0};
    scene.add(box);

    Entity hidden("Hidden", SphereShape{});
    hidden.visible = false;
    scene.add(hidden);

    scene.add(Entity("Loop", PolylineShape{{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}}, true}));
    return scene;
}

TEST(ExportTest, ObjContainsVisibleGeometryInWorldSpace) {
    std::ostringstream out;
    exportObj(out, exportScene());
    const std::string obj = out.str();

    EXPECT_EQ(countLinesStartingWith(obj, "o "), 2u);
    EXPECT_NE(obj.find("o My_Box"), std::string::npos);
    EXPECT_EQ(countLinesStartingWith(obj, "v "), 24u + 3u);
    EXPECT_EQ(countLinesStartingWith(obj, "vn "), 24u);
    EXPECT_EQ(countLinesStartingWith(obj, "f "), 12u);
    EXPECT_NE(obj.find("l 25 26 27 25"), std::string::npos);
    EXPECT_NE(obj.find("v 10.5 "), std::string::npos);
}

TEST(ExportTest, BinaryStlHasCorrectLayout) {
    std::ostringstream out(std::ios::binary);
    exportStl(out, exportScene());
    const std::string stl = out.str();

    ASSERT_EQ(stl.size(), 84u + 50u * 12u);
    const auto* bytes = reinterpret_cast<const unsigned char*>(stl.data());
    const std::uint32_t count = static_cast<std::uint32_t>(bytes[80]) | (static_cast<std::uint32_t>(bytes[81]) << 8) |
                                (static_cast<std::uint32_t>(bytes[82]) << 16) |
                                (static_cast<std::uint32_t>(bytes[83]) << 24);
    EXPECT_EQ(count, 12u);
    EXPECT_EQ(exportableTriangleCount(exportScene()), 12u);
}

}  // namespace
}  // namespace draft3d
