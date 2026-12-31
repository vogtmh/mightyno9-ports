#ifndef MN9_PORT_H
#define MN9_PORT_H
/* Force-included into every Android / SDL translation unit: Vita paths ("ux0:data/mn9vita/...", "app0:data/...")
   opened with fopen resolve to the user directory and the game data. */
#define MN9_PORT 1
#if defined(MN9_MACOS_GAME) || defined(MN9_PORTABLE_DESKTOP)
#define MN9_DESKTOP_GAME 1
#endif
#if defined(__APPLE__) || defined(MN9_PORTABLE_DESKTOP)
#define MN9_DESKTOP_REFRACTION 1
#endif
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
FILE *mn9_fopen(const char *path, const char *mode);
int mn9_high_quality(void);
void port_render_size(int *w, int *h);
#ifdef MN9_DESKTOP_GAME
void port_desktop_configure(int resolution, int fullscreen); /* before vita2d initialization */
int port_desktop_resolution(void); /* active preference, which may be capped or overridden at launch */
int port_desktop_fullscreen(void);
void port_desktop_display_limit(int *w, int *h);
/* Apply on the main GL thread between frames, after pumping events. Setters return 0 on success. */
int port_desktop_set_resolution(int resolution);
int port_desktop_set_fullscreen(int fullscreen);
int port_desktop_update_display(void); /* nonzero when the limit changed */
#endif
#ifdef MN9_PORTABLE_DESKTOP
int port_portable_init(void);
#endif
#ifdef __ANDROID__
void port_android_ram(size_t *resident, size_t *total);
unsigned port_supported_fps_limits(const int *limits, int count);
void port_set_fps_limit(int fps);
#endif
#ifdef __cplusplus
}
#endif
#define fopen(path, mode) mn9_fopen(path, mode)
#endif
