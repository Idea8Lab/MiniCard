#include "render/GpuBuffers.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace minicad {

namespace {

const void* byteOffset(std::size_t offset) { return reinterpret_cast<const void*>(static_cast<std::uintptr_t>(offset)); }

}  // namespace

VertexArray::VertexArray() {
    gl::GenVertexArrays(1, &vao_);
    gl::GenBuffers(1, &vbo_);
    gl::GenBuffers(1, &ebo_);
}

VertexArray::~VertexArray() { release(); }

VertexArray::VertexArray(VertexArray&& other) noexcept
    : vao_(std::exchange(other.vao_, 0)),
      vbo_(std::exchange(other.vbo_, 0)),
      ebo_(std::exchange(other.ebo_, 0)),
      count_(std::exchange(other.count_, 0)) {}

VertexArray& VertexArray::operator=(VertexArray&& other) noexcept {
    if (this != &other) {
        release();
        vao_ = std::exchange(other.vao_, 0);
        vbo_ = std::exchange(other.vbo_, 0);
        ebo_ = std::exchange(other.ebo_, 0);
        count_ = std::exchange(other.count_, 0);
    }
    return *this;
}

void VertexArray::release() {
    if (ebo_ != 0) {
        gl::DeleteBuffers(1, &ebo_);
    }
    if (vbo_ != 0) {
        gl::DeleteBuffers(1, &vbo_);
    }
    if (vao_ != 0) {
        gl::DeleteVertexArrays(1, &vao_);
    }
    vao_ = vbo_ = ebo_ = 0;
    count_ = 0;
}

void GpuMesh::upload(const Mesh& mesh) {
    std::vector<float> interleaved;
    interleaved.reserve(mesh.positions.size() * 6);
    for (std::size_t i = 0; i < mesh.positions.size(); ++i) {
        const Vec3 p = mesh.positions[i];
        const Vec3 n = i < mesh.normals.size() ? mesh.normals[i] : Vec3{0, 0, 1};
        interleaved.insert(interleaved.end(), {p.x, p.y, p.z, n.x, n.y, n.z});
    }

    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::kArrayBuffer, vbo_);
    gl::BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(interleaved.size() * sizeof(float)),
                   interleaved.data(), gl::kStaticDraw);
    gl::BindBuffer(gl::kElementArrayBuffer, ebo_);
    gl::BufferData(gl::kElementArrayBuffer, static_cast<gl::GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)),
                   mesh.indices.data(), gl::kStaticDraw);

    constexpr auto kStride = static_cast<gl::GLsizei>(6 * sizeof(float));
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, kStride, byteOffset(0));
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 3, gl::kFloat, gl::kFalse, kStride, byteOffset(3 * sizeof(float)));
    gl::BindVertexArray(0);

    count_ = static_cast<gl::GLsizei>(mesh.indices.size());
}

void GpuMesh::draw() const {
    if (count_ == 0) {
        return;
    }
    gl::BindVertexArray(vao_);
    gl::DrawElements(gl::kTriangles, count_, gl::kUnsignedInt, nullptr);
    gl::BindVertexArray(0);
}

void LineBuffer::upload(std::span<const LineVertex> vertices) {
    static_assert(sizeof(LineVertex) == 7 * sizeof(float), "LineVertex must be tightly packed");

    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::kArrayBuffer, vbo_);
    gl::BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(vertices.size_bytes()), vertices.data(),
                   gl::kDynamicDraw);

    constexpr auto kStride = static_cast<gl::GLsizei>(sizeof(LineVertex));
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, kStride, byteOffset(offsetof(LineVertex, position)));
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 4, gl::kFloat, gl::kFalse, kStride, byteOffset(offsetof(LineVertex, color)));
    gl::BindVertexArray(0);

    count_ = static_cast<gl::GLsizei>(vertices.size());
}

void LineBuffer::draw() const {
    if (count_ == 0) {
        return;
    }
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::kLines, 0, count_);
    gl::BindVertexArray(0);
}

}  // namespace minicad
