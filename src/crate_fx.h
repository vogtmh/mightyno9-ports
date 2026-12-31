#ifndef MN9_CRATE_FX_H
#define MN9_CRATE_FX_H
/* Crate effects and sounds: MN9Gm26Pawn.BootExplosionEffect (ExplosionEffect + Gm26_ExplosionWoodSe) and Landed
   (LandedSound). Buster impacts keep Beck's own shot hit effect. */
#include <math.h>
#include "audio.h"
#include "crate.h"
#include "particles.h"

typedef struct {
    int sys_break, cue_break, cue_land, sys_explode, sys_mine_fire, cue_explode;
    /* Water Works: kind 0 are MN9Gm17IceBlockPawn (BreakEffectTemplate, stage-bank Break / LandSoundCue) */
    int ice_kind, sys_ice, cue_ice_break, cue_ice_land;
    int sys_rock[3], cue_gravel, cue_block;
    int sys_gm60, sys_gm61;  /* Ray stage: MN9Gm60Pawn / MN9Gm61Pawn BreakEffect (SeTable from the stage bank) */
} CrateFx;

static inline void crate_fx_init(CrateFx *f, const EffectLibrary *lib, const AudioBank *bank) {
    f->sys_break = effects_find(lib, "crate_break");
    f->cue_break = audio_find_cue(bank, "crate_break");
    f->cue_land = audio_find_cue(bank, "crate_land");
    /* Barrels still use the generic blast; Gm28 uses eff_MineFire and MN9_SE_bomb_Cue. */
    f->sys_explode = effects_find(lib, "explode_large");
    f->sys_mine_fire = effects_find(lib, "gm28_mine_fire");
    f->cue_explode = audio_find_cue(bank, "bomb");
    f->ice_kind = f->sys_ice = f->cue_ice_break = f->cue_ice_land = -1;
    for (int index = 0; index < 3; index++) f->sys_rock[index] = -1;
    f->cue_gravel = f->cue_block = -1;
    f->sys_gm60 = effects_find(lib, "gm60_break");
    f->sys_gm61 = effects_find(lib, "gm61_break");
}

static inline void crate_fx_rocks(CrateFx *f, const EffectLibrary *lib, const AudioBank *stage_bank) {
    static const char *const systems[3] = {"rock_break", "rock_break_small", "rock_break_hard"};
    for (int index = 0; index < 3; index++) f->sys_rock[index] = effects_find(lib, systems[index]);
    f->cue_gravel = stage_bank && stage_bank->blob ? audio_find_cue(stage_bank, "rock_gravel_break") : -1;
    f->cue_block = stage_bank && stage_bank->blob ? audio_find_cue(stage_bank, "rock_block_break") : -1;
}

/* After crate_fx_init on a stage whose crates0 are ice blocks; stage_bank may be NULL. */
static inline void crate_fx_ice(CrateFx *f, const EffectLibrary *lib, const AudioBank *stage_bank) {
    f->ice_kind = 0;
    f->sys_ice = effects_find(lib, "ice_break");
    f->cue_ice_break = stage_bank && stage_bank->blob ? audio_find_cue(stage_bank, "ice_break") : -1;
    f->cue_ice_land = stage_bank && stage_bank->blob ? audio_find_cue(stage_bank, "ice_land") : -1;
}

/* The wooden crate's break and land cues use the default UE3 SoundNodeAttenuation. */
static inline float crate_wood_volume(const CrateEvent *e, const Player *listener) {
    const float x = e->pos[0] - listener->plane_x, y = e->pos[1] - listener->y, z = e->pos[2] - listener->z - 64.0f;
    const float distance2 = x * x + y * y + z * z;
    if (distance2 >= 4000.0f * 4000.0f) return 0.0f;
    return fminf(1.0f, (4000.0f - sqrtf(distance2)) / 3600.0f);
}

/* mixer may be NULL (no audio). */
static inline void crate_fx_update(const CrateFx *f, EffectWorld *w, AudioMixer *m, const Crates *s,
                                   const Player *listener) {
    unsigned rock_sounds = 0;
    for (int i = 0; i < s->event_count; i++) {
        const CrateEvent *e = &s->events[i];
        const CrateKind *kind = e->crate >= 0 && e->crate < s->count ? &s->kinds[s->c[e->crate].kind] : NULL;
        const uint32_t flags = kind ? kind->flags : 0;
        const int ice = f->ice_kind >= 0 && e->crate >= 0 && e->crate < s->count && s->c[e->crate].kind == f->ice_kind;
        if ((flags & (CRATE_SHUTTER | CRATE_TANK)) && (e->type == CEV_BREAK || e->type == CEV_CRACK)) {
            const int tank = (flags & CRATE_TANK) != 0;
            if (e->type == CEV_BREAK) fx_spawn(w, tank ? f->sys_gm61 : f->sys_gm60, e->pos);
            if (m && m->cue_bank) {
                static const char *const cues[2][2] = {{"gm60_half", "gm60_break"}, {"gm61_half", "gm61_break"}};
                audio_play_bank_cue(m, audio_find_cue(m->cue_bank, cues[tank][e->type == CEV_BREAK]), 1.0f);
            }
        } else if ((flags & CRATE_ROCK) && e->type == CEV_BREAK) {
            const int index = (flags & CRATE_MACHINE_ONLY) ? 2 : (flags & CRATE_BEDROCK) ? 1 : 0;
            if (index == 0) fx_spawn_impact(w, f->sys_rock[index], e->pos);  /* submit riprap dust before debris meshes */
            else fx_spawn(w, f->sys_rock[index], e->pos);
            const int cue = index ? f->cue_block : f->cue_gravel;
            const unsigned bit = index ? 2u : 1u;
            if (m && cue >= 0 && !(rock_sounds & bit)) audio_play_bank_cue(m, cue, 1.0f);
            rock_sounds |= bit;
        } else if (ice && e->type == CEV_BREAK) {
            fx_spawn(w, f->sys_ice >= 0 ? f->sys_ice : f->sys_break, e->pos);
            if (m && f->cue_ice_break >= 0) audio_play_bank_cue(m, f->cue_ice_break, 1.0f);
        } else if (ice && e->type == CEV_LAND) {
            if (m && f->cue_ice_land >= 0) audio_play_bank_cue(m, f->cue_ice_land, 1.0f);
        } else if (e->type == CEV_BREAK) {
            fx_spawn(w, f->sys_break, e->pos);
            const float volume = m ? crate_wood_volume(e, listener) : 0.0f;
            if (volume > 0) audio_play(m, f->cue_break, volume);
        } else if (e->type == CEV_EXPLODE) {
            const int effect = kind && kind->blast_delay > 0.0f ? f->sys_mine_fire : f->sys_explode;
            fx_spawn(w, effect >= 0 ? effect : f->sys_break, e->pos);
            if (m) audio_play(m, f->cue_explode >= 0 ? f->cue_explode : f->cue_break, 1.0f);
        } else if (e->type == CEV_LAND && m) {
            const float volume = crate_wood_volume(e, listener);
            if (volume > 0) audio_play(m, f->cue_land, volume);
        }
    }
}

#endif
