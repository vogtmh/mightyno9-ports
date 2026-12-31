#ifndef MN9_TUTORIAL_TRAIN_H
#define MN9_TUTORIAL_TRAIN_H
/* The Tutorial's train fall (Map10_Tutorial_Persistent00 Main_Sequence): two maglev trains stand in the background
   below the road (InterpActor_2 = Tut_MaglevTrain01, InterpActor_4 = Tut_MaglevTrain00).
   - MN9HostPlayerTrigger_6 touch: SeqAct_ActorFactory_4 (eff_Explosion_large, SpawnCount 3, SpawnDelay 0.3, one per
     Note_Train_Explode_Point in order, the first at once) + SeqAct_PlaySound_7 Amb_Train_Explo_Cue at InterpActor_2.
   - ActorFactory_4 Finished (third spawn) -> SeqAct_Delay_8 0.25 -> SeqAct_Interp_4 (InterpActor_2 falls, InterpData_3),
     SeqAct_Interp_6 (InterpActor_4 rocks, InterpData_6, bReversePlayback) and SeqAct_PlaySound_8 Amb_Train_Fall_Cue.
   - Interp_4 SmokeStart: SeqAct_ActorFactory_7 (eff_Landingsmoke at Note_83, Note_82) and SeqAct_Delay_7 0.03 ->
     SeqAct_ActorFactory_9 (eff_pl_smoke at Note_2) -> SetProperty DrawScale 5 -> Delay_7 again, until SmokeEnd
     stops the Delay. Completed: Destroy InterpActor_2 (+ TrainFall_Flag).
   - Interp_6 smoke_0 / smoke_1: SeqAct_ActorFactory_5 (eff_Landingsmoke, SpawnCount 6 over Note_79 .. Note_85).
   Each SetProperty DrawScale 5 targets the factory's Spawned variable, i.e. only its LAST spawn. Checkpoint
   rollback restores this controller and its movers together; it has no separate respawn handler. */
#include "tutorial_gm11.h"

/* MN9HostPlayerTrigger_6: CylinderComponent_1 radius 149.375, half-height 837.5. */
#define TRAIN_TRIGGER_Y 38454.555f
#define TRAIN_TRIGGER_Z -510.1572f
#define TRAIN_TRIGGER_RADIUS 149.375f
#define TRAIN_TRIGGER_HALF 837.5f

#define TRAIN_EXPLODE_DELAY 0.3f   /* ActorFactory_4 SpawnDelay */
#define TRAIN_EXPLOSIONS 3
#define TRAIN_T_FALL ((TRAIN_EXPLOSIONS - 1) * TRAIN_EXPLODE_DELAY + 0.25f)  /* + SeqAct_Delay_8 */
#define TRAIN_FALL_LEN 2.0244405f  /* InterpData_3 */
#define TRAIN_SMOKE_END 1.43f      /* InterpData_3 SmokeEnd */
#define TRAIN_SMOKE_DELAY 0.03f    /* SeqAct_Delay_7 */
#define TRAIN_SMOKE_SCALE 5.0f     /* SeqAct_SetProperty_0 / _2 / _6 DrawScale */
#define TRAIN_ROCK_LEN 0.52f       /* InterpData_6, played backwards: smoke_1 @0.19, smoke_0 @0.07 */
static const float train_rock_events[2] = {TRAIN_ROCK_LEN - 0.19f, TRAIN_ROCK_LEN - 0.07f};

/* Note_66, Note_71, Note_67 (Tag Note_Train_Explode_Point). */
static const float train_explode_points[TRAIN_EXPLOSIONS][3] = {
    {1048, 37863, -870}, {1240, 37972, -717}, {1176, 37739, -613}};
static const float train_smoke_point[3] = {965, 38876, -876};                      /* Note_2 */
static const float train_start_smoke[2][3] = {{965, 38212, -876}, {965, 38580, -876}};  /* Note_83, Note_82 */
static const float train_rock_smoke[6][3] = {{965, 35608, -876}, {965, 35941, -876}, {965, 36309, -876},
                                             {965, 36796, -876}, {965, 37130, -876}, {965, 37498, -876}};
/* Note_79, 81, 80, 84, 86, 85 */

/* InterpData_3 (IMF_RelativeToInitial, actor rotation 0): Y / Z position and Euler X (roll, degrees). */
static const Gm11Key train_fall_y[] = {
    {0.0f, 87.98f, 1153.86f, 0, 1},          {0.8096f, 348.441f, 513.568f, 513.568f, 1},
    {1.2f, 704.262f, 1051.247f, 1051.247f, 1}, {1.48f, 933.461f, 0, 1330.537f, 1},
    {1.55f, 960.793f, 164.343f, 164.343f, 1}, {1.7f, 984.84f, 0, 1261.085f, 1},
    {2.02f, 924.91f, 0, 0, 0}};
static const Gm11Key train_fall_z[] = {
    {0.0f, -0.002f, 640.298f, 0, 1},          {0.8096f, 227.171f, 276.697f, 276.697f, 1},
    {1.2f, 332.034f, -230.139f, -230.139f, 1}, {1.48f, -153.75f, -3751.457f, -3751.457f, 1},
    {1.55f, -473.572f, -3810.841f, -3810.841f, 1}, {1.7f, -1574.901f, -5943.366f, -5943.366f, 1},
    {2.02f, -3390.326f, 0, 0, 0}};
static const Gm11Key train_fall_roll[] = {
    {0.0f, 0.0f, 81.835f, 0, 1},           {0.8096f, 21.204f, 46.985f, 46.985f, 1},
    {1.2f, 56.382f, 90.511f, 90.511f, 1},  {1.48f, 79.563f, 0, 41.069f, 1},
    {1.55f, 83.167f, 12.965f, 12.965f, 1}, {1.7f, 85.188f, 0, 120.66f, 1},
    {2.02f, 85.188f, 0, 0, 0}};
/* InterpData_6 (linear): Euler Y (pitch, degrees); its position keys stay within 0.06 units. */
static const Gm11Key train_rock_pitch[] = {
    {0.0f, 0.0f, 0, 0, 0}, {0.11f, -5.999f, 0, 0, 0}, {0.23f, 0.0f, 0, 0, 0}, {0.37f, 5.999f, 0, 0, 0},
    {0.52f, 0.0f, 0, 0, 0}};

/* Amb_Train_Explo_Cue: SoundNodeAttenuation RadiusMin 2000, RadiusMax 4000, linear; Amb_Train_Fall_Cue has none. */
#define TRAIN_ATTEN_MIN 2000.0f
#define TRAIN_ATTEN_MAX 4000.0f

enum { TRAIN_CUE_EXPLO, TRAIN_CUE_FALL, TRAIN_CUES };
static const char *const train_cue_names[TRAIN_CUES] = {"train_explo", "train_fall"};
enum { TRAIN_FX_EXPLODE, TRAIN_FX_DUST, TRAIN_FX_SMOKE, TRAIN_FXS };
static const char *const train_fx_names[TRAIN_FXS] = {"explode_large", "landing_smoke", "dash_smoke"};

typedef struct {
    Level *level;
    int active;
    int train, rocker;  /* movers InterpActor_2, InterpActor_4 */
    int touched;
    float t;  /* since the touch */
    int explosions, falling, rock_events, smokes, done;
    int cue[TRAIN_CUES], fx[TRAIN_FXS];
} TutorialTrain;

/* Call after tutorial_gm11_init (it clears every mover's state). */
static inline void tutorial_train_init(TutorialTrain *g, Level *level, const AudioBank *bank,
                                       const EffectLibrary *lib) {
    memset(g, 0, sizeof(*g));
    g->level = level;
    for (int i = 0; i < TRAIN_CUES; i++) g->cue[i] = bank ? audio_find_cue(bank, train_cue_names[i]) : -1;
    for (int i = 0; i < TRAIN_FXS; i++) g->fx[i] = lib ? effects_find(lib, train_fx_names[i]) : -1;
    g->train = level_mover_find(level, "InterpActor_2");
    g->rocker = level_mover_find(level, "InterpActor_4");
    g->active = g->train >= 0 && level->mover_state != NULL;
}

static inline void train_spawn(TutorialTrain *g, EffectWorld *fx, int system, const float pos[3], float scale) {
    if (!fx) return;
    /* The 24-instance world overflows during the fall: bursts may evict the oldest smoke puff. */
    const int h = system == TRAIN_FX_SMOKE ? fx_spawn(fx, g->fx[system], pos) : fx_spawn_impact(fx, g->fx[system], pos);
    if (h >= 0 && scale != 1.0f) fx_set_scale(fx, h, scale);
}

/* ActorFactory over its spawn points in order; DrawScale only reaches the last spawn. */
static inline void train_spawn_all(TutorialTrain *g, EffectWorld *fx, const float (*points)[3], int n) {
    for (int k = 0; k < n; k++) train_spawn(g, fx, TRAIN_FX_DUST, points[k], k == n - 1 ? TRAIN_SMOKE_SCALE : 1.0f);
}

static inline void tutorial_train_update(TutorialTrain *g, float dt, const Player *p, AudioMixer *mixer,
                                         EffectWorld *fx) {
    if (!g->active || g->done) return;
    if (!g->touched) {
        const float cz = p->z + GM11_PLAYER_HALF;
        if (fabsf(p->y - TRAIN_TRIGGER_Y) >= TRAIN_TRIGGER_RADIUS + GM11_PLAYER_RADIUS ||
            fabsf(cz - TRAIN_TRIGGER_Z) >= TRAIN_TRIGGER_HALF + GM11_PLAYER_HALF)
            return;
        g->touched = 1;
        g->t = 0.0f;
        if (mixer && g->cue[TRAIN_CUE_EXPLO] >= 0) {
            const float *a = g->level->movers[g->train].location;
            const float d[3] = {a[0] - p->plane_x, a[1] - p->y, a[2] - cz};
            const float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            const float v = dist <= TRAIN_ATTEN_MIN ? 1.0f
                            : dist >= TRAIN_ATTEN_MAX ? 0.0f
                                                      : (TRAIN_ATTEN_MAX - dist) / (TRAIN_ATTEN_MAX - TRAIN_ATTEN_MIN);
            if (v > 0.0f) audio_play(mixer, g->cue[TRAIN_CUE_EXPLO], v);
        }
    } else {
        g->t += dt;
    }
    while (g->explosions < TRAIN_EXPLOSIONS && g->t >= g->explosions * TRAIN_EXPLODE_DELAY)
        train_spawn(g, fx, TRAIN_FX_EXPLODE, train_explode_points[g->explosions++], 1.0f);
    const float f = g->t - TRAIN_T_FALL;
    if (f < 0.0f) return;
    if (!g->falling) {  /* SmokeStart fires with the first frame of the Matinee */
        g->falling = 1;
        if (mixer && g->cue[TRAIN_CUE_FALL] >= 0) audio_play(mixer, g->cue[TRAIN_CUE_FALL], 1.0f);
        train_spawn_all(g, fx, train_start_smoke, 2);
    }
    while ((g->smokes + 1) * TRAIN_SMOKE_DELAY <= fminf(f, TRAIN_SMOKE_END)) {
        train_spawn(g, fx, TRAIN_FX_SMOKE, train_smoke_point, TRAIN_SMOKE_SCALE);
        g->smokes++;
    }
    if (g->rocker >= 0) {
        const float r = fminf(f, TRAIN_ROCK_LEN);
        g->level->mover_state[g->rocker].pitch =
            gm11_curve(train_rock_pitch, GM11_N(train_rock_pitch), TRAIN_ROCK_LEN - r) * 0.017453293f;
        while (g->rock_events < 2 && f >= train_rock_events[g->rock_events]) {
            train_spawn_all(g, fx, train_rock_smoke, 6);
            g->rock_events++;
        }
    }
    LevelMoverState *s = &g->level->mover_state[g->train];
    if (f >= TRAIN_FALL_LEN) {  /* Completed -> SeqAct_Destroy_7 */
        s->destroyed = 1;
        g->done = 1;
        level_movers_update(g->level);
        return;
    }
    s->offset[1] = gm11_curve(train_fall_y, GM11_N(train_fall_y), f) - train_fall_y[0].v;
    s->offset[2] = gm11_curve(train_fall_z, GM11_N(train_fall_z), f) - train_fall_z[0].v;
    s->roll = gm11_curve(train_fall_roll, GM11_N(train_fall_roll), f) * 0.017453293f;
    level_movers_update(g->level);
}

#endif
