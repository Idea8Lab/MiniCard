#include "Texture.hpp"

#include <algorithm>
#include <utility>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include <stb_image.h>

namespace minicad::solar {

namespace {

int channelsFor(TextureKind kind) {
    switch (kind) {
        case TextureKind::Color:
            return 3;
        case TextureKind::ColorAlpha:
            return 4;
        case TextureKind::Mask:
            return 1;
    }
    return 4;
}

float maxAnisotropy() {
    static const float value = [] {
        gl::GLfloat supported = 1.0f;
        gl::GetFloatv(gl::kMaxTextureMaxAnisotropy, &supported);
        while (gl::GetError() != 0) {
        }
        return std::clamp(supported, 1.0f, 8.0f);
    }();
    return value;
}

}  // namespace

Texture::~Texture() {
    if (id_ != 0) {
        gl::DeleteTextures(1, &id_);
    }
}

Texture::Texture(Texture&& other) noexcept
    : id_(std::exchange(other.id_, 0)), fromFile_(std::exchange(other.fromFile_, false)) {}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        if (id_ != 0) {
            gl::DeleteTextures(1, &id_);
        }
        id_ = std::exchange(other.id_, 0);
        fromFile_ = std::exchange(other.fromFile_, false);
    }
    return *this;
}

Texture Texture::load(const std::filesystem::path& path, TextureKind kind, bool repeatHorizontally) {
    Texture texture;
    stbi_set_flip_vertically_on_load(1);
    int width = 0;
    int height = 0;
    int fileChannels = 0;
    unsigned char* pixels = stbi_load(path.string().c_str(), &width, &height, &fileChannels, channelsFor(kind));
    if (pixels == nullptr) {
        return texture;
    }
    texture.upload(pixels, width, height, kind, repeatHorizontally);
    texture.fromFile_ = true;
    stbi_image_free(pixels);
    return texture;
}

Texture Texture::solid(std::array<unsigned char, 4> rgba, TextureKind kind) {
    Texture texture;
    std::array<unsigned char, 4> pixel = rgba;
    if (kind == TextureKind::Color) {
        pixel = {rgba[0], rgba[1], rgba[2], 0};
    } else if (kind == TextureKind::Mask) {
        pixel = {rgba[3], 0, 0, 0};
    }
    texture.upload(pixel.data(), 1, 1, kind, true);
    return texture;
}

void Texture::upload(const unsigned char* pixels, int width, int height, TextureKind kind, bool repeatHorizontally) {
    gl::GenTextures(1, &id_);
    gl::BindTexture(gl::kTexture2D, id_);
    gl::PixelStorei(gl::kUnpackAlignment, 1);

    switch (kind) {
        case TextureKind::Color:
            gl::TexImage2D(gl::kTexture2D, 0, static_cast<gl::GLint>(gl::kSrgb8), width, height, 0, gl::kRgb,
                           gl::kUnsignedByte, pixels);
            break;
        case TextureKind::ColorAlpha:
            gl::TexImage2D(gl::kTexture2D, 0, static_cast<gl::GLint>(gl::kSrgb8Alpha8), width, height, 0, gl::kRgba,
                           gl::kUnsignedByte, pixels);
            break;
        case TextureKind::Mask:
            gl::TexImage2D(gl::kTexture2D, 0, static_cast<gl::GLint>(gl::kR8), width, height, 0, gl::kRed,
                           gl::kUnsignedByte, pixels);
            break;
    }
    gl::PixelStorei(gl::kUnpackAlignment, 4);

    gl::GenerateMipmap(gl::kTexture2D);
    gl::TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, static_cast<gl::GLint>(gl::kLinearMipmapLinear));
    gl::TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kLinear));
    gl::TexParameteri(gl::kTexture2D, gl::kTextureWrapS,
                      static_cast<gl::GLint>(repeatHorizontally ? gl::kRepeat : gl::kClampToEdge));
    gl::TexParameteri(gl::kTexture2D, gl::kTextureWrapT, static_cast<gl::GLint>(gl::kClampToEdge));
    gl::TexParameterf(gl::kTexture2D, gl::kTextureMaxAnisotropy, maxAnisotropy());
    while (gl::GetError() != 0) {
    }
    gl::BindTexture(gl::kTexture2D, 0);
}

void Texture::bind(int unit) const {
    gl::ActiveTexture(gl::kTexture0 + static_cast<gl::GLenum>(unit));
    gl::BindTexture(gl::kTexture2D, id_);
}

}  // namespace minicad::solar
