/* vita2d on the GXM port: 2D quads in view pixels through port_draw_2d, PNG via stb_image, PGF text via stb_truetype
   with a system font. */
#include "port_internal.h"
#include "vita2d.h"

#include <SDL.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "../third_party/stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"

#define VIEW_W PORT_VIEW_W
#define VIEW_H PORT_VIEW_H
/* PGF's default font at scale 1 is about this tall; glyphs are baked larger and scaled down. */
#define PGF_PIXELS 20.0f
#define BAKE_PIXELS 32.0f
#define ATLAS 512

struct vita2d_texture {
    GLuint id;
    unsigned width, height;
    uint8_t *pixels;
    int dirty;
};

struct vita2d_pgf {
    vita2d_texture *atlas;
    stbtt_bakedchar chars[96];
    float pixels;
};

static unsigned g_clear_color = 0xFF000000u;
static int g_vsync = 1;
static int g_high_quality;
static char g_context_token, g_patcher_token;

/* The loading spinner's renderer: its own context, so none of the GL thread's cached state applies. */
static struct {
    GLuint program, vao, vertices, indices;
    GLint view;
} g_loading;

static int loading_setup(void) {
#if MN9_GLES
    if (g_loading.program) return 1;
    static const char *const sources[2] = {
        "#version 300 es\nprecision highp float;\nin vec2 aPos;\nin vec2 aUv;\nin vec4 aColor;\nuniform vec2 uView;\n"
        "out vec2 vUv;\nout vec4 vColor;\nvoid main() {\n"
        "    gl_Position = vec4(aPos.x * 2.0 / uView.x - 1.0, 1.0 - aPos.y * 2.0 / uView.y, 0.0, 1.0);\n"
        "    vUv = aUv;\n    vColor = aColor;\n}\n",
        "#version 300 es\nprecision mediump float;\nin highp vec2 vUv;\nin vec4 vColor;\nuniform sampler2D t0;\n"
        "out vec4 fragColor;\nvoid main() { fragColor = texture(t0, vUv) * vColor; }\n"};
    const GLuint program = glCreateProgram();
    for (int k = 0; k < 2; k++) {
        const GLuint shader = glCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        glShaderSource(shader, 1, &sources[k], NULL);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glBindAttribLocation(program, 0, "aPos");
    glBindAttribLocation(program, 1, "aUv");
    glBindAttribLocation(program, 2, "aColor");
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        port_log("loading screen: shader link failed");
        glDeleteProgram(program);
        return 0;
    }
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "t0"), 0);
    g_loading.view = glGetUniformLocation(program, "uView");
    glGenVertexArrays(1, &g_loading.vao);
    glBindVertexArray(g_loading.vao);
    glGenBuffers(1, &g_loading.vertices);
    glBindBuffer(GL_ARRAY_BUFFER, g_loading.vertices);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(PortVertex2D), (const void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PortVertex2D), (const void *)8);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PortVertex2D), (const void *)16);
    for (GLuint k = 0; k < 3; k++) glEnableVertexAttribArray(k);
    uint16_t indices[256 * 6];
    for (int q = 0; q < 256; q++) {
        static const uint16_t tri[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) indices[q * 6 + k] = (uint16_t)(q * 4 + tri[k]);
    }
    glGenBuffers(1, &g_loading.indices);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_loading.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    g_loading.program = program;
    return 1;
#else
    return 0;
#endif
}

/* Spinner thread: the 960x544 view letterboxed into the window. */
static void loading_frame_begin(void) {
    int dw = 0, dh = 0;
    port_drawable_size(&dw, &dh);
    int rw, rh;
    port_render_size(&rw, &rh);
    const float sx = (float)dw / rw, sy = (float)dh / rh, scale = sx < sy ? sx : sy;
    const int w = (int)(rw * scale + 0.5f), h = (int)(rh * scale + 0.5f);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, dw, dh);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport((dw - w) / 2, (dh - h) / 2, w, h);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

static void loading_quads(GLuint texture, const PortVertex2D *vertices, int quads) {
    if (quads <= 0 || !loading_setup()) return;
    if (quads > 256) quads = 256;
    glUseProgram(g_loading.program);
    glUniform2f(g_loading.view, VIEW_W, VIEW_H);
    glBindVertexArray(g_loading.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_loading.vertices);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)quads * 4 * sizeof(PortVertex2D), vertices, GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture ? texture : port_white_texture());
    glDrawElements(GL_TRIANGLES, quads * 6, GL_UNSIGNED_SHORT, NULL);
}

/* The GL thread draws into the scene; the loading spinner thread straight into the window. */
static int drawable(void) { return port_on_gl_thread() || port_loading_claim(); }

static void draw_quads(GLuint texture, const PortVertex2D *vertices, int quads) {
    if (port_on_gl_thread())
        port_draw_2d(texture, vertices, quads);
    else
        loading_quads(texture, vertices, quads);
}


int vita2d_init_advanced_with_msaa(unsigned pool_size, SceGxmMultisampleMode msaa) {
    if (port_platform_init() != 0) return -1;
    int high_quality = 0;
    FILE *quality = fopen("app0:data/quality.bin", "rb");
    if (quality) {
        unsigned char bytes[9];
        const size_t size = fread(bytes, 1, sizeof(bytes), quality);
        const int failed = ferror(quality);
        const int closed = fclose(quality);
        if (failed || closed || !port_quality_parse(bytes, size)) {
            port_log("invalid or unreadable quality.bin; reimport the game assets");
            return -1;
        }
        high_quality = 1;
    } else if (errno != ENOENT) {
        port_log("cannot open quality.bin: %s", strerror(errno));
        return -1;
    }
    const int samples = msaa == SCE_GXM_MULTISAMPLE_4X ? 4 : msaa == SCE_GXM_MULTISAMPLE_2X ? 2 : 0;
#ifdef MN9_DESKTOP_GAME
    const PortRenderSize scene = port_desktop_initial_scene();
    const int width = scene.w, height = scene.h;
    if (!width || !height || port_gxm_init(width, height, samples) != 0) {
        port_log("cannot initialize the %dx%d scene", width, height);
#ifdef MN9_PORTABLE_DESKTOP
        return port_startup_error("Cannot initialize the OpenGL scene.",
            "Try MN9_DESKTOP_RESOLUTION=720p or check your graphics driver.");
#else
        port_log("try MN9_MACOS_RESOLUTION=720p or check your graphics driver");
        return -1;
#endif
    }
#else
    const int width = high_quality ? PORT_HQ_W : VIEW_W, height = high_quality ? PORT_HQ_H : VIEW_H;
    if (port_gxm_init(width, height, samples) != 0) return -1;
#endif
    if (port_pool_init(pool_size) != 0) return -1;
    g_high_quality = high_quality;
    port_log("quality: %s; scene %dx%d (logical %dx%d)", high_quality ? "High" : "Standard",
             width, height, VIEW_W, VIEW_H);
    return 0;
}

SceGxmContext *vita2d_get_context(void) { return (SceGxmContext *)&g_context_token; }
int mn9_high_quality(void) { return g_high_quality; }
SceGxmShaderPatcher *vita2d_get_shader_patcher(void) { return (SceGxmShaderPatcher *)&g_patcher_token; }
void vita2d_set_vblank_wait(int enable) { g_vsync = enable; }

void vita2d_start_drawing(void) {
    if (port_on_gl_thread())
        port_scene_begin();
    else if (port_loading_claim())
        loading_frame_begin();
}

void vita2d_start_drawing_advanced(vita2d_texture *target, unsigned flags) {
    (void)flags;
    if (!target && port_on_gl_thread()) port_scene_resume();
}

void vita2d_end_drawing(void) {
    if (port_on_gl_thread()) port_scene_end();
}

void vita2d_swap_buffers(void) {
    if (!port_on_gl_thread()) {
        if (port_loading_claim())
            port_loading_swap();
        else
            SDL_Delay(16);
        return;
    }
    port_present();
    port_platform_swap(g_vsync);
    port_stats(0);
    port_pump_events();
}

void vita2d_wait_rendering_done(void) {}
void vita2d_set_clear_color(unsigned color) { g_clear_color = color; }

void vita2d_clear_screen(void) {
    if (port_on_gl_thread()) {
        port_clear_color(g_clear_color);
    } else if (port_loading_claim()) {
        const unsigned c = g_clear_color;
        glClearColor((c & 255) / 255.0f, (c >> 8 & 255) / 255.0f, (c >> 16 & 255) / 255.0f, (c >> 24 & 255) / 255.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

void *vita2d_pool_malloc(unsigned size) { return port_pool_alloc(size, 4); }
void *vita2d_pool_memalign(unsigned size, unsigned alignment) { return port_pool_alloc(size, alignment); }

vita2d_texture *vita2d_create_empty_texture(unsigned width, unsigned height) {
    vita2d_texture *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->pixels = calloc((size_t)width * height, 4);
    if (!t->pixels) {
        free(t);
        return NULL;
    }
    t->width = width;
    t->height = height;
    t->dirty = 1;
    return t;
}

vita2d_texture *vita2d_load_PNG_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *data = NULL;
    size_t size = 0, capacity = 0;
    for (;;) {
        if (size == capacity) {
            capacity = capacity ? capacity * 2 : 65536;
            uint8_t *grown = realloc(data, capacity);
            if (!grown) break;
            data = grown;
        }
        const size_t got = fread(data + size, 1, capacity - size, f);
        size += got;
        if (!got) break;
    }
    fclose(f);
    int w = 0, h = 0, n = 0;
    uint8_t *rgba = data ? stbi_load_from_memory(data, (int)size, &w, &h, &n, 4) : NULL;
    free(data);
    if (!rgba) return NULL;
    vita2d_texture *t = vita2d_create_empty_texture((unsigned)w, (unsigned)h);
    if (t) memcpy(t->pixels, rgba, (size_t)w * h * 4);
    stbi_image_free(rgba);
    return t;
}

void vita2d_free_texture(vita2d_texture *t) {
    if (!t) return;
    if (t->id && port_on_gl_thread()) glDeleteTextures(1, &t->id);
    free(t->pixels);
    free(t);
}

unsigned vita2d_texture_get_width(const vita2d_texture *t) { return t ? t->width : 0; }
unsigned vita2d_texture_get_height(const vita2d_texture *t) { return t ? t->height : 0; }
unsigned vita2d_texture_get_stride(const vita2d_texture *t) { return t ? t->width * 4 : 0; }
void *vita2d_texture_get_datap(const vita2d_texture *t) {
    if (!t) return NULL;
    ((vita2d_texture *)t)->dirty = 1;
    return t->pixels;
}

/* GL thread or loading spinner thread. */
static GLuint texture_id(const vita2d_texture *ct) {
    vita2d_texture *t = (vita2d_texture *)ct;
    if (!t) return port_white_texture();
    if (t->dirty) {
        if (!t->id) glGenTextures(1, &t->id);
        if (port_on_gl_thread()) port_scratch_unit();
        glBindTexture(GL_TEXTURE_2D, t->id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)t->width, (GLsizei)t->height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     t->pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        t->dirty = 0;
    }
    return t->id;
}

static void quad(PortVertex2D *v, const float x[4], const float y[4], float u0, float v0, float u1, float v1,
                 unsigned color) {
    const float us[4] = {u0, u1, u1, u0}, vs[4] = {v0, v0, v1, v1};
    for (int k = 0; k < 4; k++) v[k] = (PortVertex2D){x[k], y[k], us[k], vs[k], color};
}

void vita2d_draw_rectangle(float x, float y, float w, float h, unsigned color) {
    if (!drawable()) return;
    PortVertex2D v[4];
    const float xs[4] = {x, x + w, x + w, x}, ys[4] = {y, y, y + h, y + h};
    quad(v, xs, ys, 0, 0, 1, 1, color);
    draw_quads(0, v, 1);
}

void vita2d_draw_line(float x0, float y0, float x1, float y1, unsigned color) {
    if (!drawable()) return;
    float dx = x1 - x0, dy = y1 - y0;
    const float length = sqrtf(dx * dx + dy * dy);
    if (length <= 0.0f) return;
    dx = -dy / length * 0.5f;
    dy = (x1 - x0) / length * 0.5f;
    PortVertex2D v[4];
    const float xs[4] = {x0 + dx, x1 + dx, x1 - dx, x0 - dx}, ys[4] = {y0 + dy, y1 + dy, y1 - dy, y0 - dy};
    quad(v, xs, ys, 0, 0, 1, 1, color);
    draw_quads(0, v, 1);
}

void vita2d_draw_array(SceGxmPrimitiveType mode, const vita2d_color_vertex *vertices, size_t count) {
    if (!drawable() || mode != SCE_GXM_PRIMITIVE_TRIANGLES || !vertices) return;
    PortVertex2D batch[128 * 4];
    for (size_t first = 0; first < count / 3; first += 128) {
        const size_t triangles = count / 3 - first < 128 ? count / 3 - first : 128;
        for (size_t triangle = 0; triangle < triangles; triangle++) {
            for (int corner = 0; corner < 4; corner++) {
                const vita2d_color_vertex *vertex = &vertices[(first + triangle) * 3 + (corner < 3 ? corner : 2)];
                batch[triangle * 4 + corner] = (PortVertex2D){vertex->x, vertex->y, 0, 0, vertex->color};
            }
        }
        draw_quads(0, batch, (int)triangles);
    }
}

void vita2d_draw_array_textured(const vita2d_texture *t, SceGxmPrimitiveType mode, const vita2d_texture_vertex *v,
                                size_t count, unsigned color) {
    if (!t || !drawable() || mode != SCE_GXM_PRIMITIVE_TRIANGLE_STRIP || !v) return;
    const GLuint id = texture_id(t);
    for (size_t i = 0; i + 4 <= count; i += 2) {  /* each strip quad: corners 0 1 3 2 */
        static const int corner[4] = {0, 1, 3, 2};
        PortVertex2D q[4];
        for (int k = 0; k < 4; k++) {
            const vita2d_texture_vertex *p = &v[i + corner[k]];
            q[k] = (PortVertex2D){p->x, p->y, p->u, p->v, color};
        }
        draw_quads(id, q, 1);
    }
}

void vita2d_draw_texture_part_scale(const vita2d_texture *t, float x, float y, float tx, float ty, float tw, float th,
                                    float sx, float sy) {
    if (!t || !drawable()) return;
    const GLuint id = texture_id(t);
    PortVertex2D v[4];
    const float w = tw * sx, h = th * sy;
    const float xs[4] = {x, x + w, x + w, x}, ys[4] = {y, y, y + h, y + h};
    quad(v, xs, ys, tx / t->width, ty / t->height, (tx + tw) / t->width, (ty + th) / t->height, 0xFFFFFFFFu);
    draw_quads(id, v, 1);
}

void vita2d_draw_texture_scale(const vita2d_texture *t, float x, float y, float sx, float sy) {
    if (t) vita2d_draw_texture_part_scale(t, x, y, 0, 0, (float)t->width, (float)t->height, sx, sy);
}

void vita2d_draw_texture_tint(const vita2d_texture *t, float x, float y, unsigned color) {
    if (t) vita2d_draw_texture_tint_scale(t, x, y, 1, 1, color);
}

void vita2d_draw_texture_tint_scale(const vita2d_texture *t, float x, float y, float sx, float sy, unsigned color) {
    if (!t || !drawable()) return;
    const GLuint id = texture_id(t);
    PortVertex2D v[4];
    const float w = t->width * sx, h = t->height * sy;
    const float xs[4] = {x, x + w, x + w, x}, ys[4] = {y, y, y + h, y + h};
    quad(v, xs, ys, 0, 0, 1, 1, color);
    draw_quads(id, v, 1);
}

void vita2d_draw_texture_scale_rotate_hotspot(const vita2d_texture *t, float x, float y, float sx, float sy, float rad,
                                              float cx, float cy) {
    if (!t || !drawable()) return;
    const GLuint id = texture_id(t);
    const float c = cosf(rad), s = sinf(rad);
    const float us[4] = {0, (float)t->width, (float)t->width, 0}, vs[4] = {0, 0, (float)t->height, (float)t->height};
    float xs[4], ys[4];
    for (int k = 0; k < 4; k++) {
        const float dx = (us[k] - cx) * sx, dy = (vs[k] - cy) * sy;
        xs[k] = x + dx * c - dy * s;
        ys[k] = y + dx * s + dy * c;
    }
    PortVertex2D v[4];
    quad(v, xs, ys, 0, 0, 1, 1, 0xFFFFFFFFu);
    draw_quads(id, v, 1);
}

/* ---- PGF ---- */
static uint8_t *read_font(void) {
    static const char *const paths[] = {
#if defined(__ANDROID__)
        "/system/fonts/Roboto-Regular.ttf", "/system/fonts/NotoSans-Regular.ttf", "/system/fonts/DroidSans.ttf",
#else
        "/System/Library/Fonts/Supplemental/Arial.ttf", "/Library/Fonts/Arial.ttf",
#endif
    };
    for (unsigned i = 0; i < sizeof(paths) / sizeof(*paths); i++) {
        FILE *f = fopen(paths[i], "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        uint8_t *data = size > 0 ? malloc((size_t)size) : NULL;
        if (data && fread(data, 1, (size_t)size, f) != (size_t)size) {
            free(data);
            data = NULL;
        }
        fclose(f);
        if (data) return data;
    }
    return NULL;
}

vita2d_pgf *vita2d_load_default_pgf(void) {
    vita2d_pgf *font = calloc(1, sizeof(*font));
    if (!font) return NULL;
    int rw, rh;
    port_render_size(&rw, &rh);
    const unsigned size = rw > VIEW_W ? ATLAS * 2 : ATLAS;
    font->pixels = rw > VIEW_W ? BAKE_PIXELS * 2 : BAKE_PIXELS;
    uint8_t *ttf = read_font();
    uint8_t *coverage = malloc(size * size);
    font->atlas = vita2d_create_empty_texture(size, size);
    if (ttf && coverage && font->atlas &&
        stbtt_BakeFontBitmap(ttf, 0, font->pixels, coverage, (int)size, (int)size, 32, 96, font->chars) > 0) {
        for (unsigned i = 0; i < size * size; i++) {
            uint8_t *p = font->atlas->pixels + (size_t)i * 4;
            p[0] = p[1] = p[2] = 255;
            p[3] = coverage[i];
        }
    } else {
        port_log("no system font: PGF text disabled");
    }
    free(coverage);
    free(ttf);
    return font;
}

int vita2d_pgf_text_width(vita2d_pgf *font, float scale, const char *text) {
    if (!font || !text) return 0;
    const float k = scale * PGF_PIXELS / font->pixels;
    float width = 0, line = 0;
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) {
        if (*c == '\n') {
            line = 0;
            continue;
        }
        if (*c >= 32 && *c < 128) line += font->chars[*c - 32].xadvance * k;
        if (line > width) width = line;
    }
    return (int)(width + 0.5f);
}

int vita2d_pgf_draw_text(vita2d_pgf *font, int x, int y, unsigned color, float scale, const char *text) {
    if (!font || !text || !drawable()) return 0;
    PortVertex2D v[4 * 256];
    int quads = 0;
    const float k = scale * PGF_PIXELS / font->pixels;
    float pen_x = 0, pen_y = 0;
    for (const unsigned char *c = (const unsigned char *)text; *c && quads < 256; c++) {
        if (*c == '\n') {
            pen_x = 0;
            pen_y += font->pixels * 1.25f;
            continue;
        }
        if (*c < 32 || *c >= 128) continue;
        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(font->chars, (int)font->atlas->width, (int)font->atlas->height,
                           *c - 32, &pen_x, &pen_y, &q, 1);
        const float xs[4] = {x + q.x0 * k, x + q.x1 * k, x + q.x1 * k, x + q.x0 * k};
        const float ys[4] = {y + q.y0 * k, y + q.y0 * k, y + q.y1 * k, y + q.y1 * k};
        quad(&v[quads * 4], xs, ys, q.s0, q.t0, q.s1, q.t1, color);
        quads++;
    }
    draw_quads(texture_id(font->atlas), v, quads);
    return (int)(pen_x * k);
}

int vita2d_pgf_draw_textf(vita2d_pgf *font, int x, int y, unsigned color, float scale, const char *text, ...) {
    char buffer[512];
    va_list args;
    va_start(args, text);
    vsnprintf(buffer, sizeof(buffer), text, args);
    va_end(args);
    return vita2d_pgf_draw_text(font, x, y, color, scale, buffer);
}
