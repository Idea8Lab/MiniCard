#include "render/Shader.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace minicad {

namespace {

gl::GLuint compile(gl::GLenum stage, std::string_view source) {
    const gl::GLuint shader = gl::CreateShader(stage);
    const gl::GLchar* text = source.data();
    const auto length = static_cast<gl::GLint>(source.size());
    gl::ShaderSource(shader, 1, &text, &length);
    gl::CompileShader(shader);

    gl::GLint ok = 0;
    gl::GetShaderiv(shader, gl::kCompileStatus, &ok);
    if (ok == 0) {
        gl::GLint logLength = 0;
        gl::GetShaderiv(shader, gl::kInfoLogLength, &logLength);
        std::string log(static_cast<std::size_t>(std::max(logLength, 1)), '\0');
        gl::GetShaderInfoLog(shader, logLength, nullptr, log.data());
        gl::DeleteShader(shader);
        throw std::runtime_error(std::string(stage == gl::kVertexShader ? "vertex" : "fragment") +
                                 " shader failed to compile: " + log);
    }
    return shader;
}

}  // namespace

ShaderProgram::ShaderProgram(std::string_view vertexSource, std::string_view fragmentSource) {
    const gl::GLuint vertex = compile(gl::kVertexShader, vertexSource);
    const gl::GLuint fragment = compile(gl::kFragmentShader, fragmentSource);

    id_ = gl::CreateProgram();
    gl::AttachShader(id_, vertex);
    gl::AttachShader(id_, fragment);
    gl::LinkProgram(id_);
    gl::DeleteShader(vertex);
    gl::DeleteShader(fragment);

    gl::GLint ok = 0;
    gl::GetProgramiv(id_, gl::kLinkStatus, &ok);
    if (ok == 0) {
        gl::GLint logLength = 0;
        gl::GetProgramiv(id_, gl::kInfoLogLength, &logLength);
        std::string log(static_cast<std::size_t>(std::max(logLength, 1)), '\0');
        gl::GetProgramInfoLog(id_, logLength, nullptr, log.data());
        gl::DeleteProgram(id_);
        id_ = 0;
        throw std::runtime_error("shader program failed to link: " + log);
    }
}

ShaderProgram::~ShaderProgram() {
    if (id_ != 0) {
        gl::DeleteProgram(id_);
    }
}

ShaderProgram::ShaderProgram(ShaderProgram&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

ShaderProgram& ShaderProgram::operator=(ShaderProgram&& other) noexcept {
    if (this != &other) {
        if (id_ != 0) {
            gl::DeleteProgram(id_);
        }
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}

void ShaderProgram::use() const { gl::UseProgram(id_); }

gl::GLint ShaderProgram::location(const char* name) const { return gl::GetUniformLocation(id_, name); }

void ShaderProgram::set(const char* name, const Mat4& value) const {
    gl::UniformMatrix4fv(location(name), 1, gl::kFalse, value.data());
}

void ShaderProgram::set(const char* name, Vec3 value) const { gl::Uniform3f(location(name), value.x, value.y, value.z); }

void ShaderProgram::set(const char* name, Vec4 value) const {
    gl::Uniform4f(location(name), value.x, value.y, value.z, value.w);
}

void ShaderProgram::set(const char* name, float value) const { gl::Uniform1f(location(name), value); }

void ShaderProgram::set(const char* name, int value) const { gl::Uniform1i(location(name), value); }

}  // namespace minicad
