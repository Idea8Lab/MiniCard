#include "gl/Gl.hpp"

namespace draft3d::gl {

#define DRAFT3D_GL_DEFINE(ret, name, ...) Pfn##name name = nullptr;
DRAFT3D_GL_FUNCTIONS(DRAFT3D_GL_DEFINE)
#undef DRAFT3D_GL_DEFINE

bool load(ProcLoader loader, std::string& missingFunction) {
#define DRAFT3D_GL_LOAD(ret, name, ...)                             \
    name = reinterpret_cast<Pfn##name>(loader("gl" #name));        \
    if (name == nullptr) {                                          \
        missingFunction = "gl" #name;                               \
        return false;                                               \
    }
    DRAFT3D_GL_FUNCTIONS(DRAFT3D_GL_LOAD)
#undef DRAFT3D_GL_LOAD
    return true;
}

}  // namespace draft3d::gl
