#ifndef MN9_VITA2D_SHIM_H
#define MN9_VITA2D_SHIM_H
/* The subset of vita2d the game uses, on the GXM port (src/port/vita2d_gl.c). The display is an offscreen
   960x544 scene scaled to the window on vita2d_swap_buffers; PGF text uses a system TrueType font. */
#include "psp2_shim.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RGBA8(r, g, b, a) ((((a) & 0xFFu) << 24) | (((b) & 0xFFu) << 16) | (((g) & 0xFFu) << 8) | ((r) & 0xFFu))

typedef struct vita2d_texture vita2d_texture;
typedef struct vita2d_pgf vita2d_pgf;
typedef struct vita2d_color_vertex {
   float x, y, z;
   unsigned int color;
} vita2d_color_vertex;
typedef struct vita2d_texture_vertex {
   float x, y, z, u, v;
} vita2d_texture_vertex;

int vita2d_init_advanced_with_msaa(unsigned pool_size, SceGxmMultisampleMode msaa);
SceGxmContext *vita2d_get_context(void);
SceGxmShaderPatcher *vita2d_get_shader_patcher(void);
void vita2d_set_vblank_wait(int enable);
void vita2d_start_drawing(void);
void vita2d_start_drawing_advanced(vita2d_texture *target, unsigned flags);
void vita2d_end_drawing(void);
void vita2d_swap_buffers(void);
void vita2d_wait_rendering_done(void);
void vita2d_set_clear_color(unsigned color);
void vita2d_clear_screen(void);
void *vita2d_pool_malloc(unsigned size);
void *vita2d_pool_memalign(unsigned size, unsigned alignment);

vita2d_texture *vita2d_create_empty_texture(unsigned width, unsigned height);
vita2d_texture *vita2d_load_PNG_file(const char *path);
void vita2d_free_texture(vita2d_texture *texture);
unsigned vita2d_texture_get_width(const vita2d_texture *texture);
unsigned vita2d_texture_get_height(const vita2d_texture *texture);
unsigned vita2d_texture_get_stride(const vita2d_texture *texture);
void *vita2d_texture_get_datap(const vita2d_texture *texture);

void vita2d_draw_rectangle(float x, float y, float w, float h, unsigned color);
void vita2d_draw_line(float x0, float y0, float x1, float y1, unsigned color);
void vita2d_draw_array(SceGxmPrimitiveType mode, const vita2d_color_vertex *vertices, size_t count);
/* Triangle strips only (as the HUD uses them); color modulates the texture. */
void vita2d_draw_array_textured(const vita2d_texture *texture, SceGxmPrimitiveType mode,
                                const vita2d_texture_vertex *vertices, size_t count, unsigned color);
void vita2d_draw_texture_scale(const vita2d_texture *texture, float x, float y, float sx, float sy);
void vita2d_draw_texture_part_scale(const vita2d_texture *texture, float x, float y, float tx, float ty, float tw,
                                    float th, float sx, float sy);
void vita2d_draw_texture_tint(const vita2d_texture *texture, float x, float y, unsigned color);
void vita2d_draw_texture_tint_scale(const vita2d_texture *texture, float x, float y, float sx, float sy,
                                    unsigned color);
void vita2d_draw_texture_scale_rotate_hotspot(const vita2d_texture *texture, float x, float y, float sx, float sy,
                                              float rad, float cx, float cy);

vita2d_pgf *vita2d_load_default_pgf(void);
int vita2d_pgf_draw_text(vita2d_pgf *font, int x, int y, unsigned color, float scale, const char *text);
int vita2d_pgf_draw_textf(vita2d_pgf *font, int x, int y, unsigned color, float scale, const char *text, ...);
int vita2d_pgf_text_width(vita2d_pgf *font, float scale, const char *text);

#ifdef __cplusplus
}
#endif
#endif
