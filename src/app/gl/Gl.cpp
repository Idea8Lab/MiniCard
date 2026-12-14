#include "gl/Gl.hpp"

namespace minicad::gl {

#define MINICAD_GL_DEFINE(ret, name, ...) Pfn##name name = nullptr;
MINICAD_GL_FUNCTIONS(MINICAD_GL_DEFINE)
#undef MINICAD_GL_DEFINE

bool load(ProcLoader loader, std::string& missingFunction) {
#define MINICAD_GL_LOAD(ret, name, ...)                             \
    name = reinterpret_cast<Pfn##name>(loader("gl" #name));        \
    if (name == nullptr) {                                          \
        missingFunction = "gl" #name;                               \
        return false;                                               \
    }
    MINICAD_GL_FUNCTIONS(MINICAD_GL_LOAD)
#undef MINICAD_GL_LOAD
    return true;
}

}  // namespace minicad::gl
