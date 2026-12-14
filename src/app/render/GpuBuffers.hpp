#pragma once

#include <span>

#include "minicad/geometry/Mesh.hpp"
#include "minicad/tools/Tool.hpp"
#include "gl/Gl.hpp"

namespace minicad {

class VertexArray {
public:
    VertexArray();
    ~VertexArray();

    VertexArray(const VertexArray&) = delete;
    VertexArray& operator=(const VertexArray&) = delete;
    VertexArray(VertexArray&& other) noexcept;
    VertexArray& operator=(VertexArray&& other) noexcept;

protected:
    void release();

    gl::GLuint vao_ = 0;
    gl::GLuint vbo_ = 0;
    gl::GLuint ebo_ = 0;
    gl::GLsizei count_ = 0;
};

class GpuMesh : public VertexArray {
public:
    void upload(const Mesh& mesh);
    void draw() const;
    bool empty() const { return count_ == 0; }
};

class LineBuffer : public VertexArray {
public:
    void upload(std::span<const LineVertex> vertices);
    void draw() const;
};

}  // namespace minicad
