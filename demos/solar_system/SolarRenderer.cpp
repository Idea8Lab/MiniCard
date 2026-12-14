#include "SolarRenderer.hpp"

#include <cmath>
#include <cstdint>
#include <utility>

namespace minicad::solar {

namespace {

constexpr unsigned kSphereStacks = 96;
constexpr unsigned kSphereSlices = 192;
constexpr unsigned kRingSegments = 256;
constexpr float kAmbient = 0.004f;

const void* byteOffset(std::size_t offset) { return reinterpret_cast<const void*>(static_cast<std::uintptr_t>(offset)); }

constexpr const char* kBodyVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aUv;
uniform mat4 uModel;
uniform mat4 uViewProjection;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUv;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorld = world.xyz;
    vNormal = mat3(uModel) * aPosition;
    vUv = aUv;
    gl_Position = uViewProjection * world;
}
)";

constexpr const char* kRevealHeader = R"(#version 330 core
float revealEdge(float reveal) { return reveal * 1.2 - 0.1; }
float revealMask(float reveal, float coord) {
    float edge = revealEdge(reveal);
    return 1.0 - smoothstep(edge - 0.03, edge + 0.03, coord);
}
vec3 revealSeam(float reveal, float coord) {
    if (reveal <= 0.0 || reveal >= 1.0) {
        return vec3(0.0);
    }
    return vec3(0.35, 0.85, 1.0) * exp(-abs(coord - revealEdge(reveal)) * 90.0) * 1.6;
}
)";

constexpr const char* kPlanetFragment = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUv;
uniform sampler2D uSurface;
uniform sampler2D uNight;
uniform sampler2D uClouds;
uniform sampler2D uRing;
uniform vec3 uEye;
uniform vec3 uFlatColor;
uniform float uReveal;
uniform float uNightReveal;
uniform vec3 uAtmosphere;
uniform float uAmbient;
uniform float uHighlight;
uniform int uHasNight;
uniform int uHasCloudShadow;
uniform float uCloudOffset;
uniform int uHasRingShadow;
uniform vec3 uCenter;
uniform vec3 uRingNormal;
uniform float uRingInner;
uniform float uRingOuter;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    vec3 l = normalize(-vWorld);
    vec3 v = normalize(uEye - vWorld);
    float ndl = dot(n, l);
    float light = max(ndl, 0.0);

    if (uHasCloudShadow == 1) {
        light *= 1.0 - 0.45 * texture(uClouds, vec2(vUv.x + uCloudOffset, vUv.y)).r;
    }
    if (uHasRingShadow == 1) {
        float facing = dot(l, uRingNormal);
        if (abs(facing) > 1e-4) {
            float t = dot(uCenter - vWorld, uRingNormal) / facing;
            if (t > 0.0) {
                float r = length(vWorld + l * t - uCenter);
                if (r > uRingInner && r < uRingOuter) {
                    float opacity = texture(uRing, vec2((r - uRingInner) / (uRingOuter - uRingInner), 0.5)).a;
                    light *= 1.0 - 0.9 * opacity;
                }
            }
        }
    }

    float scan = 1.0 - vUv.y;
    vec3 albedo = mix(uFlatColor, texture(uSurface, vUv).rgb, revealMask(uReveal, scan));
    vec3 color = albedo * (light + uAmbient);
    if (uHasNight == 1) {
        float darkness = smoothstep(0.12, -0.08, ndl);
        color += texture(uNight, vUv).rgb * darkness * 1.4 * revealMask(uNightReveal, scan);
        color += revealSeam(uNightReveal, scan);
    }
    color += revealSeam(uReveal, scan);
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0);
    color += uAtmosphere * rim * smoothstep(-0.25, 0.35, ndl);
    color += vec3(0.25, 0.45, 0.85) * rim * uHighlight;
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
)";

constexpr const char* kCloudFragment = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUv;
uniform sampler2D uClouds;
uniform vec3 uEye;
uniform float uReveal;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    float ndl = dot(n, normalize(-vWorld));
    float scan = 1.0 - vUv.y;
    float coverage = texture(uClouds, vUv).r * revealMask(uReveal, scan);
    vec3 seam = revealSeam(uReveal, scan);
    float light = max(ndl, 0.0) + 0.015;
    float rim = pow(1.0 - max(dot(n, normalize(uEye - vWorld)), 0.0), 2.0);
    float alpha = max(coverage * (0.92 - 0.4 * rim), max(seam.b, 0.0) * 0.6);
    fragColor = vec4(pow(vec3(light) + seam, vec3(1.0 / 2.2)), alpha);
}
)";

constexpr const char* kSunFragment = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUv;
uniform sampler2D uSurface;
uniform vec3 uEye;
uniform vec3 uFlatColor;
uniform float uReveal;
out vec4 fragColor;
void main() {
    float scan = 1.0 - vUv.y;
    vec3 surface = mix(uFlatColor, texture(uSurface, vUv).rgb, revealMask(uReveal, scan));
    float mu = max(dot(normalize(vNormal), normalize(uEye - vWorld)), 0.0);
    float limb = 0.45 + 0.55 * pow(mu, 0.5);
    vec3 color = surface * 1.9 * limb + vec3(0.25, 0.12, 0.02) * (1.0 - mu) + revealSeam(uReveal, scan);
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
)";

constexpr const char* kRingFragment = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUv;
uniform sampler2D uRing;
uniform vec3 uEye;
uniform vec3 uCenter;
uniform vec3 uRingNormal;
uniform float uPlanetRadius;
uniform float uReveal;
out vec4 fragColor;
void main() {
    vec4 ring = mix(vec4(0.45, 0.40, 0.32, 0.55), texture(uRing, vec2(vUv.x, 0.5)), revealMask(uReveal, vUv.x));
    vec3 l = normalize(-vWorld);
    vec3 oc = vWorld - uCenter;
    float b = dot(oc, l);
    float h = b * b - (dot(oc, oc) - uPlanetRadius * uPlanetRadius);
    float soft = uPlanetRadius * uPlanetRadius * 0.02;
    float shadow = b < 0.0 ? smoothstep(-soft, soft, h) : 0.0;
    float sunSide = dot(l, uRingNormal);
    float eyeSide = dot(uEye - vWorld, uRingNormal);
    float transmission = sunSide * eyeSide >= 0.0 ? 1.0 : 0.35;
    vec3 color = ring.rgb * 1.8 * transmission * (1.0 - 0.94 * shadow) + ring.rgb * 0.02;
    vec3 seam = revealSeam(uReveal, vUv.x);
    fragColor = vec4(pow(color + seam, vec3(1.0 / 2.2)), max(ring.a, seam.b * 0.8));
}
)";

constexpr const char* kSkyVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aUv;
uniform mat4 uRotation;
uniform mat4 uProjection;
out vec2 vUv;
void main() {
    vUv = aUv;
    vec4 clip = uProjection * uRotation * vec4(aPosition, 1.0);
    gl_Position = clip.xyww;
}
)";

constexpr const char* kSkyFragment = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uStars;
uniform float uReveal;
out vec4 fragColor;
void main() {
    vec3 color = texture(uStars, vUv).rgb * 0.55 * uReveal;
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
)";

constexpr const char* kGlowVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aUv;
uniform vec3 uCenter;
uniform vec3 uRight;
uniform vec3 uUp;
uniform float uSize;
uniform mat4 uViewProjection;
out vec2 vOffset;
void main() {
    vOffset = aPosition.xy;
    gl_Position = uViewProjection * vec4(uCenter + (uRight * aPosition.x + uUp * aPosition.y) * uSize, 1.0);
}
)";

constexpr const char* kGlowFragment = R"(#version 330 core
in vec2 vOffset;
uniform float uCoreFraction;
out vec4 fragColor;
void main() {
    float d = length(vOffset);
    float outside = max(d - uCoreFraction, 0.0) / (1.0 - uCoreFraction);
    float corona = exp(-outside * 7.0) * (1.0 - smoothstep(0.85, 1.0, d));
    float halo = exp(-outside * 2.2) * 0.25 * (1.0 - smoothstep(0.7, 1.0, d));
    vec3 color = vec3(1.0, 0.62, 0.25) * corona + vec3(1.0, 0.8, 0.55) * halo;
    fragColor = vec4(color, 1.0);
}
)";

constexpr const char* kLineVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
uniform mat4 uViewProjection;
void main() { gl_Position = uViewProjection * vec4(aPosition, 1.0); }
)";

constexpr const char* kLineFragment = R"(#version 330 core
uniform vec4 uColor;
out vec4 fragColor;
void main() { fragColor = uColor; }
)";

struct SurfaceStyle {
    const char* file;
    std::array<unsigned char, 4> fallback;
    Vec3 atmosphere;
    Vec4 orbitColor;
};

constexpr std::array<SurfaceStyle, kBodyCount> kStyles{{
    {"2k_sun.jpg", {255, 190, 80, 255}, {}, {}},
    {"2k_mercury.jpg", {150, 145, 140, 255}, {}, {0.70f, 0.68f, 0.66f, 0.35f}},
    {"2k_venus_atmosphere.jpg", {225, 200, 150, 255}, {0.55f, 0.45f, 0.25f}, {0.92f, 0.80f, 0.55f, 0.35f}},
    {"2k_earth_daymap.jpg", {60, 100, 170, 255}, {0.25f, 0.5f, 1.0f}, {0.40f, 0.65f, 1.00f, 0.40f}},
    {"2k_mars.jpg", {190, 100, 60, 255}, {0.45f, 0.22f, 0.12f}, {0.95f, 0.50f, 0.32f, 0.35f}},
    {"2k_jupiter.jpg", {200, 170, 140, 255}, {0.20f, 0.17f, 0.13f}, {0.85f, 0.72f, 0.58f, 0.35f}},
    {"2k_saturn.jpg", {210, 190, 140, 255}, {0.20f, 0.18f, 0.12f}, {0.90f, 0.82f, 0.60f, 0.35f}},
    {"2k_uranus.jpg", {170, 220, 230, 255}, {0.20f, 0.35f, 0.40f}, {0.60f, 0.88f, 0.95f, 0.35f}},
    {"2k_neptune.jpg", {70, 110, 220, 255}, {0.12f, 0.22f, 0.55f}, {0.42f, 0.58f, 1.00f, 0.35f}},
}};

Vec3 flatColor(std::size_t body) {
    const auto linear = [](unsigned char c) { return std::pow(static_cast<float>(c) / 255.0f, 2.2f); };
    const std::array<unsigned char, 4>& c = kStyles[body].fallback;
    return {linear(c[0]), linear(c[1]), linear(c[2])};
}

Mat4 modelMatrix(const BodyState& state, float scale) {
    return Mat4::translation(state.position) * state.orientation * Mat4::scale({scale, scale, scale});
}

void buildSphere(IndexedMesh& mesh) {
    std::vector<float> vertices;
    std::vector<unsigned> indices;
    for (unsigned i = 0; i <= kSphereStacks; ++i) {
        const float v = static_cast<float>(i) / kSphereStacks;
        const float latitude = (v - 0.5f) * kPi;
        for (unsigned j = 0; j <= kSphereSlices; ++j) {
            const float u = static_cast<float>(j) / kSphereSlices;
            const float longitude = (u - 0.5f) * 2.0f * kPi;
            vertices.insert(vertices.end(), {std::cos(latitude) * std::cos(longitude),
                                             std::cos(latitude) * std::sin(longitude), std::sin(latitude), u, v});
        }
    }
    constexpr unsigned kRow = kSphereSlices + 1;
    for (unsigned i = 0; i < kSphereStacks; ++i) {
        for (unsigned j = 0; j < kSphereSlices; ++j) {
            const unsigned a = i * kRow + j;
            const unsigned b = a + kRow;
            indices.insert(indices.end(), {a, a + 1, b + 1, a, b + 1, b});
        }
    }
    mesh.upload(vertices, indices);
}

void buildRing(IndexedMesh& mesh) {
    std::vector<float> vertices;
    std::vector<unsigned> indices;
    for (unsigned i = 0; i <= kRingSegments; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) / kRingSegments;
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        vertices.insert(vertices.end(), {c * kRingInnerRadii, s * kRingInnerRadii, 0.0f, 0.0f, 0.5f});
        vertices.insert(vertices.end(), {c * kRingOuterRadii, s * kRingOuterRadii, 0.0f, 1.0f, 0.5f});
    }
    for (unsigned i = 0; i < kRingSegments; ++i) {
        const unsigned a = i * 2;
        indices.insert(indices.end(), {a, a + 1, a + 3, a, a + 3, a + 2});
    }
    mesh.upload(vertices, indices);
}

void buildQuad(IndexedMesh& mesh) {
    const std::array<float, 20> vertices{-1, -1, 0, 0, 0, 1, -1, 0, 1, 0, 1, 1, 0, 1, 1, -1, 1, 0, 0, 1};
    const std::array<unsigned, 6> indices{0, 1, 2, 0, 2, 3};
    mesh.upload(vertices, indices);
}

}  // namespace

IndexedMesh::~IndexedMesh() {
    if (ebo_ != 0) {
        gl::DeleteBuffers(1, &ebo_);
    }
    if (vbo_ != 0) {
        gl::DeleteBuffers(1, &vbo_);
    }
    if (vao_ != 0) {
        gl::DeleteVertexArrays(1, &vao_);
    }
}

void IndexedMesh::upload(std::span<const float> positionUv, std::span<const unsigned> indices) {
    if (vao_ == 0) {
        gl::GenVertexArrays(1, &vao_);
        gl::GenBuffers(1, &vbo_);
        gl::GenBuffers(1, &ebo_);
    }
    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::kArrayBuffer, vbo_);
    gl::BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(positionUv.size_bytes()), positionUv.data(),
                   gl::kStaticDraw);
    gl::BindBuffer(gl::kElementArrayBuffer, ebo_);
    gl::BufferData(gl::kElementArrayBuffer, static_cast<gl::GLsizeiptr>(indices.size_bytes()), indices.data(),
                   gl::kStaticDraw);

    constexpr auto kStride = static_cast<gl::GLsizei>(5 * sizeof(float));
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, kStride, byteOffset(0));
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 2, gl::kFloat, gl::kFalse, kStride, byteOffset(3 * sizeof(float)));
    gl::BindVertexArray(0);
    count_ = static_cast<gl::GLsizei>(indices.size());
}

void IndexedMesh::draw() const {
    gl::BindVertexArray(vao_);
    gl::DrawElements(gl::kTriangles, count_, gl::kUnsignedInt, nullptr);
    gl::BindVertexArray(0);
}

LineStrips::~LineStrips() {
    if (vbo_ != 0) {
        gl::DeleteBuffers(1, &vbo_);
    }
    if (vao_ != 0) {
        gl::DeleteVertexArrays(1, &vao_);
    }
}

void LineStrips::upload(std::span<const std::vector<Vec3>> strips) {
    if (vao_ == 0) {
        gl::GenVertexArrays(1, &vao_);
        gl::GenBuffers(1, &vbo_);
    }
    std::vector<Vec3> points;
    ranges_.clear();
    for (const std::vector<Vec3>& strip : strips) {
        ranges_.emplace_back(static_cast<gl::GLint>(points.size()), static_cast<gl::GLsizei>(strip.size()));
        points.insert(points.end(), strip.begin(), strip.end());
    }
    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::kArrayBuffer, vbo_);
    gl::BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(points.size() * sizeof(Vec3)), points.data(),
                   gl::kDynamicDraw);
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, static_cast<gl::GLsizei>(sizeof(Vec3)), byteOffset(0));
    gl::BindVertexArray(0);
}

void LineStrips::draw(std::size_t strip) const {
    if (strip >= ranges_.size() || ranges_[strip].second < 2) {
        return;
    }
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::kLineStrip, ranges_[strip].first, ranges_[strip].second);
    gl::BindVertexArray(0);
}

std::vector<std::string> SolarRenderer::init(const std::filesystem::path& textureDirectory) {
    const std::string header = kRevealHeader;
    planetShader_ = ShaderProgram(kBodyVertex, header + kPlanetFragment);
    sunShader_ = ShaderProgram(kBodyVertex, header + kSunFragment);
    cloudShader_ = ShaderProgram(kBodyVertex, header + kCloudFragment);
    ringShader_ = ShaderProgram(kBodyVertex, header + kRingFragment);
    skyShader_ = ShaderProgram(kSkyVertex, kSkyFragment);
    glowShader_ = ShaderProgram(kGlowVertex, kGlowFragment);
    lineShader_ = ShaderProgram(kLineVertex, kLineFragment);

    buildSphere(sphere_);
    buildRing(ring_);
    buildQuad(quad_);

    std::vector<std::string> missing;
    const auto load = [&](const char* file, TextureKind kind, bool repeat, std::array<unsigned char, 4> fallback) {
        Texture texture = Texture::load(textureDirectory / file, kind, repeat);
        if (texture.loadedFromFile()) {
            return texture;
        }
        missing.emplace_back(file);
        return Texture::solid(fallback, kind);
    };

    for (std::size_t i = 0; i < surfaces_.size(); ++i) {
        surfaces_[i] = load(kStyles[i].file, TextureKind::Color, true, kStyles[i].fallback);
    }
    earthNight_ = load("2k_earth_nightmap.jpg", TextureKind::Color, true, {0, 0, 0, 255});
    earthClouds_ = load("2k_earth_clouds.jpg", TextureKind::Mask, true, {0, 0, 0, 0});
    saturnRing_ = load("2k_saturn_ring_alpha.png", TextureKind::ColorAlpha, false, {200, 180, 140, 120});
    stars_ = load("2k_stars_milky_way.jpg", TextureKind::Color, true, {0, 0, 0, 255});
    return missing;
}

void SolarRenderer::draw(std::span<const BodyState> states, std::span<const std::vector<Vec3>> orbits,
                         const FrameView& frame, const RenderOptions& options) {
    gl::Viewport(0, 0, frame.framebufferWidth, frame.framebufferHeight);
    gl::ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl::Clear(gl::kColorBufferBit | gl::kDepthBufferBit);
    gl::Enable(gl::kMultisample);

    const Mat4 viewProjection = frame.projection * frame.view;
    orbitLines_.upload(orbits);

    drawSky(frame, options.reveal[kStarsSlot]);

    gl::Enable(gl::kDepthTest);
    gl::DepthFunc(gl::kLess);
    gl::DepthMask(gl::kTrue);
    gl::Enable(gl::kCullFace);
    gl::CullFace(gl::kBack);
    drawSun(states[Sun], viewProjection, frame, options.reveal[Sun]);
    drawPlanets(states, viewProjection, frame, options);

    gl::Enable(gl::kBlend);
    gl::BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    gl::DepthMask(gl::kFalse);
    if (options.showOrbits) {
        drawOrbits(viewProjection, options);
    }
    drawClouds(states[Earth], viewProjection, frame, options);
    gl::Disable(gl::kCullFace);
    drawRings(states[Saturn], viewProjection, frame, options.reveal[kSaturnRingSlot]);

    gl::BlendFunc(gl::kOne, gl::kOne);
    drawGlow(states[Sun], viewProjection, frame);

    gl::DepthMask(gl::kTrue);
    gl::Disable(gl::kBlend);
    gl::Disable(gl::kDepthTest);
}

void SolarRenderer::drawSky(const FrameView& frame, float reveal) {
    Mat4 rotation = frame.view;
    rotation(0, 3) = 0.0f;
    rotation(1, 3) = 0.0f;
    rotation(2, 3) = 0.0f;

    gl::Disable(gl::kDepthTest);
    gl::DepthMask(gl::kFalse);
    gl::Disable(gl::kCullFace);
    skyShader_.use();
    skyShader_.set("uRotation", rotation * equatorialToEcliptic());
    skyShader_.set("uProjection", frame.projection);
    skyShader_.set("uStars", 0);
    skyShader_.set("uReveal", reveal);
    stars_.bind(0);
    sphere_.draw();
}

void SolarRenderer::drawSun(const BodyState& sun, const Mat4& viewProjection, const FrameView& frame, float reveal) {
    sunShader_.use();
    sunShader_.set("uModel", modelMatrix(sun, sun.radius));
    sunShader_.set("uViewProjection", viewProjection);
    sunShader_.set("uEye", frame.eye);
    sunShader_.set("uSurface", 0);
    sunShader_.set("uReveal", reveal);
    sunShader_.set("uFlatColor", flatColor(Sun));
    surfaces_[Sun].bind(0);
    sphere_.draw();
}

void SolarRenderer::drawPlanets(std::span<const BodyState> states, const Mat4& viewProjection,
                                const FrameView& frame, const RenderOptions& options) {
    planetShader_.use();
    planetShader_.set("uViewProjection", viewProjection);
    planetShader_.set("uEye", frame.eye);
    planetShader_.set("uAmbient", kAmbient);
    planetShader_.set("uSurface", 0);
    planetShader_.set("uNight", 1);
    planetShader_.set("uClouds", 2);
    planetShader_.set("uRing", 3);
    earthNight_.bind(1);
    earthClouds_.bind(2);
    saturnRing_.bind(3);

    for (std::size_t i = Mercury; i < states.size(); ++i) {
        const BodyState& state = states[i];
        const bool earth = i == Earth;
        const bool saturn = i == Saturn;
        planetShader_.set("uModel", modelMatrix(state, state.radius));
        planetShader_.set("uAtmosphere", kStyles[i].atmosphere);
        planetShader_.set("uFlatColor", flatColor(i));
        planetShader_.set("uReveal", options.reveal[i]);
        planetShader_.set("uNightReveal", options.reveal[kEarthNightSlot]);
        planetShader_.set("uHighlight", static_cast<int>(i) == options.highlightedBody ? 0.6f : 0.0f);
        planetShader_.set("uHasNight", earth ? 1 : 0);
        planetShader_.set("uHasCloudShadow", earth ? 1 : 0);
        planetShader_.set("uCloudOffset", -options.cloudDriftRadians / (2.0f * kPi));
        planetShader_.set("uHasRingShadow", saturn ? 1 : 0);
        if (saturn) {
            planetShader_.set("uCenter", state.position);
            planetShader_.set("uRingNormal", normalize(state.orientation.transformVector({0.0f, 0.0f, 1.0f})));
            planetShader_.set("uRingInner", state.radius * kRingInnerRadii);
            planetShader_.set("uRingOuter", state.radius * kRingOuterRadii);
        }
        surfaces_[i].bind(0);
        sphere_.draw();
    }
}

void SolarRenderer::drawOrbits(const Mat4& viewProjection, const RenderOptions& options) {
    lineShader_.use();
    lineShader_.set("uViewProjection", viewProjection);
    for (std::size_t i = Mercury; i < kBodyCount; ++i) {
        Vec4 color = kStyles[i].orbitColor;
        if (static_cast<int>(i) == options.highlightedBody) {
            color.w = 0.8f;
        }
        lineShader_.set("uColor", color);
        orbitLines_.draw(i);
    }
}

void SolarRenderer::drawClouds(const BodyState& earth, const Mat4& viewProjection, const FrameView& frame,
                               const RenderOptions& options) {
    BodyState shell = earth;
    shell.orientation = earth.orientation * Mat4::rotation({0.0f, 0.0f, 1.0f}, options.cloudDriftRadians);
    cloudShader_.use();
    cloudShader_.set("uModel", modelMatrix(shell, earth.radius * 1.008f));
    cloudShader_.set("uViewProjection", viewProjection);
    cloudShader_.set("uEye", frame.eye);
    cloudShader_.set("uClouds", 0);
    cloudShader_.set("uReveal", options.reveal[kEarthCloudsSlot]);
    earthClouds_.bind(0);
    sphere_.draw();
}

void SolarRenderer::drawRings(const BodyState& saturn, const Mat4& viewProjection, const FrameView& frame,
                              float reveal) {
    ringShader_.use();
    ringShader_.set("uModel", modelMatrix(saturn, saturn.radius));
    ringShader_.set("uViewProjection", viewProjection);
    ringShader_.set("uEye", frame.eye);
    ringShader_.set("uCenter", saturn.position);
    ringShader_.set("uRingNormal", normalize(saturn.orientation.transformVector({0.0f, 0.0f, 1.0f})));
    ringShader_.set("uPlanetRadius", saturn.radius);
    ringShader_.set("uRing", 0);
    ringShader_.set("uReveal", reveal);
    saturnRing_.bind(0);
    ring_.draw();
}

void SolarRenderer::drawGlow(const BodyState& sun, const Mat4& viewProjection, const FrameView& frame) {
    constexpr float kGlowRadii = 3.2f;
    glowShader_.use();
    glowShader_.set("uCenter", sun.position);
    glowShader_.set("uRight", frame.cameraRight);
    glowShader_.set("uUp", frame.cameraUp);
    glowShader_.set("uSize", sun.radius * kGlowRadii);
    glowShader_.set("uCoreFraction", 1.0f / kGlowRadii);
    glowShader_.set("uViewProjection", viewProjection);
    quad_.draw();
}

}  // namespace minicad::solar
