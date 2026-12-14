#pragma once

#include <string_view>

#include "minicad/math/Mat4.hpp"
#include "gl/Gl.hpp"

namespace minicad {

class ShaderProgram {
public:
    ShaderProgram() = default;
    ShaderProgram(std::string_view vertexSource, std::string_view fragmentSource);
    ~ShaderProgram();

    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;
    ShaderProgram(ShaderProgram&& other) noexcept;
    ShaderProgram& operator=(ShaderProgram&& other) noexcept;

    void use() const;
    void set(const char* name, const Mat4& value) const;
    void set(const char* name, Vec3 value) const;
    void set(const char* name, Vec4 value) const;
    void set(const char* name, float value) const;
    void set(const char* name, int value) const;

private:
    gl::GLint location(const char* name) const;

    gl::GLuint id_ = 0;
};

}  // namespace minicad
