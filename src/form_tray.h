#ifndef MN9_FORM_TRAY_H
#define MN9_FORM_TRAY_H
/* Form selection tray (tools/export_form_tray.py -> formtray.bin): MN9CokMain.UpdatePl01Weapon /
   UpdatePl01TransformWindow driving gaugePl.frameFace - the portrait of the current form, the winTransform window with
   the unlocked forms' panels (gaugePlAll.winTransformOpen / Close, setTransformCurrent / Select) and the transform
   flash (transform01 with the window open, transform02 without). */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "hud_layout.h"
#include "level.h"
#include "message_window.h"
#include "player.h"

#define FORM_TRAY_MAX_TEXTURES 32
#define FORM_TRAY_MAX_QUADS 128
#define FORM_TRAY_FACE_FRAMES 85
#define FORM_TRAY_SLOTS 10
#define FORM_TRAY_WINDOW (FORM_TRAY_FACE_FRAMES * 10)
#define FORM_TRAY_PANELS (FORM_TRAY_WINDOW + 1)
/* frameFace labels and their last frames (stop, or gotoAndPlay 'neutral') */
enum { TRAY_NEUTRAL = 0, TRAY_NEUTRAL_END = 4, TRAY_WIN_OPEN = 5, TRAY_WIN_OPEN_END = 14, TRAY_TRANSFORM01 = 15,
       TRAY_TRANSFORM01_END = 44, TRAY_WIN_CLOSE = 45, TRAY_WIN_CLOSE_END = 54, TRAY_TRANSFORM02 = 55,
       TRAY_TRANSFORM02_END = 84 };
enum { TRAY_PANEL_UP, TRAY_PANEL_OVER, TRAY_PANEL_CURRENT };

typedef struct {
    uint8_t texture, additive;
    uint16_t pad;
    float corners[4][2], uv[4], mul[4], add[3];
} FormTrayQuad;

typedef struct {
    uint32_t shown;
    float scale[2], alpha;
} FormTrayWindow;

typedef struct {
    uint32_t texture_count, frame_count, quad_count;
    float origin[2];
    LevelTexture textures[FORM_TRAY_MAX_TEXTURES], silhouettes[FORM_TRAY_MAX_TEXTURES];
    const uint32_t (*frames)[2];
    const FormTrayQuad *quads;
    const FormTrayWindow *window;
    uint8_t *blob, *silhouette_data;
    int character;  /* PLAYER_*: CokMain (Beck) or CokRay (dlc/ray/formtray.bin), set by the loader's caller */
} FormTrayAssets;

typedef struct {
    int frame, end;      /* playing frameFace frame and the frame it stops / loops at */
    float clock;
    int displayed;       /* bPlWinTransfromDispFlag */
    int weapon;          /* PlWeaponNo */
} FormTray;

static inline void form_tray_assets_free(FormTrayAssets *a) {
    free(a->blob);
    free(a->silhouette_data);
    memset(a, 0, sizeof(*a));
}

static inline int form_tray_assets_load(FormTrayAssets *a, const char *path) {
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 28, silhouette_bytes = 0;
    uint8_t *d = file_read_all(path, &size);
    uint32_t h[5];
    if (!d || size < 28 || memcmp(d, "MN9Y", 4)) goto fail;
    memcpy(h, d + 4, sizeof(uint32_t) * 4);
    memcpy(a->origin, d + 20, sizeof(a->origin));
    if (h[0] != 1 || !h[1] || h[1] > FORM_TRAY_MAX_TEXTURES || h[2] != FORM_TRAY_PANELS + FORM_TRAY_SLOTS * 3 * 11)
        goto fail;
    a->texture_count = h[1], a->frame_count = h[2], a->quad_count = h[3], a->blob = d;
    for (uint32_t i = 0; i < a->texture_count; i++) {
        uint16_t wh[2];
        if (o + 4 > size) goto fail;
        memcpy(wh, d + o, sizeof(wh));
        const size_t bytes = (size_t)wh[0] * wh[1] * 4;
        if (!bytes || o + 4 + bytes > size) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, (uint32_t)bytes, d + o + 4, 0};
        o += 4 + bytes;
        silhouette_bytes += bytes;
    }
    const size_t frames = (size_t)a->frame_count * 8, quads = (size_t)a->quad_count * sizeof(FormTrayQuad);
    if (o + frames + quads + FORM_TRAY_FACE_FRAMES * sizeof(FormTrayWindow) != size) goto fail;
    a->frames = (const uint32_t (*)[2])(d + o);
    a->quads = (const FormTrayQuad *)(d + o + frames);
    a->window = (const FormTrayWindow *)(d + o + frames + quads);
    for (uint32_t i = 0; i < a->frame_count; i++)
        if (a->frames[i][0] + a->frames[i][1] > a->quad_count) goto fail;
    for (uint32_t i = 0; i < a->quad_count; i++)
        if (a->quads[i].texture >= a->texture_count) goto fail;
    /* Flash's added colour: white where the texture is opaque (as src/start_effect.h). */
    if (!(a->silhouette_data = malloc(silhouette_bytes))) goto fail;
    for (uint32_t i = 0, at = 0; i < a->texture_count; i++) {
        const LevelTexture *t = &a->textures[i];
        uint8_t *out = a->silhouette_data + at;
        for (uint32_t k = 0; k < t->size; k += 4) out[k] = out[k + 1] = out[k + 2] = out[k + 3] = t->data[k + 3];
        a->silhouettes[i] = *t;
        a->silhouettes[i].data = out;
        at += t->size;
    }
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

static inline void form_tray_play(FormTray *t, int from, int end) {
    t->frame = from;
    t->end = end;
    t->clock = 0.0f;
}

static inline void form_tray_reset(FormTray *t, const Player *p) {
    *t = (FormTray){0};
    form_tray_play(t, TRAY_NEUTRAL, TRAY_NEUTRAL_END);
    t->weapon = p->weapon;
}

/* MN9CokMain.UpdatePl01TransformWindow, once per frame after player_update; the frameFace timeline runs at 60 fps. */
static inline void form_tray_update(FormTray *t, const Player *p, float dt) {
    int forms[PLAYER_WEAPON_COUNT];
    const int count = player_forms(p, forms), open = p->tray_time > 0.0f, changed = p->weapon != t->weapon;
    t->weapon = p->weapon;
    if (t->displayed) {
        /* the form changes before PlayerChangeEnding closes the tray */
        if (changed) form_tray_play(t, TRAY_TRANSFORM01, TRAY_TRANSFORM01_END);
        else if (!open) form_tray_play(t, TRAY_WIN_CLOSE, TRAY_WIN_CLOSE_END);
        if (changed || !open) t->displayed = 0;
    } else if (open && count) {
        form_tray_play(t, TRAY_WIN_OPEN, TRAY_WIN_OPEN_END);
        t->displayed = 1;
    } else if (changed) {
        form_tray_play(t, TRAY_TRANSFORM02, TRAY_TRANSFORM02_END);
    }
    for (t->clock += dt; t->clock >= 1.0f / 60.0f; t->clock -= 1.0f / 60.0f) {
        if (t->frame < t->end) t->frame++;
        else if (t->end != TRAY_NEUTRAL_END && t->end != TRAY_WIN_OPEN_END)
            form_tray_play(t, TRAY_NEUTRAL, TRAY_NEUTRAL_END);
    }
}

static inline int form_tray_emit(const FormTrayAssets *a, int frame, float dx, float dy, const float *scale,
                                 float alpha, MessageQuad *out, int written, int max) {
    const uint32_t *range = a->frames[frame];
    for (uint32_t i = 0; i < range[1] && written < max; i++) {
        const FormTrayQuad *q = &a->quads[range[0] + i];
        MessageQuad *m = &out[written++];
        m->texture = q->additive ? ~(int)q->texture : q->texture;
        memcpy(m->uv, q->uv, sizeof(m->uv));
        memcpy(m->mul, q->mul, sizeof(m->mul));
        memcpy(m->add, q->add, sizeof(m->add));
        m->mul[3] *= alpha;
        for (int c = 0; c < 4; c++) {
            float x = q->corners[c][0], y = q->corners[c][1];
            if (scale) {
                x = a->origin[0] + (x - a->origin[0]) * scale[0];
                y = a->origin[1] + (y - a->origin[1]) * scale[1];
            }
            m->corners[c][0] = x + dx;
            m->corners[c][1] = y + dy;
        }
    }
    return written;
}

static inline float form_tray_frame_bottom(const FormTrayAssets *a, int frame) {
    const uint32_t *range = a->frames[frame];
    float bottom = a->origin[1];
    for (uint32_t i = 0; i < range[1]; i++)
        for (int c = 0; c < 4; c++) bottom = fmaxf(bottom, a->quads[range[0] + i].corners[c][1]);
    return bottom;
}

/* Icon 1's frame: the empty icon 0 has no quads. */
static inline float form_tray_slot_bottom(const FormTrayAssets *a, int slot) {
    return form_tray_frame_bottom(a, FORM_TRAY_PANELS + slot * 3 * 11 + 1);
}

/* Port change: between selections the window stays collapsed to a single panel showing the reserve; it expands
   from there for a selection (winTransformOpen) and shrinks back to it on close or transform. Returns the window's
   bottom edge and sets *single while only that panel fits. */
static inline float form_tray_window_bottom(const FormTray *t, const FormTrayAssets *a, int *single) {
    const float bottom = form_tray_frame_bottom(a, FORM_TRAY_WINDOW);
    const float collapsed = form_tray_slot_bottom(a, 0) + bottom - form_tray_slot_bottom(a, FORM_TRAY_SLOTS - 1);
    float open = 0.0f;  /* 0 collapsed .. 1 fully open */
    if (t->frame >= TRAY_WIN_OPEN && t->frame <= TRAY_WIN_OPEN_END)
        open = (float)(t->frame - TRAY_WIN_OPEN) / (TRAY_WIN_OPEN_END - TRAY_WIN_OPEN);
    else if (t->frame >= TRAY_TRANSFORM01 && t->frame <= TRAY_TRANSFORM01_END)
        open = fmaxf(0.0f, 1.0f - (float)(t->frame - TRAY_TRANSFORM01) / (TRAY_WIN_OPEN_END - TRAY_WIN_OPEN));
    else if (t->frame >= TRAY_WIN_CLOSE && t->frame <= TRAY_WIN_CLOSE_END)
        open = 1.0f - (float)(t->frame - TRAY_WIN_CLOSE) / (TRAY_WIN_CLOSE_END - TRAY_WIN_CLOSE);
    open = open * open * (3.0f - 2.0f * open);
    *single = open <= 0.0f;
    return collapsed + (bottom - collapsed) * open;
}

/* dx, dy: the gauge shake (src/hud_fx.h). facePl / markPl show No. 1..8 for the forms (Ray's CokRay: her codes),
   No. 9 for Beck (Ray's own face). */
static inline int form_tray_quads(const FormTray *t, const FormTrayAssets *a, const Player *p, float dx, float dy,
                                  MessageQuad *out, int max) {
    if (!a->blob || t->frame < 0 || t->frame >= FORM_TRAY_FACE_FRAMES) return 0;
    dx += HUD_LEFT_OFFSET;
    const int face = p->weapon == PLAYER_WEAPON_BUSTER ? 8 : p->weapon - 1;
    int written = 0, forms[PLAYER_WEAPON_COUNT], single;
    const int count = player_forms(p, forms);
    if (count) {
        const float top = a->origin[1], bottom = form_tray_frame_bottom(a, FORM_TRAY_WINDOW);
        const float reach = form_tray_window_bottom(t, a, &single);
        const float scale[2] = {1.0f, (reach - top) / (bottom - top)};
        const float margin = bottom - form_tray_slot_bottom(a, FORM_TRAY_SLOTS - 1);
        const int reserve = p->tray_index < count ? p->tray_index : 0;
        written = form_tray_emit(a, FORM_TRAY_WINDOW, dx, dy, scale, 1.0f, out, written, max);
        for (int slot = 0; slot < (single ? 1 : FORM_TRAY_SLOTS); slot++) {
            const int index = single ? reserve : slot;
            /* setTransformSelect runs after setTransformCurrent: the reserve's 'over' wins */
            const int current = index < count && forms[index] == p->weapon;
            const int state = index >= count ? TRAY_PANEL_UP : single ? (current ? TRAY_PANEL_CURRENT : TRAY_PANEL_OVER) :
                              index == reserve ? TRAY_PANEL_OVER : current ? TRAY_PANEL_CURRENT : TRAY_PANEL_UP;
            const int frame = FORM_TRAY_PANELS + (slot * 3 + state) * 11 + (index < count ? forms[index] : 0);
            if (!single && form_tray_slot_bottom(a, slot) > reach - margin + 0.5f) break;
            written = form_tray_emit(a, frame, dx, dy, NULL, 1.0f, out, written, max);
        }
    }
    /* Ray on CokMain's tray (no CokRay export) keeps her own portrait (GameHud.ray_face) */
    if (p->character != a->character) return written;
    return form_tray_emit(a, t->frame * 10 + face, dx, dy, NULL, 1.0f, out, written, max);
}

#endif
