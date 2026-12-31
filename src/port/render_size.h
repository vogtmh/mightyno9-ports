#ifndef MN9_RENDER_SIZE_H
#define MN9_RENDER_SIZE_H

#include <string.h>

#define PORT_VIEW_W 960
#define PORT_VIEW_H 544
#define PORT_HQ_W 1920
#define PORT_HQ_H 1080
typedef struct { int w, h; } PortRenderSize;

#ifdef MN9_MACOS_GAME
#define PORT_DESKTOP_DEFAULT_RESOLUTION 1440
#define PORT_DESKTOP_DEFAULT_FULLSCREEN 1
#else
#define PORT_DESKTOP_DEFAULT_RESOLUTION 1080
#define PORT_DESKTOP_DEFAULT_FULLSCREEN 0
#endif

/* Persist preset heights, not menu indices: available choices vary by monitor. Zero follows the display. */
static const struct { int height; const char *name; } PORT_DESKTOP_PRESETS[] = {
    {360, "360p"}, {540, "540p"}, {720, "720p"}, {900, "900p"}, {1080, "1080p"}, {1440, "1440p"}, {2160, "2160p"},
};
enum { PORT_DESKTOP_PRESET_COUNT = sizeof(PORT_DESKTOP_PRESETS) / sizeof(*PORT_DESKTOP_PRESETS) };

static inline int port_desktop_resolution_valid(int height) {
    for (int i = 0; i < PORT_DESKTOP_PRESET_COUNT; ++i)
        if (height == PORT_DESKTOP_PRESETS[i].height) return 1;
    return height == 0;
}

static inline int port_desktop_resolution_parse(const char *value, int *height) {
    if (!value) return 0;
    for (int i = 0; i < PORT_DESKTOP_PRESET_COUNT; ++i)
        if (!strcmp(value, PORT_DESKTOP_PRESETS[i].name)) {
            *height = PORT_DESKTOP_PRESETS[i].height;
            return 1;
        }
    if (strcmp(value, "native")) return 0;
    *height = 0;
    return 1;
}

/* Fit 16:9 inside both pixel limits, even on ultrawide, portrait, or unusually sized screens. */
static inline PortRenderSize port_desktop_resolution_size(PortRenderSize limit, int height) {
    int units = limit.w / 16 < limit.h / 9 ? limit.w / 16 : limit.h / 9;
    if (units <= 0) return (PortRenderSize){0, 0};
    if (height > 0 && height / 9 < units) units = height / 9;
    return (PortRenderSize){units * 16, units * 9};
}

static inline int port_desktop_resolution_count(PortRenderSize limit) {
    const int max_height = port_desktop_resolution_size(limit, 0).h;
    if (!max_height) return 0;
    int presets = 0;
    while (presets < PORT_DESKTOP_PRESET_COUNT && PORT_DESKTOP_PRESETS[presets].height < max_height) ++presets;
    return presets + 1;   /* Last choice is the display maximum, without a duplicate same-size preset. */
}

static inline int port_desktop_resolution_choice(PortRenderSize limit, int height, int direction) {
    const int count = port_desktop_resolution_count(limit);
    if (count < 2) return height;
    int index = 0;
    while (index < count - 1 && PORT_DESKTOP_PRESETS[index].height != height) ++index;
    index = (index + (direction < 0 ? count - 1 : 1)) % count;
    return index == count - 1 ? 0 : PORT_DESKTOP_PRESETS[index].height;
}

static inline int port_quality_parse(const unsigned char *data, size_t size) {
    return size == 8 && !memcmp(data, "MN9HQ001", 8);
}

static inline int port_scaled_extent(int logical, int render, int view) {
    return (logical * render + view / 2) / view;
}

static inline int port_pointer_position(float px, float py, int w, int h, int render_w, int render_h,
                                         float *x, float *y) {
    if (w <= 0 || h <= 0) return 0;
    float scale = (float)w / render_w;
    if ((float)h / render_h < scale) scale = (float)h / render_h;
    *x = (px - (w - render_w * scale) * .5f) * PORT_VIEW_W / (render_w * scale);
    *y = (py - (h - render_h * scale) * .5f) * PORT_VIEW_H / (render_h * scale);
    return *x >= 0 && *x < PORT_VIEW_W && *y >= 0 && *y < PORT_VIEW_H;
}

#endif
