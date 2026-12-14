#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Ephemeris.hpp"
#include "render/Texture.hpp"
#include "render/Shader.hpp"

namespace minicad::solar {

enum TextureSlot { kEarthNightSlot = kBodyCount, kEarthCloudsSlot, kSaturnRingSlot, kStarsSlot, kTextureSlotCount };

using RevealArray = std::array<float, kTextureSlotCount>;

struct BodyState {
    Vec3 position;
    float radius = 1.0f;
    Mat4 orientation;
};

struct FrameView {
    Mat4 view;
    Mat4 projection;
    Vec3 eye;
    Vec3 cameraRight;
    Vec3 cameraUp;
    int framebufferWidth = 0;
    int framebufferHeight = 0;
};

struct RenderOptions {
    bool showOrbits = true;
    int highlightedBody = -1;
    float cloudDriftRadians = 0.0f;
    RevealArray reveal = filledReveal(1.0f);

    static RevealArray filledReveal(float value) {
        RevealArray reveal;
        reveal.fill(value);
        return reveal;
    }
};

inline constexpr float kRingInnerRadii = 1.15f;
inline constexpr float kRingOuterRadii = 2.35f;

class IndexedMesh {
public:
    IndexedMesh() = default;
    ~IndexedMesh();

    IndexedMesh(const IndexedMesh&) = delete;
    IndexedMesh& operator=(const IndexedMesh&) = delete;

    void upload(std::span<const float> positionUv, std::span<const unsigned> indices);
    void draw() const;

private:
    gl::GLuint vao_ = 0;
    gl::GLuint vbo_ = 0;
    gl::GLuint ebo_ = 0;
    gl::GLsizei count_ = 0;
};

class LineStrips {
public:
    LineStrips() = default;
    ~LineStrips();

    LineStrips(const LineStrips&) = delete;
    LineStrips& operator=(const LineStrips&) = delete;

    void upload(std::span<const std::vector<Vec3>> strips);
    void draw(std::size_t strip) const;

private:
    gl::GLuint vao_ = 0;
    gl::GLuint vbo_ = 0;
    std::vector<std::pair<gl::GLint, gl::GLsizei>> ranges_;
};

class SolarRenderer {
public:
    std::vector<std::string> init(const std::filesystem::path& textureDirectory);
    void draw(std::span<const BodyState> states, std::span<const std::vector<Vec3>> orbits, const FrameView& frame,
              const RenderOptions& options);

private:
    void drawSky(const FrameView& frame, float reveal);
    void drawSun(const BodyState& sun, const Mat4& viewProjection, const FrameView& frame, float reveal);
    void drawPlanets(std::span<const BodyState> states, const Mat4& viewProjection, const FrameView& frame,
                     const RenderOptions& options);
    void drawOrbits(const Mat4& viewProjection, const RenderOptions& options);
    void drawClouds(const BodyState& earth, const Mat4& viewProjection, const FrameView& frame,
                    const RenderOptions& options);
    void drawRings(const BodyState& saturn, const Mat4& viewProjection, const FrameView& frame, float reveal);
    void drawGlow(const BodyState& sun, const Mat4& viewProjection, const FrameView& frame);

    ShaderProgram planetShader_;
    ShaderProgram sunShader_;
    ShaderProgram cloudShader_;
    ShaderProgram ringShader_;
    ShaderProgram skyShader_;
    ShaderProgram glowShader_;
    ShaderProgram lineShader_;

    IndexedMesh sphere_;
    IndexedMesh ring_;
    IndexedMesh quad_;
    LineStrips orbitLines_;

    std::array<Texture, kBodyCount> surfaces_;
    Texture earthNight_;
    Texture earthClouds_;
    Texture saturnRing_;
    Texture stars_;
};

}  // namespace minicad::solar
