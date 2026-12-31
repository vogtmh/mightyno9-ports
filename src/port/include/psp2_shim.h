#ifndef MN9_PSP2_SHIM_H
#define MN9_PSP2_SHIM_H
/* The subset of the Vita SDK the game uses (GXM, kernel, ctrl, audio, power, io), implemented on SDL2 and OpenGL ES 3
   (Android) / OpenGL 3.2 core (macOS development build) in src/port/. Names, types and semantics follow the Vita SDK
   so the game code stays close to the Vita port; only what the game calls exists. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int SceUID;
typedef unsigned int SceSize;
typedef unsigned int SceUInt;
typedef unsigned int SceUInt32;
typedef int64_t SceOff;
typedef int SceMode;

/* ---- kernel ---- */
typedef enum {
    SCE_KERNEL_MEMBLOCK_TYPE_USER_RW = 0x0c20d060,
    SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW = 0x09408060,
    SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_NC_RW = 0x0c80d060
} SceKernelMemBlockType;

typedef struct {
    SceSize size;
    SceSize size_user;
    SceSize size_cdram;
    SceSize size_phycont;
} SceKernelFreeMemorySizeInfo;

enum { SCE_KERNEL_CPU_MASK_USER_0 = 0x10000, SCE_KERNEL_CPU_MASK_USER_1 = 0x20000, SCE_KERNEL_CPU_MASK_USER_2 = 0x40000 };
enum { SCE_KERNEL_POWER_TICK_DEFAULT = 0, SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING = 4 };

typedef int (*SceKernelThreadEntry)(SceSize args, void *argp);

SceUID sceKernelAllocMemBlock(const char *name, SceKernelMemBlockType type, SceSize size, void *opt);
int sceKernelGetMemBlockBase(SceUID uid, void **base);
int sceKernelFreeMemBlock(SceUID uid);
int sceKernelGetFreeMemorySize(SceKernelFreeMemorySizeInfo *info);
uint64_t sceKernelGetProcessTimeWide(void);
SceUID sceKernelCreateThread(const char *name, SceKernelThreadEntry entry, int priority, SceSize stack, SceUInt attr,
                             int cpu_mask, const void *opt);
int sceKernelStartThread(SceUID thread, SceSize args, void *argp);
int sceKernelWaitThreadEnd(SceUID thread, int *status, SceUInt *timeout);
int sceKernelDeleteThread(SceUID thread);
SceUID sceKernelGetThreadId(void);
int sceKernelGetThreadCpuAffinityMask(SceUID thread);
SceUID sceKernelCreateSema(const char *name, SceUInt attr, int init, int max, void *opt);
int sceKernelWaitSema(SceUID sema, int count, SceUInt *timeout);
int sceKernelSignalSema(SceUID sema, int count);
SceUID sceKernelCreateMutex(const char *name, SceUInt attr, int init, void *opt);
int sceKernelLockMutex(SceUID mutex, int count, SceUInt *timeout);
int sceKernelUnlockMutex(SceUID mutex, int count);
int sceKernelPowerTick(int type);
int sceKernelExitProcess(int status);
int sceIoMkdir(const char *path, SceMode mode);

/* ---- power ---- */
int scePowerSetArmClockFrequency(int mhz);
int scePowerSetBusClockFrequency(int mhz);
int scePowerSetGpuClockFrequency(int mhz);
int scePowerSetGpuXbarClockFrequency(int mhz);

/* ---- ctrl ---- */
enum {
    SCE_CTRL_SELECT = 0x000001, SCE_CTRL_START = 0x000008, SCE_CTRL_UP = 0x000010, SCE_CTRL_RIGHT = 0x000020,
    SCE_CTRL_DOWN = 0x000040, SCE_CTRL_LEFT = 0x000080, SCE_CTRL_LTRIGGER = 0x000100, SCE_CTRL_RTRIGGER = 0x000200,
    SCE_CTRL_TRIANGLE = 0x001000, SCE_CTRL_CIRCLE = 0x002000, SCE_CTRL_CROSS = 0x004000, SCE_CTRL_SQUARE = 0x008000
};
enum { SCE_CTRL_MODE_DIGITAL = 0, SCE_CTRL_MODE_ANALOG = 1 };
typedef struct {
    uint64_t timeStamp;
    unsigned int buttons;
    unsigned char lx, ly, rx, ry;
    uint8_t reserved[16];
} SceCtrlData;
int sceCtrlSetSamplingMode(int mode);
int sceCtrlPeekBufferPositive(int port, SceCtrlData *pad, int count);

/* ---- audio ---- */
enum { SCE_AUDIO_OUT_PORT_TYPE_MAIN = 0 };
enum { SCE_AUDIO_OUT_MODE_MONO = 0, SCE_AUDIO_OUT_MODE_STEREO = 1 };
enum { SCE_AUDIO_VOLUME_FLAG_L_CH = 1, SCE_AUDIO_VOLUME_FLAG_R_CH = 2 };
#define SCE_AUDIO_VOLUME_0DB 0x8000
int sceAudioOutOpenPort(int type, int len, int freq, int mode);
int sceAudioOutSetVolume(int port, int flags, int *vol);
int sceAudioOutOutput(int port, const void *buf);

/* ---- gxm ---- */
typedef struct SceGxmContext SceGxmContext;
typedef struct SceGxmShaderPatcher SceGxmShaderPatcher;
typedef struct SceGxmRenderTarget SceGxmRenderTarget;
typedef struct SceGxmVertexProgram SceGxmVertexProgram;
typedef struct SceGxmFragmentProgram SceGxmFragmentProgram;
typedef struct SceGxmProgramParameter SceGxmProgramParameter;
/* A shader: GLSL source (src/shaders_gl.c), compiled on registration. */
typedef struct SceGxmProgram {
    const char *name;
    const char *source;
    int fragment;
} SceGxmProgram;
typedef const SceGxmProgram *SceGxmShaderPatcherId;

/* A handle into the port's texture table (copies alias the same texture); width/height cached. */
typedef struct {
    uint32_t handle;
    uint16_t width, height;
} SceGxmTexture;

typedef enum { SCE_GXM_MULTISAMPLE_NONE = 0, SCE_GXM_MULTISAMPLE_2X = 1, SCE_GXM_MULTISAMPLE_4X = 2 } SceGxmMultisampleMode;
typedef enum { SCE_GXM_CULL_NONE = 0, SCE_GXM_CULL_CW = 1, SCE_GXM_CULL_CCW = 2 } SceGxmCullMode;
typedef enum {
    SCE_GXM_DEPTH_FUNC_NEVER, SCE_GXM_DEPTH_FUNC_LESS, SCE_GXM_DEPTH_FUNC_EQUAL, SCE_GXM_DEPTH_FUNC_LESS_EQUAL,
    SCE_GXM_DEPTH_FUNC_GREATER, SCE_GXM_DEPTH_FUNC_NOT_EQUAL, SCE_GXM_DEPTH_FUNC_GREATER_EQUAL, SCE_GXM_DEPTH_FUNC_ALWAYS
} SceGxmDepthFunc;
typedef enum { SCE_GXM_DEPTH_WRITE_DISABLED = 0, SCE_GXM_DEPTH_WRITE_ENABLED = 1 } SceGxmDepthWriteMode;
typedef enum { SCE_GXM_BLEND_FUNC_NONE = 0, SCE_GXM_BLEND_FUNC_ADD = 1 } SceGxmBlendFunc;
typedef enum {
    SCE_GXM_BLEND_FACTOR_ZERO, SCE_GXM_BLEND_FACTOR_ONE, SCE_GXM_BLEND_FACTOR_SRC_COLOR,
    SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_COLOR, SCE_GXM_BLEND_FACTOR_SRC_ALPHA, SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    SCE_GXM_BLEND_FACTOR_DST_COLOR, SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_COLOR, SCE_GXM_BLEND_FACTOR_DST_ALPHA,
    SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_ALPHA
} SceGxmBlendFactor;
typedef enum { SCE_GXM_COLOR_MASK_NONE = 0, SCE_GXM_COLOR_MASK_ALL = 15 } SceGxmColorMask;
typedef struct {
    uint8_t colorMask, colorFunc, alphaFunc, colorSrc, colorDst, alphaSrc, alphaDst;
} SceGxmBlendInfo;
typedef enum { SCE_GXM_ATTRIBUTE_FORMAT_U8 = 0, SCE_GXM_ATTRIBUTE_FORMAT_U8N = 1, SCE_GXM_ATTRIBUTE_FORMAT_U16N = 3, SCE_GXM_ATTRIBUTE_FORMAT_F32 = 9 } SceGxmAttributeFormat;
typedef struct {
    unsigned short streamIndex;
    unsigned short offset;
    uint8_t format;
    unsigned char componentCount;
    unsigned short regIndex;
} SceGxmVertexAttribute;
typedef enum { SCE_GXM_INDEX_SOURCE_INDEX_16BIT = 0, SCE_GXM_INDEX_SOURCE_INSTANCE_16BIT = 2 } SceGxmIndexSource;
typedef struct {
    unsigned short stride;
    unsigned short indexSource;
} SceGxmVertexStream;
typedef enum { SCE_GXM_PRIMITIVE_TRIANGLES = 0, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP = 1 } SceGxmPrimitiveType;
typedef enum { SCE_GXM_INDEX_FORMAT_U16 = 0 } SceGxmIndexFormat;
typedef enum { SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4 = 0 } SceGxmOutputRegisterFormat;
typedef enum { SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT = 0 } SceGxmOutputRegisterSize;
typedef enum { SCE_GXM_REGION_CLIP_NONE = 0, SCE_GXM_REGION_CLIP_OUTSIDE = 2 } SceGxmRegionClipMode;
typedef enum { SCE_GXM_MEMORY_ATTRIB_READ = 1, SCE_GXM_MEMORY_ATTRIB_WRITE = 2, SCE_GXM_MEMORY_ATTRIB_RW = 3 } SceGxmMemoryAttribFlags;
typedef enum {
    SCE_GXM_TEXTURE_FORMAT_UBC1_ABGR = 1, SCE_GXM_TEXTURE_FORMAT_UBC3_ABGR = 3,
    SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR = 8, SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB = 9, SCE_GXM_TEXTURE_FORMAT_U8_1RRR = 10
} SceGxmTextureFormat;
typedef enum { SCE_GXM_TEXTURE_FILTER_POINT = 0, SCE_GXM_TEXTURE_FILTER_LINEAR = 1 } SceGxmTextureFilter;
typedef enum { SCE_GXM_TEXTURE_MIP_FILTER_DISABLED = 0, SCE_GXM_TEXTURE_MIP_FILTER_ENABLED = 1 } SceGxmTextureMipFilter;
typedef enum { SCE_GXM_TEXTURE_ADDR_REPEAT = 0, SCE_GXM_TEXTURE_ADDR_CLAMP = 1 } SceGxmTextureAddrMode;
typedef enum { SCE_GXM_COLOR_FORMAT_A8B8G8R8 = 0 } SceGxmColorFormat;
typedef enum { SCE_GXM_COLOR_SURFACE_LINEAR = 0 } SceGxmColorSurfaceType;
typedef enum { SCE_GXM_COLOR_SURFACE_SCALE_NONE = 0, SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE = 1 } SceGxmColorSurfaceScaleMode;
typedef enum { SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24 = 0 } SceGxmDepthStencilFormat;
typedef enum { SCE_GXM_DEPTH_STENCIL_SURFACE_TILED = 0 } SceGxmDepthStencilSurfaceType;

typedef struct {
    void *base;
    unsigned width, height;
} SceGxmColorSurface;
typedef struct {
    void *base;
} SceGxmDepthStencilSurface;
typedef struct {
    uint32_t flags;
    uint16_t width, height, scenesPerFrame, multisampleMode;
    uint32_t multisampleLocations;
    SceUID driverMemBlock;
} SceGxmRenderTargetParams;
typedef struct {
    volatile unsigned int *address;
    unsigned int value;
} SceGxmNotification;
typedef struct SceGxmSyncObject SceGxmSyncObject;

int sceGxmMapMemory(void *base, SceSize size, SceGxmMemoryAttribFlags attrib);
int sceGxmUnmapMemory(void *base);
int sceGxmFinish(SceGxmContext *ctx);
volatile unsigned int *sceGxmGetNotificationRegion(void);
int sceGxmNotificationWait(const SceGxmNotification *notification);

int sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *patcher, const SceGxmProgram *program,
                                       SceGxmShaderPatcherId *id);
int sceGxmShaderPatcherCreateVertexProgram(SceGxmShaderPatcher *patcher, SceGxmShaderPatcherId id,
                                           const SceGxmVertexAttribute *attributes, unsigned attribute_count,
                                           const SceGxmVertexStream *streams, unsigned stream_count,
                                           SceGxmVertexProgram **out);
int sceGxmShaderPatcherCreateFragmentProgram(SceGxmShaderPatcher *patcher, SceGxmShaderPatcherId id,
                                             SceGxmOutputRegisterFormat format, SceGxmMultisampleMode msaa,
                                             const SceGxmBlendInfo *blend, const SceGxmProgram *vertex,
                                             SceGxmFragmentProgram **out);
const SceGxmProgramParameter *sceGxmProgramFindParameterByName(const SceGxmProgram *program, const char *name);
unsigned sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *parameter);

int sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext *ctx, void **buffer);
int sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext *ctx, void **buffer);
int sceGxmSetUniformDataF(void *buffer, const SceGxmProgramParameter *parameter, unsigned offset, unsigned count,
                          const float *data);
void sceGxmSetVertexProgram(SceGxmContext *ctx, const SceGxmVertexProgram *program);
void sceGxmSetFragmentProgram(SceGxmContext *ctx, const SceGxmFragmentProgram *program);
int sceGxmSetFragmentTexture(SceGxmContext *ctx, unsigned unit, const SceGxmTexture *texture);
int sceGxmSetVertexStream(SceGxmContext *ctx, unsigned stream, const void *data);
int sceGxmDraw(SceGxmContext *ctx, SceGxmPrimitiveType primitive, SceGxmIndexFormat format, const void *indices,
               unsigned count);
/* count is the total over all instances; the index list restarts every `wrap` indices. */
int sceGxmDrawInstanced(SceGxmContext *ctx, SceGxmPrimitiveType primitive, SceGxmIndexFormat format,
                        const void *indices, unsigned count, unsigned wrap);
void sceGxmSetCullMode(SceGxmContext *ctx, SceGxmCullMode mode);
void sceGxmSetFrontDepthFunc(SceGxmContext *ctx, SceGxmDepthFunc func);
void sceGxmSetBackDepthFunc(SceGxmContext *ctx, SceGxmDepthFunc func);
void sceGxmSetFrontDepthWriteEnable(SceGxmContext *ctx, SceGxmDepthWriteMode mode);
void sceGxmSetBackDepthWriteEnable(SceGxmContext *ctx, SceGxmDepthWriteMode mode);
void sceGxmSetFrontDepthBias(SceGxmContext *ctx, int factor, int units);
void sceGxmSetBackDepthBias(SceGxmContext *ctx, int factor, int units);
void sceGxmSetRegionClip(SceGxmContext *ctx, SceGxmRegionClipMode mode, unsigned x0, unsigned y0, unsigned x1,
                         unsigned y1);

int sceGxmTextureSetData(SceGxmTexture *texture, const void *data);
int sceGxmTextureInitLinear(SceGxmTexture *texture, const void *data, SceGxmTextureFormat format, unsigned width,
                            unsigned height, unsigned mips);
int sceGxmTextureInitSwizzled(SceGxmTexture *texture, const void *data, SceGxmTextureFormat format, unsigned width,
                              unsigned height, unsigned mips);
int sceGxmTextureSetMinFilter(SceGxmTexture *texture, SceGxmTextureFilter filter);
int sceGxmTextureSetMagFilter(SceGxmTexture *texture, SceGxmTextureFilter filter);
int sceGxmTextureSetMipFilter(SceGxmTexture *texture, SceGxmTextureMipFilter filter);
int sceGxmTextureSetUAddrMode(SceGxmTexture *texture, SceGxmTextureAddrMode mode);
int sceGxmTextureSetVAddrMode(SceGxmTexture *texture, SceGxmTextureAddrMode mode);
int sceGxmTextureSetLodBias(SceGxmTexture *texture, unsigned int bias);
unsigned sceGxmTextureGetWidth(const SceGxmTexture *texture);
unsigned sceGxmTextureGetHeight(const SceGxmTexture *texture);

int sceGxmColorSurfaceInit(SceGxmColorSurface *surface, SceGxmColorFormat format, SceGxmColorSurfaceType type,
                           SceGxmColorSurfaceScaleMode scale, SceGxmOutputRegisterSize size, unsigned width,
                           unsigned height, unsigned stride, void *data);
int sceGxmDepthStencilSurfaceInit(SceGxmDepthStencilSurface *surface, SceGxmDepthStencilFormat format,
                                  SceGxmDepthStencilSurfaceType type, unsigned stride, void *depth, void *stencil);
int sceGxmCreateRenderTarget(const SceGxmRenderTargetParams *params, SceGxmRenderTarget **target);
int sceGxmDestroyRenderTarget(SceGxmRenderTarget *target);
int sceGxmBeginScene(SceGxmContext *ctx, unsigned flags, SceGxmRenderTarget *target, const void *valid_region,
                     SceGxmSyncObject *vertex_sync, SceGxmSyncObject *fragment_sync, const SceGxmColorSurface *color,
                     const SceGxmDepthStencilSurface *depth);
int sceGxmEndScene(SceGxmContext *ctx, const SceGxmNotification *vertex_notification,
                   const SceGxmNotification *fragment_notification);

/* ---- port extensions (not in the Vita SDK) ---- */
/* Opt in after ColorSurfaceInit and before its first BeginScene. Returns <0 if unavailable;
   BeginScene allocates and validates the unscaled color/depth target, and returns <0 if that fails. */
int sceGxmShimFixedSurface(SceGxmColorSurface *surface);
/* On the GL thread after rendering a fixed surface, synchronously read its texture into at least
   width * height * 4 bytes, as tightly packed RGBA8 rows in native GL order (bottom-up). Returns 0 or <0 on error. */
int port_read_texture_rgba(const SceGxmTexture *texture, uint8_t *pixels, size_t size);
/* Sampleable, same-pixel-size copy of the active GL draw target. Only valid after a successful copy. */
typedef struct {
    SceGxmTexture color, depth;
    unsigned fbo;
} PortSceneSnapshot;
int port_scene_snapshot(PortSceneSnapshot *snapshot);
int port_scene_depth_snapshot(PortSceneSnapshot *snapshot);
void port_scene_snapshot_free(PortSceneSnapshot *snapshot);
#ifdef __APPLE__
/* Desktop GL diagnostics. Scopes cannot nest; the counters must stay alive until collect. */
typedef struct {
    unsigned draws, triangles, queries, timers;
    uint64_t samples, gpu_ns;
} PortDrawWork;
void port_draw_work_begin(PortDrawWork *work, int count_samples);
void port_draw_work_end(void);
/* Read query results after the measured window, or delete them without reading on abort. */
void port_draw_work_collect(int discard);
#endif
/* Whole-frame GPU time for performance tests. From the next frame on, each frame's time is added to *target, which
   must stay alive until port_gpu_time_finish; NULL stops. Returns 0 if the driver has no timer. Not with PortDrawWork. */
typedef struct {
    uint64_t ns;
    unsigned frames;
} PortGpuTime;
int port_gpu_time(PortGpuTime *target);
void port_gpu_time_finish(void);  /* stops, and waits for the results still in flight */
/* The CPU rewrote bytes of mapped GPU memory after mapping: upload them before the next draw that reads them. */
void sceGxmShimDirty(const void *data, size_t size);
/* Deletes the GL texture behind a texture handle (GXM textures are descriptors and need no release). */
void sceGxmShimTextureFree(SceGxmTexture *texture);
/* The writable per-user directory (saves, settings, log, data overrides), with a trailing slash. */
const char *mn9_user_dir(void);
/* Around a loading screen on the GL thread: begin lends the window to the next thread that draws with vita2d
   (0 if the platform cannot; draw a still frame then); end takes it back once that thread has ended. */
int port_loading_begin(void);
void port_loading_end(void);
/* Whether an autopilot.txt drives this run. */
int port_autopilot_active(void);

#ifdef __cplusplus
}
#endif
#endif
