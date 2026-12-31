#ifndef MN9_GL_DESKTOP_H
#define MN9_GL_DESKTOP_H

/* Use SDL's GL declarations for the driver ABI without linking an OpenGL import library. */
#define GL_GLEXT_PROTOTYPES 1
#include <SDL_opengl.h>

/* The desktop shaders use GLSL 330 core. */
#define MN9_DESKTOP_GL_MAJOR 3
#define MN9_DESKTOP_GL_MINOR 3

#define MN9_GL_FUNCTIONS(X) \
    X(ActiveTexture) X(AttachShader) X(BindAttribLocation) X(BindBuffer) X(BindFramebuffer) \
    X(BindRenderbuffer) X(BindTexture) X(BindVertexArray) X(BlendEquation) X(BlendFuncSeparate) \
    X(BlitFramebuffer) X(BufferData) X(BufferSubData) X(CheckFramebufferStatus) X(Clear) \
    X(ClearBufferfv) X(ClearColor) X(ClearDepth) X(ClientWaitSync) X(ColorMask) X(CompileShader) \
    X(CompressedTexImage2D) X(CreateProgram) X(CreateShader) X(CullFace) X(DeleteBuffers) \
    X(DeleteFramebuffers) X(DeleteProgram) X(DeleteRenderbuffers) X(DeleteShader) X(DeleteSync) \
    X(DeleteTextures) X(DepthFunc) X(DepthMask) X(Disable) X(DisableVertexAttribArray) X(DrawBuffers) \
    X(DrawElements) X(DrawElementsInstanced) X(Enable) X(EnableVertexAttribArray) X(FenceSync) X(Finish) \
    X(FramebufferRenderbuffer) X(FramebufferTexture2D) X(FrontFace) X(GenBuffers) X(GenFramebuffers) \
    X(GenRenderbuffers) X(GenTextures) X(GenVertexArrays) X(GetBooleanv) X(GetError) \
    X(GetFramebufferAttachmentParameteriv) X(GetIntegerv) X(GetProgramInfoLog) X(GetProgramiv) \
    X(GetShaderInfoLog) X(GetShaderiv) X(GetString) X(GetUniformLocation) X(IsEnabled) X(LinkProgram) \
    X(MapBufferRange) X(PixelStorei) X(PolygonOffset) X(ReadBuffer) X(ReadPixels) X(RenderbufferStorage) \
    X(RenderbufferStorageMultisample) X(Scissor) X(ShaderSource) X(TexImage2D) X(TexParameteri) \
    X(Uniform1f) X(Uniform1fv) X(Uniform1i) X(Uniform2f) X(Uniform2fv) X(Uniform3fv) X(Uniform4fv) \
    X(UniformMatrix4fv) X(UseProgram) X(VertexAttribDivisor) X(VertexAttribPointer) X(Viewport)

#define MN9_GL_DECLARE(name) extern __typeof__(&gl##name) mn9_gl##name;
MN9_GL_FUNCTIONS(MN9_GL_DECLARE)
#undef MN9_GL_DECLARE

int port_gl_load(void);

#define glActiveTexture mn9_glActiveTexture
#define glAttachShader mn9_glAttachShader
#define glBindAttribLocation mn9_glBindAttribLocation
#define glBindBuffer mn9_glBindBuffer
#define glBindFramebuffer mn9_glBindFramebuffer
#define glBindRenderbuffer mn9_glBindRenderbuffer
#define glBindTexture mn9_glBindTexture
#define glBindVertexArray mn9_glBindVertexArray
#define glBlendEquation mn9_glBlendEquation
#define glBlendFuncSeparate mn9_glBlendFuncSeparate
#define glBlitFramebuffer mn9_glBlitFramebuffer
#define glBufferData mn9_glBufferData
#define glBufferSubData mn9_glBufferSubData
#define glCheckFramebufferStatus mn9_glCheckFramebufferStatus
#define glClear mn9_glClear
#define glClearBufferfv mn9_glClearBufferfv
#define glClearColor mn9_glClearColor
#define glClearDepth mn9_glClearDepth
#define glClientWaitSync mn9_glClientWaitSync
#define glColorMask mn9_glColorMask
#define glCompileShader mn9_glCompileShader
#define glCompressedTexImage2D mn9_glCompressedTexImage2D
#define glCreateProgram mn9_glCreateProgram
#define glCreateShader mn9_glCreateShader
#define glCullFace mn9_glCullFace
#define glDeleteBuffers mn9_glDeleteBuffers
#define glDeleteFramebuffers mn9_glDeleteFramebuffers
#define glDeleteProgram mn9_glDeleteProgram
#define glDeleteRenderbuffers mn9_glDeleteRenderbuffers
#define glDeleteShader mn9_glDeleteShader
#define glDeleteSync mn9_glDeleteSync
#define glDeleteTextures mn9_glDeleteTextures
#define glDepthFunc mn9_glDepthFunc
#define glDepthMask mn9_glDepthMask
#define glDisable mn9_glDisable
#define glDisableVertexAttribArray mn9_glDisableVertexAttribArray
#define glDrawBuffers mn9_glDrawBuffers
#define glDrawElements mn9_glDrawElements
#define glDrawElementsInstanced mn9_glDrawElementsInstanced
#define glEnable mn9_glEnable
#define glEnableVertexAttribArray mn9_glEnableVertexAttribArray
#define glFenceSync mn9_glFenceSync
#define glFinish mn9_glFinish
#define glFramebufferRenderbuffer mn9_glFramebufferRenderbuffer
#define glFramebufferTexture2D mn9_glFramebufferTexture2D
#define glFrontFace mn9_glFrontFace
#define glGenBuffers mn9_glGenBuffers
#define glGenFramebuffers mn9_glGenFramebuffers
#define glGenRenderbuffers mn9_glGenRenderbuffers
#define glGenTextures mn9_glGenTextures
#define glGenVertexArrays mn9_glGenVertexArrays
#define glGetBooleanv mn9_glGetBooleanv
#define glGetError mn9_glGetError
#define glGetFramebufferAttachmentParameteriv mn9_glGetFramebufferAttachmentParameteriv
#define glGetIntegerv mn9_glGetIntegerv
#define glGetProgramInfoLog mn9_glGetProgramInfoLog
#define glGetProgramiv mn9_glGetProgramiv
#define glGetShaderInfoLog mn9_glGetShaderInfoLog
#define glGetShaderiv mn9_glGetShaderiv
#define glGetString mn9_glGetString
#define glGetUniformLocation mn9_glGetUniformLocation
#define glIsEnabled mn9_glIsEnabled
#define glLinkProgram mn9_glLinkProgram
#define glMapBufferRange mn9_glMapBufferRange
#define glPixelStorei mn9_glPixelStorei
#define glPolygonOffset mn9_glPolygonOffset
#define glReadBuffer mn9_glReadBuffer
#define glReadPixels mn9_glReadPixels
#define glRenderbufferStorage mn9_glRenderbufferStorage
#define glRenderbufferStorageMultisample mn9_glRenderbufferStorageMultisample
#define glScissor mn9_glScissor
#define glShaderSource mn9_glShaderSource
#define glTexImage2D mn9_glTexImage2D
#define glTexParameteri mn9_glTexParameteri
#define glUniform1f mn9_glUniform1f
#define glUniform1fv mn9_glUniform1fv
#define glUniform1i mn9_glUniform1i
#define glUniform2f mn9_glUniform2f
#define glUniform2fv mn9_glUniform2fv
#define glUniform3fv mn9_glUniform3fv
#define glUniform4fv mn9_glUniform4fv
#define glUniformMatrix4fv mn9_glUniformMatrix4fv
#define glUseProgram mn9_glUseProgram
#define glVertexAttribDivisor mn9_glVertexAttribDivisor
#define glVertexAttribPointer mn9_glVertexAttribPointer
#define glViewport mn9_glViewport

#endif
