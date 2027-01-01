/* GXM on OpenGL ES 3.0 / OpenGL 3.2 core: vertex and fragment programs are set independently and linked per pair on
   first use, uniforms are applied at draw time by name, mapped memory is mirrored into GL buffers (in full on first
   use, later as sceGxmShimDirty ranges), textures are a handle table so struct copies alias one GL texture, vita2d's
   pool is streamed through a ring buffer. GL calls only happen on the thread that created the context: textures and
   buffers made on loader threads are created lazily. */
#include "port_internal.h"
#include "psp2_shim.h"

#include <SDL.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAME_MAX_COUNT 192
#define PARAMS_MAX 48
#define SHADERS_MAX 144
#define PROGRAMS_MAX 192
#define BLOCKS_MAX 1024
#define TEXTURES_MAX 16384
#define SURFACES_MAX 24
#define UNITS 8
#define SCRATCH_UNIT UNITS
#define STREAMS 4
#define VERTEX_ATTRIBS_MAX 16  /* minimum GL_MAX_VERTEX_ATTRIBS */
#define RING_SIZE (12u << 20)
#define QUAD_INDEX_QUADS 8192

/* ---- GL state cache (every GL binding change goes through it or invalidates it) ---- */
static struct {
    GLuint program, array_buffer, element_buffer, textures[UNITS];
    int blend_key, cull_key, depth_key, write, bias, active_unit;
    GLint scissor[4];
    unsigned enabled_attribs, instanced_attribs;
    const void *attrib_vp;
    GLuint attrib_buffer[STREAMS];
    size_t attrib_offset[STREAMS];
} g_gl;

static void invalidate_gl_state(void) {
    memset(&g_gl, 0, sizeof(g_gl));
    g_gl.blend_key = g_gl.cull_key = g_gl.depth_key = g_gl.write = g_gl.bias = g_gl.active_unit = -1;
    g_gl.scissor[2] = -1;
    g_gl.enabled_attribs = 0;  /* a fresh VAO has every array disabled */
}

/* The attributes (bit per location) that advance per instance instead of per vertex. */
static void set_instanced_attribs(unsigned instanced) {
    const unsigned changed = instanced ^ g_gl.instanced_attribs;
    for (unsigned k = 0; k < VERTEX_ATTRIBS_MAX; k++)
        if (changed >> k & 1) glVertexAttribDivisor(k, instanced >> k & 1);
    g_gl.instanced_attribs = instanced;
}

static void bind_array_buffer(GLuint buffer) {
    if (g_gl.array_buffer != buffer) glBindBuffer(GL_ARRAY_BUFFER, g_gl.array_buffer = buffer);
}

static void bind_element_buffer(GLuint buffer) {
    if (g_gl.element_buffer != buffer) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_gl.element_buffer = buffer);
}

static void use_program(GLuint program) {
    if (g_gl.program != program) glUseProgram(g_gl.program = program);
}

/* Texture uploads bind on a unit the draws never use. */
static void scratch_unit(void) {
    if (g_gl.active_unit != SCRATCH_UNIT) glActiveTexture(GL_TEXTURE0 + (GLenum)(g_gl.active_unit = SCRATCH_UNIT));
}

void port_scratch_unit(void) { scratch_unit(); }

static void bind_texture(int unit, GLuint id) {
    if (g_gl.textures[unit] == id) return;
    if (g_gl.active_unit != unit) glActiveTexture(GL_TEXTURE0 + (GLenum)(g_gl.active_unit = unit));
    glBindTexture(GL_TEXTURE_2D, g_gl.textures[unit] = id);
}

/* ---- names and uniform values ---- */
static char g_names[NAME_MAX_COUNT][32];
static int g_name_count;
static float g_value[NAME_MAX_COUNT][16];
static float *g_array[NAME_MAX_COUNT];  /* vec4 uniform arrays */
static unsigned g_array_floats[NAME_MAX_COUNT], g_array_capacity[NAME_MAX_COUNT];
static uint32_t g_version[NAME_MAX_COUNT], g_version_counter = 1;
static int g_attr_loc[NAME_MAX_COUNT];
static int g_attr_next;

static int name_id(const char *name) {
    for (int i = 0; i < g_name_count; i++)
        if (!strcmp(g_names[i], name)) return i;
    if (g_name_count == NAME_MAX_COUNT) return -1;
    snprintf(g_names[g_name_count], sizeof(g_names[0]), "%s", name);
    g_attr_loc[g_name_count] = -1;
    return g_name_count++;
}

static int set_value(int id, unsigned count, const float *data, int vec4_array) {
    if (id < 0 || !count || (vec4_array ? count % 4 != 0 : count > 16)) return -1;
    if (vec4_array) {
        if (count > g_array_capacity[id]) {
            float *grown = realloc(g_array[id], count * sizeof(float));
            if (!grown) return -1;
            g_array[id] = grown;
            g_array_capacity[id] = count;
        }
        memcpy(g_array[id], data, count * sizeof(float));
        g_array_floats[id] = count;
        g_version[id] = ++g_version_counter;
        return 0;
    }
    g_array_floats[id] = 0;
    memcpy(g_value[id], data, count * sizeof(float));
    g_version[id] = ++g_version_counter;
    return 0;
}

static int attr_location(int id) {
    if (id < 0 || id >= NAME_MAX_COUNT) return -1;
    if (g_attr_loc[id] < 0 && g_attr_next < VERTEX_ATTRIBS_MAX) g_attr_loc[id] = g_attr_next++;
    return g_attr_loc[id];
}

/* ---- shaders ---- */
enum { PARAM_ATTRIBUTE, PARAM_UNIFORM, PARAM_SAMPLER };
struct SceGxmProgramParameter {
    char name[32];
    int16_t id;
    uint8_t kind, floats, vec4_array;
};
typedef struct {
    const SceGxmProgram *program;
    GLuint shader;
    int fragment, count;
    struct SceGxmProgramParameter params[PARAMS_MAX];
} ShaderInfo;
static ShaderInfo *g_shaders[SHADERS_MAX];
static int g_shader_count;

#if MN9_GLES
static const char VERTEX_PRELUDE[] = "#version 300 es\nprecision highp float;\n";
static const char FRAGMENT_PRELUDE[] = "#version 300 es\nprecision mediump float;\nprecision mediump sampler2D;\n";
#else
static const char VERTEX_PRELUDE[] = "#version 330 core\n";
static const char FRAGMENT_PRELUDE[] = "#version 330 core\n";
#endif
/* GXM clip space keeps z in [0, w]; GL's is [-w, w]. uFlipY = -1 renders offscreen targets top row first, as the
   Vita lays them out in memory. */
static const char VERTEX_COMMON[] =
    "uniform float uFlipY;\n"
    "#define FINISH gl_Position = vec4(gl_Position.x, gl_Position.y * uFlipY, 2.0 * gl_Position.z - gl_Position.w, "
    "gl_Position.w)\n";
static const char FRAGMENT_COMMON[] =
    "out vec4 fragColor;\n"
    "#define saturate(x) clamp((x), 0.0, 1.0)\n";

static int type_floats(const char *type) {
    if (!strcmp(type, "float")) return 1;
    if (!strcmp(type, "vec2")) return 2;
    if (!strcmp(type, "vec3")) return 3;
    if (!strcmp(type, "vec4")) return 4;
    if (!strcmp(type, "mat4")) return 16;
    return 0;
}

/* Declarations start a line: "uniform [precision] type name;" and, in vertex shaders, "in [precision] type name;". */
static void parse_params(ShaderInfo *s, const char *source) {
    for (const char *line = source; *line;) {
        const char *declaration = line, *end = strchr(line, '\n');
        const size_t length = end ? (size_t)(end - line) : strlen(line);
        char buffer[160], *words[6];
        int n = 0;
        snprintf(buffer, sizeof(buffer), "%.*s", (int)(length < sizeof(buffer) - 1 ? length : sizeof(buffer) - 1), line);
        char *save = NULL;
        for (char *t = strtok_r(buffer, " \t;[,", &save); t && n < 6; t = strtok_r(NULL, " \t;[,", &save)) words[n++] = t;
        line = end ? end + 1 : line + length;
        if (n < 3) continue;
        const int uniform = !strcmp(words[0], "uniform"), attribute = !s->fragment && !strcmp(words[0], "in");
        if (!uniform && !attribute) continue;
        int k = 1;
        if (!strcmp(words[k], "lowp") || !strcmp(words[k], "mediump") || !strcmp(words[k], "highp")) k++;
        if (k + 1 >= n || s->count == PARAMS_MAX) continue;
        struct SceGxmProgramParameter *p = &s->params[s->count++];
        snprintf(p->name, sizeof(p->name), "%s", words[k + 1]);
        p->id = (int16_t)name_id(p->name);
        p->kind = attribute ? PARAM_ATTRIBUTE : !strcmp(words[k], "sampler2D") ? PARAM_SAMPLER : PARAM_UNIFORM;
        p->floats = (uint8_t)type_floats(words[k]);
        /* A partial bone palette can be smaller than a mat4; use the declaration, not the upload size. */
        const char *suffix = declaration + (words[k + 1] - buffer) + strlen(words[k + 1]);
        const char *limit = declaration + length;
        while (suffix < limit && (*suffix == ' ' || *suffix == '\t')) suffix++;
        p->vec4_array = p->kind == PARAM_UNIFORM && p->floats == 4 && suffix < limit && *suffix == '[';
    }
}

static ShaderInfo *shader_info(const SceGxmProgram *program) {
    if (!program) return NULL;
    for (int i = 0; i < g_shader_count; i++)
        if (g_shaders[i]->program == program) return g_shaders[i];
    if (g_shader_count == SHADERS_MAX || !port_on_gl_thread()) return NULL;
    ShaderInfo *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->program = program;
    s->fragment = program->fragment;
    const char *parts[3] = {program->fragment ? FRAGMENT_PRELUDE : VERTEX_PRELUDE,
                            program->fragment ? FRAGMENT_COMMON : VERTEX_COMMON, program->source};
    size_t total = 1;
    for (int k = 0; k < 3; k++) total += strlen(parts[k]);
    char *full = malloc(total);
    if (!full) {
        free(s);
        return NULL;
    }
    snprintf(full, total, "%s%s%s", parts[0], parts[1], parts[2]);
    parse_params(s, full);
    s->shader = glCreateShader(program->fragment ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
    const char *src = full;
    glShaderSource(s->shader, 1, &src, NULL);
    glCompileShader(s->shader);
    GLint ok = 0;
    glGetShaderiv(s->shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s->shader, sizeof(log), NULL, log);
        port_log("shader %s: compile failed: %s", program->name, log);
        glDeleteShader(s->shader);
        s->shader = 0;
    }
    free(full);
    g_shaders[g_shader_count++] = s;
    return s;
}

typedef struct {
    int16_t id;
    uint8_t floats;
    GLint location;
    uint32_t applied;
} LinkedUniform;
typedef struct {
    const ShaderInfo *vs, *fs;
    GLuint program;
    int count;
    LinkedUniform uniforms[PARAMS_MAX * 2];
} Linked;
static Linked *g_linked[PROGRAMS_MAX];
static int g_linked_count;

static Linked *link_programs(const ShaderInfo *vs, const ShaderInfo *fs) {
    for (int i = 0; i < g_linked_count; i++)
        if (g_linked[i]->vs == vs && g_linked[i]->fs == fs) return g_linked[i];
    if (g_linked_count == PROGRAMS_MAX || !vs->shader || !fs->shader) return NULL;
    Linked *l = calloc(1, sizeof(*l));
    if (!l) return NULL;
    l->vs = vs;
    l->fs = fs;
    l->program = glCreateProgram();
    glAttachShader(l->program, vs->shader);
    glAttachShader(l->program, fs->shader);
    for (int i = 0; i < vs->count; i++)
        if (vs->params[i].kind == PARAM_ATTRIBUTE && attr_location(vs->params[i].id) >= 0)
            glBindAttribLocation(l->program, (GLuint)attr_location(vs->params[i].id), vs->params[i].name);
    glLinkProgram(l->program);
    GLint ok = 0;
    glGetProgramiv(l->program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(l->program, sizeof(log), NULL, log);
        port_log("link %s + %s failed: %s", vs->program->name, fs->program->name, log);
        glDeleteProgram(l->program);
        l->program = 0;
    } else {
        use_program(l->program);
        const ShaderInfo *both[2] = {vs, fs};
        for (int s = 0; s < 2; s++)
            for (int i = 0; i < both[s]->count; i++) {
                const struct SceGxmProgramParameter *p = &both[s]->params[i];
                if (p->kind == PARAM_ATTRIBUTE) continue;
                const GLint location = glGetUniformLocation(l->program, p->name);
                if (location < 0) continue;
                if (p->kind == PARAM_SAMPLER) {
                    glUniform1i(location, p->name[0] == 't' ? atoi(p->name + 1) : 0);
                    continue;
                }
                int seen = 0;
                for (int k = 0; k < l->count; k++) seen |= l->uniforms[k].id == p->id;
                if (!seen) l->uniforms[l->count++] = (LinkedUniform){p->id, p->floats, location, 0};
            }
    }
    g_linked[g_linked_count++] = l;
    return l;
}

struct SceGxmVertexProgram {
    ShaderInfo *vs;
    int count;
    struct {
        GLuint location;
        uint8_t stream, components;
        GLenum type;
        GLboolean normalized;
        uint16_t offset;
    } attributes[VERTEX_ATTRIBS_MAX];
    uint16_t strides[STREAMS];
    unsigned instanced;  /* attribute locations fed by an INSTANCE stream */
};
struct SceGxmFragmentProgram {
    ShaderInfo *fs;
    SceGxmBlendInfo blend;
    int blended;
};

/* ---- mapped memory ---- */
typedef struct {
    uint8_t *base;
    size_t size;
    GLuint buffer;
    size_t lo, hi;  /* dirty range */
} Block;
static Block g_blocks[BLOCKS_MAX];
static int g_block_count;
static SDL_mutex *g_lock;

static int block_index(const void *p) {
    int lo = 0, hi = g_block_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const Block *b = &g_blocks[mid];
        if ((const uint8_t *)p < b->base) hi = mid - 1;
        else if ((const uint8_t *)p >= b->base + b->size) lo = mid + 1;
        else return mid;
    }
    return -1;
}

int sceGxmMapMemory(void *base, SceSize size, SceGxmMemoryAttribFlags attrib) {
    (void)attrib;
    SDL_LockMutex(g_lock);
    if (g_block_count == BLOCKS_MAX) {
        SDL_UnlockMutex(g_lock);
        return -1;
    }
    int at = 0;
    while (at < g_block_count && g_blocks[at].base < (uint8_t *)base) at++;
    memmove(&g_blocks[at + 1], &g_blocks[at], (size_t)(g_block_count - at) * sizeof(Block));
    g_blocks[at] = (Block){base, size, 0, 0, size};
    g_block_count++;
    SDL_UnlockMutex(g_lock);
    return 0;
}

void sceGxmShimDirty(const void *data, size_t size) {
    SDL_LockMutex(g_lock);
    const int k = block_index(data);
    if (k >= 0) {
        Block *b = &g_blocks[k];
        const size_t lo = (size_t)((const uint8_t *)data - b->base);
        size_t hi = lo + size;
        if (hi > b->size) hi = b->size;
        if (b->lo >= b->hi) b->lo = lo, b->hi = hi;
        else {
            if (lo < b->lo) b->lo = lo;
            if (hi > b->hi) b->hi = hi;
        }
    }
    SDL_UnlockMutex(g_lock);
}

/* Uploads pending bytes; returns the GL buffer. GL thread, lock held. */
static uint64_t g_upload_bytes;
static GLuint block_buffer(Block *b) {
    if (!b->buffer) {
        glGenBuffers(1, &b->buffer);
        bind_array_buffer(b->buffer);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)b->size, b->base, GL_DYNAMIC_DRAW);
        b->lo = b->hi = 0;
    } else if (b->lo < b->hi) {
        bind_array_buffer(b->buffer);
        glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)b->lo, (GLsizeiptr)(b->hi - b->lo), b->base + b->lo);
        g_upload_bytes += b->hi - b->lo;
        b->lo = b->hi = 0;
    }
    return b->buffer;
}

/* ---- ring buffer and vita2d pool ---- */
/* Persistently mapped (GL_EXT_buffer_storage) and split into fenced per-frame regions; otherwise orphaned per frame
   and filled with glBufferSubData (macOS: unsynchronized mapping). Mapping per write stalled ~2 ms each on the
   Adreno 610. */
#define RING_FRAMES 3
#ifndef GL_MAP_PERSISTENT_BIT_EXT
#define GL_MAP_PERSISTENT_BIT_EXT 0x0040
#define GL_MAP_COHERENT_BIT_EXT 0x0080
#endif
static GLuint g_ring;
static size_t g_ring_pos, g_ring_start, g_ring_end;
static uint32_t g_ring_generation;
static uint8_t *g_ring_map;
static GLsync g_ring_fences[RING_FRAMES];
static int g_ring_frame;
static uint8_t *g_pool;
static unsigned g_pool_size, g_pool_pos;
typedef struct {
    unsigned offset, size;
    uint32_t generation;  /* ring generation the copy below belongs to */
    size_t ring;
} PoolAlloc;
static PoolAlloc *g_pool_allocs;
static unsigned g_pool_alloc_count, g_pool_alloc_cap;

static void ring_init(void) {
    glGenBuffers(1, &g_ring);
    bind_array_buffer(g_ring);
#if MN9_GLES
    typedef void (*BufferStorage)(GLenum, GLsizeiptr, const void *, GLbitfield);
    const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
    BufferStorage storage = extensions && strstr(extensions, "GL_EXT_buffer_storage")
                                ? (BufferStorage)SDL_GL_GetProcAddress("glBufferStorageEXT") : NULL;
    const GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT_EXT | GL_MAP_COHERENT_BIT_EXT;
    if (storage) {
        storage(GL_ARRAY_BUFFER, RING_SIZE, NULL, flags);
        g_ring_map = glMapBufferRange(GL_ARRAY_BUFFER, 0, RING_SIZE, flags);
    }
#endif
    if (!g_ring_map) glBufferData(GL_ARRAY_BUFFER, RING_SIZE, NULL, GL_STREAM_DRAW);
    port_log("ring: %s", g_ring_map ? "persistent mapping" : "glBufferSubData");
    g_ring_end = RING_SIZE;
}

static void ring_frame_begin(void) {
    g_ring_generation++;
    if (!g_ring_map) {
        bind_array_buffer(g_ring);
        glBufferData(GL_ARRAY_BUFFER, RING_SIZE, NULL, GL_STREAM_DRAW);
        g_ring_pos = 0;
        return;
    }
    g_ring_frame = (g_ring_frame + 1) % RING_FRAMES;
    if (g_ring_fences[g_ring_frame]) {
        glClientWaitSync(g_ring_fences[g_ring_frame], GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ull);
        glDeleteSync(g_ring_fences[g_ring_frame]);
        g_ring_fences[g_ring_frame] = 0;
    }
    g_ring_pos = g_ring_start = (size_t)g_ring_frame * (RING_SIZE / RING_FRAMES);
    g_ring_end = g_ring_start + RING_SIZE / RING_FRAMES;
}

static void ring_frame_end(void) {
    if (!g_ring_map) return;
    if (g_ring_fences[g_ring_frame]) glDeleteSync(g_ring_fences[g_ring_frame]);
    g_ring_fences[g_ring_frame] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}

/* Copies bytes into the ring; returns their offset. */
static unsigned g_ring_writes;
static uint64_t g_ring_us;
/* The main loop owns the sole diagnostics panel/logger. Port counters are
    optional internal samples, never an unconditional second logger. */
static int g_performance;
void port_performance_mode(int mode) { g_performance = mode != 0; }
static char g_shot_path[256];
void port_request_screenshot(const char *path) { snprintf(g_shot_path, sizeof(g_shot_path), "%s", path); }
static size_t ring_write(const void *data, size_t size) {
    if (size > RING_SIZE / RING_FRAMES) return 0;
    const uint64_t started = g_performance ? sceKernelGetProcessTimeWide() : 0;
    g_ring_writes++;
    g_ring_pos = (g_ring_pos + 15) & ~(size_t)15;
    if (g_ring_pos + size > g_ring_end) {
        /* This frame's region is full: let its queued draws finish, then reuse it. */
        if (g_ring_map) glFinish();
        else {
            bind_array_buffer(g_ring);
            glBufferData(GL_ARRAY_BUFFER, RING_SIZE, NULL, GL_STREAM_DRAW);
        }
        g_ring_pos = g_ring_start;
        g_ring_generation++;
    }
    if (g_ring_map) {
        memcpy(g_ring_map + g_ring_pos, data, size);
    } else {
        bind_array_buffer(g_ring);
#ifdef __APPLE__
        /* glBufferSubData between draws stalls on macOS. Unsynchronized is safe: the ring is orphaned before any
           range is reused. */
        void *map = size ? glMapBufferRange(GL_ARRAY_BUFFER, (GLintptr)g_ring_pos, (GLsizeiptr)size,
                                            GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT)
                         : NULL;
        if (map) memcpy(map, data, size);
        if (!map || !glUnmapBuffer(GL_ARRAY_BUFFER))
#endif
            glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)g_ring_pos, (GLsizeiptr)size, data);
    }
    g_upload_bytes += size;
    if (g_performance) g_ring_us += sceKernelGetProcessTimeWide() - started;
    const size_t at = g_ring_pos;
    g_ring_pos += size;
    return at;
}

void *port_pool_alloc(unsigned size, unsigned alignment) {
    if (!alignment) alignment = 1;
    const unsigned at = (g_pool_pos + alignment - 1) / alignment * alignment;
    if (!g_pool || at + size > g_pool_size) return NULL;
    if (g_pool_alloc_count == g_pool_alloc_cap) {
        const unsigned cap = g_pool_alloc_cap ? g_pool_alloc_cap * 2 : 1024;
        PoolAlloc *grown = realloc(g_pool_allocs, cap * sizeof(*grown));
        if (!grown) return NULL;
        g_pool_allocs = grown;
        g_pool_alloc_cap = cap;
    }
    g_pool_allocs[g_pool_alloc_count++] = (PoolAlloc){at, size, 0, 0};
    g_pool_pos = at + size;
    return g_pool + at;
}

void port_pool_skip(unsigned size) {
    g_pool_pos = g_pool_pos + size < g_pool_size ? g_pool_pos + size : g_pool_size;
}

/* Where a pointer's bytes are in GL: buffer and offset; 0 = not GPU memory. GL thread. */
static GLuint resolve(const void *p, size_t *offset) {
    if (g_pool && (const uint8_t *)p >= g_pool && (const uint8_t *)p < g_pool + g_pool_size) {
        const unsigned at = (unsigned)((const uint8_t *)p - g_pool);
        int lo = 0, hi = (int)g_pool_alloc_count - 1;
        while (lo <= hi) {
            const int mid = (lo + hi) / 2;
            PoolAlloc *a = &g_pool_allocs[mid];
            if (at < a->offset) hi = mid - 1;
            else if (at >= a->offset + a->size) lo = mid + 1;
            else {
                if (a->generation != g_ring_generation) {
                    a->ring = ring_write(g_pool + a->offset, a->size);
                    a->generation = g_ring_generation;
                }
                *offset = a->ring + (at - a->offset);
                return g_ring;
            }
        }
        return 0;
    }
    SDL_LockMutex(g_lock);
    const int k = block_index(p);
    GLuint buffer = 0;
    if (k >= 0) {
        buffer = block_buffer(&g_blocks[k]);
        *offset = (size_t)((const uint8_t *)p - g_blocks[k].base);
    }
    SDL_UnlockMutex(g_lock);
    return buffer;
}

/* ---- textures ---- */
typedef struct {
    GLuint id;
    uint32_t generation;
    int used;
    const uint8_t *data;   /* pending upload */
    uint8_t *owner;        /* mapped block the texels live in: the texture dies with it */
    void *alias;           /* colour surface base */
    uint16_t width, height;
    uint8_t format, mips, linear, dirty;
    uint8_t min, mag, mip, u, v;
} Tex;
static Tex g_textures[TEXTURES_MAX];
static int g_texture_scan;  /* first possibly free entry */
static int g_s3tc;
static GLuint g_white;

typedef struct {
    void *base;
    unsigned width, height;
    GLuint fbo, texture, depth;
    int fixed_pixels, begun;
} Surface;
static Surface g_surfaces[SURFACES_MAX];
static int g_render_w = PORT_VIEW_W, g_render_h = PORT_VIEW_H;

void port_render_size(int *w, int *h) {
    *w = g_render_w;
    *h = g_render_h;
}

static int render_width(int logical) { return port_scaled_extent(logical, g_render_w, PORT_VIEW_W); }
static int render_height(int logical) { return port_scaled_extent(logical, g_render_h, PORT_VIEW_H); }

GLuint port_white_texture(void) { return g_white; }

static Tex *texture_entry(uint32_t handle) {
    const uint32_t index = (handle & 0xFFFFFu) - 1;
    if (!handle || index >= TEXTURES_MAX) return NULL;
    Tex *t = &g_textures[index];
    return t->used && t->generation == handle >> 20 ? t : NULL;
}

static size_t mip_bytes(int format, unsigned w, unsigned h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (format == SCE_GXM_TEXTURE_FORMAT_UBC1_ABGR || format == SCE_GXM_TEXTURE_FORMAT_UBC3_ABGR)
        return (size_t)((w + 3) / 4) * ((h + 3) / 4) * (format == SCE_GXM_TEXTURE_FORMAT_UBC1_ABGR ? 8 : 16);
    return (size_t)w * h * (format == SCE_GXM_TEXTURE_FORMAT_U8_1RRR ? 1 : format == SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB ? 2 : 4);
}

static void rgb565(uint16_t c, uint8_t out[4]) {
    out[0] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
    out[1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
    out[2] = (uint8_t)((c & 31) * 255 / 31);
    out[3] = 255;
}

/* DXT1/DXT5 blocks -> RGBA8 (for GPUs without S3TC). */
static void decode_dxt(const uint8_t *src, int dxt5, unsigned w, unsigned h, uint8_t *out) {
    const unsigned bw = (w + 3) / 4, bh = (h + 3) / 4;
    for (unsigned by = 0; by < bh; by++)
        for (unsigned bx = 0; bx < bw; bx++, src += dxt5 ? 16 : 8) {
            const uint8_t *color = dxt5 ? src + 8 : src;
            uint8_t alpha[8];
            uint64_t alpha_bits = 0;
            if (dxt5) {
                alpha[0] = src[0];
                alpha[1] = src[1];
                for (int k = 2; k < 8; k++)
                    alpha[k] = alpha[0] > alpha[1] ? (uint8_t)(((8 - k) * alpha[0] + (k - 1) * alpha[1]) / 7)
                               : k < 6         ? (uint8_t)(((6 - k) * alpha[0] + (k - 1) * alpha[1]) / 5)
                               : k == 6        ? 0 : 255;
                for (int k = 0; k < 6; k++) alpha_bits |= (uint64_t)src[2 + k] << (8 * k);
            }
            const uint16_t c0 = (uint16_t)(color[0] | color[1] << 8), c1 = (uint16_t)(color[2] | color[3] << 8);
            uint8_t palette[4][4];
            rgb565(c0, palette[0]);
            rgb565(c1, palette[1]);
            const int four = c0 > c1 || dxt5;
            for (int k = 0; k < 3; k++) {
                palette[2][k] = four ? (uint8_t)((2 * palette[0][k] + palette[1][k]) / 3)
                                     : (uint8_t)((palette[0][k] + palette[1][k]) / 2);
                palette[3][k] = four ? (uint8_t)((palette[0][k] + 2 * palette[1][k]) / 3) : 0;
            }
            palette[2][3] = 255;
            palette[3][3] = four ? 255 : 0;
            const uint32_t bits = (uint32_t)(color[4] | color[5] << 8 | color[6] << 16 | (uint32_t)color[7] << 24);
            for (unsigned y = 0; y < 4; y++)
                for (unsigned x = 0; x < 4; x++) {
                    const unsigned px = bx * 4 + x, py = by * 4 + y;
                    if (px >= w || py >= h) continue;
                    const unsigned k = y * 4 + x;
                    uint8_t *o = out + ((size_t)py * w + px) * 4;
                    memcpy(o, palette[(bits >> (2 * k)) & 3], 4);
                    if (dxt5) o[3] = alpha[(alpha_bits >> (3 * k)) & 7];
                }
        }
}

/* Sampler state of the texture bound to the active unit. */
static void texture_params(Tex *t) {
    const int mipped = t->mips > 1;
    const GLint min = t->min == SCE_GXM_TEXTURE_FILTER_POINT ? (mipped ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST)
                      : !mipped ? GL_LINEAR
                      : t->mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, t->mag == SCE_GXM_TEXTURE_FILTER_POINT ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, t->u == SCE_GXM_TEXTURE_ADDR_CLAMP ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, t->v == SCE_GXM_TEXTURE_ADDR_CLAMP ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    t->dirty = 0;
}

/* GL thread, lock held. */
static void texture_upload(Tex *t) {
    scratch_unit();
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const int dxt = t->format == SCE_GXM_TEXTURE_FORMAT_UBC1_ABGR || t->format == SCE_GXM_TEXTURE_FORMAT_UBC3_ABGR;
    /* GXM linear textures pad rows to 8 texels. */
    const int padded = t->linear && !dxt && (t->width & 7);
    if (padded) {
        t->mips = 1;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)((t->width + 7) & ~7u));
    }
    uint8_t *scratch = dxt && !g_s3tc ? malloc((size_t)t->width * t->height * 4) : NULL;
    const uint8_t *p = t->data;
    unsigned levels = 0;
    for (unsigned m = 0; m < t->mips; m++) {
        const unsigned w = t->width >> m ? t->width >> m : 1, h = t->height >> m ? t->height >> m : 1;
        const size_t bytes = mip_bytes(t->format, w, h);
        if (dxt && g_s3tc) {
            glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)m,
                                   t->format == SCE_GXM_TEXTURE_FORMAT_UBC1_ABGR ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
                                                                                : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT,
                                   (GLsizei)w, (GLsizei)h, 0, (GLsizei)bytes, p);
        } else if (dxt) {
            if (!scratch) break;
            decode_dxt(p, t->format == SCE_GXM_TEXTURE_FORMAT_UBC3_ABGR, w, h, scratch);
            glTexImage2D(GL_TEXTURE_2D, (GLint)m, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, scratch);
        } else if (t->format == SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB) {
            glTexImage2D(GL_TEXTURE_2D, (GLint)m, GL_RGB565, (GLsizei)w, (GLsizei)h, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, p);
        } else if (t->format == SCE_GXM_TEXTURE_FORMAT_U8_1RRR) {
            glTexImage2D(GL_TEXTURE_2D, (GLint)m, GL_R8, (GLsizei)w, (GLsizei)h, 0, GL_RED, GL_UNSIGNED_BYTE, p);
        } else {
            glTexImage2D(GL_TEXTURE_2D, (GLint)m, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
        }
        p += bytes;
        levels++;
    }
    free(scratch);
    if (padded) glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    if (t->format == SCE_GXM_TEXTURE_FORMAT_U8_1RRR) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_RED);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
    }
    t->mips = (uint8_t)(levels ? levels : 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, (GLint)t->mips - 1);
    texture_params(t);
    t->data = NULL;
}

static Surface *surface_at(const void *base) {
    for (int i = 0; i < SURFACES_MAX; i++)
        if (g_surfaces[i].base && g_surfaces[i].base == base) return &g_surfaces[i];
    return NULL;
}

static void surface_release_gl(Surface *s) {
    if (s->fbo) glDeleteFramebuffers(1, &s->fbo);
    if (s->texture) glDeleteTextures(1, &s->texture);
    if (s->depth) glDeleteRenderbuffers(1, &s->depth);
    for (int unit = 0; unit < UNITS; unit++)
        if (g_gl.textures[unit] == s->texture) g_gl.textures[unit] = 0;
    s->fbo = s->texture = s->depth = 0;
}

/* GL thread: allocate the surface, keeping the draw framebuffer binding. Resizing supplies the color by blit. */
static int surface_create_at(Surface *s, int w, int h, int init_color) {
    const int checked = s->fixed_pixels || !init_color;
    if (checked) {
        GLint texture_limit = 0, depth_limit = 0, viewport_limit[2] = {0};
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &texture_limit);
        glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &depth_limit);
        glGetIntegerv(GL_MAX_VIEWPORT_DIMS, viewport_limit);
        if (w <= 0 || h <= 0 || w > texture_limit || h > texture_limit || w > depth_limit || h > depth_limit ||
            w > viewport_limit[0] || h > viewport_limit[1]) return -1;
    }
    glGenTextures(1, &s->texture);
    glGenRenderbuffers(1, &s->depth);
    glGenFramebuffers(1, &s->fbo);
    if (checked && (!s->texture || !s->depth || !s->fbo)) {
        surface_release_gl(s);
        return -1;
    }
    scratch_unit();
    glBindTexture(GL_TEXTURE_2D, s->texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindRenderbuffer(GL_RENDERBUFFER, s->depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    const GLenum target = checked ? GL_DRAW_FRAMEBUFFER : GL_FRAMEBUFFER;
    GLint previous = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
    glBindFramebuffer(target, s->fbo);
    glFramebufferTexture2D(target, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s->texture, 0);
    glFramebufferRenderbuffer(target, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s->depth);
    if (checked) {
        const GLenum status = glCheckFramebufferStatus(target);
        /* A complete framebuffer can still be missing an attachment. */
        GLint color_type = GL_NONE, depth_type = GL_NONE;
        if (status == GL_FRAMEBUFFER_COMPLETE) {
            glGetFramebufferAttachmentParameteriv(target, GL_COLOR_ATTACHMENT0,
                                                  GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &color_type);
            glGetFramebufferAttachmentParameteriv(target, GL_DEPTH_ATTACHMENT,
                                                  GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &depth_type);
        }
        if (status != GL_FRAMEBUFFER_COMPLETE || color_type != GL_TEXTURE || depth_type != GL_RENDERBUFFER) {
            glBindFramebuffer(target, (GLuint)previous);
            surface_release_gl(s);
            port_log("%s surface %dx%d framebuffer unavailable (status 0x%x)", s->fixed_pixels ? "fixed" : "scaled",
                     w, h, (unsigned)status);
            return -1;
        }
    }
    if (s->fixed_pixels) {
        /* Initialize the texture even under a depth-only pass, without changing its color state. */
        static const GLfloat black[4] = {0, 0, 0, 1};
        const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
        GLboolean mask[4];
        glGetBooleanv(GL_COLOR_WRITEMASK, mask);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearBufferfv(GL_COLOR, 0, black);
        glColorMask(mask[0], mask[1], mask[2], mask[3]);
        if (scissor) glEnable(GL_SCISSOR_TEST);
    } else if (init_color) {
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);
    }
    glBindFramebuffer(target, (GLuint)previous);
    return 0;
}

static int surface_create(Surface *s) {
    if (s->fbo) return 0;
    const int w = s->fixed_pixels ? (int)s->width : render_width((int)s->width);
    const int h = s->fixed_pixels ? (int)s->height : render_height((int)s->height);
    return surface_create_at(s, w, h, 1);
}

static void surface_destroy(Surface *s) {
    surface_release_gl(s);
    memset(s, 0, sizeof(*s));
}

static int texture_init(SceGxmTexture *texture, const void *data, SceGxmTextureFormat format, unsigned width,
                        unsigned height, unsigned mips, int linear) {
    SDL_LockMutex(g_lock);
    int index = -1;
    for (int i = g_texture_scan; i < TEXTURES_MAX && index < 0; i++)
        if (!g_textures[i].used) index = i;
    if (index < 0) {
        SDL_UnlockMutex(g_lock);
        port_log("texture table full");
        return -1;
    }
    g_texture_scan = index + 1;
    Tex *t = &g_textures[index];
    uint32_t generation = (t->generation + 1) & 0xFFFu;
    if (!generation) generation = 1;
    const int block = block_index(data);
    *t = (Tex){0, generation, 1, data, block >= 0 ? g_blocks[block].base : NULL, NULL, (uint16_t)width,
               (uint16_t)height, (uint8_t)format, (uint8_t)(mips ? mips : 1), (uint8_t)linear, 1,
               SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR, 0, 0, 0};
    if (surface_at(data)) {
        t->alias = (void *)data;
        t->data = NULL;
    }
    texture->handle = (uint32_t)(index + 1) | generation << 20;
    texture->width = (uint16_t)width;
    texture->height = (uint16_t)height;
    if (t->data && port_on_gl_thread()) texture_upload(t);
    SDL_UnlockMutex(g_lock);
    return 0;
}

int sceGxmTextureSetData(SceGxmTexture *texture, const void *data) {
    SDL_LockMutex(g_lock);
    Tex *entry = texture_entry(texture->handle);
    if (entry) entry->data = data;
    SDL_UnlockMutex(g_lock);
    return entry ? 0 : -1;
}

int sceGxmTextureInitLinear(SceGxmTexture *texture, const void *data, SceGxmTextureFormat format, unsigned width,
                            unsigned height, unsigned mips) {
    return texture_init(texture, data, format, width, height, mips, 1);
}
int sceGxmTextureInitSwizzled(SceGxmTexture *texture, const void *data, SceGxmTextureFormat format, unsigned width,
                              unsigned height, unsigned mips) {
    return texture_init(texture, data, format, width, height, mips, 0);
}

#define TEXTURE_SETTER(fn, field, type)                 \
    int fn(SceGxmTexture *texture, type value) {        \
        SDL_LockMutex(g_lock);                          \
        Tex *t = texture_entry(texture->handle);        \
        if (t) t->field = (uint8_t)value, t->dirty = 1; \
        SDL_UnlockMutex(g_lock);                        \
        return t ? 0 : -1;                              \
    }
TEXTURE_SETTER(sceGxmTextureSetMinFilter, min, SceGxmTextureFilter)
TEXTURE_SETTER(sceGxmTextureSetMagFilter, mag, SceGxmTextureFilter)
TEXTURE_SETTER(sceGxmTextureSetMipFilter, mip, SceGxmTextureMipFilter)
TEXTURE_SETTER(sceGxmTextureSetUAddrMode, u, SceGxmTextureAddrMode)
TEXTURE_SETTER(sceGxmTextureSetVAddrMode, v, SceGxmTextureAddrMode)
/* Descriptors share one GL texture per handle; the GLSL programs apply their bias themselves. */
int sceGxmTextureSetLodBias(SceGxmTexture *texture, unsigned int bias) {
    (void)texture, (void)bias;
    return 0;
}

unsigned sceGxmTextureGetWidth(const SceGxmTexture *texture) { return texture->width; }
unsigned sceGxmTextureGetHeight(const SceGxmTexture *texture) { return texture->height; }

static void texture_release(Tex *t, int index) {
    if (t->id) {
        for (int unit = 0; unit < UNITS; unit++)
            if (g_gl.textures[unit] == t->id) g_gl.textures[unit] = 0;
        glDeleteTextures(1, &t->id);
    }
    t->id = 0;
    t->used = 0;
    t->data = NULL;
    if (index < g_texture_scan) g_texture_scan = index;
}

void sceGxmShimTextureFree(SceGxmTexture *texture) {
    SDL_LockMutex(g_lock);
    Tex *t = texture_entry(texture->handle);
    if (t && !t->alias) texture_release(t, (int)(t - g_textures));
    SDL_UnlockMutex(g_lock);
    texture->handle = 0;
}

/* GL id to sample (lazy upload / surface). GL thread, lock held. */
static GLuint texture_gl(uint32_t handle) {
    Tex *t = texture_entry(handle);
    if (!t) return g_white;
    if (t->alias) {
        Surface *s = surface_at(t->alias);
        if (!s) return g_white;
        if (s->fixed_pixels) return s->begun ? s->texture : g_white;
        surface_create(s);
        return s->texture;
    }
    if (t->data) texture_upload(t);
    if (t->dirty && t->id) {
        scratch_unit();
        glBindTexture(GL_TEXTURE_2D, t->id);
        texture_params(t);
    }
    return t->id ? t->id : g_white;
}

int sceGxmUnmapMemory(void *base) {
    SDL_LockMutex(g_lock);
    const int k = block_index(base);
    if (k < 0) {
        SDL_UnlockMutex(g_lock);
        return -1;
    }
    Block *b = &g_blocks[k];
    for (int i = 0; i < TEXTURES_MAX; i++)
        if (g_textures[i].used && g_textures[i].owner == b->base) texture_release(&g_textures[i], i);
    for (int i = 0; i < SURFACES_MAX; i++)
        if (g_surfaces[i].base && (uint8_t *)g_surfaces[i].base >= b->base &&
            (uint8_t *)g_surfaces[i].base < b->base + b->size)
            surface_destroy(&g_surfaces[i]);
    if (b->buffer) {
        if (g_gl.array_buffer == b->buffer) g_gl.array_buffer = 0;
        if (g_gl.element_buffer == b->buffer) g_gl.element_buffer = 0;
        g_gl.attrib_vp = NULL;
        glDeleteBuffers(1, &b->buffer);
    }
    memmove(b, b + 1, (size_t)(g_block_count - k - 1) * sizeof(Block));
    g_block_count--;
    SDL_UnlockMutex(g_lock);
    return 0;
}

/* ---- render targets ---- */
struct SceGxmRenderTarget {
    unsigned width, height;
};

int sceGxmColorSurfaceInit(SceGxmColorSurface *surface, SceGxmColorFormat format, SceGxmColorSurfaceType type,
                           SceGxmColorSurfaceScaleMode scale, SceGxmOutputRegisterSize size, unsigned width,
                           unsigned height, unsigned stride, void *data) {
    (void)format, (void)type, (void)scale, (void)size, (void)stride;
    surface->base = data;
    surface->width = width;
    surface->height = height;
    SDL_LockMutex(g_lock);
    Surface *s = surface_at(data);
    for (int i = 0; i < SURFACES_MAX && !s; i++)
        if (!g_surfaces[i].base) s = &g_surfaces[i];
    if (s && s->base != data) *s = (Surface){.base = data, .width = width, .height = height};
    SDL_UnlockMutex(g_lock);
    return s ? 0 : -1;
}

int sceGxmShimFixedSurface(SceGxmColorSurface *surface) {
    if (!g_lock || !surface || !surface->base || !surface->width || !surface->height ||
        surface->width > INT_MAX || surface->height > INT_MAX) return -1;
    SDL_LockMutex(g_lock);
    Surface *s = surface_at(surface->base);
    const int ok = s && !s->begun && s->width == surface->width && s->height == surface->height;
    if (ok) s->fixed_pixels = 1;
    SDL_UnlockMutex(g_lock);
    return ok ? 0 : -1;
}

int port_read_texture_rgba(const SceGxmTexture *texture, uint8_t *pixels, size_t size) {
    if (!texture || !pixels || !g_lock || !port_on_gl_thread()) return -1;
    const unsigned w = texture->width, h = texture->height;
    if (!w || !h || size / ((size_t)w * 4) < h) return -1;

    SDL_LockMutex(g_lock);
    const Tex *t = texture_entry(texture->handle);
    const Surface *s = t && t->alias ? surface_at(t->alias) : NULL;
    if (!s || !s->fixed_pixels || !s->begun || !s->fbo || !s->texture ||
        t->width != w || t->height != h || s->width != w || s->height != h) {
        SDL_UnlockMutex(g_lock);
        return -1;
    }

    /* Don't attribute a previous rendering error to this readback. */
    for (GLenum error; (error = glGetError()) != GL_NO_ERROR;)
        port_log("GL error before texture readback: 0x%x", (unsigned)error);
    GLint previous_fbo = 0, previous_buffer = GL_COLOR_ATTACHMENT0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previous_fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s->fbo);
    glGetIntegerv(GL_READ_BUFFER, &previous_buffer);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    const GLenum status = glCheckFramebufferStatus(GL_READ_FRAMEBUFFER);
    if (status == GL_FRAMEBUFFER_COMPLETE) {
        static const GLenum pack[] = {GL_PACK_ALIGNMENT, GL_PACK_ROW_LENGTH, GL_PACK_SKIP_ROWS, GL_PACK_SKIP_PIXELS};
        GLint saved[sizeof(pack) / sizeof(pack[0])] = {4}, pack_buffer = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack_buffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        for (size_t i = 0; i < sizeof(pack) / sizeof(pack[0]); i++) {
            glGetIntegerv(pack[i], &saved[i]);
            glPixelStorei(pack[i], i == 0 ? 1 : 0);
        }
        glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        for (size_t i = 0; i < sizeof(pack) / sizeof(pack[0]); i++) glPixelStorei(pack[i], saved[i]);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint)pack_buffer);
    }
    glReadBuffer((GLenum)previous_buffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)previous_fbo);
    const GLenum error = glGetError();
    SDL_UnlockMutex(g_lock);
    if (status != GL_FRAMEBUFFER_COMPLETE || error != GL_NO_ERROR) {
        port_log("texture readback %ux%u failed (status 0x%x, GL error 0x%x)", w, h, (unsigned)status,
                 (unsigned)error);
        return -1;
    }
    return 0;
}

int sceGxmDepthStencilSurfaceInit(SceGxmDepthStencilSurface *surface, SceGxmDepthStencilFormat format,
                                  SceGxmDepthStencilSurfaceType type, unsigned stride, void *depth, void *stencil) {
    (void)format, (void)type, (void)stride, (void)stencil;
    surface->base = depth;
    return 0;
}

int sceGxmCreateRenderTarget(const SceGxmRenderTargetParams *params, SceGxmRenderTarget **target) {
    *target = malloc(sizeof(**target));
    if (!*target) return -1;
    (*target)->width = params->width;
    (*target)->height = params->height;
    return 0;
}

int sceGxmDestroyRenderTarget(SceGxmRenderTarget *target) {
    free(target);
    return 0;
}

/* ---- draw state ---- */
static struct {
    const SceGxmVertexProgram *vp;
    const SceGxmFragmentProgram *fp;
    SceGxmCullMode cull;
    SceGxmDepthFunc depth;
    int write, bias;
    unsigned clip[4];
    uint32_t textures[UNITS];
    const void *streams[STREAMS];
} g_want;

static int g_view_w, g_view_h, g_target_w, g_target_h, g_target_fixed_pixels, g_flip = 1, g_main_scene;
typedef struct {
    GLuint fbo, color, depth, resolve_fbo, resolve_color;
} SceneBuffers;
static SceneBuffers g_scene;
static GLuint g_vao, g_quad_indices;
static int g_samples;
static GLuint g_program_2d;
static GLint g_view_2d, g_flip_2d;
static volatile unsigned int g_notifications[512];

/* Port statistics, logged about once a second (port_stats). */
static struct {
    unsigned frames, draws, draws_2d;
    uint64_t upload_bytes, draw_us, draw_2d_us, present_us, last_us;
} g_stats;

static const GLenum BLEND_FACTORS[10] = {GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA,
                                         GL_ONE_MINUS_SRC_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_DST_ALPHA,
                                         GL_ONE_MINUS_DST_ALPHA};

static void apply_blend(const SceGxmBlendInfo *b) {
    const int key = !b ? 0 : (b->colorMask ? 1 : 2) | (b->colorFunc != SCE_GXM_BLEND_FUNC_NONE) << 2 |
                                 b->colorSrc << 4 | b->colorDst << 8 | b->alphaSrc << 12 | b->alphaDst << 16;
    if (key == g_gl.blend_key) return;
    g_gl.blend_key = key;
    const GLboolean mask = !b || b->colorMask;
    glColorMask(mask, mask, mask, mask);
    if (b && b->colorFunc != SCE_GXM_BLEND_FUNC_NONE) {
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(BLEND_FACTORS[b->colorSrc], BLEND_FACTORS[b->colorDst], BLEND_FACTORS[b->alphaSrc],
                            BLEND_FACTORS[b->alphaDst]);
    } else {
        glDisable(GL_BLEND);
    }
}

static void apply_cull(SceGxmCullMode cull) {
    const int key = (int)cull | (g_flip < 0) << 4;
    if (key == g_gl.cull_key) return;
    g_gl.cull_key = key;
    if (cull == SCE_GXM_CULL_NONE) {
        glDisable(GL_CULL_FACE);
        return;
    }
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    /* CW culls clockwise triangles (front = CCW); a flipped target mirrors the winding. */
    glFrontFace((cull == SCE_GXM_CULL_CW) != (g_flip < 0) ? GL_CCW : GL_CW);
}

static void apply_depth(SceGxmDepthFunc func, int write, int bias) {
    static const GLenum funcs[8] = {GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS};
    if ((int)func != g_gl.depth_key) glDepthFunc(funcs[g_gl.depth_key = (int)func]);
    if (write != g_gl.write) glDepthMask((GLboolean)(g_gl.write = write));
    if (bias != g_gl.bias) {
        g_gl.bias = bias;
        if (bias) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(0.0f, (float)bias);
        } else {
            glDisable(GL_POLYGON_OFFSET_FILL);
        }
    }
}

static void apply_scissor(const unsigned clip[4]) {
    GLint x0 = (GLint)clip[0], y0 = (GLint)clip[1], x1 = (GLint)clip[2] + 1, y1 = (GLint)clip[3] + 1;
    if (x1 > g_target_w) x1 = g_target_w;
    if (y1 > g_target_h) y1 = g_target_h;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    int height = g_target_h;
    if (!g_target_fixed_pixels) {
        const int width = render_width(g_target_w);
        height = render_height(g_target_h);
        x0 = x0 * width / g_target_w;
        x1 = (x1 * width + g_target_w - 1) / g_target_w;
        y0 = y0 * height / g_target_h;
        y1 = (y1 * height + g_target_h - 1) / g_target_h;
    }
    const GLint s[4] = {x0, g_flip < 0 ? y0 : height - y1, x1 - x0, y1 - y0};
    if (!memcmp(s, g_gl.scissor, sizeof(s))) return;
    memcpy(g_gl.scissor, s, sizeof(s));
    glScissor(s[0], s[1], s[2], s[3]);
}

static void full_clip(void) {
    g_want.clip[0] = g_want.clip[1] = 0;
    g_want.clip[2] = (unsigned)g_target_w - 1;
    g_want.clip[3] = (unsigned)g_target_h - 1;
}

static void bind_target(GLuint fbo, int w, int h, int flip, int fixed_pixels) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, fixed_pixels ? w : render_width(w), fixed_pixels ? h : render_height(h));
    g_target_w = w;
    g_target_h = h;
    g_target_fixed_pixels = fixed_pixels;
    g_flip = flip;
    const float value = (float)flip;
    set_value(name_id("uFlipY"), 1, &value, 0);
    full_clip();
    g_gl.cull_key = -1;
    g_gl.scissor[2] = -1;
    if (fixed_pixels) apply_scissor(g_want.clip);
}

/* Clears colour (optional), depth to reverse-Z far and stencil of the bound target. */
static void clear_target(const float *color) {
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    g_gl.write = 1;
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    g_gl.blend_key = -1;
#if defined(MN9_PORTABLE_DESKTOP)
    glClearDepth(0.0);
#else
    glClearDepthf(0.0f);
#endif
    if (color) glClearColor(color[0], color[1], color[2], color[3]);
    glClear((color ? GL_COLOR_BUFFER_BIT : 0) | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
}

/* ---- GXM entry points ---- */
int sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *patcher, const SceGxmProgram *program,
                                       SceGxmShaderPatcherId *id) {
    (void)patcher;
    const ShaderInfo *s = shader_info(program);
    if (!s || !s->shader) return -1;
    *id = program;
    return 0;
}

const SceGxmProgramParameter *sceGxmProgramFindParameterByName(const SceGxmProgram *program, const char *name) {
    ShaderInfo *s = shader_info(program);
    for (int i = 0; s && i < s->count; i++)
        if (!strcmp(s->params[i].name, name)) return &s->params[i];
    return NULL;
}

unsigned sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *parameter) {
    return parameter ? (unsigned)parameter->id : 0;
}

int sceGxmShaderPatcherCreateVertexProgram(SceGxmShaderPatcher *patcher, SceGxmShaderPatcherId id,
                                           const SceGxmVertexAttribute *attributes, unsigned attribute_count,
                                           const SceGxmVertexStream *streams, unsigned stream_count,
                                           SceGxmVertexProgram **out) {
    (void)patcher;
    ShaderInfo *s = shader_info(id);
    if (!s || !s->shader || attribute_count > VERTEX_ATTRIBS_MAX || stream_count > STREAMS) return -1;
    SceGxmVertexProgram *vp = calloc(1, sizeof(*vp));
    if (!vp) return -1;
    vp->vs = s;
    vp->count = (int)attribute_count;
    for (unsigned i = 0; i < attribute_count; i++) {
        const SceGxmVertexAttribute *a = &attributes[i];
        const int location = attr_location(a->regIndex);
        if (location < 0 || a->streamIndex >= stream_count) {
            free(vp);
            return -1;
        }
        vp->attributes[i].location = (GLuint)location;
        vp->attributes[i].stream = (uint8_t)a->streamIndex;
        vp->attributes[i].components = a->componentCount;
        vp->attributes[i].offset = a->offset;
        vp->attributes[i].type = a->format == SCE_GXM_ATTRIBUTE_FORMAT_U8N || a->format == SCE_GXM_ATTRIBUTE_FORMAT_U8 ? GL_UNSIGNED_BYTE
                                 : a->format == SCE_GXM_ATTRIBUTE_FORMAT_U16N ? GL_UNSIGNED_SHORT : GL_FLOAT;
        if (streams[a->streamIndex].indexSource == SCE_GXM_INDEX_SOURCE_INSTANCE_16BIT) vp->instanced |= 1u << location;
        vp->attributes[i].normalized = a->format != SCE_GXM_ATTRIBUTE_FORMAT_F32 && a->format != SCE_GXM_ATTRIBUTE_FORMAT_U8;
    }
    for (unsigned i = 0; i < stream_count; i++) vp->strides[i] = streams[i].stride;
    *out = vp;
    return 0;
}

int sceGxmShaderPatcherCreateFragmentProgram(SceGxmShaderPatcher *patcher, SceGxmShaderPatcherId id,
                                             SceGxmOutputRegisterFormat format, SceGxmMultisampleMode msaa,
                                             const SceGxmBlendInfo *blend, const SceGxmProgram *vertex,
                                             SceGxmFragmentProgram **out) {
    (void)patcher, (void)format, (void)msaa;
    ShaderInfo *s = shader_info(id);
    const ShaderInfo *v = shader_info(vertex);
    if (!s || !s->shader || !v || !v->shader) return -1;
    const Linked *l = link_programs(v, s);
    if (!l || !l->program) return -1;
    SceGxmFragmentProgram *fp = calloc(1, sizeof(*fp));
    if (!fp) return -1;
    fp->fs = s;
    fp->blended = blend != NULL;
    if (blend) fp->blend = *blend;
    *out = fp;
    return 0;
}

static char g_vertex_token, g_fragment_token;
int sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext *ctx, void **buffer) {
    (void)ctx;
    *buffer = &g_vertex_token;
    return 0;
}
int sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext *ctx, void **buffer) {
    (void)ctx;
    *buffer = &g_fragment_token;
    return 0;
}
int sceGxmSetUniformDataF(void *buffer, const SceGxmProgramParameter *parameter, unsigned offset, unsigned count,
                          const float *data) {
    (void)buffer;
    if (!parameter || offset) return -1;
    return set_value(parameter->id, count, data, parameter->vec4_array);
}

void sceGxmSetVertexProgram(SceGxmContext *ctx, const SceGxmVertexProgram *program) {
    (void)ctx;
    g_want.vp = program;
}
void sceGxmSetFragmentProgram(SceGxmContext *ctx, const SceGxmFragmentProgram *program) {
    (void)ctx;
    g_want.fp = program;
}
int sceGxmSetFragmentTexture(SceGxmContext *ctx, unsigned unit, const SceGxmTexture *texture) {
    (void)ctx;
    if (unit >= UNITS) return -1;
    g_want.textures[unit] = texture ? texture->handle : 0;
    return 0;
}
int sceGxmSetVertexStream(SceGxmContext *ctx, unsigned stream, const void *data) {
    (void)ctx;
    if (stream >= STREAMS) return -1;
    g_want.streams[stream] = data;
    return 0;
}
void sceGxmSetCullMode(SceGxmContext *ctx, SceGxmCullMode mode) {
    (void)ctx;
    g_want.cull = mode;
}
void sceGxmSetFrontDepthFunc(SceGxmContext *ctx, SceGxmDepthFunc func) {
    (void)ctx;
    g_want.depth = func;
}
void sceGxmSetBackDepthFunc(SceGxmContext *ctx, SceGxmDepthFunc func) { (void)ctx, (void)func; }
void sceGxmSetFrontDepthWriteEnable(SceGxmContext *ctx, SceGxmDepthWriteMode mode) {
    (void)ctx;
    g_want.write = mode == SCE_GXM_DEPTH_WRITE_ENABLED;
}
void sceGxmSetBackDepthWriteEnable(SceGxmContext *ctx, SceGxmDepthWriteMode mode) { (void)ctx, (void)mode; }
void sceGxmSetFrontDepthBias(SceGxmContext *ctx, int factor, int units) {
    (void)ctx, (void)factor;
    g_want.bias = units;
}
void sceGxmSetBackDepthBias(SceGxmContext *ctx, int factor, int units) { (void)ctx, (void)factor, (void)units; }
void sceGxmSetRegionClip(SceGxmContext *ctx, SceGxmRegionClipMode mode, unsigned x0, unsigned y0, unsigned x1,
                         unsigned y1) {
    (void)ctx;
    if (mode == SCE_GXM_REGION_CLIP_NONE) {
        full_clip();
        return;
    }
    g_want.clip[0] = x0, g_want.clip[1] = y0, g_want.clip[2] = x1, g_want.clip[3] = y1;
}

#ifdef __APPLE__
typedef struct {
    GLuint samples, timer;
    unsigned initial_draws;
    PortDrawWork *work;
} DrawWorkQuery;

static PortDrawWork *g_draw_work;
static DrawWorkQuery *g_work_queries;
static unsigned g_work_count, g_work_capacity;
static int g_work_query_open;

void port_draw_work_begin(PortDrawWork *work, int count_samples) {
    g_draw_work = work;
    if (!work) return;
    static GLint samples_bits = -1, timer_bits = -1;
    if (samples_bits < 0) {
        glGetQueryiv(GL_SAMPLES_PASSED, GL_QUERY_COUNTER_BITS, &samples_bits);
        glGetQueryiv(GL_TIME_ELAPSED, GL_QUERY_COUNTER_BITS, &timer_bits);
    }
    if ((!count_samples || samples_bits < 32) && timer_bits <= 0) return;
    if (g_work_count == g_work_capacity) {
        const unsigned capacity = g_work_capacity ? g_work_capacity * 2 : 256;
        DrawWorkQuery *queries = realloc(g_work_queries, capacity * sizeof(*queries));
        if (!queries) return;
        g_work_queries = queries;
        g_work_capacity = capacity;
    }
    DrawWorkQuery q = {.initial_draws = work->draws, .work = work};
    if (count_samples && samples_bits >= 32) glGenQueries(1, &q.samples);
    if (timer_bits > 0) glGenQueries(1, &q.timer);
    if (q.timer) glBeginQuery(GL_TIME_ELAPSED, q.timer);
    if (q.samples) glBeginQuery(GL_SAMPLES_PASSED, q.samples);
    if (!q.samples && !q.timer) return;
    g_work_queries[g_work_count++] = q;
    g_work_query_open = 1;
}

void port_draw_work_end(void) {
    if (g_work_query_open) {
        const DrawWorkQuery *q = &g_work_queries[g_work_count - 1];
        if (q->samples) glEndQuery(GL_SAMPLES_PASSED);
        if (q->timer) glEndQuery(GL_TIME_ELAPSED);
        if (q->initial_draws == q->work->draws) {
            if (q->samples) glDeleteQueries(1, &q->samples);
            if (q->timer) glDeleteQueries(1, &q->timer);
            g_work_count--;
        }
    }
    g_work_query_open = 0;
    g_draw_work = NULL;
}

void port_draw_work_collect(int discard) {
    for (unsigned i = 0; i < g_work_count; i++) {
        const DrawWorkQuery *q = &g_work_queries[i];
        if (!discard && q->samples) {
            GLuint result = 0;
            glGetQueryObjectuiv(q->samples, GL_QUERY_RESULT, &result);
            q->work->samples += result;
            q->work->queries++;
        }
        if (!discard && q->timer) {
            GLuint64 result = 0;
            glGetQueryObjectui64v(q->timer, GL_QUERY_RESULT, &result);
            q->work->gpu_ns += result;
            q->work->timers++;
        }
        if (q->samples) glDeleteQueries(1, &q->samples);
        if (q->timer) glDeleteQueries(1, &q->timer);
    }
    free(g_work_queries);
    g_work_queries = NULL;
    g_work_count = g_work_capacity = 0;
}
#endif

static int draw(SceGxmPrimitiveType primitive, const void *indices, unsigned count, unsigned instances);

static int submit(SceGxmPrimitiveType primitive, const void *indices, unsigned count, unsigned instances) {
    const SceGxmVertexProgram *vp = g_want.vp;
    const SceGxmFragmentProgram *fp = g_want.fp;
    if (!vp || !fp || !count || !port_on_gl_thread()) return -1;
    const uint64_t started = g_performance ? sceKernelGetProcessTimeWide() : 0;
    const int result = draw(primitive, indices, count, instances);
#ifdef __APPLE__
    if (g_draw_work && result >= 0) {
        g_draw_work->draws++;
        g_draw_work->triangles += instances *
            (primitive == SCE_GXM_PRIMITIVE_TRIANGLE_STRIP ? (count > 2 ? count - 2 : 0) : count / 3);
    }
#endif
    g_stats.draws++;
    if (g_performance) g_stats.draw_us += sceKernelGetProcessTimeWide() - started;
    return result;
}

int sceGxmDraw(SceGxmContext *ctx, SceGxmPrimitiveType primitive, SceGxmIndexFormat format, const void *indices,
               unsigned count) {
    (void)ctx, (void)format;
    return submit(primitive, indices, count, 1);
}

int sceGxmDrawInstanced(SceGxmContext *ctx, SceGxmPrimitiveType primitive, SceGxmIndexFormat format,
                        const void *indices, unsigned count, unsigned wrap) {
    (void)ctx, (void)format;
    if (!wrap || count % wrap) return -1;
    return submit(primitive, indices, wrap, count / wrap);
}

static int draw(SceGxmPrimitiveType primitive, const void *indices, unsigned count, unsigned instances) {
    const SceGxmVertexProgram *vp = g_want.vp;
    const SceGxmFragmentProgram *fp = g_want.fp;
    Linked *l = link_programs(vp->vs, fp->fs);
    if (!l || !l->program) return -1;
    /* Streams first: streaming and uploads rebind GL_ARRAY_BUFFER. */
    GLuint buffers[STREAMS] = {0};
    size_t offsets[STREAMS] = {0};
    unsigned used = 0;
    for (int i = 0; i < vp->count; i++) used |= 1u << vp->attributes[i].stream;
    for (int s = 0; s < STREAMS; s++)
        if ((used >> s & 1) && (!g_want.streams[s] || !(buffers[s] = resolve(g_want.streams[s], &offsets[s]))))
            return -1;
    size_t index_offset = 0;
    const GLuint index_buffer = resolve(indices, &index_offset);
    if (!index_buffer) return -1;
    use_program(l->program);
    for (int i = 0; i < l->count; i++) {
        LinkedUniform *u = &l->uniforms[i];
        if (u->applied == g_version[u->id]) continue;
        u->applied = g_version[u->id];
        const float *v = g_value[u->id];
        if (g_array_floats[u->id]) {
            glUniform4fv(u->location, (GLsizei)(g_array_floats[u->id] / 4), g_array[u->id]);
            continue;
        }
        switch (u->floats) {
        case 1: glUniform1fv(u->location, 1, v); break;
        case 2: glUniform2fv(u->location, 1, v); break;
        case 3: glUniform3fv(u->location, 1, v); break;
        case 16: glUniformMatrix4fv(u->location, 1, GL_FALSE, v); break;
        default: glUniform4fv(u->location, 1, v); break;
        }
    }
    apply_blend(fp->blended ? &fp->blend : NULL);
    apply_cull(g_want.cull);
    apply_depth(g_want.depth, g_want.write, g_want.bias);
    apply_scissor(g_want.clip);
    SDL_LockMutex(g_lock);
    GLuint ids[UNITS];
    for (int unit = 0; unit < UNITS; unit++) ids[unit] = g_want.textures[unit] ? texture_gl(g_want.textures[unit]) : 0;
    SDL_UnlockMutex(g_lock);
    for (int unit = 0; unit < UNITS; unit++)
        if (ids[unit]) bind_texture(unit, ids[unit]);
    int same = g_gl.attrib_vp == vp;
    for (int s = 0; s < STREAMS && same; s++)
        same = !(used >> s & 1) || (g_gl.attrib_buffer[s] == buffers[s] && g_gl.attrib_offset[s] == offsets[s]);
    if (!same) {
        unsigned enabled = 0;
        for (int i = 0; i < vp->count; i++) {
            const int s = vp->attributes[i].stream;
            bind_array_buffer(buffers[s]);
            glVertexAttribPointer(vp->attributes[i].location, vp->attributes[i].components, vp->attributes[i].type,
                                  vp->attributes[i].normalized, vp->strides[s],
                                  (const void *)(uintptr_t)(offsets[s] + vp->attributes[i].offset));
            enabled |= 1u << vp->attributes[i].location;
        }
        for (unsigned k = 0; k < VERTEX_ATTRIBS_MAX; k++) {
            const unsigned bit = 1u << k;
            if ((enabled & bit) && !(g_gl.enabled_attribs & bit)) glEnableVertexAttribArray(k);
            if (!(enabled & bit) && (g_gl.enabled_attribs & bit)) glDisableVertexAttribArray(k);
        }
        set_instanced_attribs(vp->instanced);
        g_gl.enabled_attribs = enabled;
        g_gl.attrib_vp = vp;
        memcpy(g_gl.attrib_buffer, buffers, sizeof(buffers));
        memcpy(g_gl.attrib_offset, offsets, sizeof(offsets));
    }
    bind_element_buffer(index_buffer);
    const GLenum mode = primitive == SCE_GXM_PRIMITIVE_TRIANGLE_STRIP ? GL_TRIANGLE_STRIP : GL_TRIANGLES;
    const void *first = (const void *)(uintptr_t)index_offset;
    if (vp->instanced) glDrawElementsInstanced(mode, (GLsizei)count, GL_UNSIGNED_SHORT, first, (GLsizei)instances);
    else glDrawElements(mode, (GLsizei)count, GL_UNSIGNED_SHORT, first);
    return 0;
}

int sceGxmFinish(SceGxmContext *ctx) {
    (void)ctx;
    return 0;
}

volatile unsigned int *sceGxmGetNotificationRegion(void) { return g_notifications; }
int sceGxmNotificationWait(const SceGxmNotification *notification) {
    (void)notification;
    return 0;
}

int sceGxmBeginScene(SceGxmContext *ctx, unsigned flags, SceGxmRenderTarget *target, const void *valid_region,
                     SceGxmSyncObject *vertex_sync, SceGxmSyncObject *fragment_sync, const SceGxmColorSurface *color,
                     const SceGxmDepthStencilSurface *depth) {
    (void)ctx, (void)flags, (void)target, (void)valid_region, (void)vertex_sync, (void)fragment_sync, (void)depth;
    if (!port_on_gl_thread() || !color) return -1;
    SDL_LockMutex(g_lock);
    Surface *s = surface_at(color->base);
    /* A texture alias may have allocated scaled storage before the opt-in. */
    if (s && s->fixed_pixels && !s->begun) surface_release_gl(s);
    if (!s || surface_create(s) < 0) {
        SDL_UnlockMutex(g_lock);
        return -1;
    }
    s->begun = 1;
    bind_target(s->fbo, (int)s->width, (int)s->height, -1, s->fixed_pixels);
    SDL_UnlockMutex(g_lock);
    g_main_scene = 0;
    clear_target(NULL);
    return 0;
}

int sceGxmEndScene(SceGxmContext *ctx, const SceGxmNotification *vertex_notification,
                   const SceGxmNotification *fragment_notification) {
    (void)ctx;
    if (vertex_notification) *vertex_notification->address = vertex_notification->value;
    if (fragment_notification) *fragment_notification->address = fragment_notification->value;
    if (port_on_gl_thread() && !g_main_scene) {

        bind_target(g_scene.fbo, g_view_w, g_view_h, 1, 0);
        g_main_scene = 1;
    }
    return 0;
}

void port_scene_snapshot_free(PortSceneSnapshot *snapshot) {
    if (snapshot->fbo) glDeleteFramebuffers(1, &snapshot->fbo);
    if (snapshot->color.handle) sceGxmShimTextureFree(&snapshot->color);
    if (snapshot->depth.handle) sceGxmShimTextureFree(&snapshot->depth);
    *snapshot = (PortSceneSnapshot){0};
}

static GLuint snapshot_texture(SceGxmTexture *texture, int w, int h, int depth) {
    if (sceGxmTextureInitLinear(texture, NULL, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, w, h, 0) < 0) return 0;
    SDL_LockMutex(g_lock);
    Tex *t = texture_entry(texture->handle);
    glGenTextures(1, &t->id);
    scratch_unit();
    glBindTexture(GL_TEXTURE_2D, t->id);
    glTexImage2D(GL_TEXTURE_2D, 0, depth ? GL_DEPTH24_STENCIL8 : GL_RGBA8, w, h, 0,
                 depth ? GL_DEPTH_STENCIL : GL_RGBA, depth ? GL_UNSIGNED_INT_24_8 : GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    t->dirty = 0;
    const GLuint id = t->id;
    SDL_UnlockMutex(g_lock);
    return id;
}

static int scene_snapshot(PortSceneSnapshot *snapshot, int copy_color) {
    if (!port_on_gl_thread()) return -1;
    const int w = g_target_fixed_pixels ? g_target_w : render_width(g_target_w);
    const int h = g_target_fixed_pixels ? g_target_h : render_height(g_target_h);
    GLint draw = 0, read = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    if (!draw || w <= 0 || h <= 0 || w > UINT16_MAX || h > UINT16_MAX) return -1;
    if (w != snapshot->depth.width || h != snapshot->depth.height || !!snapshot->color.handle != copy_color)
        port_scene_snapshot_free(snapshot);
    /* Don't attribute a previous rendering error to this copy. */
    for (GLenum error; (error = glGetError()) != GL_NO_ERROR;)
        port_log("GL error before scene snapshot: 0x%x", (unsigned)error);
    GLenum status = GL_FRAMEBUFFER_COMPLETE;
    if (!snapshot->fbo) {
        const GLuint color = copy_color ? snapshot_texture(&snapshot->color, w, h, 0) : 0;
        const GLuint depth = snapshot_texture(&snapshot->depth, w, h, 1);
        glGenFramebuffers(1, &snapshot->fbo);
        if ((copy_color && !color) || !depth || !snapshot->fbo) {
            port_scene_snapshot_free(snapshot);
            return -1;
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, snapshot->fbo);
        if (copy_color) glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
        else {
            const GLenum none = GL_NONE;
            glDrawBuffers(1, &none);
        }
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
        status = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
    }
    if (status == GL_FRAMEBUFFER_COMPLETE) {
        const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
        glDisable(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)draw);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, snapshot->fbo);
        /* Same dimensions and formats, including for a multisampled source. No Y flip:
           the receiver addresses these textures in gl_FragCoord, not GXM surface UV. */
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, (copy_color ? GL_COLOR_BUFFER_BIT : 0) | GL_DEPTH_BUFFER_BIT,
                          GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
        if (scissor) glEnable(GL_SCISSOR_TEST);
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw);
    const GLenum error = glGetError();
    if (status != GL_FRAMEBUFFER_COMPLETE || error != GL_NO_ERROR) {
        port_log("scene snapshot %dx%d unavailable (status 0x%x, GL error 0x%x)", w, h, (unsigned)status,
                 (unsigned)error);
        if (status != GL_FRAMEBUFFER_COMPLETE) port_scene_snapshot_free(snapshot);
        return -1;
    }
    return 0;
}

int port_scene_snapshot(PortSceneSnapshot *snapshot) { return scene_snapshot(snapshot, 1); }
int port_scene_depth_snapshot(PortSceneSnapshot *snapshot) { return scene_snapshot(snapshot, 0); }

/* ---- scene and presentation ---- */
static void scene_buffers_destroy(SceneBuffers *scene) {
    const GLuint fbos[] = {scene->fbo, scene->resolve_fbo};
    const GLuint buffers[] = {scene->color, scene->depth, scene->resolve_color};
    glDeleteFramebuffers(2, fbos);
    glDeleteRenderbuffers(3, buffers);
    *scene = (SceneBuffers){0};
}

/* Allocates a fresh set; the caller sets or restores the framebuffer and renderbuffer bindings. */
static int scene_buffers_create(SceneBuffers *scene, int w, int h, int samples) {
    glGenRenderbuffers(1, &scene->color);
    glGenRenderbuffers(1, &scene->depth);
    glGenFramebuffers(1, &scene->fbo);
    if (!scene->color || !scene->depth || !scene->fbo) goto failed;
    glBindRenderbuffer(GL_RENDERBUFFER, scene->color);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, scene->depth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, scene->fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, scene->color);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, scene->depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) goto failed;
    if (samples) {
        glGenRenderbuffers(1, &scene->resolve_color);
        glGenFramebuffers(1, &scene->resolve_fbo);
        if (!scene->resolve_color || !scene->resolve_fbo) goto failed;
        glBindRenderbuffer(GL_RENDERBUFFER, scene->resolve_color);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, scene->resolve_fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, scene->resolve_color);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) goto failed;
    }
    return 0;

failed:
    port_log("scene framebuffer unavailable (%dx%d, samples %d)", w, h, samples);
    scene_buffers_destroy(scene);
    return -1;
}

#ifdef MN9_DESKTOP_GAME
int port_desktop_resize_scene(int w, int h) {
    if (!g_lock || !port_on_gl_thread() || !g_scene.fbo || !g_main_scene || w <= 0 || h <= 0) return -1;
    if (w == g_render_w && h == g_render_h) return 0;
    GLint renderbuffer_limit = 0, texture_limit = 0, viewport[2] = {0};
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &renderbuffer_limit);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &texture_limit);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, viewport);
    const int limit = SDL_min(renderbuffer_limit, texture_limit);
    if (w > limit || h > limit || w > viewport[0] || h > viewport[1]) return -1;

    SDL_LockMutex(g_lock);
    for (GLenum error; (error = glGetError()) != GL_NO_ERROR;)
        port_log("GL error before scene resize: 0x%x", (unsigned)error);
    GLint draw = 0, read = 0, renderbuffer = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &renderbuffer);
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);

    SceneBuffers scene = {0};
    Surface surfaces[SURFACES_MAX] = {0};
    int ok = scene_buffers_create(&scene, w, h, g_samples) == 0;
    /* Cached feeds/backdrops can be sampled before they are drawn again. Keep their color and alias keys;
       depth is cleared at BeginScene. Stage all replacements so the viewport and storage change together. */
    for (int i = 0; ok && i < SURFACES_MAX; i++) {
        const Surface *s = &g_surfaces[i];
        if (!s->fbo || s->fixed_pixels) continue;
        const int sw = port_scaled_extent((int)s->width, w, PORT_VIEW_W);
        const int sh = port_scaled_extent((int)s->height, h, PORT_VIEW_H);
        const int old_w = render_width((int)s->width), old_h = render_height((int)s->height);
        if (sw == old_w && sh == old_h) continue;
        surfaces[i] = *s;
        surfaces[i].fbo = surfaces[i].texture = surfaces[i].depth = 0;
        ok = surface_create_at(&surfaces[i], sw, sh, 0) == 0;
        if (!ok) break;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s->fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, surfaces[i].fbo);
        glBlitFramebuffer(0, 0, old_w, old_h, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }
    for (GLenum error; (error = glGetError()) != GL_NO_ERROR;) {
        port_log("GL error resizing scene to %dx%d: 0x%x", w, h, (unsigned)error);
        ok = 0;
    }
    if (scissor) glEnable(GL_SCISSOR_TEST);
    glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)renderbuffer);
    if (ok) {
        scene_buffers_destroy(&g_scene);
        g_scene = scene;
        g_render_w = w;
        g_render_h = h;
        for (int i = 0; i < SURFACES_MAX; i++) {
            if (!surfaces[i].fbo) continue;
            surface_release_gl(&g_surfaces[i]);
            g_surfaces[i] = surfaces[i];
        }
        port_scene_resume();
    } else {
        scene_buffers_destroy(&scene);
        for (int i = 0; i < SURFACES_MAX; i++)
            if (surfaces[i].fbo) surface_release_gl(&surfaces[i]);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
    }
    SDL_UnlockMutex(g_lock);
    return ok ? 0 : -1;
}
#endif

static GLuint compile_2d(GLenum type, const char *body) {
    char source[1024];
    snprintf(source, sizeof(source), "%s%s", type == GL_VERTEX_SHADER ? VERTEX_PRELUDE : FRAGMENT_PRELUDE, body);
    const GLuint s = glCreateShader(type);
    const char *src = source;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        port_log("2d shader: %s", log);
    }
    return s;
}

int port_gxm_init(int render_w, int render_h, int msaa_samples) {
    g_lock = SDL_CreateMutex();
    if (!g_lock) return -1;
    g_view_w = PORT_VIEW_W;
    g_view_h = PORT_VIEW_H;
    g_render_w = render_w;
    g_render_h = render_h;
    invalidate_gl_state();
#if MN9_GLES
    const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
    g_s3tc = extensions && strstr(extensions, "GL_EXT_texture_compression_s3tc") != NULL;
#elif defined(MN9_PORTABLE_DESKTOP)
    g_s3tc = SDL_GL_ExtensionSupported("GL_EXT_texture_compression_s3tc");
#else
    g_s3tc = 1;
#endif
    port_log("GL %s / %s / %s; S3TC %s", (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER),
             (const char *)glGetString(GL_VENDOR), g_s3tc ? "yes" : "no (DXT decoded to RGBA8)");
    glGenVertexArrays(1, &g_vao);
    glBindVertexArray(g_vao);
    uint32_t white[64];
    for (int i = 0; i < 64; i++) white[i] = 0xFFFFFFFFu;
    glGenTextures(1, &g_white);
    scratch_unit();
    glBindTexture(GL_TEXTURE_2D, g_white);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    GLint max_samples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
    g_samples = msaa_samples > max_samples ? max_samples : msaa_samples;
    if (g_samples < 2) g_samples = 0;
    if (scene_buffers_create(&g_scene, render_w, render_h, g_samples) < 0) return -1;
    ring_init();
    uint16_t *quads = malloc(QUAD_INDEX_QUADS * 6 * sizeof(uint16_t));
    if (!quads) return -1;
    for (unsigned q = 0; q < QUAD_INDEX_QUADS; q++) {
        static const uint16_t tri[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) quads[q * 6 + k] = (uint16_t)(q * 4 + tri[k]);
    }
    glGenBuffers(1, &g_quad_indices);
    bind_element_buffer(g_quad_indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, QUAD_INDEX_QUADS * 6 * sizeof(uint16_t), quads, GL_STATIC_DRAW);
    free(quads);
    const GLuint vs = compile_2d(GL_VERTEX_SHADER,
        "in vec2 aPos;\nin vec2 aUv;\nin vec4 aColor;\nuniform vec2 uView;\nuniform float uFlip;\n"
        "out vec2 vUv;\nout vec4 vColor;\n"
        "void main() {\n"
        "    gl_Position = vec4(aPos.x * 2.0 / uView.x - 1.0, (1.0 - aPos.y * 2.0 / uView.y) * uFlip, 0.0, 1.0);\n"
        "    vUv = aUv;\n    vColor = aColor;\n}\n");
    const GLuint fs = compile_2d(GL_FRAGMENT_SHADER,
        "in highp vec2 vUv;\nin vec4 vColor;\nuniform sampler2D t0;\nout vec4 fragColor;\n"
        "void main() { fragColor = texture(t0, vUv) * vColor; }\n");
    g_program_2d = glCreateProgram();
    glAttachShader(g_program_2d, vs);
    glAttachShader(g_program_2d, fs);
    glBindAttribLocation(g_program_2d, 0, "aPos");
    glBindAttribLocation(g_program_2d, 1, "aUv");
    glBindAttribLocation(g_program_2d, 2, "aColor");
    glLinkProgram(g_program_2d);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(g_program_2d, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        glGetProgramInfoLog(g_program_2d, sizeof(log), NULL, log);
        port_log("2d shader link: %s", log);
        return -1;
    }
    use_program(g_program_2d);
    glUniform1i(glGetUniformLocation(g_program_2d, "t0"), 0);
    g_view_2d = glGetUniformLocation(g_program_2d, "uView");
    g_flip_2d = glGetUniformLocation(g_program_2d, "uFlip");
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    g_want.depth = SCE_GXM_DEPTH_FUNC_ALWAYS;
    bind_target(g_scene.fbo, g_view_w, g_view_h, 1, 0);
    g_main_scene = 1;
    return 0;
}

int port_pool_init(unsigned size) {
    g_pool = malloc(size);
    g_pool_size = g_pool ? size : 0;
    return g_pool ? 0 : -1;
}

/* ---- whole-frame GPU timer (performance tests) ---- */
#define GPU_TIMERS 8
#if MN9_GLES
#define GPU_TIME_TARGET GL_TIME_ELAPSED_EXT
#else
#define GPU_TIME_TARGET 0x88BF /* GL_TIME_ELAPSED */
#endif
static struct {
    int state, open;  /* state: 0 not looked up, 1 available, -1 unavailable */
    unsigned next, pending;
    GLuint query[GPU_TIMERS];
    PortGpuTime *result[GPU_TIMERS], *target;
    void (*gen)(GLsizei, GLuint *);
    void (*begin)(GLenum, GLuint);
    void (*end)(GLenum);
    void (*get)(GLuint, GLenum, GLuint *);
    void (*get64)(GLuint, GLenum, uint64_t *);
} g_gpu_time;

static void gpu_time_collect(int wait) {
    while (g_gpu_time.pending) {
        const unsigned k = (g_gpu_time.next + GPU_TIMERS - g_gpu_time.pending) % GPU_TIMERS;
        GLuint ready = 0;
        if (!wait) g_gpu_time.get(g_gpu_time.query[k], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!wait && !ready) return;
        uint64_t ns = 0;
        g_gpu_time.get64(g_gpu_time.query[k], GL_QUERY_RESULT, &ns);
#if MN9_GLES
        GLint disjoint = 0;  /* a clock change or suspend makes the pending results meaningless */
        glGetIntegerv(GL_GPU_DISJOINT_EXT, &disjoint);
        if (disjoint) ns = 0;
#endif
        if (ns) {
            g_gpu_time.result[k]->ns += ns;
            g_gpu_time.result[k]->frames++;
        }
        g_gpu_time.pending--;
    }
}

int port_gpu_time(PortGpuTime *target) {
    if (!g_gpu_time.state && target) {
        g_gpu_time.state = -1;
#if MN9_GLES
        const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
        const int supported = extensions && strstr(extensions, "GL_EXT_disjoint_timer_query");
        static const char *const names[] = {"glGenQueriesEXT", "glBeginQueryEXT", "glEndQueryEXT",
                                            "glGetQueryObjectuivEXT", "glGetQueryObjectui64vEXT"};
#else
        const int supported = 1;
        static const char *const names[] = {"glGenQueries", "glBeginQuery", "glEndQuery", "glGetQueryObjectuiv",
                                            "glGetQueryObjectui64v"};
#endif
        void *found[5] = {0};
        for (int i = 0; supported && i < 5; i++) found[i] = SDL_GL_GetProcAddress(names[i]);
        if (found[0] && found[1] && found[2] && found[3] && found[4]) {
            memcpy(&g_gpu_time.gen, &found[0], sizeof(found[0]));
            memcpy(&g_gpu_time.begin, &found[1], sizeof(found[1]));
            memcpy(&g_gpu_time.end, &found[2], sizeof(found[2]));
            memcpy(&g_gpu_time.get, &found[3], sizeof(found[3]));
            memcpy(&g_gpu_time.get64, &found[4], sizeof(found[4]));
            g_gpu_time.gen(GPU_TIMERS, g_gpu_time.query);
            g_gpu_time.state = 1;
        }
        port_log("GPU timer: %s", g_gpu_time.state > 0 ? "available" : "unavailable");
    }
    g_gpu_time.target = g_gpu_time.state > 0 ? target : NULL;
    return g_gpu_time.state > 0;
}

void port_gpu_time_finish(void) {
    g_gpu_time.target = NULL;
    if (g_gpu_time.open) g_gpu_time.end(GPU_TIME_TARGET), g_gpu_time.open = 0;
    gpu_time_collect(1);
}

static void gpu_time_frame_begin(void) {
    if (g_gpu_time.pending) gpu_time_collect(g_gpu_time.pending == GPU_TIMERS);
    if (!g_gpu_time.target || g_gpu_time.open) return;
    g_gpu_time.result[g_gpu_time.next] = g_gpu_time.target;
    g_gpu_time.begin(GPU_TIME_TARGET, g_gpu_time.query[g_gpu_time.next]);
    g_gpu_time.next = (g_gpu_time.next + 1) % GPU_TIMERS;
    g_gpu_time.pending++;
    g_gpu_time.open = 1;
}

static void gpu_time_frame_end(void) {
    if (!g_gpu_time.open) return;
    g_gpu_time.end(GPU_TIME_TARGET);
    g_gpu_time.open = 0;
}

void port_scene_begin(void) {
    gpu_time_frame_begin();
    SDL_LockMutex(g_lock);
    for (int i = 0; i < TEXTURES_MAX; i++)
        if (g_textures[i].used && g_textures[i].data) texture_upload(&g_textures[i]);
    SDL_UnlockMutex(g_lock);
    ring_frame_begin();
    g_pool_pos = 0;
    g_pool_alloc_count = 0;
    bind_target(g_scene.fbo, g_view_w, g_view_h, 1, 0);
    g_main_scene = 1;
}

void port_scene_resume(void) {
    bind_target(g_scene.fbo, g_view_w, g_view_h, 1, 0);
    g_main_scene = 1;
}

void port_scene_end(void) { g_main_scene = 1; }

void port_clear_color(uint32_t c) {
    const float color[4] = {(c & 255) / 255.0f, (c >> 8 & 255) / 255.0f, (c >> 16 & 255) / 255.0f,
                            (c >> 24 & 255) / 255.0f};
    clear_target(color);
}

void port_draw_2d(GLuint texture, const PortVertex2D *vertices, int quads) {
    if (quads <= 0 || !port_on_gl_thread()) return;
    if (quads > QUAD_INDEX_QUADS) quads = QUAD_INDEX_QUADS;
    const uint64_t started = g_performance ? sceKernelGetProcessTimeWide() : 0;
    const size_t at = ring_write(vertices, (size_t)quads * 4 * sizeof(PortVertex2D));
    use_program(g_program_2d);
    glUniform2f(g_view_2d, (float)g_view_w, (float)g_view_h);
    glUniform1f(g_flip_2d, (float)g_flip);
    static const SceGxmBlendInfo alpha = {SCE_GXM_COLOR_MASK_ALL, SCE_GXM_BLEND_FUNC_ADD, SCE_GXM_BLEND_FUNC_ADD,
                                          SCE_GXM_BLEND_FACTOR_SRC_ALPHA, SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                                          SCE_GXM_BLEND_FACTOR_ONE, SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA};
    apply_blend(&alpha);
    apply_cull(SCE_GXM_CULL_NONE);
    apply_depth(SCE_GXM_DEPTH_FUNC_ALWAYS, 0, 0);
    const unsigned full[4] = {0, 0, (unsigned)g_target_w - 1, (unsigned)g_target_h - 1};
    apply_scissor(full);
    bind_texture(0, texture ? texture : g_white);
    bind_array_buffer(g_ring);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(PortVertex2D), (const void *)(uintptr_t)at);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PortVertex2D), (const void *)(uintptr_t)(at + 8));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PortVertex2D), (const void *)(uintptr_t)(at + 16));
    for (unsigned k = 0; k < VERTEX_ATTRIBS_MAX; k++) {
        const unsigned bit = 1u << k;
        if (k < 3 && !(g_gl.enabled_attribs & bit)) glEnableVertexAttribArray(k);
        if (k >= 3 && (g_gl.enabled_attribs & bit)) glDisableVertexAttribArray(k);
    }
    set_instanced_attribs(0);
    g_gl.enabled_attribs = 7;
    g_gl.attrib_vp = NULL;
    bind_element_buffer(g_quad_indices);
    glDrawElements(GL_TRIANGLES, quads * 6, GL_UNSIGNED_SHORT, NULL);
    g_stats.draws_2d++;
    if (g_performance) g_stats.draw_2d_us += sceKernelGetProcessTimeWide() - started;
}

void port_present(void) {
    const uint64_t present_start = g_performance ? sceKernelGetProcessTimeWide() : 0;
    ring_frame_end();
    int dw = 0, dh = 0;
    port_drawable_size(&dw, &dh);
    GLuint source = g_scene.fbo;
    glDisable(GL_SCISSOR_TEST);
    if (g_samples) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, g_scene.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_scene.resolve_fbo);
        glBlitFramebuffer(0, 0, g_render_w, g_render_h, 0, 0, g_render_w, g_render_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        source = g_scene.resolve_fbo;
    }
    unsigned frame;
    if (port_autopilot_shot(&frame)) {
        uint8_t *pixels = malloc((size_t)g_render_w * g_render_h * 4);
        char path[1024];
        snprintf(path, sizeof(path), "%sshot_%u.ppm", mn9_user_dir(), frame);
        FILE *f = pixels ? fopen(path, "wb") : NULL;
        if (f) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, g_render_w, g_render_h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            fprintf(f, "P6\n%d %d\n255\n", g_render_w, g_render_h);
            for (int y = g_render_h - 1; y >= 0; y--)
                for (int x = 0; x < g_render_w; x++) fwrite(pixels + ((size_t)y * g_render_w + x) * 4, 1, 3, f);
            fclose(f);
            port_log("wrote %s", path);
        }
        free(pixels);
    }
    if (g_shot_path[0]) {  /* port_request_screenshot: bottom-up rows, as GL reads them */
        uint8_t *pixels = malloc((size_t)g_render_w * g_render_h * 4);
        FILE *f = pixels ? fopen(g_shot_path, "wb") : NULL;
        if (f) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, g_render_w, g_render_h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            const uint32_t row = (uint32_t)g_render_w * 3, pad = (4 - row % 4) % 4, size = 54 + (row + pad) * g_render_h;
            uint8_t header[54] = {'B', 'M'};
            const uint32_t fields[] = {size, 0, 54, 40, (uint32_t)g_render_w, (uint32_t)g_render_h, 1 | 24u << 16, 0,
                                       (row + pad) * g_render_h, 2835, 2835, 0, 0};
            memcpy(header + 2, fields, sizeof(fields));
            fwrite(header, 1, sizeof(header), f);
            static const uint8_t zero[3];
            for (int y = 0; y < g_render_h; y++) {
                for (int x = 0; x < g_render_w; x++) {
                    const uint8_t *p = pixels + ((size_t)y * g_render_w + x) * 4;
                    const uint8_t bgr[3] = {p[2], p[1], p[0]};
                    fwrite(bgr, 1, 3, f);
                }
                fwrite(zero, 1, pad, f);
            }
            fclose(f);
            port_log("wrote %s", g_shot_path);
        }
        free(pixels);
        g_shot_path[0] = 0;
    }
    port_frame_done();
#if MN9_GLES
    /* Tilers need not write the scene's depth back to memory. */
    const GLenum discard[1] = {GL_DEPTH_STENCIL_ATTACHMENT};
    glBindFramebuffer(GL_FRAMEBUFFER, g_scene.fbo);
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, discard);
#endif
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, dw, dh);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const float sx = (float)dw / (float)g_render_w, sy = (float)dh / (float)g_render_h, scale = sx < sy ? sx : sy;
    const int w = (int)((float)g_render_w * scale + 0.5f), h = (int)((float)g_render_h * scale + 0.5f);
    const int x = (dw - w) / 2, y = (dh - h) / 2;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
    glBlitFramebuffer(0, 0, g_render_w, g_render_h, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    gpu_time_frame_end();
    glEnable(GL_SCISSOR_TEST);
    g_gl.scissor[2] = -1;
    if (g_performance) g_stats.present_us += sceKernelGetProcessTimeWide() - present_start;
}

/* After the swap: logs the last second's averages. */
void port_stats(uint64_t swap_us) {
    (void)swap_us;
    g_upload_bytes = 0;
    g_ring_writes = 0;
    g_ring_us = 0;
    memset(&g_stats, 0, sizeof(g_stats));
}
