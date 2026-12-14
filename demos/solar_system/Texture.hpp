#pragma once

#include <array>
#include <filesystem>

#include "gl/Gl.hpp"

namespace minicad::solar {

enum class TextureKind { Color, ColorAlpha, Mask };

class Texture {
public:
    Texture() = default;
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    static Texture load(const std::filesystem::path& path, TextureKind kind, bool repeatHorizontally);
    static Texture solid(std::array<unsigned char, 4> rgba, TextureKind kind);

    void bind(int unit) const;
    bool loadedFromFile() const { return fromFile_; }

private:
    void upload(const unsigned char* pixels, int width, int height, TextureKind kind, bool repeatHorizontally);

    gl::GLuint id_ = 0;
    bool fromFile_ = false;
};

}  // namespace minicad::solar
