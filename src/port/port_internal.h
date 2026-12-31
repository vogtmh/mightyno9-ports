#ifndef MN9_PORT_INTERNAL_H
#define MN9_PORT_INTERNAL_H
/* Shared between the GXM, vita2d and SDL halves of the port. */
#include <stdint.h>
#include "gl.h"
#include "render_size.h"

typedef struct {
    float x, y, u, v;
    uint32_t color; /* RGBA8() */
} PortVertex2D;

/* SDL window + GL context; 0 on success. */
int port_platform_init(void);
#ifdef MN9_DESKTOP_GAME
PortRenderSize port_desktop_initial_scene(void);
int port_desktop_resize_scene(int w, int h);
#endif
#ifdef MN9_PORTABLE_DESKTOP
int port_startup_error(const char *operation, const char *detail);
#endif
void port_platform_swap(int vsync);
void port_drawable_size(int *w, int *h);
void port_pump_events(void);
int port_on_gl_thread(void);
void port_log(const char *fmt, ...);

/* Loading screens: while the GL thread loads (surfaceless), a spinner thread may own the window through a second,
   shared context. begin/end: GL thread, begin returns 0 if unsupported; claim/swap: the spinner thread. */
int port_loading_begin(void);
void port_loading_end(void);
int port_loading_claim(void);
void port_loading_swap(void);

/* Test autopilot (<user dir>/autopilot.txt, one step per line, frames counted by presented frames):
   "hold FROM TO BUTTON" (cross circle square triangle l r start select up down left right), "shot FRAME" (writes
   shot_FRAME.ppm to the user dir), "quit FRAME". */
unsigned port_autopilot_buttons(void);
int port_autopilot_shot(unsigned *frame);
void port_frame_done(void);
const char *mn9_user_dir(void);

/* GXM side. */
int port_gxm_init(int render_w, int render_h, int msaa_samples);
void port_scene_begin(void);  /* binds the scene, using 960x544 logical coordinates */
void port_scene_resume(void);
void port_scene_end(void);
void port_present(void);       /* scene -> window */
void port_stats(uint64_t swap_us);
void port_clear_color(uint32_t rgba);
/* Untextured (texture 0 = white) or textured quads in view pixels, alpha blended, outside the GXM state. */
void port_draw_2d(GLuint texture, const PortVertex2D *vertices, int quads);
GLuint port_white_texture(void);
/* Makes the upload-only texture unit active (draws never sample it). */
void port_scratch_unit(void);
int port_pool_init(unsigned size);
void *port_pool_alloc(unsigned size, unsigned alignment);
void port_pool_skip(unsigned size);

#endif
