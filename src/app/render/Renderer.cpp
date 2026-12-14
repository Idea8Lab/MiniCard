#include "render/Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace minicad {

namespace {

constexpr const char* kLitVertexShader = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uNormalMatrix;
out vec3 vNormal;
out vec3 vWorld;
out vec3 vLocal;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorld = world.xyz;
    vLocal = aPosition;
    vNormal = mat3(uNormalMatrix) * aNormal;
    gl_Position = uViewProj * world;
}
)";

constexpr const char* kLitFragmentShader = R"(#version 330 core
in vec3 vNormal;
in vec3 vWorld;
in vec3 vLocal;
uniform vec4 uColor;
uniform vec3 uEye;
uniform float uUnlit;
uniform float uTextured;
uniform sampler2D uTexture;
out vec4 fragColor;
vec3 surfaceColor() {
    if (uTextured < 0.5) {
        return uColor.rgb;
    }
    vec3 d = normalize(vLocal);
    float u = atan(d.y, d.x) / 6.2831853 + 0.5;
    vec2 uv = vec2(u, 0.5 + asin(clamp(d.z, -1.0, 1.0)) / 3.1415927);
    vec2 seamless = vec2(fract(u + 0.5), uv.y);
    vec2 gx = dFdx(uv);
    vec2 gy = dFdy(uv);
    vec2 sx = dFdx(seamless);
    vec2 sy = dFdy(seamless);
    if (abs(sx.x) + abs(sy.x) < abs(gx.x) + abs(gy.x)) {
        gx = sx;
        gy = sy;
    }
    return pow(textureGrad(uTexture, uv, gx, gy).rgb, vec3(1.0 / 2.2));
}
void main() {
    if (uUnlit > 0.5) {
        fragColor = uColor;
        return;
    }
    vec3 n = normalize(vNormal);
    vec3 v = normalize(uEye - vWorld);
    if (dot(n, v) < 0.0) {
        n = -n;
    }
    vec3 keyDir = normalize(vec3(0.35, -0.55, 0.75));
    float key = max(dot(n, keyDir), 0.0);
    float head = max(dot(n, v), 0.0);
    float sky = 0.5 + 0.5 * n.z;
    vec3 h = normalize(keyDir + v);
    float spec = pow(max(dot(n, h), 0.0), 48.0) * 0.22;
    vec3 lit = surfaceColor() * (0.16 + 0.22 * sky + 0.42 * key + 0.28 * head) + vec3(spec);
    fragColor = vec4(lit, uColor.a);
}
)";

constexpr const char* kLineVertexShader = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
uniform mat4 uViewProj;
out vec4 vColor;
out vec3 vWorld;
void main() {
    vColor = aColor;
    vWorld = aPosition;
    gl_Position = uViewProj * vec4(aPosition, 1.0);
}
)";

constexpr const char* kLineFragmentShader = R"(#version 330 core
in vec4 vColor;
in vec3 vWorld;
uniform vec3 uFadeCenter;
uniform float uFadeRadius;
out vec4 fragColor;
void main() {
    float alpha = vColor.a;
    if (uFadeRadius > 0.0) {
        float d = length(vWorld.xy - uFadeCenter.xy);
        alpha *= 1.0 - smoothstep(uFadeRadius * 0.55, uFadeRadius, d);
    }
    fragColor = vec4(vColor.rgb, alpha);
}
)";

constexpr Vec4 kGridMinor{0.30f, 0.32f, 0.36f, 0.45f};
constexpr Vec4 kGridMajor{0.40f, 0.43f, 0.48f, 0.75f};
constexpr Vec4 kPreviewColor{0.55f, 0.78f, 1.0f, 0.42f};
constexpr int kMaxGridLinesPerSide = 120;

Mat4 normalMatrixOf(const Mat4& model) { return model.inverse().value_or(Mat4{}).transposed(); }

}  // namespace

void Renderer::init(std::filesystem::path textureDirectory) {
    textureDirectory_ = std::move(textureDirectory);
    litShader_ = ShaderProgram(kLitVertexShader, kLitFragmentShader);
    litShader_.use();
    litShader_.set("uTexture", 0);
    blankTexture_ = Texture::solid({255, 255, 255, 255}, TextureKind::Color);
    lineShader_ = ShaderProgram(kLineVertexShader, kLineFragmentShader);
    previewMesh_ = std::make_unique<GpuMesh>();
    gridBuffer_ = std::make_unique<LineBuffer>();
    polylineBuffer_ = std::make_unique<LineBuffer>();
    overlayBuffer_ = std::make_unique<LineBuffer>();
    topBuffer_ = std::make_unique<LineBuffer>();
}

void Renderer::syncMeshes(const Scene& scene) {
    for (auto& [id, cached] : meshes_) {
        cached.used = false;
    }
    for (const Entity& entity : scene.entities()) {
        if (!isSolid(entity.shape())) {
            continue;
        }
        auto [it, inserted] = meshes_.try_emplace(entity.id);
        CachedMesh& cached = it->second;
        if (inserted || cached.revision != entity.revision()) {
            cached.mesh.upload(entity.mesh());
            cached.revision = entity.revision();
        }
        cached.used = true;
    }
    std::erase_if(meshes_, [](const auto& entry) { return !entry.second.used; });
}

const Texture* Renderer::textureFor(const std::string& path) {
    auto it = textures_.find(path);
    if (it == textures_.end()) {
        const std::filesystem::path file(path);
        const std::filesystem::path resolved = file.is_absolute() ? file : textureDirectory_ / file;
        it = textures_.emplace(path, Texture::load(resolved, TextureKind::Color, true)).first;
    }
    return it->second.loadedFromFile() ? &it->second : nullptr;
}

void Renderer::buildGrid(const OrbitCamera& camera, const WorkPlane& workPlane) {
    gridVertices_.clear();

    const float baseStep = workPlane.gridStep > 0.0f ? workPlane.gridStep : 1.0f;
    const float extent = std::max(camera.distance * 2.5f, baseStep * 20.0f);
    float step = baseStep;
    while (extent / step > static_cast<float>(kMaxGridLinesPerSide)) {
        step *= 10.0f;
    }
    const float major = step * 10.0f;
    const float z = workPlane.elevation;
    const float cx = std::round(camera.target.x / major) * major;
    const float cy = std::round(camera.target.y / major) * major;
    const int count = static_cast<int>(std::ceil(extent / step));
    const float half = static_cast<float>(count) * step;

    for (int i = -count; i <= count; ++i) {
        const float x = cx + static_cast<float>(i) * step;
        const float y = cy + static_cast<float>(i) * step;
        const auto globalX = static_cast<long long>(std::llround(x / step));
        const auto globalY = static_cast<long long>(std::llround(y / step));

        const Vec4 colorX = globalX == 0 ? colors::kAxisY : (globalX % 10 == 0 ? kGridMajor : kGridMinor);
        const Vec4 colorY = globalY == 0 ? colors::kAxisX : (globalY % 10 == 0 ? kGridMajor : kGridMinor);
        gridVertices_.push_back({{x, cy - half, z}, colorX});
        gridVertices_.push_back({{x, cy + half, z}, colorX});
        gridVertices_.push_back({{cx - half, y, z}, colorY});
        gridVertices_.push_back({{cx + half, y, z}, colorY});
    }

    gridVertices_.push_back({{0.0f, 0.0f, z}, colors::kAxisZ});
    gridVertices_.push_back({{0.0f, 0.0f, z + major}, colors::kAxisZ});

    gridFadeRadius_ = half;
    gridCenter_ = camera.target;
}

void Renderer::buildPolylines(const Scene& scene, const Selection& selection) {
    polylineVertices_.clear();
    for (const Entity& entity : scene.entities()) {
        const auto* polyline = std::get_if<PolylineShape>(&entity.shape());
        if (polyline == nullptr || !entity.visible) {
            continue;
        }
        const Vec4 color{selection.contains(entity.id) ? colors::kSelection : entity.color, 1.0f};
        const std::vector<Vec3> points = entity.worldPolylinePoints();
        for (std::size_t i = 1; i < points.size(); ++i) {
            polylineVertices_.push_back({points[i - 1], color});
            polylineVertices_.push_back({points[i], color});
        }
        if (polyline->closed && points.size() > 2) {
            polylineVertices_.push_back({points.back(), color});
            polylineVertices_.push_back({points.front(), color});
        }
    }
}

void Renderer::drawSolids(const Scene& scene, const Selection& selection, const RenderSettings& settings) {
    for (const Entity& entity : scene.entities()) {
        if (!entity.visible || !isSolid(entity.shape())) {
            continue;
        }
        const auto it = meshes_.find(entity.id);
        if (it == meshes_.end()) {
            continue;
        }

        const Mat4 model = entity.transform.matrix();
        litShader_.set("uModel", model);
        litShader_.set("uNormalMatrix", normalMatrixOf(model));
        const bool selected = selection.contains(entity.id);

        if (settings.wireframe) {
            litShader_.set("uUnlit", 1.0f);
            litShader_.set("uColor", Vec4{selected ? colors::kSelection : entity.color, 1.0f});
            gl::PolygonMode(gl::kFrontAndBack, gl::kLine);
            it->second.mesh.draw();
            gl::PolygonMode(gl::kFrontAndBack, gl::kFill);
            continue;
        }

        const Texture* texture = entity.texture.empty() ? nullptr : textureFor(entity.texture);
        (texture != nullptr ? *texture : blankTexture_).bind(0);
        litShader_.set("uUnlit", 0.0f);
        litShader_.set("uTextured", texture != nullptr ? 1.0f : 0.0f);
        litShader_.set("uColor", Vec4{entity.color, 1.0f});
        gl::Enable(gl::kPolygonOffsetFill);
        gl::PolygonOffset(1.0f, 1.0f);
        it->second.mesh.draw();
        gl::Disable(gl::kPolygonOffsetFill);
        litShader_.set("uTextured", 0.0f);

        if (selected) {
            litShader_.set("uUnlit", 1.0f);
            litShader_.set("uColor", Vec4{colors::kSelection, 0.85f});
            gl::PolygonMode(gl::kFrontAndBack, gl::kLine);
            it->second.mesh.draw();
            gl::PolygonMode(gl::kFrontAndBack, gl::kFill);
        }
    }
}

void Renderer::drawPreview(const Overlay& overlay) {
    if (!overlay.preview || !isSolid(overlay.preview->shape())) {
        return;
    }
    const Entity& preview = *overlay.preview;
    if (preview.revision() != previewRevision_) {
        previewMesh_->upload(preview.mesh());
        previewRevision_ = preview.revision();
    }

    const Mat4 model = preview.transform.matrix();
    litShader_.set("uModel", model);
    litShader_.set("uNormalMatrix", normalMatrixOf(model));
    litShader_.set("uUnlit", 0.0f);
    litShader_.set("uColor", kPreviewColor);
    gl::DepthMask(gl::kFalse);
    previewMesh_->draw();
    litShader_.set("uUnlit", 1.0f);
    litShader_.set("uColor", Vec4{kPreviewColor.xyz(), 0.35f});
    gl::PolygonMode(gl::kFrontAndBack, gl::kLine);
    previewMesh_->draw();
    gl::PolygonMode(gl::kFrontAndBack, gl::kFill);
    gl::DepthMask(gl::kTrue);
}

void Renderer::drawLines(LineBuffer& buffer, const std::vector<LineVertex>& vertices, const Mat4& viewProjection,
                         float fadeRadius, Vec3 fadeCenter) {
    if (vertices.empty()) {
        return;
    }
    lineShader_.use();
    lineShader_.set("uViewProj", viewProjection);
    lineShader_.set("uFadeRadius", fadeRadius);
    lineShader_.set("uFadeCenter", fadeCenter);
    buffer.upload(vertices);
    buffer.draw();
}

void Renderer::render(const Scene& scene, const Selection& selection, const Overlay& overlay,
                      const OrbitCamera& camera, const WorkPlane& workPlane, const RenderSettings& settings,
                      const RenderTarget& target) {
    gl::Viewport(0, 0, target.framebufferWidth, target.framebufferHeight);
    gl::ClearColor(settings.background.x, settings.background.y, settings.background.z, 1.0f);
    gl::Clear(gl::kColorBufferBit | gl::kDepthBufferBit);

    const ViewportRect& rect = target.viewport;
    if (rect.width < 1.0f || rect.height < 1.0f || target.windowSize.x <= 0.0f) {
        return;
    }
    const float scaleX = static_cast<float>(target.framebufferWidth) / target.windowSize.x;
    const float scaleY = static_cast<float>(target.framebufferHeight) / target.windowSize.y;
    gl::Viewport(static_cast<gl::GLint>(rect.x * scaleX),
                 static_cast<gl::GLint>((target.windowSize.y - rect.y - rect.height) * scaleY),
                 static_cast<gl::GLsizei>(rect.width * scaleX), static_cast<gl::GLsizei>(rect.height * scaleY));

    gl::Enable(gl::kDepthTest);
    gl::DepthFunc(gl::kLequal);
    gl::Enable(gl::kBlend);
    gl::BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    gl::Enable(gl::kMultisample);

    const Mat4 viewProjection = camera.viewProjection(rect.size());

    syncMeshes(scene);
    litShader_.use();
    litShader_.set("uViewProj", viewProjection);
    litShader_.set("uEye", camera.eye());
    litShader_.set("uTextured", 0.0f);
    blankTexture_.bind(0);
    drawSolids(scene, selection, settings);

    buildPolylines(scene, selection);
    drawLines(*polylineBuffer_, polylineVertices_, viewProjection, 0.0f, {});

    if (settings.showGrid) {
        buildGrid(camera, workPlane);
        gl::DepthMask(gl::kFalse);
        drawLines(*gridBuffer_, gridVertices_, viewProjection, gridFadeRadius_, gridCenter_);
        gl::DepthMask(gl::kTrue);
    }

    litShader_.use();
    drawPreview(overlay);

    drawLines(*overlayBuffer_, overlay.lines, viewProjection, 0.0f, {});

    gl::Disable(gl::kDepthTest);
    drawLines(*topBuffer_, overlay.topLines, viewProjection, 0.0f, {});
    gl::Enable(gl::kDepthTest);

    gl::BindVertexArray(0);
    gl::UseProgram(0);
}

}  // namespace minicad
