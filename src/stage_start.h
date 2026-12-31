#ifndef MN9_STAGE_START_H
#define MN9_STAGE_START_H
/* The opening every stage map shares (Kismet SubSequenceGameStart in each *_Persistent00): 1 s fade-in, then the 'Core'
   emitter (pl01_start00) flies onto the player along InterpData_2 while BECK_appear plays and GFxAction_OpenMovie
   opens effectStart ("Systems / Ready... / GO!"); Beck is unhidden in PlayerAppearing (MN9Pl01Pawn.StartAppear:
   Pl01_Appearance + pl01_start01 at 'Center'). The movie's 'EffectStart PlayerStart' FSCommand hands over to the
   level's own scripts (the City's SubSeq_TutStartDemo, stage dialogues) and to the player.
   Ray (SeqCond_PlayerType 'Ray'): pl03_entry_dash flies the shorter InterpData_7 with MN9_PL3_Dash1_Cue, then
   Pl03_W00_Appearance's notifies play pl03_entry_landing at 'Root' and, at 0.5175 s, pl03_entry_shout at 'Center'. */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "particles.h"
#include "player.h"
#include "start_effect.h"

#define STAGE_START_FADE_TIME 1.0f   /* InterpData_5 InterpTrackFade 1 -> 0 */
#define STAGE_START_CORE_TIME 1.0f   /* InterpData_2 */
#define STAGE_START_RAY_CORE_TIME 0.5f  /* InterpData_7 */
#define STAGE_START_RAY_SHOUT 0.5175067f      /* AnimNotify_PlayParticleEffect_1 */
#define STAGE_START_RAY_SHOUT_SOUND 0.561f    /* AnimNotify_Sound_0 */
#define STAGE_START_BECK_BLEND 0.15f

/* InterpData_2 (CurveAutoClamped): offsets of the Core from the player, tangents per second. */
static const struct { float t, p[3], m[3]; } stage_start_core_keys[] = {
    {0.0f, {0, 0, 0}, {0, 0, 0}}, {0.001f, {-1032.0f, 0, 0}, {0, 0, 0}},
    {0.5f, {-372.1f, -320.2f, 576.0f}, {1033.1f, 0, 0}}, {1.0f, {0, 0, 0}, {0, 0, 0}}};
/* InterpData_7 (CIM_Linear): from behind the camera's left, above, onto the player; EulerTrack yaw 45 degrees. */
static const float stage_start_ray_core_from[3] = {-848.0f, -624.0f, 640.0f};
#define STAGE_START_RAY_CORE_YAW 0.7853982f
/* effectStart callbacks if start-effect.bin is missing (same ticks as the export). */
static const struct { int tick; uint32_t events; } stage_start_movie_fallback[] = {
    {11, START_EV_CHARA}, {18, START_EV_VOICE}, {31, START_EV_CHARA}, {119, START_EV_GO},
    {128, START_EV_PLAYER_START}, {248, START_EV_END}};

enum { STAGE_START_EV_CORE_START = 1, STAGE_START_EV_CORE_END = 2, STAGE_START_EV_BECK_APPEAR = 4,
       STAGE_START_EV_PLAYER_START = 8, STAGE_START_EV_SHOUT = 16, STAGE_START_EV_COLO_SPAWN = 32 };

/* COLO Common.SubSeq_GameStart: InterpData_27 fades in, opens effectStart and starts InterpData_25.
   The latter reveals Beck at 1 s and enables the forced battle at 2.5 s. */
#define STAGE_START_COLO_SPAWN_TIME (STAGE_START_FADE_TIME + 1.0f)
#define STAGE_START_COLO_ENABLE_TIME (STAGE_START_FADE_TIME + 2.5f)

typedef struct {
    int active;
    float t;              /* since the level started */
    float since_player;   /* since gameplay handoff; < 0 = still waiting on 'EffectStart PlayerStart' or COLO Start Game */
    int movie_tick;       /* last effectStart tick processed, -1 = not opened */
    const StartEffect *movie;
    uint32_t events;      /* STAGE_START_EV_* raised by the last update */
    float core_origin[3];
    int appearance_clip;
    int cue_beck_appear, cue_chara, cue_voice, cue_go;
    int ray;              /* the player model is Ray's */
    float core_time;
    int colo_swoop;
    float colo_player_at;  /* scheduled handoff after both the movie callback and InterpData_25 */
    const AudioBank *skin;  /* the player's skin bank: its beck_appear / ray_shout cues win */
} StageStart;

static inline void stage_start_init(StageStart *s, const AudioBank *bank, const Character *beck, const StartEffect *movie,
                                    int enabled) {
    memset(s, 0, sizeof(*s));
    s->active = enabled;
    s->since_player = enabled ? -1.0f : 0.0f;
    s->movie_tick = -1;
    s->movie = movie && movie->frame_count ? movie : NULL;
    s->appearance_clip = beck ? character_clip(beck, "Pl01_Appearance") : -1;
    s->cue_beck_appear = bank ? audio_find_cue(bank, "beck_appear") : -1;
    s->cue_chara = bank ? audio_find_cue(bank, "chara_display") : -1;
    s->cue_voice = bank ? audio_find_cue(bank, "sysv_na_1") : -1;
    s->cue_go = bank ? audio_find_cue(bank, "caption_go") : -1;
    s->ray = beck && character_clip(beck, "Pl03_W00_AttackNormal") >= 0;
    s->core_time = s->ray ? STAGE_START_RAY_CORE_TIME : STAGE_START_CORE_TIME;
}

/* Select only for fresh Beck Colosseum runs before ticking StageStart. */
static inline void stage_start_use_colo_swoop(StageStart *s) {
    s->colo_swoop = s->active && !s->ray;
}

static inline int stage_start_locks_input(const StageStart *s) { return s->active && s->since_player < 0.0f; }

static inline void stage_start_input(const StageStart *s, PlayerInput *in) {
    if (stage_start_locks_input(s)) memset(in, 0, sizeof(*in));
}

/* Skip to gameplay: no fade, the movie stops drawing, Beck visible. The caller stops the Core particle. */
static inline void stage_start_skip(StageStart *s) {
    if (!s->active) return;
    s->t = STAGE_START_FADE_TIME + STAGE_START_CORE_TIME + 1000.0f;  /* past the fade, Core and appearance blend */
    s->movie_tick = s->movie ? (int)s->movie->frame_count : -1;
    if (s->since_player < 0.0f) s->since_player = 0.0f;
    s->events = 0;
}

static inline void stage_start_play(AudioMixer *mixer, int cue) {
    if (mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* The skin bank's cue of that name, else the main bank's cue. */
static inline int stage_start_cue(const StageStart *s, const char *name, int fallback) {
    const int own = s->skin ? audio_find_cue(s->skin, name) : -1;
    return own >= 0 ? AUDIO_SKIN_CUE + own : fallback;
}

static inline uint32_t stage_start_movie_events(const StageStart *s, int tick) {
    if (s->movie) return s->movie->frames[tick].events;
    for (unsigned k = 0; k < sizeof(stage_start_movie_fallback) / sizeof(stage_start_movie_fallback[0]); k++)
        if (stage_start_movie_fallback[k].tick == tick) return stage_start_movie_fallback[k].events;
    return 0;
}

/* Call once per simulated frame before player_update; p is the player as of the previous frame. */
static inline void stage_start_update(StageStart *s, AudioMixer *mixer, const Player *p, float plane_x, float dt) {
    s->events = 0;
    if (!s->active) return;
    const float prev = s->t, core_at = STAGE_START_FADE_TIME, appear_at = STAGE_START_FADE_TIME + s->core_time;
    s->t += dt;
    if (s->since_player >= 0.0f) s->since_player += dt;
    if (s->colo_swoop) {
        if (prev < STAGE_START_COLO_SPAWN_TIME && s->t >= STAGE_START_COLO_SPAWN_TIME)
            s->events |= STAGE_START_EV_COLO_SPAWN;
    } else {
        if (prev < core_at && s->t >= core_at) {
            /* GetLocationAndRotation(Player): the collision cylinder centre. */
            s->core_origin[0] = plane_x;
            s->core_origin[1] = p->y;
            s->core_origin[2] = p->z + 64.0f;
            s->events |= STAGE_START_EV_CORE_START;
            stage_start_play(mixer, stage_start_cue(s, "beck_appear", s->cue_beck_appear));
        }
        if (prev < appear_at && s->t >= appear_at) s->events |= STAGE_START_EV_CORE_END | STAGE_START_EV_BECK_APPEAR;
        if (s->ray && prev < appear_at + STAGE_START_RAY_SHOUT && s->t >= appear_at + STAGE_START_RAY_SHOUT)
            s->events |= STAGE_START_EV_SHOUT;
        if (s->ray && prev < appear_at + STAGE_START_RAY_SHOUT_SOUND && s->t >= appear_at + STAGE_START_RAY_SHOUT_SOUND)
            stage_start_play(mixer, stage_start_cue(s, "ray_shout", -1));
    }
    if (s->t < core_at) return;
    const float fps = s->movie ? s->movie->fps : 60.0f;
    const int ticks = s->movie ? (int)s->movie->frame_count : 249, tick = (int)((s->t - core_at) * fps);
    while (s->movie_tick < tick && s->movie_tick + 1 < ticks) {
        const uint32_t ev = stage_start_movie_events(s, ++s->movie_tick);
        if (ev & START_EV_CHARA) stage_start_play(mixer, s->cue_chara);
        if (ev & START_EV_VOICE) stage_start_play(mixer, s->cue_voice);
        if (ev & START_EV_GO) stage_start_play(mixer, s->cue_go);
        if ((ev & START_EV_PLAYER_START) && s->since_player < 0.0f) {
            if (s->colo_swoop) {
                if (s->colo_player_at == 0.0f)
                    s->colo_player_at = fmaxf(core_at + (float)s->movie_tick / fps, STAGE_START_COLO_ENABLE_TIME);
            } else {
                s->since_player = fmaxf(0.0f, s->t - core_at - (float)s->movie_tick / fps);
                s->events |= STAGE_START_EV_PLAYER_START;
            }
        }
    }
    if (s->since_player < 0.0f && s->colo_player_at > 0.0f && s->t >= s->colo_player_at) {
        s->since_player = s->t - s->colo_player_at;
        s->events |= STAGE_START_EV_PLAYER_START;
    }
}

static inline int stage_start_beck_hidden(const StageStart *s) {
    const float appear_at = s->colo_swoop ? STAGE_START_COLO_SPAWN_TIME : STAGE_START_FADE_TIME + s->core_time;
    return s->active && s->t < appear_at;
}

/* Pl01_Appearance and its blend into the player's own animation; 0 = use the player's animation. */
static inline int stage_start_beck_pose(const StageStart *s, const Character *c, const Player *p, AnimLayer *from,
                                        AnimLayer *to, float *blend) {
    const float u = s->t - STAGE_START_FADE_TIME - s->core_time;
    if (!s->active || s->colo_swoop || !c || s->appearance_clip < 0 || u < 0.0f) return 0;
    const float len = character_clip_length(c, s->appearance_clip);
    if (u < len) {
        *from = *to = (AnimLayer){s->appearance_clip, u, 0};
        *blend = 1.0f;
        return 1;
    }
    if (u >= len + STAGE_START_BECK_BLEND) return 0;
    *from = (AnimLayer){s->appearance_clip, len, 0};
    *to = p->to;
    *blend = (u - len) / STAGE_START_BECK_BLEND;
    return 1;
}

/* World position of the flying Core while InterpData_2 (Ray: InterpData_7) runs. */
static inline int stage_start_core(const StageStart *s, float out[3]) {
    const float u = s->t - STAGE_START_FADE_TIME;
    const unsigned n = sizeof(stage_start_core_keys) / sizeof(stage_start_core_keys[0]);
    if (!s->active || s->colo_swoop || u < 0.0f || u > s->core_time) return 0;
    if (s->ray) {
        const float k = 1.0f - fminf(1.0f, u / s->core_time);
        for (int i = 0; i < 3; i++) out[i] = s->core_origin[i] + k * stage_start_ray_core_from[i];
        return 1;
    }
    unsigned k = 0;
    while (k + 2 < n && u >= stage_start_core_keys[k + 1].t) k++;
    const float dt = stage_start_core_keys[k + 1].t - stage_start_core_keys[k].t;
    const float x = fminf(1.0f, (u - stage_start_core_keys[k].t) / dt);
    const float h00 = 2 * x * x * x - 3 * x * x + 1, h10 = x * x * x - 2 * x * x + x, h01 = 3 * x * x - 2 * x * x * x,
                h11 = x * x * x - x * x;
    for (int i = 0; i < 3; i++)
        out[i] = s->core_origin[i] + h00 * stage_start_core_keys[k].p[i] + h10 * dt * stage_start_core_keys[k].m[i] +
                 h01 * stage_start_core_keys[k + 1].p[i] + h11 * dt * stage_start_core_keys[k + 1].m[i];
    return 1;
}

/* Black over the scene: the fade-in. */
static inline float stage_start_fade(const StageStart *s) {
    if (!s->active || s->t >= STAGE_START_FADE_TIME) return 0.0f;
    const float u = s->t / STAGE_START_FADE_TIME;
    return 1.0f - u * u * (3.0f - 2.0f * u);
}

/* effectStart tick to draw, -1 = none. */
static inline int stage_start_movie_frame(const StageStart *s) {
    return s->active && s->movie && s->movie_tick >= 0 && s->movie_tick < (int)s->movie->frame_count ? s->movie_tick
                                                                                                        : -1;
}

/* The opening's particles: core (beck_core / ray_entry_dash), appearance (beck_appear at 'Center' /
   ray_entry_landing at 'Root') and Ray's shout. */
typedef struct {
    int core, appear, shout;
} StageStartFx;

static inline void stage_start_fx_init(StageStartFx *f, const StageStart *s, const EffectLibrary *lib) {
    const int ray = lib && s->ray && effects_find(lib, "ray_entry_dash") >= 0;
    f->core = lib ? effects_find(lib, ray ? "ray_entry_dash" : "beck_core") : -1;
    f->appear = lib ? effects_find(lib, ray ? "ray_entry_landing" : "beck_appear") : -1;
    f->shout = ray ? effects_find(lib, "ray_entry_shout") : -1;
}

/* After stage_start_update and the player's pose; core_fx is the caller's handle of the flying core. */
static inline void stage_start_fx_update(const StageStart *s, const StageStartFx *f, EffectWorld *w, int *core_fx,
                                         const Character *c, const float (*skin)[12], const float model[12]) {
    float at[3];
    if (s->events & STAGE_START_EV_CORE_START) {
        *core_fx = fx_spawn_cinematic(w, f->core, s->core_origin);
        if (s->ray) fx_set_rotation(w, *core_fx, 0.0f, STAGE_START_RAY_CORE_YAW);
    }
    if (stage_start_core(s, at)) fx_move(w, *core_fx, at);
    if (s->events & STAGE_START_EV_CORE_END) {
        fx_deactivate(w, *core_fx);  /* Ray: SeqAct_Toggle_1 Turn Off */
        *core_fx = -1;
    }
    float center[3] = {model[9], model[10], model[11] + 75.0f};
    if (c) character_socket(c, "Center", skin, model, center);
    if (s->events & STAGE_START_EV_BECK_APPEAR) {
        const float foot[3] = {model[9], model[10], model[11]};
        fx_spawn_cinematic(w, f->appear, s->ray && f->shout >= 0 ? foot : center);
    }
    if (s->events & STAGE_START_EV_SHOUT) fx_spawn_cinematic(w, f->shout, center);
}

#endif
