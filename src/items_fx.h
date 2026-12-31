#ifndef MN9_ITEMS_FX_H
#define MN9_ITEMS_FX_H
/* PickupSound on GiveTo, ItemEffect (eff_item) and the standalone 1-Up's Itm07_1up particle. */
#include <math.h>

#include "audio.h"
#include "items.h"
#include "particles.h"

#define ITEMS_GLOW_RANGE 2000.0f

typedef struct {
    int cue_pickup, cue_one_up;
    int glow_system, one_up_system;
    int glow[ITEM_MAX], one_up[ITEM_MAX];
} ItemsFx;

static inline void items_fx_init(ItemsFx *f, const AudioBank *bank, const EffectLibrary *lib) {
    f->cue_pickup = audio_find_cue(bank, "xel_pickup");
    f->cue_one_up = audio_find_cue(bank, "one_up_pickup");
    f->glow_system = lib ? effects_find(lib, "item_glow") : -1;
    f->one_up_system = lib ? effects_find(lib, "item_one_up") : -1;
    for (int i = 0; i < ITEM_MAX; i++) f->glow[i] = f->one_up[i] = -1;
}

static inline void items_fx_loop(EffectWorld *world, int *handle, int system, int want,
                                 const float pos[3], float warm) {
    if (system < 0) return;
    const int alive = *handle >= 0 && fx_alive(world, *handle);
    if (want && !alive) {
        *handle = fx_spawn(world, system, pos);
        if (warm > 0) fx_warm(world, *handle, warm);
    } else if (!want && alive) {
        fx_kill(world, *handle);
        *handle = -1;
    }
}

/* mixer may be NULL (no audio); world may be NULL (no effects). */
static inline void items_fx_update(ItemsFx *f, AudioMixer *m, const Items *s, EffectWorld *world, float plane_x,
                                   float player_y) {
    for (int i = 0; m && i < s->event_count; i++)
        if (s->events[i].type == IEV_PICKUP) {
            const int one_up = s->it[s->events[i].item].body == ITEM_BODY_ONE_UP;
            audio_play(m, one_up ? f->cue_one_up : f->cue_pickup, 1.0f);
        }
    if (!world) return;
    for (int i = 0; i < ITEM_MAX; i++) {  /* dropped items leave on a restart: their glows must go too */
        const Item *it = &s->it[i];
        const int want = i < s->count && !it->taken && !it->falling && fabsf(it->pos[1] - player_y) < ITEMS_GLOW_RANGE;
        const int one_up = it->body == ITEM_BODY_ONE_UP;
        /* The two particle components have opposite authored translations on Item_1Up. */
        const float glow[3] = {plane_x, it->pos[1], it->pos[2] + (one_up ? 30.0f : 0.0f)};
        const float panel[3] = {plane_x, it->pos[1], it->pos[2] - 30.0f};
        items_fx_loop(world, &f->glow[i], f->glow_system, want, glow, 1.0f);
        items_fx_loop(world, &f->one_up[i], f->one_up_system, want && one_up, panel, 0.0f);
    }
}

#endif
