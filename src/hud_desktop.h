#ifndef MN9_HUD_DESKTOP_H
#define MN9_HUD_DESKTOP_H
/* The Vita HUD (src/hud_vita.h) on the desktop: the few vita2d calls it makes, in immediate-mode GL inside
   menu_begin_overlay. PNGs load through ImageIO; "app0:data/ui/x.png" maps to MN9_DEFAULT_UI_DIR/x.png. */
#include <ImageIO/ImageIO.h>

typedef struct {
    GLuint id;
    int w, h;
    unsigned char *pixels;  /* CPU copy once vita2d_texture_get_datap asked for it */
    int dirty;              /* pixels changed: upload before the next draw */
} vita2d_texture;
typedef int vita2d_pgf;
typedef struct { float x, y, z, u, v; } vita2d_texture_vertex;
#define SCE_GXM_PRIMITIVE_TRIANGLES 0
#define SCE_GXM_PRIMITIVE_TRIANGLE_STRIP 1
#define HUD_PREMULTIPLIED 1  /* ImageIO hands premultiplied texels */
#define RGBA8(r, g, b, a) ((unsigned)(r) | ((unsigned)(g) << 8) | ((unsigned)(b) << 16) | ((unsigned)(a) << 24))

static vita2d_texture *vita2d_load_PNG_file(const char *path) {
    static const char app[] = "app0:data/ui/";
    if (strncmp(path, app, sizeof(app) - 1)) return NULL;  /* ux0: overrides are Vita-only */
    char file[1024];
    snprintf(file, sizeof(file), "%s/%s", MN9_DEFAULT_UI_DIR, path + sizeof(app) - 1);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)file, (CFIndex)strlen(file), false);
    CGImageSourceRef src = url ? CGImageSourceCreateWithURL(url, NULL) : NULL;
    CGImageRef img = src ? CGImageSourceCreateImageAtIndex(src, 0, NULL) : NULL;
    vita2d_texture *t = NULL;
    if (img) {
        const int w = (int)CGImageGetWidth(img), h = (int)CGImageGetHeight(img);
        unsigned char *px = calloc((size_t)w * h, 4);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = px ? CGBitmapContextCreate(px, w, h, 8, (size_t)w * 4, cs, kCGImageAlphaPremultipliedLast) : NULL;
        if (ctx) {
            CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), img);
            t = calloc(1, sizeof(*t));
            t->w = w, t->h = h;
            glGenTextures(1, &t->id);
            glBindTexture(GL_TEXTURE_2D, t->id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            CGContextRelease(ctx);
        }
        CGColorSpaceRelease(cs);
        free(px);
        CGImageRelease(img);
    }
    if (src) CFRelease(src);
    if (url) CFRelease(url);
    if (!t) fprintf(stderr, "HUD: cannot load %s\n", file);
    return t;
}

static void vita2d_free_texture(vita2d_texture *texture) {
    glDeleteTextures(1, &texture->id);
    free(texture->pixels);
    free(texture);
}

static vita2d_texture *vita2d_create_empty_texture(unsigned w, unsigned h) {
    vita2d_texture *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->pixels = calloc((size_t)w * h, 4);
    if (!t->pixels) {
        free(t);
        return NULL;
    }
    t->w = (int)w, t->h = (int)h, t->dirty = 1;
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
static unsigned vita2d_texture_get_width(const vita2d_texture *t) { return (unsigned)t->w; }
static unsigned vita2d_texture_get_height(const vita2d_texture *t) { return (unsigned)t->h; }
static unsigned vita2d_texture_get_stride(const vita2d_texture *t) { return (unsigned)t->w * 4; }
static void *vita2d_texture_get_datap(const vita2d_texture *ct) {
    vita2d_texture *t = (vita2d_texture *)ct;
    if (!t->pixels && (t->pixels = calloc((size_t)t->w * t->h, 4))) {
        glBindTexture(GL_TEXTURE_2D, t->id);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pixels);
    }
    t->dirty = 1;
    return t->pixels;
}

static void *vita2d_pool_memalign(unsigned size, unsigned alignment) {
    static unsigned char *pool;
    static unsigned capacity;
    (void)alignment;
    if (size > capacity) {
        free(pool);
        pool = malloc(size);
        capacity = pool ? size : 0;
    }
    return pool;
}

/* Premultiplied texels (ImageIO) over the scene. */
static void vita2d_draw_texture_part_scale(const vita2d_texture *t, float x, float y, float tx, float ty, float tw,
                                           float th, float sx, float sy) {
    const float u0 = tx / t->w, v0 = ty / t->h, u1 = (tx + tw) / t->w, v1 = (ty + th) / t->h;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->id);
    if (t->dirty) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pixels);
        ((vita2d_texture *)t)->dirty = 0;
    }
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(u0, v0), glVertex2f(x, y);
    glTexCoord2f(u1, v0), glVertex2f(x + tw * sx, y);
    glTexCoord2f(u1, v1), glVertex2f(x + tw * sx, y + th * sy);
    glTexCoord2f(u0, v1), glVertex2f(x, y + th * sy);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void vita2d_draw_texture_scale(const vita2d_texture *t, float x, float y, float sx, float sy) {
    vita2d_draw_texture_part_scale(t, x, y, 0, 0, (float)t->w, (float)t->h, sx, sy);
}

/* Premultiplied like the other texture draws; color modulates. */
static void vita2d_draw_array_textured(const vita2d_texture *t, int mode, const vita2d_texture_vertex *v, size_t count,
                                       unsigned color) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->id);
    if (t->dirty) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pixels);
        ((vita2d_texture *)t)->dirty = 0;
    }
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub(color & 255, (color >> 8) & 255, (color >> 16) & 255, color >> 24);
    glBegin(mode == SCE_GXM_PRIMITIVE_TRIANGLE_STRIP ? GL_TRIANGLE_STRIP : GL_TRIANGLES);
    for (size_t i = 0; i < count; i++) glTexCoord2f(v[i].u, v[i].v), glVertex2f(v[i].x, v[i].y);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 1, 1, 1);
}

/* color is premultiplied (hud_tint) like the texels. */
static void vita2d_draw_texture_tint_scale(const vita2d_texture *t, float x, float y, float sx, float sy,
                                           unsigned color) {
    const vita2d_texture_vertex v[4] = {{x, y, 0.5f, 0, 0}, {x + t->w * sx, y, 0.5f, 1, 0},
                                        {x, y + t->h * sy, 0.5f, 0, 1}, {x + t->w * sx, y + t->h * sy, 0.5f, 1, 1}};
    vita2d_draw_array_textured(t, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, v, 4, color);
}

static void vita2d_draw_rectangle(float x, float y, float w, float h, unsigned c) {
    menu_rect(x, y, w, h, c & 255, (c >> 8) & 255, (c >> 16) & 255, c >> 24);
}

/* PGF text sits on its baseline, like menu_text's y. */
static void vita2d_pgf_draw_text(vita2d_pgf *font, float x, float y, unsigned c, float scale, const char *text) {
    (void)font;
    const float px = 2.6f * scale;
    menu_text_alpha = (int)(c >> 24);
    menu_text(text, x, y, px, c & 255, (c >> 8) & 255, (c >> 16) & 255);
    menu_text_alpha = 255;
}

#include "hud_vita.h"
#include "hud_aurora_shader.h"

static void draw_hud_aurora_desktop(void *user, const HudEnergyQuad *quad) {
    (void)user;
    static GLuint program;
    static GLint params;
    static int attempted;
    if (!attempted) {
        attempted = 1;
        const char *source = "#version 120\nuniform vec4 uAurora;\n" HUD_AURORA_GLSL
            "void main() { gl_FragColor = vec4(hud_aurora(gl_TexCoord[0].xy, uAurora.x, uAurora.y), 0.0); }\n";
        const GLuint fragment = material_shader(GL_FRAGMENT_SHADER, source);
        if (!fragment) {
            fprintf(stderr, "HUD Aurora: fragment compilation failed; health artwork remains static\n");
            return;
        }
        program = glCreateProgram();
        glAttachShader(program, fragment);
        glLinkProgram(program);
        glDeleteShader(fragment);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetProgramInfoLog(program, sizeof(log), NULL, log);
            fprintf(stderr, "HUD Aurora: link failed: %s\n", log);
            glDeleteProgram(program);
            program = 0;
            return;
        }
        params = glGetUniformLocation(program, "uAurora");
        if (params < 0) {
            fprintf(stderr, "HUD Aurora: uAurora uniform missing\n");
            glDeleteProgram(program);
            program = 0;
            return;
        }
    }
    if (!program) return;
    glUseProgram(program);
    glUniform4f(params, quad->time, (float)quad->tier, 0, 0);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ZERO, GL_ONE);
    glBegin(GL_QUADS);
    glTexCoord2f(quad->u0, 23.0f / 24.0f); glVertex2f(quad->x, quad->y);
    glTexCoord2f(quad->u1, 23.0f / 24.0f); glVertex2f(quad->x + quad->width, quad->y);
    glTexCoord2f(quad->u1, 1.0f / 24.0f); glVertex2f(quad->x + quad->width, quad->y + 22);
    glTexCoord2f(quad->u0, 1.0f / 24.0f); glVertex2f(quad->x, quad->y + 22);
    glEnd();
    glUseProgram(0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

#endif
