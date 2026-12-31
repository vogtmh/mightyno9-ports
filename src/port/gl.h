#ifndef MN9_PORT_GL_H
#define MN9_PORT_GL_H
#if defined(__ANDROID__)
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#define MN9_GLES 1
#elif defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#define MN9_GLES 0
#elif defined(MN9_PORTABLE_DESKTOP)
#include "gl_desktop.h"
#define MN9_GLES 0
#else
#error "unsupported platform"
#endif
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
#endif
