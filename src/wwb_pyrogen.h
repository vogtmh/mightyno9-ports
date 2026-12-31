#ifndef MN9_WWB_PYROGEN_H
#define MN9_WWB_PYROGEN_H
/* Pyrogen (Mighty No. 1) melting the Water Works ice once the Oil Platform is cleared (Map05_WWB_Persistent00
   Kismet, SubSeq_CheckBs01Help02 / Trigger_1):
   - SkeletalMeshActorMAT_1 ("1_Bs01", background walkway) charges with bs01_Explosion_charge on F_Spine2 (Interp_4,
     Bs01_ExplosionHeraldDemo looping) until Beck touches Trigger_1: MS0008, then Delay_1 (2.5 s) -> Interp_1
     (InterpData_1, 2.09 s): Bs01_ExplosionAttackHerald, ExplosionAttackLoop from 0.5, ExplosionAttackReturnFront
     at 1.7; Explosion (0.6): bs01_Explosion on F_Spine2 and FireBlast, 0.05 s later at Note_0 / Note_1; Fade_Out
     (0.7): white 0.5 s (MN9_White_Fade_Cue); Fade_In (1.2): back in 0.5 s, Bs01SlipFloorOff -> WWB07:Event0308
     clears the sublevels' bSlipFloor and changes the targeted IceOpacity materials. Completed: Bs01_StayFront (Interp_9).
   - MS0008's EndMessage opens MS0009 (stage dialogue AFTER).
   - A restart from RestartID 7 on (past Trigger_1) goes straight to the melted state (SubSeq_Bs01Help02After).
   The Oil Plant check is only on the Beck story branch. Otherwise Pyrogen and the trigger are destroyed. */
#include <math.h>
#include <string.h>
#include "audio.h"
#include "character.h"
#include "particles.h"
#include "player.h"
#include "stage_dialogue.h"

enum { WWBP_CHARGING, WWBP_MESSAGE, WWBP_WAITING, WWBP_BLAST, WWBP_DONE };
enum { WWBP_EV_MESSAGE = 1, WWBP_EV_BLAST = 2, WWBP_EV_EXPLOSION = 4, WWBP_EV_BURSTS = 8, WWBP_EV_FADE = 16,
       WWBP_EV_MELT = 32 };

#define WWBP_DELAY 2.5f        /* Delay_1 after MS0008 opens */
#define WWBP_LENGTH 2.09f      /* InterpData_1 */
#define WWBP_EXPLOSION 0.6f
#define WWBP_BURSTS 0.65f      /* + Delay_10 */
#define WWBP_FADE_OUT 0.7f
#define WWBP_FADE_IN 1.2f
#define WWBP_FADE_TIME 0.5f    /* NotifyStartFade FadeTime */
#define WWBP_HERALD_LOOP 5.11f /* InterpData_3 */
#define WWBP_STAY_LOOP 1.4f    /* InterpData_0 / InterpData_6 */
/* SkeletalMeshActorMAT_1 (yaw 16384: facing +Y, the boss model's identity). Drop the port's pose and attached
   effects 64 units from the authored Z=-3248 to match the retail silhouette at the tank railing. */
static const float wwbp_actor[3] = {1024.0f, 53216.0f, -3248.0f - 64.0f};
/* Trigger_1 (y, z, radius, half height) and the two world-space bursts stay at their authored positions. */
static const float wwbp_trigger[4] = {51657.711f, -3071.636f, 150.0f, 250.0f};
static const float wwbp_notes[2][3] = {{790.533f, 52537.176f, -3104.0f}, {929.281f, 54314.996f, -3104.0f}};

typedef struct {
    int enabled;  /* Oil Platform cleared */
    int state;    /* WWBP_* */
    float t, idle_t;
    unsigned events;
    /* The drawn Pyrogen's F_Spine2, F_Head, F_LHand, F_RHand (set by the renderer). */
    float sockets[4][3];
    int sockets_valid;
} WaterWorksPyro;

static inline int wwb_pyro_available(int character, int story, int oil_cleared) {
    return character == PLAYER_BECK && story && oil_cleared;
}

static inline void wwb_pyro_reset(WaterWorksPyro *p, int enabled) {
    memset(p, 0, sizeof(*p));
    p->enabled = enabled;
}

/* ExtraCost 7 on MN9RestartTrigger_25 is the last authored restart ID in this map.
   MN9L preserves the cylinder's Y/Z box, not ExtraCost (53763.344, -3104.288; radius 150, height 355). */
static inline int wwb_pyro_checkpoint_after(const Level *level, const Player *player) {
    const int volume = player->checkpoint_volume;
    for (uint32_t i = 0; i < level->volume_count; i++) {
        const LevelVolume *v = &level->volumes[i];
        if (v->type != VOLUME_CHECKPOINT || fabsf(v->box[0] - 53613.344f) > 0.1f ||
            fabsf(v->box[1] + 3459.288f) > 0.1f || fabsf(v->box[2] - 53913.344f) > 0.1f ||
            fabsf(v->box[3] + 2749.288f) > 0.1f) continue;
        if (volume >= 0) return volume == (int)i;
        /* Older pause restarts dropped the index. Recover it only from a saved pose that overlaps the
           authored activation box (the player_box used by check_volumes), never from the current Y. */
        return player->checkpoint[0] + 34.0f >= v->box[0] && player->checkpoint[0] - 34.0f <= v->box[2] &&
               player->checkpoint[1] + 128.0f >= v->box[1] && player->checkpoint[1] <= v->box[3];
    }
    return 0;
}

/* Help02After: no replay, no fade, and the same remote event as the live blast. */
static inline void wwb_pyro_restore(WaterWorksPyro *p, const Level *level, const Player *player, int saved_melt) {
    p->state = p->enabled && (saved_melt || wwb_pyro_checkpoint_after(level, player)) ? WWBP_DONE : WWBP_CHARGING;
    p->t = p->idle_t = 0.0f;
    p->events = 0;
}

static inline int wwb_pyro_melted(const WaterWorksPyro *p) {
    return p->enabled && (p->state == WWBP_DONE || (p->state == WWBP_BLAST && p->t >= WWBP_FADE_IN));
}

static inline int wwbp_crossed(float before, float now, float t) { return before < t && now >= t; }

static inline void wwb_pyro_update(WaterWorksPyro *p, const Player *player, const Level *level,
                                  StageDialogueRun *dialogue, AudioMixer *mixer, int show_dialogue, float dt) {
    p->events = 0;
    if (!p->enabled) return;
    if (player_has_event(player, PEV_RESPAWN)) {
        wwb_pyro_restore(p, level, player, p->state == WWBP_DONE);
        stage_dialogue_rearm(dialogue, mixer, 8);
        stage_dialogue_rearm(dialogue, mixer, 9);
        return;
    }
    p->idle_t += dt;
    switch (p->state) {
    case WWBP_CHARGING:
        if (player->dead_time <= 0.0f && !player->hidden &&
            fabsf(player->y - wwbp_trigger[0]) < wwbp_trigger[2] + 34.0f &&
            fabsf(player->z + 64.0f - wwbp_trigger[1]) < wwbp_trigger[3] + 64.0f) {
            p->state = WWBP_MESSAGE;
            p->events |= WWBP_EV_MESSAGE;
            if (show_dialogue) stage_dialogue_trigger(dialogue, 8);
        }
        break;
    case WWBP_WAITING:
        if ((p->t += dt) >= WWBP_DELAY) {
            p->state = WWBP_BLAST;
            p->t = 0.0f;
            p->events |= WWBP_EV_BLAST;
        }
        break;
    case WWBP_BLAST: {
        const float a = p->t, b = p->t += dt;
        if (wwbp_crossed(a, b, WWBP_EXPLOSION)) p->events |= WWBP_EV_EXPLOSION;
        if (wwbp_crossed(a, b, WWBP_BURSTS)) p->events |= WWBP_EV_BURSTS;
        if (wwbp_crossed(a, b, WWBP_FADE_OUT)) p->events |= WWBP_EV_FADE;
        if (wwbp_crossed(a, b, WWBP_FADE_IN)) p->events |= WWBP_EV_MELT;
        if (b >= WWBP_LENGTH) {
            p->state = WWBP_DONE;
            p->t = 0.0f;
        }
        break;
    }
    case WWBP_DONE:
        p->t += dt;
        break;
    default:
        break;
    }
}

/* Run after stage_dialogue_update: queuing isn't Success. A busy window delays the open, not the blast timer. */
static inline void wwb_pyro_dialogue(WaterWorksPyro *p, const StageDialogueRun *dialogue) {
    if (p->state != WWBP_MESSAGE) return;
    const int i = dialogue->data ? dialogue_index(dialogue->data, 8) : -1;
    if (i >= 0 && ((dialogue->current == i && message_active(&dialogue->msg)) || dialogue->ended_id == 8)) {
        p->state = WWBP_WAITING;
        p->t = 0.0f;
    } else if (i < 0 || dialogue->wait[i] < 0.0f) {
        /* The original Failed output is unconnected. If the port cannot open MS0008 (e.g. no dialogue
           assets), settle to Help02After rather than leaving a pending scene or faking a successful open. */
        p->state = WWBP_DONE;
        p->t = 0.0f;
    }
}

/* The white fade: out over 0.5 s from Fade_Out, back in over 0.5 s from Fade_In. */
static inline float wwb_pyro_white(const WaterWorksPyro *p) {
    if (!p->enabled) return 0.0f;
    const float t = p->state == WWBP_BLAST ? p->t : p->state == WWBP_DONE ? WWBP_LENGTH + p->t : -1.0f;
    if (t < WWBP_FADE_OUT) return 0.0f;
    if (t < WWBP_FADE_IN) return fminf(1.0f, (t - WWBP_FADE_OUT) / WWBP_FADE_TIME);
    return fmaxf(0.0f, 1.0f - (t - WWBP_FADE_IN) / WWBP_FADE_TIME);
}

/* Both sets of Event0308 receivers change together, under the white fade or on checkpoint restore. */
static inline void wwb_pyro_surface(const WaterWorksPyro *p, Level *level, Player *player) {
    player->slip_melted = wwb_pyro_melted(p);
    level_wwb_ice(level, player->slip_melted);
}

/* InterpData_1's SlotA / SlotB: from = SlotA, to = SlotB, blend = SlotB's share; the model at the actor (camera within
   4000). Returns 0 when Pyrogen is not here or far away. */
static inline int wwb_pyro_pose(const WaterWorksPyro *p, float camera_y, const char **from, float *from_t,
                                int *from_loop, const char **to, float *to_t, int *to_loop, float *blend,
                                float model[12]) {
    if (!p->enabled || fabsf(wwbp_actor[1] - camera_y) > 4000.0f) return 0;
    *from_loop = *to_loop = 0;
    *blend = 1.0f;
    if (p->state == WWBP_BLAST) {
        const float t = p->t;
        *from = "Bs01_ExplosionAttackLoop";
        *from_t = fmaxf(t - 0.5f, 0.0f);
        *from_loop = 1;
        if (t < 1.7f) {
            *to = "Bs01_ExplosionAttackHerald";
            *to_t = t;
            /* SlotB 1 until 0.37 (CurveAutoClamped) to 0 at 0.5 */
            const float u = fminf(fmaxf((t - 0.37f) / 0.13f, 0.0f), 1.0f);
            *blend = 1.0f - u * u * (3.0f - 2.0f * u);
        } else {
            *to = "Bs01_ExplosionAttackReturnFront";
            *to_t = t - 1.7f;
        }
    } else {
        const int done = p->state == WWBP_DONE;
        *from = *to = done ? "Bs01_StayFront" : "Bs01_ExplosionHeraldDemo";
        *from_t = *to_t = fmodf(done ? p->t : p->idle_t, done ? WWBP_STAY_LOOP : WWBP_HERALD_LOOP);
        *from_loop = *to_loop = 1;
    }
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, wwbp_actor[0], wwbp_actor[1], wwbp_actor[2]};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* Boot_No01's body fire, Interp_4's charge (destroyed when the blast starts), the explosions and sounds. */
static inline void wwb_pyro_store_sockets(WaterWorksPyro *p, const Character *c, const float (*skin)[12],
                                          const float model[12]) {
    static const char *const names[4] = {"F_Spine2", "F_Head", "F_LHand", "F_RHand"};
    p->sockets_valid = 1;
    for (int k = 0; k < 4; k++)
        if (!character_socket(c, names[k], skin, model, p->sockets[k])) p->sockets_valid = 0;
}

typedef struct {
    int body[4], charge;
} WaterWorksPyroFx;

static inline void wwb_pyro_fx_init(WaterWorksPyroFx *f) {
    for (int k = 0; k < 4; k++) f->body[k] = -1;
    f->charge = -1;
}

static inline void wwbp_attached(EffectWorld *w, int *handle, const char *system, int on, const float at[3]) {
    if (!on) {
        if (*handle >= 0) fx_deactivate(w, *handle);
        *handle = -1;
        return;
    }
    if (!fx_alive(w, *handle)) *handle = fx_spawn(w, effects_find(w->lib, system), at);
    fx_move(w, *handle, at);
}

static inline void wwbp_cue(AudioMixer *m, const char *name, int bank) {
    if (!m) return;
    if (!bank) audio_play(m, audio_find_cue(m->bank, name), 1.0f);
    else if (m->cue_bank) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, name), 1.0f);
}

static inline void wwb_pyro_effects(WaterWorksPyroFx *f, const WaterWorksPyro *p, EffectWorld *w, AudioMixer *m,
                                    float camera_y) {
    static const char *const body[4] = {"bs01_bodyfire_chest", "bs01_bodyfire_head", "bs01_bodyfire_hand",
                                        "bs01_bodyfire_hand"};
    const int near = p->enabled && fabsf(wwbp_actor[1] - camera_y) < 4000.0f;
    for (int k = 0; k < 4; k++) {
        float at[3] = {wwbp_actor[0], wwbp_actor[1], wwbp_actor[2] + (k == 1 ? 200.0f : 110.0f)};
        if (p->sockets_valid) memcpy(at, p->sockets[k], sizeof(at));
        wwbp_attached(w, &f->body[k], body[k], near && p->sockets_valid, at);
    }
    float spine[3] = {wwbp_actor[0], wwbp_actor[1], wwbp_actor[2] + 110.0f};
    if (p->sockets_valid) memcpy(spine, p->sockets[0], sizeof(spine));
    wwbp_attached(w, &f->charge, "bs01_explosion_charge",
                  near && p->state < WWBP_BLAST, spine);
    if (p->events & WWBP_EV_EXPLOSION) {
        fx_spawn_impact(w, effects_find(w->lib, "bs01_explosion"), spine);
        wwbp_cue(m, "bs01_fire_blast", 1);
    }
    for (int k = 0; k < 2 && (p->events & WWBP_EV_BURSTS); k++)
        fx_spawn_impact(w, effects_find(w->lib, "bs01_explosion"), wwbp_notes[k]);
    if (p->events & WWBP_EV_FADE) wwbp_cue(m, "white_fade", 0);
}

#endif
