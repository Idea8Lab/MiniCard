#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "minicad/edit/WorkPlane.hpp"
#include "minicad/scene/Scene.hpp"
#include "minicad/scene/Selection.hpp"
#include "minicad/tools/Tool.hpp"
#include "minicad/view/OrbitCamera.hpp"
#include "render/GpuBuffers.hpp"
#include "render/Shader.hpp"
#include "render/Texture.hpp"

namespace minicad {

struct RenderSettings {
    bool showGrid = true;
    bool wireframe = false;
    Vec3 background{0.115f, 0.122f, 0.137f};
};

struct ViewportRect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 1.0f;
    float height = 1.0f;

    Vec2 size() const { return {width, height}; }
    bool contains(Vec2 p) const { return p.x >= x && p.y >= y && p.x < x + width && p.y < y + height; }
};

struct RenderTarget {
    ViewportRect viewport;
    Vec2 windowSize;
    int framebufferWidth = 0;
    int framebufferHeight = 0;
};

class Renderer {
public:
    void init(std::filesystem::path textureDirectory);

    void render(const Scene& scene, const Selection& selection, const Overlay& overlay, const OrbitCamera& camera,
                const WorkPlane& workPlane, const RenderSettings& settings, const RenderTarget& target);

private:
    struct CachedMesh {
        std::uint64_t revision = 0;
        GpuMesh mesh;
        bool used = false;
    };

    void syncMeshes(const Scene& scene);
    const Texture* textureFor(const std::string& path);
    void drawSolids(const Scene& scene, const Selection& selection, const RenderSettings& settings);
    void drawPreview(const Overlay& overlay);
    void buildGrid(const OrbitCamera& camera, const WorkPlane& workPlane);
    void buildPolylines(const Scene& scene, const Selection& selection);
    void drawLines(LineBuffer& buffer, const std::vector<LineVertex>& vertices, const Mat4& viewProjection,
                   float fadeRadius, Vec3 fadeCenter);

    ShaderProgram litShader_;
    ShaderProgram lineShader_;
    std::unordered_map<EntityId, CachedMesh> meshes_;
    std::filesystem::path textureDirectory_;
    std::unordered_map<std::string, Texture> textures_;
    Texture blankTexture_;

    std::unique_ptr<GpuMesh> previewMesh_;
    std::uint64_t previewRevision_ = 0;
    std::unique_ptr<LineBuffer> gridBuffer_;
    std::unique_ptr<LineBuffer> polylineBuffer_;
    std::unique_ptr<LineBuffer> overlayBuffer_;
    std::unique_ptr<LineBuffer> topBuffer_;

    std::vector<LineVertex> gridVertices_;
    std::vector<LineVertex> polylineVertices_;
    float gridFadeRadius_ = 0.0f;
    Vec3 gridCenter_;
};

}  // namespace minicad
