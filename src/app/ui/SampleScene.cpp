#include "ui/SampleScene.hpp"

#include <utility>

#include "minicad/tools/Tool.hpp"

namespace minicad {

namespace {

EntityId place(Scene& scene, std::string name, Shape shape, Vec3 position, Vec3 color, Vec3 rotation = {}) {
    Entity entity(std::move(name), std::move(shape));
    entity.transform.position = position;
    entity.transform.rotationDegrees = rotation;
    entity.color = color;
    return scene.add(std::move(entity));
}

}  // namespace

Scene makeSampleScene() {
    constexpr float kPlateThickness = 0.25f;

    Scene scene;
    place(scene, "Base Plate", BoxShape{{6.0f, 4.0f, kPlateThickness}}, {0, 0, 0}, {0.56f, 0.60f, 0.66f});
    place(scene, "Block", BoxShape{{1.5f, 1.5f, 1.5f}}, {-1.5f, 0.6f, kPlateThickness}, paletteColor(1), {0, 0, 18});
    place(scene, "Post", CylinderShape{0.4f, 2.2f, 48}, {1.6f, 1.0f, kPlateThickness}, paletteColor(0));
    place(scene, "Ball", SphereShape{0.6f, 48, 24}, {1.4f, -1.0f, kPlateThickness + 0.6f}, paletteColor(2));
    place(scene, "Marker", ConeShape{0.45f, 1.2f, 48}, {-1.9f, -1.3f, kPlateThickness}, paletteColor(4));
    place(scene, "Ring", TorusShape{0.8f, 0.18f, 64, 24}, {-4.6f, 1.4f, 0.18f}, paletteColor(3));
    place(scene, "Outline",
          PolylineShape{{{0, 0, 0}, {11.4f, 0, 0}, {11.4f, 6.4f, 0}, {0, 6.4f, 0}}, true},
          {-5.7f, -3.2f, 0.0f}, colors::kPolyline);
    return scene;
}

}  // namespace minicad
