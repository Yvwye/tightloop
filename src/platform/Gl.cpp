#include "platform/Gl.h"
#include "core/Log.h"

namespace tl {

#define TL_GL_DEF(ret, name, ...) PFN_##name name = nullptr;
TL_GL_FUNCS(TL_GL_DEF)
#undef TL_GL_DEF

namespace {

template <typename T>
bool LoadProc(T& fn, const char* name) {
    void* addr = reinterpret_cast<void*>(wglGetProcAddress(name));
    if (!addr) {
        addr = reinterpret_cast<void*>(::GetProcAddress(::GetModuleHandleA("opengl32.dll"), name));
    }
    fn = reinterpret_cast<T>(addr);
    if (!fn) {
        Log::Error("Required OpenGL function missing: %s", name);
        return false;
    }
    return true;
}

} // namespace

bool LoadGl() {
#define TL_GL_LOAD(ret, name, ...) if (!LoadProc(name, #name)) return false;
    TL_GL_FUNCS(TL_GL_LOAD)
#undef TL_GL_LOAD

    const GLubyte* ver = glGetString(GL_VERSION);
    Log::Info("OpenGL loaded: %s", ver ? reinterpret_cast<const char*>(ver) : "unknown");
    return true;
}

} // namespace tl
