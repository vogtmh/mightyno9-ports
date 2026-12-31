#include "port_internal.h"

#include <SDL.h>

#define MN9_GL_DEFINE(name) __typeof__(mn9_gl##name) mn9_gl##name;
MN9_GL_FUNCTIONS(MN9_GL_DEFINE)
#undef MN9_GL_DEFINE

static void *gl_address(const char *name) {
    void *address = SDL_GL_GetProcAddress(name);
#ifdef _WIN32
    /* Some WGL drivers return non-NULL sentinels for unrecognized names. */
    const uintptr_t value = (uintptr_t)address;
    if (value <= 3 || value == UINTPTR_MAX) {
        HMODULE library = GetModuleHandleW(L"opengl32.dll");
        address = library ? (void *)GetProcAddress(library, name) : NULL;
    }
#endif
    return address;
}

int port_gl_load(void) {
#define MN9_GL_LOAD(name) do { \
        mn9_gl##name = (__typeof__(mn9_gl##name))gl_address("gl" #name); \
        if (!mn9_gl##name) return SDL_SetError("OpenGL driver does not provide gl" #name); \
    } while (0);
    MN9_GL_FUNCTIONS(MN9_GL_LOAD)
#undef MN9_GL_LOAD

    GLint major = 0, minor = 0, profile = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    if (major < MN9_DESKTOP_GL_MAJOR || (major == MN9_DESKTOP_GL_MAJOR && minor < MN9_DESKTOP_GL_MINOR) ||
        !(profile & GL_CONTEXT_CORE_PROFILE_BIT)) {
        const char *version = (const char *)glGetString(GL_VERSION);
        return SDL_SetError("OpenGL %d.%d core is required; found %s", MN9_DESKTOP_GL_MAJOR, MN9_DESKTOP_GL_MINOR,
                            version ? version : "no OpenGL context");
    }
    return 0;
}
