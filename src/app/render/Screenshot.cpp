#include "render/Screenshot.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <vector>

#include "gl/Gl.hpp"

namespace minicad {

namespace {

constexpr std::uint32_t kHeaderSize = 54;

void putU16(std::array<char, kHeaderSize>& header, std::size_t offset, std::uint16_t value) {
    header[offset] = static_cast<char>(value & 0xFFu);
    header[offset + 1] = static_cast<char>((value >> 8) & 0xFFu);
}

void putU32(std::array<char, kHeaderSize>& header, std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        header[offset + i] = static_cast<char>((value >> (8 * i)) & 0xFFu);
    }
}

}  // namespace

void saveFramebufferBmp(const std::filesystem::path& path, int width, int height) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("framebuffer is empty");
    }
    const auto w = static_cast<std::size_t>(width);
    const auto h = static_cast<std::size_t>(height);

    std::vector<std::uint8_t> pixels(w * h * 3);
    gl::PixelStorei(gl::kPackAlignment, 1);
    gl::ReadPixels(0, 0, width, height, gl::kRgb, gl::kUnsignedByte, pixels.data());

    const std::size_t rowBytes = (w * 3 + 3) & ~static_cast<std::size_t>(3);
    const auto imageSize = static_cast<std::uint32_t>(rowBytes * h);

    std::array<char, kHeaderSize> header{};
    header[0] = 'B';
    header[1] = 'M';
    putU32(header, 2, kHeaderSize + imageSize);
    putU32(header, 10, kHeaderSize);
    putU32(header, 14, 40);
    putU32(header, 18, static_cast<std::uint32_t>(width));
    putU32(header, 22, static_cast<std::uint32_t>(height));
    putU16(header, 26, 1);
    putU16(header, 28, 24);
    putU32(header, 34, imageSize);

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("cannot write screenshot to '" + path.string() + "'");
    }
    out.write(header.data(), header.size());

    std::vector<char> row(rowBytes, 0);
    for (std::size_t y = 0; y < h; ++y) {
        for (std::size_t x = 0; x < w; ++x) {
            const std::size_t src = (y * w + x) * 3;
            row[x * 3 + 0] = static_cast<char>(pixels[src + 2]);
            row[x * 3 + 1] = static_cast<char>(pixels[src + 1]);
            row[x * 3 + 2] = static_cast<char>(pixels[src + 0]);
        }
        out.write(row.data(), static_cast<std::streamsize>(row.size()));
    }
    if (!out) {
        throw std::runtime_error("failed while writing '" + path.string() + "'");
    }
}

}  // namespace minicad
