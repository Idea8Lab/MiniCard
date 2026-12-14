#pragma once

#include <cstddef>
#include <string>

#if defined(_WIN32)
#define MINICAD_GLAPI __stdcall
#else
#define MINICAD_GLAPI
#endif

namespace minicad::gl {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLchar = char;
using GLsizeiptr = std::ptrdiff_t;

inline constexpr GLboolean kFalse = 0;
inline constexpr GLboolean kTrue = 1;

inline constexpr GLbitfield kColorBufferBit = 0x4000;
inline constexpr GLbitfield kDepthBufferBit = 0x0100;

inline constexpr GLenum kPoints = 0x0000;
inline constexpr GLenum kLines = 0x0001;
inline constexpr GLenum kTriangles = 0x0004;

inline constexpr GLenum kDepthTest = 0x0B71;
inline constexpr GLenum kBlend = 0x0BE2;
inline constexpr GLenum kCullFace = 0x0B44;
inline constexpr GLenum kMultisample = 0x809D;
inline constexpr GLenum kPolygonOffsetFill = 0x8037;
inline constexpr GLenum kPolygonOffsetLine = 0x2A02;

inline constexpr GLenum kLess = 0x0201;
inline constexpr GLenum kLequal = 0x0203;
inline constexpr GLenum kSrcAlpha = 0x0302;
inline constexpr GLenum kOneMinusSrcAlpha = 0x0303;

inline constexpr GLenum kFrontAndBack = 0x0408;
inline constexpr GLenum kLine = 0x1B01;
inline constexpr GLenum kFill = 0x1B02;

inline constexpr GLenum kRgb = 0x1907;
inline constexpr GLenum kUnsignedByte = 0x1401;
inline constexpr GLenum kPackAlignment = 0x0D05;
inline constexpr GLenum kFloat = 0x1406;
inline constexpr GLenum kUnsignedInt = 0x1405;

inline constexpr GLenum kArrayBuffer = 0x8892;
inline constexpr GLenum kElementArrayBuffer = 0x8893;
inline constexpr GLenum kStaticDraw = 0x88E4;
inline constexpr GLenum kDynamicDraw = 0x88E8;

inline constexpr GLenum kFragmentShader = 0x8B30;
inline constexpr GLenum kVertexShader = 0x8B31;
inline constexpr GLenum kCompileStatus = 0x8B81;
inline constexpr GLenum kLinkStatus = 0x8B82;
inline constexpr GLenum kInfoLogLength = 0x8B84;

#define MINICAD_GL_FUNCTIONS(X)                                                             \
    X(void, Viewport, GLint, GLint, GLsizei, GLsizei)                                       \
    X(void, ClearColor, GLfloat, GLfloat, GLfloat, GLfloat)                                 \
    X(void, Clear, GLbitfield)                                                              \
    X(void, Enable, GLenum)                                                                 \
    X(void, Disable, GLenum)                                                                \
    X(void, DepthFunc, GLenum)                                                              \
    X(void, DepthMask, GLboolean)                                                           \
    X(void, BlendFunc, GLenum, GLenum)                                                      \
    X(void, PolygonMode, GLenum, GLenum)                                                    \
    X(void, PolygonOffset, GLfloat, GLfloat)                                                \
    X(GLenum, GetError, void)                                                               \
    X(GLuint, CreateShader, GLenum)                                                         \
    X(void, ShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*)              \
    X(void, CompileShader, GLuint)                                                          \
    X(void, GetShaderiv, GLuint, GLenum, GLint*)                                            \
    X(void, GetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                           \
    X(void, DeleteShader, GLuint)                                                           \
    X(GLuint, CreateProgram, void)                                                          \
    X(void, AttachShader, GLuint, GLuint)                                                   \
    X(void, LinkProgram, GLuint)                                                            \
    X(void, GetProgramiv, GLuint, GLenum, GLint*)                                           \
    X(void, GetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*)                          \
    X(void, DeleteProgram, GLuint)                                                          \
    X(void, UseProgram, GLuint)                                                             \
    X(GLint, GetUniformLocation, GLuint, const GLchar*)                                     \
    X(void, Uniform1f, GLint, GLfloat)                                                      \
    X(void, Uniform3f, GLint, GLfloat, GLfloat, GLfloat)                                    \
    X(void, Uniform4f, GLint, GLfloat, GLfloat, GLfloat, GLfloat)                           \
    X(void, UniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*)                    \
    X(void, GenVertexArrays, GLsizei, GLuint*)                                              \
    X(void, DeleteVertexArrays, GLsizei, const GLuint*)                                     \
    X(void, BindVertexArray, GLuint)                                                        \
    X(void, GenBuffers, GLsizei, GLuint*)                                                   \
    X(void, DeleteBuffers, GLsizei, const GLuint*)                                          \
    X(void, BindBuffer, GLenum, GLuint)                                                     \
    X(void, BufferData, GLenum, GLsizeiptr, const void*, GLenum)                            \
    X(void, EnableVertexAttribArray, GLuint)                                                \
    X(void, VertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)    \
    X(void, DrawArrays, GLenum, GLint, GLsizei)                                             \
    X(void, DrawElements, GLenum, GLsizei, GLenum, const void*)                             \
    X(void, PixelStorei, GLenum, GLint)                                                     \
    X(void, ReadPixels, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)

#define MINICAD_GL_DECLARE(ret, name, ...)                    \
    using Pfn##name = ret(MINICAD_GLAPI*)(__VA_ARGS__);      \
    extern Pfn##name name;
MINICAD_GL_FUNCTIONS(MINICAD_GL_DECLARE)
#undef MINICAD_GL_DECLARE

using ProcAddress = void (*)();
using ProcLoader = ProcAddress (*)(const char*);

bool load(ProcLoader loader, std::string& missingFunction);

}  // namespace minicad::gl
