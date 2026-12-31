#ifndef MN9_FACTORY_H
#define MN9_FACTORY_H
/* The Robot Factory (Map14_Factory): its Main_Sequence.Gimmicks (stages/factory/factory.bin, factory.rs).
   - MN9Gm42Pawn switches (crate kinds CRATE_SWITCH, crates1/2.bin): a hit switches one on (TakeDamage ->
     StateSwitchON); Gm42_OnePush stays on, Gm42_TimeOut goes back to StateWait after TimeSwitchOff
     (StateSwitchON: Sleep(TimeSwitchOff)), a hit while on restarts that.
   - Every SwitchDoor_* / LaserWire_* subsequence polls its switch's bSwitchOnOff (0.03 s) and sets the target's
     bOpen (MN9Gm53Pawn shutters) or clears bActive (MN9Gm37Manager laser nets) while it is on.
   - MN9Gm53Pawn: StateOpen sleeps 0.5 s, then plays DoorAnim (Gm39_DoorOpen) forward; CheckOpenAndClose drops to
     StateClose (the anim backwards) as soon as bOpen clears, StateClosed reopens it.
   - MN9Gm37Manager: the factory's managers override SwitchTime1 / OmenTime0 / OmenTime1 to 0, so SwitchTimer never
     hands over (SwitchTime[1] <= 0) and every part's death line burns while bActive (no omen).
   - ContainerGenerator_*: while Beck touches its TriggerVolume, an ActorFactory drops an archetype at the Note
     (Gm26_TypeIron containers onto the belts, ContainerGenerator_1 Zk24 robots), then waits Boot Duration;
     at most Boot Num Limit of them live at once (SeqEvent_Death counts them down).
   - Bs19Event_Begin (until restart id 3): Trigger_6 boots Bs19_BattleFirst (MN9Bs19Pawn at Note_2) and opens
     MN9Gm38Pawn_8; Trigger_7 closes it, MN9BossGauge, ForcedBattleTimeClear 45 and Bs19Battle: Delay (1 s) ->
     bRequiredAlert -> StateCreatingEnemy (StartAlert, OpenShutter: Bs12BG_OpenStart, CloseShutter after
     BS19_TIME_CLOSE_SHUTTER; once open SetHit(true), Sleep(BS19_TIME_ALERT) -> StateDefence, bEndAlert) -> Wave_N
     (WaveIndex 1..4, wrapping) boots its enemies (factory.bin v2) -> GenerateCounter back to 0 -> Delay (1 s) ->
     WaveIndex + 1 -> bRequiredAlert again. bDieStart -> PlayerDemo, kill the wave, Delay 2, white fade,
     Delay 0.5, BossDying, Delay 0.1, Destroy, Delay 0.5, fade in, control -> gauge off, MN9Gm38Pawn_9 opens;
     Trigger_14 locks it shut behind Beck (bLockClose). BossBeforeDying explodes every 0.2 s (Explode: 3 of 10 none,
     2 eff_Explosion_large, else eff_Explosion within CollisionRadius, up to BS19_HEIGHT_EXPLODE_MAX). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "crate.h"
#include "enemy.h"
#include "file_io.h"
#include "player.h"
#include "boss_rates.h"
#include "tutorial_boss.h"

#define FACTORY_SWITCHES 16
#define FACTORY_DOORS 4
#define FACTORY_DOORS_DRAWN 3
#define FACTORY_NETS 8
#define FACTORY_NET_PARTS 4
#define FACTORY_GENERATORS 4
#define FACTORY_GEN_LIVE 8
#define FACTORY_DOOR_SLEEP 0.5f   /* StateOpen: Sleep(0.5) before AnimDoor(1) */
#define FACTORY_DOOR_RANGE 6000.0f
#define FACTORY_NET_DAMAGE 4      /* port: as the Capitol's Gm37 webs (G7), not HAP_Kill */
#define FACTORY_POLL 0.1f         /* the generators' Delay 0.1 check loop */
enum { FDOOR_CLOSED, FDOOR_OPENING, FDOOR_OPENED, FDOOR_CLOSING };
enum { FACTORY_EV_SWITCH = 1, FACTORY_EV_OPEN = 2, FACTORY_EV_CLOSE = 4, FACTORY_EV_BS19_OPEN = 8,
       FACTORY_EV_BS19_CLOSE = 16, FACTORY_EV_BS19_BOMB = 32, FACTORY_EV_WHITE = 64, FACTORY_EV_GM38_MOVE = 128,
       FACTORY_EV_GM38_CLOSE = 256, FACTORY_EV_BS19_HIT = 512, FACTORY_EV_BS19_ABSORB = 1024, FACTORY_EV_MESSAGE = 2048,
       FACTORY_EV_SKIP = 4096 };
/* Bs19Battle's Wave_0..3 boot Zk24 / Zk01 / Zk28 / Zk04 / Zk16, Demo_3's generators Zk16 / Zk12 (models loaded with
   the stage's own). */
#define FACTORY_BATTLE_TYPES (1ull << ENEMY_ZK01 | 1ull << ENEMY_ZK04 | 1ull << ENEMY_ZK16 | 1ull << ENEMY_ZK24 | \
                              1ull << ENEMY_ZK28 | 1ull << ENEMY_ZK12)
#define FACTORY_WAVES 4
#define FACTORY_WAVE_SPAWNS 8
#define FACTORY_BS19_LIVE 16
/* MN9Bs19Pawn defaults (Bs19_BattleFirst: BS19_TIME_CLOSE_SHUTTER 5). */
#define BS19_Y 24304.0f              /* Note_2 */
#define BS19_Z 704.0f
#define BS19_HEALTH 240
#define BS19_WEAKEN 80.0f
#define BS19_HEAL_WEAKEN 20.0f
#define BS19_WEAKEN_WAIT 3.0f
#define BS19_RADIUS 240.0f           /* CollisionCylinder */
#define BS19_HALF 40.0f
#define BS19_CYLINDER_Z 316.0f      /* InitColisionCylinder: 256 + Mesh.Translation.Z */
#define BS19_MESH_Z 60.0f            /* Default__MN9Bs19Pawn.MySkeletalMeshComponent Translation, Scale3D 0.9 */
#define BS19_MESH_SCALE 0.9f
#define BS19_SCREEN_YAW 165.0f       /* the 'screen' socket: the pawn faces left, Bs12BG's M_Center turns it by -15 */
#define BS19_ABSORB_RADIUS 200.0f
#define BS19_TIME_CLOSE_SHUTTER 5.0f
#define BS19_TIME_ALERT 1.5f
#define BS19_WINDOW_DAMAGE 0.5f
#define BS19_CONTACT_DAMAGE 4
#define BS19_EXPLODE_SPAN 0.2f
#define BS19_SHAKE_SPAN 0.6f
#define BS19_EXPLODE_HEIGHT 1000.0f
#define BS19_KISMET_DELAY 1.0f       /* SeqAct_Delay default Duration */
#define BS19_DIE_DELAY 2.0f
#define BS19_FADE 1.0f               /* SeqAct_NotifyStartFade */
#define BS19_DOOR_HALF_Y 64.4f       /* Gm38_TypeStandard, as src/tutorial_boss.h */
#define BS19_DOOR_Z0 -9.0f
#define BS19_DOOR_Z1 573.0f
enum { BS19_CLIP_STAY, BS19_CLIP_OPEN_START, BS19_CLIP_OPEN, BS19_CLIP_CLOSE, BS19_CLIP_DAMAGE, BS19_CLIPS };
enum { BS19_IDLE, BS19_WAIT, BS19_BATTLE, BS19_DYING, BS19_DONE };
enum { BS19K_DELAY, BS19K_ALERT, BS19K_KILL, BS19K_NEXT };
/* Demo_3 (src/factory.h factory_demo3_update): Trigger_4, Note_32, MN9Gm38Pawn_0 / _1, Trigger_17, the towers'
   Note_30 / Note_9 (x 1800), BattleEvent's SeqAct_Interp_1 and its DamageLevel1..3 events. */
#define D3_PATTERNS 8
#define D3_LIVE 16
#define D3_NOTE32_Y 44550.0f
#define D3_TOWER_X 1800.0f
#define D3_TOWER_FX_RANGE 3500.0f
#define D3_BATTLE_TIME 35.0f
#define D3_LIVE_LIMIT 5          /* "Wait Kill All": GenerateCounter < 5 */
#define D3_GENERATE_DELAY 0.5f   /* SeqAct_Delay_9 / _8 */
#define D3_POLL 0.03f            /* SeqAct_Delay_0 */
#define D3_DYING_DELAY 3.0f      /* EndDemo SeqAct_Delay_12 / _9 before BossDying */
#define D3_TOWER_TINT 0.8f
#define D3_INTERP_FINISH 4.486f  /* InterpData_9 Finish -> MS0009 */
#define D3_ZOOM_TIME 0.5023f     /* "Zoom Bs04" InterpData_10 */
#define D3_CAMERA_BLEND 0.5f     /* MN9SeqActCamInterpToCamActor_1 BlendTime, _0 ReturnBlendTime */
#define D3_RESTART_DELAY 0.1f    /* "Game Restart" SeqAct_Delay_1 */
#define D3_SKIP_CHECK 0.1f       /* "SkipCheck" SeqAct_Delay_0: MN9SeqEventKismetSkip_2 from then */
#define D3_SKIP_FADE 0.5f        /* NotifyStartFade_6 / _4 */
enum { D3_IDLE, D3_WALK, D3_SCENE, D3_BATTLE, D3_END, D3_DONE };
/* Sequence_24 after CloseDoor: Interp_9, MS0009, Zoom Bs04, MS0010, the camera's return and Game Restart; D3S_SKIP:
   the skip's fade in before Game Restart. */
enum { D3S_INTERP, D3S_MS0009, D3S_ZOOM, D3S_MS0010, D3S_RETURN, D3S_SKIP };
static const float d3_trigger[4] = {44263.87f, 893.59f, 40.0f, 200.0f};      /* Trigger_4 (radius: Trigger's 40) */
static const float d3_lock_trigger[4] = {48108.82f, 939.05f, 200.0f, 500.0f}; /* Trigger_17 */
static const float d3_doors[2][2] = {{44350.0f, 695.0f}, {47034.0f, 695.0f}};
static const float d3_towers[2][2] = {{45048.0f, 630.0f}, {46350.0f, 630.0f}};
static const float d3_damage_times[3] = {8.75f, 17.5f, 26.25f};

typedef struct {
    float pos[2];
    int timeout, crate, on;
    float time_off, t;
} FactorySwitch;

typedef struct {
    float pos[3];
    int model, switch_index, state;
    float sleep, t;     /* t: DoorAnim time, 0 closed .. clip length open */
    float box[4];       /* closed shutter on the plane */
} FactoryDoor;

typedef struct {
    int switch_index, count;
    float parts[FACTORY_NET_PARTS][4];
    float depth[FACTORY_NET_PARTS][2];
} FactoryNet;

typedef struct {
    int kind;           /* 0 Gm26 iron container (crate kind 0), 1 Zk24 */
    float spawn[2], duration, trigger[4];
    int limit, touched, live[FACTORY_GEN_LIVE], live_count;
    float wait;
} FactoryGenerator;

typedef struct {
    int type, facing;
    float pos[2], param[2];
    uint32_t flags;
} FactorySpawn;

typedef struct {
    int count;
    FactorySpawn spawns[FACTORY_WAVE_SPAWNS];
} FactoryWave;

/* Bs19Event_Begin's room: the two Gm38 doors (8 entrance, 9 exit), its triggers and the MN9Bs19Pawn. */
typedef struct {
    int step, kismet, wave_index, visible, creating, hittable, shutter, exit_locked;
    float t, kismet_t, pawn_t, shutter_t, explode_t, white, window_damage;
    int clip;
    float clip_t;
    int health;
    float weaken, weak_t, recover_t, invincible;
    int weak_fx, absorb_level, window_fx, window_kind;
    float absorb_pos[3];
    int live[FACTORY_BS19_LIVE], live_count;
    int door_open[2];
    float door_t[2], door_floor[2];
    unsigned random;
} FactoryBs19;

typedef struct {
    int step, index, generating, damage_step, locked, exploded;
    float t, wait, explode_t, defeat_t;
    int scene, supports;   /* D3S_*; Bs02 / Bs08 bRequiredDisp */
    float scene_t, camera_t;
    float skip_t;          /* KismetSkip: since Skip Start (its fade out), < 0 none */
    int skipped;
    int message, talking;  /* the MSnnnn opened (FACTORY_EV_MESSAGE); set by the caller: it is pending or shown */
    int live[D3_LIVE], live_count;
    int pillar_damage[2], pillar_fx[2][3], finish_attack;
    float hit_t[2];
    int door_open[2];
    float door_t[2], door_floor[2];
} FactoryDemo3;

typedef struct {
    int loaded, net_depth;
    int switch_count, door_count, net_count, generator_count, wave_count;
    FactoryWave waves[FACTORY_WAVES];
    FactoryBs19 bs19;
    int pattern_count;
    FactoryWave patterns[D3_PATTERNS];
    FactoryDemo3 d3;
    float bs19_clip_len[BS19_CLIPS], gm38_len, tower_screen_z;
    const Character *d3_tower_model;
    int d3_tower_open;
    int fx_explode, fx_explode_large, fx_weak, fx_absorb, fx_pillar, bs19_window[4];
    FactorySwitch switches[FACTORY_SWITCHES];
    FactoryDoor doors[FACTORY_DOORS];
    FactoryNet nets[FACTORY_NETS];
    FactoryGenerator generators[FACTORY_GENERATORS];
    float door_length[2];  /* Gm39_DoorOpen per door model */
    float door_extent[2][4];
    const Character *door_model[2];
    int door_clip[2];
    int events;            /* FACTORY_EV_* this update */
    float sound_y;
    int wall_count;
} Factory;

static inline void factory_bs19_reset(Factory *f, Enemies *enemies, EffectWorld *fx);
static inline void factory_demo3_reset(Factory *f, Enemies *enemies, EffectWorld *fx);

static inline int factory_read(const uint8_t **p, const uint8_t *end, void *out, size_t size) {
    if ((size_t)(end - *p) < size) return 0;
    memcpy(out, *p, size);
    *p += size;
    return 1;
}

/* One wave / generate pattern: u32 count, enemies.bin v2 records. */
static inline int factory_read_wave(const uint8_t **p, const uint8_t *end, FactoryWave *wave) {
    uint32_t spawns = 0;
    int ok = factory_read(p, end, &spawns, 4) && spawns <= FACTORY_WAVE_SPAWNS;
    for (uint32_t k = 0; ok && k < spawns; k++) {
        char name[9] = {0};
        float pos[3];
        int32_t facing = 0;
        uint32_t flags = 0;
        FactorySpawn *s = &wave->spawns[wave->count];
        ok = factory_read(p, end, name, 8) && factory_read(p, end, pos, 12) && factory_read(p, end, &facing, 4) &&
             factory_read(p, end, &flags, 4) && factory_read(p, end, s->param, 8);
        s->type = enemy_type_named(name);
        s->pos[0] = pos[1], s->pos[1] = pos[2];
        s->facing = facing < 0 ? -1 : 1;
        s->flags = flags;
        if (ok && s->type >= 0) wave->count++;
    }
    return ok;
}

/* Door bounds per model in its mesh frame (y0 z0 y1 z1), from the bind pose, the corridor thickness clamped. */
static inline void factory_door_extent(const Character *c, float out[4]) {
    out[0] = out[1] = 1e30f;
    out[2] = out[3] = -1e30f;
    for (uint32_t i = 0; c && i < c->vertex_count; i++) {
        const float *v = c->vertices[i].pos;
        out[0] = fminf(out[0], v[1]), out[2] = fmaxf(out[2], v[1]);
        out[1] = fminf(out[1], v[2]), out[3] = fmaxf(out[3], v[2]);
    }
    if (out[0] > out[2]) out[0] = -40, out[1] = 0, out[2] = 40, out[3] = 384;
}

static inline int factory_load(Factory *f, const char *path, const Character *door_a, const Character *door_b) {
    memset(f, 0, sizeof(*f));
    size_t size = 0;
    uint8_t *data = path ? file_read_all(path, &size) : NULL;
    if (!data) return 0;
    const uint8_t *p = data, *end = data + size;
    char magic[4];
    uint32_t version = 0, count = 0;
    int ok = factory_read(&p, end, magic, 4) && memcmp(magic, "MN9Y", 4) == 0 && factory_read(&p, end, &version, 4) &&
             (version >= 1 && version <= 4) && factory_read(&p, end, &count, 4) && count <= FACTORY_SWITCHES;
    f->net_depth = version >= 4;
    for (uint32_t i = 0; ok && i < count; i++) {
        FactorySwitch *s = &f->switches[f->switch_count++];
        uint32_t type = 0;
        ok = factory_read(&p, end, s->pos, 8) && factory_read(&p, end, &type, 4) && factory_read(&p, end, &s->time_off, 4);
        s->timeout = (int)type;
        s->crate = -1;
    }
    ok = ok && factory_read(&p, end, &count, 4) && count <= FACTORY_DOORS;
    for (uint32_t i = 0; ok && i < count; i++) {
        FactoryDoor *d = &f->doors[f->door_count++];
        uint32_t model = 0;
        int32_t sw = -1;
        ok = factory_read(&p, end, d->pos, 12) && factory_read(&p, end, &model, 4) && factory_read(&p, end, &sw, 4);
        d->model = model ? 1 : 0;
        d->switch_index = sw >= 0 && sw < f->switch_count ? sw : -1;
    }
    ok = ok && factory_read(&p, end, &count, 4) && count <= FACTORY_NETS;
    for (uint32_t i = 0; ok && i < count; i++) {
        FactoryNet *n = &f->nets[f->net_count++];
        int32_t sw = -1;
        uint32_t parts = 0;
        ok = factory_read(&p, end, &sw, 4) && factory_read(&p, end, &parts, 4) && parts <= FACTORY_NET_PARTS;
        n->switch_index = sw >= 0 && sw < f->switch_count ? sw : -1;
        for (uint32_t k = 0; ok && k < parts; k++) {
            ok = factory_read(&p, end, n->parts[k], sizeof(n->parts[k])) &&
                 (!f->net_depth || factory_read(&p, end, n->depth[k], sizeof(n->depth[k])));
            n->count++;
        }
    }
    ok = ok && factory_read(&p, end, &count, 4) && count <= FACTORY_GENERATORS;
    for (uint32_t i = 0; ok && i < count; i++) {
        FactoryGenerator *g = &f->generators[f->generator_count++];
        uint32_t kind = 0, limit = 0;
        ok = factory_read(&p, end, &kind, 4) && factory_read(&p, end, g->spawn, 8) && factory_read(&p, end, &limit, 4) &&
             factory_read(&p, end, &g->duration, 4) && factory_read(&p, end, g->trigger, 16);
        g->kind = (int)kind;
        g->limit = limit < 1 ? 1 : limit > FACTORY_GEN_LIVE ? FACTORY_GEN_LIVE : (int)limit;
    }
    if (ok && version >= 2) ok = factory_read(&p, end, &count, 4) && count <= FACTORY_WAVES;
    for (uint32_t w = 0; ok && version >= 2 && w < count; w++) ok = factory_read_wave(&p, end, &f->waves[f->wave_count++]);
    if (ok && version >= 3) ok = factory_read(&p, end, &count, 4) && count <= D3_PATTERNS;
    for (uint32_t w = 0; ok && version >= 3 && w < count; w++)
        ok = factory_read_wave(&p, end, &f->patterns[f->pattern_count++]);
    free(data);
    if (!ok) {
        memset(f, 0, sizeof(*f));
        return 0;
    }
    for (int i = 0; i < f->net_count; i++) {
        const int sw = f->nets[i].switch_index;
        if (sw < 0) continue;
        FactorySwitch *s = &f->switches[sw];
        if (s->timeout && crate_factory_pyro_switch(s->pos[0], s->pos[1]))
            s->time_off = 4.0f;
    }
    const Character *models[2] = {door_a, door_b};
    for (int m = 0; m < 2; m++) {
        f->door_model[m] = models[m];
        f->door_clip[m] = models[m] ? character_clip(models[m], "Gm39_DoorOpen") : -1;
        if (models[m] && (models[m]->bone_count != 1 || f->door_clip[m] < 0)) {
            fprintf(stderr, "Factory shutter model %d needs its single-root Gm39_DoorOpen animation\n", m);
            memset(f, 0, sizeof(*f));
            return 0;
        }
        f->door_length[m] = models[m] ? character_clip_length(models[m], f->door_clip[m]) : 1.0f;
        factory_door_extent(models[m], f->door_extent[m]);
    }
    for (int i = 0; i < f->door_count; i++) {
        FactoryDoor *d = &f->doors[i];
        const float *e = f->door_extent[d->model];
        d->box[0] = d->pos[1] + e[0], d->box[1] = d->pos[2] + e[1];
        d->box[2] = d->pos[1] + e[2], d->box[3] = d->pos[2] + e[3];
    }
    f->bs19.door_floor[0] = 697.0f, f->bs19.door_floor[1] = 697.0f;
    f->d3.door_floor[0] = d3_doors[0][1], f->d3.door_floor[1] = d3_doors[1][1];
    f->gm38_len = 0.91667f;
    f->tower_screen_z = 460.0f;
    f->fx_pillar = -1;
    factory_bs19_reset(f, NULL, NULL);
    factory_demo3_reset(f, NULL, NULL);
    f->loaded = 1;
    return 1;
}

/* Finds each switch's crate (CRATE_SWITCH kinds, the same y z). */
static inline void factory_bind(Factory *f, const Crates *crates) {
    for (int i = 0; i < f->switch_count; i++) {
        FactorySwitch *s = &f->switches[i];
        s->crate = -1;
        for (int c = 0; crates && c < crates->placed; c++)
            if ((crates->kinds[crates->c[c].kind].flags & CRATE_SWITCH) && fabsf(crates->c[c].spawn[1] - s->pos[0]) < 2.0f &&
                fabsf(crates->c[c].spawn[2] - s->pos[1]) < 2.0f)
                s->crate = c;
    }
}

static inline void factory_reset(Factory *f) {
    for (int i = 0; i < f->switch_count; i++) f->switches[i].on = 0, f->switches[i].t = 0;
    for (int i = 0; i < f->door_count; i++) f->doors[i].state = FDOOR_CLOSED, f->doors[i].t = f->doors[i].sleep = 0;
    for (int i = 0; i < f->generator_count; i++) {
        FactoryGenerator *g = &f->generators[i];
        g->touched = 0, g->live_count = 0, g->wait = 0;
    }
    f->events = 0;
}

static inline int factory_switch_on(const Factory *f, int index) {
    return index >= 0 && index < f->switch_count && f->switches[index].on;
}

static inline int factory_door_blocks(const Factory *f, const FactoryDoor *d) {
    return d->t < 0.5f * f->door_length[d->model];
}

static inline int factory_door_wall(const Factory *f, const FactoryDoor *d, float box[4]) {
    const Character *model = f->door_model[d->model];
    if (!model && !factory_door_blocks(f, d)) return 0;
    memcpy(box, d->box, sizeof(d->box));
    if (model) {
        /* Gm53's single root slides the whole panel; collision follows the rendered pose, not half-clip timing. */
        const AnimLayer layer = {f->door_clip[d->model], fminf(d->t, f->door_length[d->model] - 1e-4f), 0};
        float skin[1][12];
        character_pose(model, NULL, &layer, 1, NULL, 0, 0, skin);
        box[0] += skin[0][10], box[2] += skin[0][10];
        box[1] += skin[0][11], box[3] += skin[0][11];
    }
    return 1;
}

static inline int factory_point_in(const float box[4], float y, float z) {
    return y >= box[0] && y <= box[2] && z >= box[1] && z <= box[3];
}

/* Laser net segments (y0 z0 y1 z1 each) burning now. */
static inline int factory_net_burning(const Factory *f, int k) {
    return !factory_switch_on(f, f->nets[k].switch_index);
}

static inline int factory_waiting_carrier(const Enemy *e) {
    return e->type == ENEMY_ZK23 && !e->spawned && fabsf(e->spawn_y - 18944.0f) < 1.0f;
}

static inline int factory_segment_hits(const float l[4], const float box[4]) {
    float t0 = 0, t1 = 1;
    const float a[2] = {l[0], l[1]}, d[2] = {l[2] - l[0], l[3] - l[1]};
    for (int axis = 0; axis < 2; axis++) {
        const float lo = box[axis], hi = box[axis + 2];
        if (fabsf(d[axis]) < 1e-6f) {
            if (a[axis] < lo || a[axis] > hi) return 0;
            continue;
        }
        float u0 = (lo - a[axis]) / d[axis], u1 = (hi - a[axis]) / d[axis];
        if (u0 > u1) { const float t = u0; u0 = u1; u1 = t; }
        t0 = fmaxf(t0, u0);
        t1 = fminf(t1, u1);
        if (t0 > t1) return 0;
    }
    return 1;
}

/* Bs19's room: Trigger_6 (boot, entrance opens), Trigger_7 (the battle), Trigger_14 (exit locks); MN9Gm38Pawn_8 / _9. */
static const float bs19_triggers[3][4] = {{22909.0f, 912.0f, 200.0f, 300.0f}, {23265.89f, 1135.34f, 200.0f, 500.0f},
                                          {25695.29f, 939.06f, 200.0f, 300.0f}};
static const float bs19_doors[2][2] = {{22910.0f, 697.0f}, {24640.0f, 697.0f}};

static inline int factory_touching(const float g[4], const Player *p) {
    return fabsf(p->y - g[0]) < g[2] + 34.0f && fabsf(p->z + 64.0f - g[1]) < g[3] + 64.0f;
}

/* Clip lengths (Bs12BG_AnimSet on bs19.bin), the Gm38 door's, effects and the doors' floors (SetGround). */
static inline void factory_bs19_bind(Factory *f, const Character *bs19, const Character *gm38, const EffectLibrary *fx,
                                     const CollisionGrid *grid, const Level *lv) {
    static const char *const names[BS19_CLIPS] = {"Bs12BG_Stay", "Bs12BG_OpenStart", "Bs12BG_Open", "Bs12BG_OpenEnd",
                                                  "Bs12BG_Damage"};
    static const float defaults[BS19_CLIPS] = {0.083f, 0.85f, 0.033f, 0.6f, 0.133f};
    for (int c = 0; c < BS19_CLIPS; c++) {
        const int k = bs19 ? character_clip(bs19, names[c]) : -1;
        f->bs19_clip_len[c] = k >= 0 ? character_clip_length(bs19, k) : defaults[c];
        if (c == BS19_CLIP_OPEN) f->d3_tower_open = k;
    }
    f->d3_tower_model = bs19;
    const int dc = gm38 ? character_clip(gm38, "Gm38_BossDoorOpen") : -1;
    f->gm38_len = dc >= 0 ? character_clip_length(gm38, dc) : 0.91667f;
    f->fx_explode = fx ? effects_find(fx, "explode") : -1;
    f->fx_explode_large = fx ? effects_find(fx, "explode_large") : -1;
    f->fx_weak = fx ? effects_find(fx, "weak") : -1;
    f->fx_absorb = fx ? effects_find(fx, "boss_absorb") : -1;
    f->fx_pillar = fx ? effects_find(fx, "bs12_pillar_damage") : -1;
    static const char *const windows[] = {
        "bs12_window", "bs12_window_warning", "bs12_window_damage", "bs12_warning_damage",
    };
    for (int i = 0; i < 4; i++) f->bs19_window[i] = fx ? effects_find(fx, windows[i]) : -1;
    /* PillarDamageEffect[k]: AttachComponentToSocket 'screen' (bind pose, the mesh component's offset and scale). */
    for (uint32_t s = 0; bs19 && s < bs19->socket_count; s++)
        if (strncmp(bs19->sockets[s].name, "screen", sizeof(bs19->sockets[s].name)) == 0)
            f->tower_screen_z = BS19_MESH_Z + BS19_MESH_SCALE * bs19->sockets[s].pos[2];
    CollisionGrid level_grid = *grid;
    level_grid.box_count = 0;
    for (int i = 0; i < 2; i++) {
        const float floor = lv ? collide_down(&level_grid, lv, bs19_doors[i][0], bs19_doors[i][1] + 100.0f,
                                              bs19_doors[i][1] - 1000.0f) : COLLIDE_NO_GROUND;
        f->bs19.door_floor[i] = COLLIDE_HIT_GROUND(floor) ? floor : bs19_doors[i][1];
        const float d3_floor = lv ? collide_down(&level_grid, lv, d3_doors[i][0], d3_doors[i][1] + 100.0f,
                                                 d3_doors[i][1] - 1000.0f) : COLLIDE_NO_GROUND;
        f->d3.door_floor[i] = COLLIDE_HIT_GROUND(d3_floor) ? d3_floor : d3_doors[i][1];
    }
}

/* Boots one Kismet enemy. The Notes sit in the ceiling's dispensers, whose hatches level.bin keeps closed: the enemy
   starts just under the ceiling and drops into the room. */
static inline int factory_boot_enemy(Enemies *enemies, const Player *p, const Level *level, const FactorySpawn *s,
                                     float floor_z) {
    CollisionGrid level_grid = p->grid;
    level_grid.box_count = 0;
    float z = s->pos[1];
    const float ceiling = level ? collide_down(&level_grid, level, s->pos[0], z, z - 600.0f) : COLLIDE_NO_GROUND;
    const int below_hatch = COLLIDE_HIT_GROUND(ceiling) && ceiling > floor_z + 300.0f;
    if (below_hatch) z = ceiling - 110.0f;
    const int id = enemies_spawn_variant(enemies, s->type, s->pos[0], z, s->facing, (int)(s->flags >> 8), s->param[0],
                                         s->param[1]);
    if (id >= 0) {
        enemies->e[id].dont_move = (s->flags & 1u) != 0;
        /* Zk28's placement adjustment traces above its head, back onto the closed hatch. Booted wheels fall. */
        if (s->type == ENEMY_ZK28 && below_hatch) enemies->e[id].settled = 1;
    }
    return id;
}

static inline void factory_bs19_kill_wave(FactoryBs19 *b, Enemies *enemies) {
    for (int k = 0; enemies && k < b->live_count; k++)
        if (b->live[k] < ENEMY_MAX && enemies->e[b->live[k]].alive) enemy_explode(enemies, b->live[k]);
    b->live_count = 0;
}

static inline void factory_bs19_reset(Factory *f, Enemies *enemies, EffectWorld *fx) {
    FactoryBs19 *b = &f->bs19;
    factory_bs19_kill_wave(b, enemies);
    if (fx && b->weak_fx >= 0) fx_deactivate(fx, b->weak_fx);
    if (fx && b->window_fx >= 0) fx_kill(fx, b->window_fx);
    const float floors[2] = {b->door_floor[0], b->door_floor[1]};
    memset(b, 0, sizeof(*b));
    memcpy(b->door_floor, floors, sizeof(floors));
    b->health = BS19_HEALTH;
    b->wave_index = 1;
    b->weak_fx = b->absorb_level = -1;
    b->window_fx = b->window_kind = -1;
    b->random = 0x5319u;
}

static inline int factory_bs19_door_blocks(const Factory *f, int i) { return f->bs19.door_t[i] < 0.5f * f->gm38_len; }

static inline void factory_bs19_door(Factory *f, int i, int open) {
    FactoryBs19 *b = &f->bs19;
    if (b->door_open[i] == open) return;
    const int moving = b->door_t[i] > 0.0f && b->door_t[i] < f->gm38_len;
    b->door_open[i] = open;
    if (!moving) f->events |= open ? FACTORY_EV_GM38_MOVE : FACTORY_EV_GM38_CLOSE;
}

static inline void factory_bs19_clip(FactoryBs19 *b, int clip) {
    b->clip = clip;
    b->clip_t = 0.0f;
}

static inline void factory_bs19_end_weaken(Factory *f, EffectWorld *fx) {
    FactoryBs19 *b = &f->bs19;
    b->weak_t = b->weaken = 0.0f;
    if (fx && b->weak_fx >= 0) fx_deactivate(fx, b->weak_fx);
    b->weak_fx = -1;
}

/* MN9BossPawn.TakeDamage while SetHit(true): Buster / weapon / melee hits on the cylinder fill the weaken meter. */
static inline void factory_bs19_hits(Factory *f, Player *p, EffectWorld *fx) {
    FactoryBs19 *b = &f->bs19;
    const float cz = BS19_Z + BS19_CYLINDER_Z, ext = 20.0f;
    const float shield_y = BS19_Y + 45.0f - BS19_RADIUS;
    const float box[4] = {
        b->hittable ? BS19_Y - BS19_RADIUS : shield_y - 24.0f,
        cz - (b->hittable ? BS19_HALF : 96.0f),
        b->hittable ? BS19_Y + BS19_RADIUS : shield_y + 24.0f,
        cz + (b->hittable ? BS19_HALF : 96.0f),
    };
    if (b->hittable) player_add_ray_boss_target(p, PLAYER_TARGET_SHUTTER, box);
    for (int k = 0; k <= PLAYER_MAX_SHOTS; k++) {
        const int melee = k == PLAYER_MAX_SHOTS;
        Shot *s = melee ? NULL : &p->shots[k];
        int damage = 0;
        if (!melee && s->kind != SHOT_BUSTER) {
            if (!(damage = player_shot_boss_part(p, k, box, ext, PLAYER_TARGET_BOSS, b->hittable))) continue;
        } else if (melee) {
            float attack[4];
            if (p->attack.boss_hit || !player_attack_box(p, attack) || attack[0] > box[2] || attack[2] < box[0] ||
                attack[1] > box[3] || attack[3] < box[1]) continue;
            p->attack.boss_hit = 1;
        } else {
            if (!s->active && !s->swept) continue;
            if (!player_shot_before_wall(s, box)) continue;
            if (s->powered && s->boss_hit) continue;
            const float z_lo = fminf(s->previous_z, s->pos[2]), z_hi = fmaxf(s->previous_z, s->pos[2]);
            if (z_hi < box[1] - ext || z_lo > box[3] + ext) continue;
            const float y0 = fminf(s->previous_y, s->pos[1]) - ext, y1 = fmaxf(s->previous_y, s->pos[1]) + ext;
            if (y1 < box[0] || y0 > box[2]) continue;
            const float hit_y = s->dir > 0 ? fmaxf(s->previous_y, box[0] - ext) : fminf(s->previous_y, box[2] + ext);
            s->boss_hit = 1;
            player_shot_impact(p, k, hit_y, s->pos[2]);
        }
        /* Closed: the shutter's MN9Shell_Bs19Shield and SetHit(false) stop everything. */
        if (melee && !b->hittable) player_ray_tackle_bump(p);
        if (!b->hittable || (b->invincible > 0.0f && !(s && s->blast_followup == PLAYER_TARGET_BOSS))) continue;
        b->invincible = 0.1f;
        b->window_damage = BS19_WINDOW_DAMAGE;
        f->events |= FACTORY_EV_BS19_HIT;
        if (b->clip != BS19_CLIP_OPEN_START) factory_bs19_clip(b, BS19_CLIP_DAMAGE);  /* ChangeAnimActionState(4) */
        if (b->weak_t > 0.0f) continue;
        if (!damage) damage = melee ? player_attack_damage(p) : player_shot_damage(s);
        const float rate = melee ? boss_attack_rate(&BOSS_RATES_BS19, p) : boss_shot_rate(&BOSS_RATES_BS19, p, s);
        b->weaken = fminf(b->weaken + boss_scaled_damage(damage, rate), fminf(BS19_WEAKEN, (float)b->health));
        if (melee) player_boss_attack_struck(p, PLAYER_TARGET_BOSS, box);
        if (melee && b->weaken < BS19_WEAKEN && b->weaken < (float)b->health) player_ray_tackle_bump(p);
        if (b->weaken >= BS19_WEAKEN || b->weaken >= (float)b->health) {
            b->weak_t = 1e-4f;
            b->recover_t = 0.0f;
            if (fx && f->fx_weak >= 0) {
                const float at[3] = {0.0f, BS19_Y, cz};
                b->weak_fx = fx_spawn(fx, f->fx_weak, at);
                fx_set_tint(fx, b->weak_fx, 0.973f, 0.0f, 1.0f);
                fx_set_scale(fx, b->weak_fx, 2.0f);
            }
        }
    }
}

static inline void factory_bs19_window(Factory *f, EffectWorld *fx) {
    FactoryBs19 *b = &f->bs19;
    if (!fx) return;
    const int kind = b->visible && b->step < BS19_DYING ?
                     (b->creating ? 1 : 0) + (b->window_damage > 0.0f ? 2 : 0) : -1;
    if (kind == b->window_kind) return;
    if (b->window_fx >= 0) fx_kill(fx, b->window_fx);
    b->window_fx = -1;
    b->window_kind = kind;
    if (kind >= 0 && f->bs19_window[kind] >= 0) {
        const float at[3] = {0.0f, BS19_Y, BS19_Z + f->tower_screen_z};
        b->window_fx = fx_spawn(fx, f->bs19_window[kind], at);
        const float yaw = BS19_SCREEN_YAW * .017453293f, k = BS19_MESH_SCALE, c = k * cosf(yaw), s = k * sinf(yaw);
        const float rows[9] = {c, s, 0, -s, c, 0, 0, 0, k};
        fx_set_basis(fx, b->window_fx, rows);
    }
}

/* BossBeforeDying's Explode timer. */
static inline void factory_bs19_explode(Factory *f, EffectWorld *fx) {
    FactoryBs19 *b = &f->bs19;
    b->random = b->random * 1664525u + 1013904223u;
    const float angle = (180.0f + 180.0f * (float)((b->random >> 8) & 0xffff) / 65535.0f) * 0.017453293f;
    b->random = b->random * 1664525u + 1013904223u;
    const float height = BS19_EXPLODE_HEIGHT * (float)((b->random >> 8) & 0xffff) / 65535.0f;
    b->random = b->random * 1664525u + 1013904223u;
    const int state = (int)((b->random >> 16) % 10);
    if (state <= 2) return;
    f->events |= FACTORY_EV_BS19_BOMB;
    const float at[3] = {0.0f, BS19_Y + cosf(angle) * BS19_RADIUS, BS19_Z + height};
    const int effect = state <= 4 ? f->fx_explode_large : f->fx_explode;
    if (fx && effect >= 0) fx_spawn(fx, effect, at);
}

/* Bs19Event_Begin / Bs19Battle and the MN9Bs19Pawn; extra crate walls (the closed Gm38 doors) into walls. */
static inline int factory_bs19_update(Factory *f, Player *p, Enemies *enemies, const Level *level, EffectWorld *fx,
                                      float walls[][4], int max, float dt) {
    FactoryBs19 *b = &f->bs19;
    b->absorb_level = -1;
    if (!f->wave_count) return 0;
    if (b->step != BS19_DONE && b->step != BS19_IDLE && player_has_event(p, PEV_RESPAWN)) factory_bs19_reset(f, enemies, fx);
    else if (b->step == BS19_IDLE && player_has_event(p, PEV_RESPAWN)) b->door_open[0] = 0, b->door_t[0] = 0.0f;
    const float prev = b->t;
    b->t += dt;
    b->clip_t += dt;
    b->invincible = fmaxf(0.0f, b->invincible - dt);
    b->window_damage = fmaxf(0.0f, b->window_damage - dt);
    for (int i = 0; i < 2; i++) b->door_t[i] = fminf(fmaxf(b->door_t[i] + (b->door_open[i] ? dt : -dt), 0.0f), f->gm38_len);
    if (b->clip == BS19_CLIP_OPEN_START && b->clip_t >= f->bs19_clip_len[BS19_CLIP_OPEN_START])
        factory_bs19_clip(b, BS19_CLIP_OPEN);
    if (b->clip == BS19_CLIP_DAMAGE && b->clip_t >= f->bs19_clip_len[BS19_CLIP_DAMAGE])
        factory_bs19_clip(b, b->shutter ? BS19_CLIP_OPEN : BS19_CLIP_STAY);
    /* The live wave: SeqEvent_Death -> GenerateCounter - 1. */
    int n = 0;
    for (int k = 0; k < b->live_count; k++)
        if (enemies && b->live[k] < ENEMY_MAX && enemies->e[b->live[k]].alive) b->live[n++] = b->live[k];
    b->live_count = n;
    const int alive = p->dead_time <= 0.0f;
    switch (b->step) {
    case BS19_IDLE:
        if (alive && factory_touching(bs19_triggers[0], p)) {  /* SeqAct_ActorFactoryBoss, then the door opens */
            b->visible = 1;
            factory_bs19_clip(b, BS19_CLIP_STAY);
            factory_bs19_door(f, 0, 1);
            b->step = BS19_WAIT;
        }
        break;
    case BS19_WAIT:
        if (alive && factory_touching(bs19_triggers[1], p)) {
            factory_bs19_door(f, 0, 0);
            b->step = BS19_BATTLE, b->t = 0.0f;
            b->kismet = BS19K_DELAY, b->kismet_t = 0.0f;
        }
        break;
    case BS19_BATTLE:
        b->kismet_t += dt;
        /* MN9Bs19Pawn: StateCreatingEnemy -> (shutter open) hittable, Sleep(BS19_TIME_ALERT) -> StateDefence. */
        if (b->shutter) {
            b->shutter_t += dt;
            if (!b->hittable && b->shutter_t >= f->bs19_clip_len[BS19_CLIP_OPEN_START]) b->hittable = 1;
            if (b->creating && b->shutter_t >= f->bs19_clip_len[BS19_CLIP_OPEN_START] + BS19_TIME_ALERT) b->creating = 0;
            if (b->shutter_t >= BS19_TIME_CLOSE_SHUTTER) {  /* CloseShutter */
                b->shutter = b->hittable = 0;
                factory_bs19_clip(b, BS19_CLIP_CLOSE);
                f->events |= FACTORY_EV_BS19_CLOSE;
            }
        }
        switch (b->kismet) {
        case BS19K_DELAY:
        case BS19K_NEXT:
            if (b->kismet_t >= BS19_KISMET_DELAY) {
                if (b->kismet == BS19K_NEXT && ++b->wave_index > f->wave_count) b->wave_index = 1;
                /* bRequiredAlert -> StartCreatingEnemy: StartAlert, OpenShutter */
                b->creating = b->shutter = 1;
                b->shutter_t = 0.0f;
                b->hittable = 0;
                factory_bs19_clip(b, BS19_CLIP_OPEN_START);
                f->events |= FACTORY_EV_BS19_OPEN;
                b->kismet = BS19K_ALERT, b->kismet_t = 0.0f;
            }
            break;
        case BS19K_ALERT:
            if (!b->creating) {  /* bEndAlert: Switch WaveIndex -> Wave_N boots its enemies */
                const FactoryWave *wave = &f->waves[b->wave_index - 1];
                for (int k = 0; enemies && k < wave->count && b->live_count < FACTORY_BS19_LIVE; k++) {
                    const int id = factory_boot_enemy(enemies, p, level, &wave->spawns[k], BS19_Z);
                    if (id >= 0) b->live[b->live_count++] = id;
                }
                b->kismet = BS19K_KILL, b->kismet_t = 0.0f;
            }
            break;
        default:  /* Wait Kill All */
            if (!b->live_count) b->kismet = BS19K_NEXT, b->kismet_t = 0.0f;
            break;
        }
        factory_bs19_hits(f, p, fx);
        if (b->weak_t > 0.0f) {
            b->weak_t += dt;
            if (b->weak_t >= BS19_WEAKEN_WAIT + b->recover_t) {
                b->recover_t += 1.0f;
                if ((b->weaken -= BS19_HEAL_WEAKEN) <= 0.0f) factory_bs19_end_weaken(f, fx);
            }
        }
        /* Resorption: a dash / swoop into the weakened, open Bs19. */
        if (b->weak_t > 0.0f && b->hittable && alive && (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) &&
            fabsf(p->y - BS19_Y) < BS19_ABSORB_RADIUS + BS19_RADIUS &&
            fabsf(p->z + 64.0f - (BS19_Z + BS19_CYLINDER_Z)) < BS19_ABSORB_RADIUS + BS19_HALF) {
            const int damage = (int)b->weaken;
            b->absorb_level = enemy_resorption_level(b->weak_t);
            b->absorb_pos[0] = 0.0f, b->absorb_pos[1] = BS19_Y, b->absorb_pos[2] = BS19_Z + BS19_CYLINDER_Z;
            if (fx && f->fx_absorb >= 0) fx_spawn(fx, f->fx_absorb, b->absorb_pos);
            f->events |= FACTORY_EV_BS19_ABSORB;
            factory_bs19_end_weaken(f, fx);
            b->invincible = 0.1f;
            if ((b->health -= damage) <= 0) {  /* BossBeforeDying: bDieStart */
                b->health = 0;
                b->shutter = b->hittable = b->creating = 0;
                factory_bs19_kill_wave(b, enemies);  /* GenerateEnable off, bRequiredDefeatAllEnemy */
                b->step = BS19_DYING, b->t = 0.0f, b->explode_t = 0.0f;
            }
        }
        if (b->hittable && b->absorb_level < 0 && alive && !p->hidden && player_vulnerable(p) &&
            fabsf(p->y - BS19_Y) < BS19_RADIUS + 34.0f &&
            p->z < BS19_Z + BS19_CYLINDER_Z + BS19_HALF &&
            p->z + (p->crouch ? 60.0f : 128.0f) > BS19_Z + BS19_CYLINDER_Z - BS19_HALF)
            player_hurt(p, BS19_CONTACT_DAMAGE, BS19_Y);
        break;
    case BS19_DYING: {
        /* Delay 2 -> fade out -> 0.5 -> BossDying -> 0.1 -> Destroy -> 0.5 -> fade in -> control; gauge off, exit. */
        const float out = BS19_DIE_DELAY, gone = out + BS19_FADE + 0.6f, in = gone + 0.5f, end = in + BS19_FADE;
        if (b->visible && (b->explode_t += dt) >= BS19_EXPLODE_SPAN) {
            b->explode_t -= BS19_EXPLODE_SPAN;
            factory_bs19_explode(f, fx);
        }
        if (prev < out && b->t >= out) f->events |= FACTORY_EV_WHITE;
        b->white = b->t < out ? 0.0f : b->t < out + BS19_FADE ? (b->t - out) / BS19_FADE : b->t < in ? 1.0f
                 : fmaxf(0.0f, 1.0f - (b->t - in) / BS19_FADE);
        if (b->t >= gone) b->visible = 0;
        if (b->t >= end) {
            b->white = 0.0f;
            factory_bs19_door(f, 1, 1);
            b->step = BS19_DONE;
        }
        break;
    }
    default:
        if (!b->exit_locked && alive && factory_touching(bs19_triggers[2], p)) {
            b->exit_locked = 1;
            factory_bs19_door(f, 1, 0);
        }
        break;
    }
    factory_bs19_window(f, fx);
    int count = 0;
    for (int i = 0; i < 2 && count < max; i++) {
        if (!factory_bs19_door_blocks(f, i) || fabsf(bs19_doors[i][0] - p->y) > FACTORY_DOOR_RANGE) continue;
        walls[count][0] = bs19_doors[i][0] - BS19_DOOR_HALF_Y, walls[count][1] = b->door_floor[i] + BS19_DOOR_Z0;
        walls[count][2] = bs19_doors[i][0] + BS19_DOOR_HALF_Y, walls[count][3] = b->door_floor[i] + BS19_DOOR_Z1;
        count++;
    }
    return count;
}

/* Demo_3 "[map11-5]Bs02 & Bs04 & Bs07 & Bs08" (until restart id 7), Beck's path. MN9Gm38Pawn_0 opens at level
   load. Trigger_4 boots Bs19_BattleThird_L / _R (MN9Bs19Pawn at Note_30 / Note_9, x 1800: background towers whose
   BossIdlingTest plays Bs12BG_Open) and runs Sequence_24 (Beck): PlayerDemo, Bs04's EnableDemoMove, the view blends
   to CameraActor_2 (0.5 s) while Beck walks to Note_32 (AIMoveToActor); CloseDoor; Interp_9 (Bs07Start 1 s,
   HitDamage 1.6 s: Npc08's StateDie, Finish 4.486 s) -> MS0009 -> "Zoom Bs04" (InterpData_10 moves CameraActor_2,
   0.5 s) -> Bs02 / Bs08 bRequiredDisp -> MS0010 -> the camera returns (0.5 s) -> Destroy Bs18Pawn -> Delay 0.1 ->
   Game Restart: bStartBattle, PlayerWaiting, BattleEvent and MS0011 (MS0012 after it, MS0013 after that).
   BattleEvent: GenerateIndex 1, GenerateCounter
   0, Delay 0.5, Demo3_Generate, whose handler polls (Delay 0.03) while GenerateCounter >= 5, else Delay 0.5, \"Select
   Generate Pattern\" boots Generator_N's enemy (its SeqEvent_Death counts it down), GenerateIndex + 1 (1 after 8),
   Delay 0.5 and Demo3_Generate again. SeqAct_Interp_1 (35 s) raises both towers' CurrentDamageStep at 8.75 / 17.5 /
   26.25 s (one more PillarDamageEffect, bs12_pillar_damage at the 'screen' socket) and clears GenerateEnable at its
   end; Beck's path finishes at once -> EndDemo: Brandish's special attack (bHitSpecialAttack) sets
   bRequiredDefeatAllEnemy (every created enemy dies), both towers go BossDying after Delay 3, then MN9Gm38Pawn_1
   opens; Trigger_17 locks it behind Beck.
   The support pawns and Npc08 are updated by factory_cameos.h. Their attack cues drive tower hit feedback
   and Brandish's finishing slash starts the room-clear sequence. */
static inline void factory_demo3_kill(FactoryDemo3 *d, Enemies *enemies) {
    for (int k = 0; enemies && k < d->live_count; k++)
        if (d->live[k] < ENEMY_MAX && enemies->e[d->live[k]].alive) enemy_explode(enemies, d->live[k]);
    d->live_count = 0;
}

static inline void factory_demo3_stop_pillar_fx(FactoryDemo3 *d, EffectWorld *fx) {
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 3; k++) {
            if (fx && d->pillar_fx[i][k] >= 0) fx_kill(fx, d->pillar_fx[i][k]);
            d->pillar_fx[i][k] = -1;
        }
}

static inline void factory_demo3_reset(Factory *f, Enemies *enemies, EffectWorld *fx) {
    FactoryDemo3 *d = &f->d3;
    factory_demo3_kill(d, enemies);
    factory_demo3_stop_pillar_fx(d, fx);
    const float floors[2] = {d->door_floor[0], d->door_floor[1]};
    memset(d, 0, sizeof(*d));
    memcpy(d->door_floor, floors, sizeof(floors));
    for (int i = 0; i < 2; i++) {
        for (int k = 0; k < 3; k++) d->pillar_fx[i][k] = -1;
    }
    d->index = 1;
    d->skip_t = -1.0f;
    d->door_open[0] = 1;  /* SeqEvent_LevelLoaded -> bOpen 1 */
    d->door_t[0] = f->gm38_len;
}

static inline int factory_demo3_door_blocks(const Factory *f, int i) { return f->d3.door_t[i] < 0.5f * f->gm38_len; }

static inline void factory_demo3_door(Factory *f, int i, int open) {
    FactoryDemo3 *d = &f->d3;
    if (d->door_open[i] == open) return;
    const int moving = d->door_t[i] > 0.0f && d->door_t[i] < f->gm38_len;
    d->door_open[i] = open;
    if (!moving) f->events |= open ? FACTORY_EV_GM38_MOVE : FACTORY_EV_GM38_CLOSE;
}

static inline void factory_demo3_explode(Factory *f, EffectWorld *fx) {
    FactoryBs19 *b = &f->bs19;
    for (int i = 0; i < 2; i++) {
        b->random = b->random * 1664525u + 1013904223u;
        const float dy = BS19_RADIUS * ((float)((b->random >> 8) & 0xffff) / 32767.5f - 1.0f);
        b->random = b->random * 1664525u + 1013904223u;
        const float height = BS19_EXPLODE_HEIGHT * (float)((b->random >> 8) & 0xffff) / 65535.0f;
        const float at[3] = {D3_TOWER_X - BS19_RADIUS, d3_towers[i][0] + dy, d3_towers[i][1] + height};
        const int effect = (b->random >> 16) % 10 <= 4 ? f->fx_explode_large : f->fx_explode;
        if (fx && effect >= 0) fx_spawn(fx, effect, at);
    }
    f->events |= FACTORY_EV_BS19_BOMB;
}

static inline void factory_demo3_cameo_hits(Factory *f, int left, int right, int finish) {
    FactoryDemo3 *d = &f->d3;
    if (d->step >= D3_WALK && d->step <= D3_BATTLE) {
        const int hits[2] = {left, right};
        for (int i = 0; i < 2; i++) if (hits[i]) {
            d->hit_t[i] = BS19_WINDOW_DAMAGE;
            d->pillar_damage[i] = d->damage_step;
        }
    }
    if (d->step == D3_END && finish) d->finish_attack = 1;
}

static inline void factory_demo3_tower_model(int tower, float out[12]) {
    /* UpdateRotation's yaw 200 plus the three meshes' RotOrigin yaw -90. */
    const float yaw = (200.0f - 90.0f) * .017453293f;
    const float k = BS19_MESH_SCALE, c = k * cosf(yaw), s = k * sinf(yaw);
    const float model[12] = {c, s, 0, -s, c, 0, 0, 0, k,
                             D3_TOWER_X, d3_towers[tower][0], d3_towers[tower][1] + BS19_MESH_Z};
    memcpy(out, model, sizeof(model));
}

static inline int factory_demo3_screen(const Factory *f, float at[3], float socket[9]) {
    const Character *c = f->d3_tower_model;
    if (!c || f->d3_tower_open < 0) return 0;
    const AnimLayer layer = {f->d3_tower_open, f->d3.t, 1};
    float skin[c->bone_count][12], model[12], axes[9];
    character_pose(c, NULL, &layer, 1, NULL, 0, 0, skin);
    factory_demo3_tower_model(0, model);
    if (!character_socket_frame(c, "screen", skin, model, at, axes)) return 0;
    /* The pillar damage particles follow the screen socket's authored roll of -90. */
    for (int j = 0; j < 3; j++) {
        socket[j] = axes[j];
        socket[3 + j] = axes[6 + j];
        socket[6 + j] = -axes[3 + j];
    }
    return 1;
}

/* The ongoing tower sparks must get a draw before the battle's transient effects spend the vertex budget. */
static inline int factory_demo3_reserved_pillar(const Factory *f) {
    const FactoryDemo3 *d = &f->d3;
    return (d->pillar_fx[0][0] >= 0 || d->pillar_fx[1][0] >= 0) ? f->fx_pillar + 1 : 0;
}

static inline void factory_demo3_pillar_fx(Factory *f, EffectWorld *fx, float player_y) {
    FactoryDemo3 *d = &f->d3;
    if (!fx || f->fx_pillar < 0 || (!d->pillar_damage[0] && !d->pillar_damage[1])) return;
    if (d->step == D3_DONE && fabsf(player_y - d3_towers[0][0]) > D3_TOWER_FX_RANGE &&
                              fabsf(player_y - d3_towers[1][0]) > D3_TOWER_FX_RANGE) {
        factory_demo3_stop_pillar_fx(d, fx);
        return;
    }
    float at[3], socket[9];
    if (!factory_demo3_screen(f, at, socket)) return;
    for (int i = 0; i < 2; i++) {
        if (i) {
            at[1] += d3_towers[1][0] - d3_towers[0][0];
            at[2] += d3_towers[1][1] - d3_towers[0][1];
        }
        for (int k = 0; k < d->pillar_damage[i]; k++) {
            if (!fx_alive(fx, d->pillar_fx[i][k]))
                d->pillar_fx[i][k] = fx_spawn(fx, f->fx_pillar, at);
            fx_move(fx, d->pillar_fx[i][k], at);
            fx_set_basis(fx, d->pillar_fx[i][k], socket);
        }
    }
}

static inline uint32_t factory_demo3_tower_body(const Factory *f, int tower) {
    /* Nonzero Bs19 types use change_Moni on the inset display, not the floating WindowEffect. */
    return CHAR_BODY_NORMAL | (f->d3.hit_t[tower] > 0.0f ? CHAR_MONITOR_DAMAGE : 0);
}

static inline int factory_demo3_update(Factory *f, Player *p, Enemies *enemies, const Level *level, EffectWorld *fx,
                                       float walls[][4], int max, float dt) {
    FactoryDemo3 *d = &f->d3;
    if (!f->pattern_count) return 0;
    if (d->step != D3_IDLE && d->step != D3_DONE && player_has_event(p, PEV_RESPAWN)) {
        if (getenv("MN9_DEMO3_TRACE")) fprintf(stderr, "Demo3: respawn reset at y %.0f\n", p->y);
        factory_demo3_reset(f, enemies, fx);
    }
    const float prev = d->t;
    d->t += dt;
    d->camera_t += dt;
    if (d->skip_t >= 0.0f) {  /* Skip Start's fade out (MN9_White_Fade_Cue), then Skip Finish under it */
        if (d->skip_t == 0.0f) f->events |= FACTORY_EV_WHITE;
        if ((d->skip_t += dt) >= D3_SKIP_FADE) {
            /* CloseMovie MS0009 / MS0010, the camera back, Interp_9 / _3 stopped, bRequiredDisp, Bs07 to Note_5
               (StateSkipStayStage14_3), Destroy Bs18Pawn; port: Beck at Note_32 behind the closed door. */
            d->skip_t = -1.0f;
            d->skipped = d->supports = 1;
            factory_demo3_door(f, 0, 0);
            d->door_t[0] = 0.0f;
            if (p->y < D3_NOTE32_Y) p->y = p->previous_y = D3_NOTE32_Y, p->vy = 0.0f;
            d->step = D3_SCENE, d->scene = D3S_SKIP, d->scene_t = 0.0f;
            f->events |= FACTORY_EV_SKIP;
        }
    }
    for (int i = 0; i < 2; i++) d->door_t[i] = fminf(fmaxf(d->door_t[i] + (d->door_open[i] ? dt : -dt), 0.0f), f->gm38_len);
    int n = 0;
    for (int k = 0; k < d->live_count; k++)
        if (enemies && d->live[k] < ENEMY_MAX && enemies->e[d->live[k]].alive) d->live[n++] = d->live[k];
    d->live_count = n;
    const int alive = p->dead_time <= 0.0f;
    switch (d->step) {
    case D3_IDLE:
        if (alive && factory_touching(d3_trigger, p)) {
            d->step = D3_WALK, d->t = d->camera_t = 0.0f;
        }
        break;
    case D3_WALK:
        if (alive && p->y >= D3_NOTE32_Y) {  /* AIMoveToActor Note_32 -> CloseDoor -> Interp_9 */
            factory_demo3_door(f, 0, 0);
            d->step = D3_SCENE, d->t = 0.0f;
            d->scene = D3S_INTERP, d->scene_t = 0.0f;
        }
        break;
    case D3_SCENE:
        d->scene_t += dt;
        switch (d->scene) {
        case D3S_INTERP:
            if (d->scene_t >= D3_INTERP_FINISH) {
                d->message = 9, f->events |= FACTORY_EV_MESSAGE;
                d->scene = D3S_MS0009, d->scene_t = 0.0f, d->talking = 1;
            }
            break;
        case D3S_MS0009:  /* its EndMessage */
            if (!d->talking) d->scene = D3S_ZOOM, d->scene_t = 0.0f;
            break;
        case D3S_ZOOM:
            if (d->scene_t >= D3_ZOOM_TIME) {  /* Completed: bRequiredDisp, MS0010 */
                d->supports = 1;
                d->message = 10, f->events |= FACTORY_EV_MESSAGE;
                d->scene = D3S_MS0010, d->scene_t = 0.0f, d->talking = 1;
            }
            break;
        case D3S_MS0010:
            if (!d->talking) d->scene = D3S_RETURN, d->scene_t = 0.0f;
            break;
        default:  /* Returned To Normal (or the skip's fade in), Delay 0.1: Game Restart */
            if (d->scene_t >= (d->scene == D3S_SKIP ? D3_SKIP_FADE : D3_CAMERA_BLEND) + D3_RESTART_DELAY) {
                d->message = 11, f->events |= FACTORY_EV_MESSAGE;
                d->step = D3_BATTLE, d->t = 0.0f;
                d->wait = D3_GENERATE_DELAY, d->generating = 0;
            }
            break;
        }
        break;
    case D3_BATTLE:
        for (int k = 0; k < 3; k++)
            if (prev < d3_damage_times[k] && d->t >= d3_damage_times[k])
                d->damage_step = k + 1;
        if ((d->wait -= dt) <= 0.0f) {
            if (d->generating) {  /* Select Generate Pattern -> Generator_N, GenerateIndex + 1, Delay 0.5 */
                const FactoryWave *w = &f->patterns[(d->index - 1) % f->pattern_count];
                for (int k = 0; enemies && k < w->count && d->live_count < D3_LIVE; k++) {
                    const int id = factory_boot_enemy(enemies, p, level, &w->spawns[k], d3_towers[0][1]);
                    if (id >= 0) d->live[d->live_count++] = id;
                }
                d->index = d->index >= D3_PATTERNS ? 1 : d->index + 1;
                d->generating = 0, d->wait = D3_GENERATE_DELAY;
            } else if (d->live_count >= D3_LIVE_LIMIT) {
                d->wait = D3_POLL;
            } else {
                d->generating = 1, d->wait = D3_GENERATE_DELAY;
            }
        }
        if (d->t >= D3_BATTLE_TIME) d->step = D3_END, d->t = 0.0f, d->explode_t = 0.0f;  /* GenerateEnable off */
        break;
    case D3_END:
        if (d->finish_attack && !d->exploded) {
            factory_demo3_kill(d, enemies);  /* bRequiredDefeatAllEnemy */
            d->exploded = 1;
            d->defeat_t = d->explode_t = 0.0f;
        }
        if (d->exploded) {
            d->defeat_t += dt;
            if (d->defeat_t >= D3_DYING_DELAY) {
                factory_demo3_door(f, 1, 1);
                d->step = D3_DONE;
            } else if ((d->explode_t += dt) >= BS19_EXPLODE_SPAN) {
                d->explode_t -= BS19_EXPLODE_SPAN;
                factory_demo3_explode(f, fx);
            }
        }
        break;
    default:
        if (!d->locked && alive && factory_touching(d3_lock_trigger, p)) {
            d->locked = 1;
            factory_demo3_door(f, 1, 0);
        }
        break;
    }
    for (int i = 0; i < 2; i++) d->hit_t[i] = fmaxf(0.0f, d->hit_t[i] - dt);
    factory_demo3_pillar_fx(f, fx, p->y);
    int count = 0;
    static int last_step = -1;
    if (d->step != last_step && getenv("MN9_DEMO3_TRACE"))
        fprintf(stderr, "Demo3: step %d t %.2f live %d\n", d->step, d->t, d->live_count);
    last_step = d->step;
    for (int i = 0; i < 2 && count < max; i++) {
        if (!factory_demo3_door_blocks(f, i) || fabsf(d3_doors[i][0] - p->y) > FACTORY_DOOR_RANGE) continue;
        walls[count][0] = d3_doors[i][0] - BS19_DOOR_HALF_Y, walls[count][1] = d->door_floor[i] + BS19_DOOR_Z0;
        walls[count][2] = d3_doors[i][0] + BS19_DOOR_HALF_Y, walls[count][3] = d->door_floor[i] + BS19_DOOR_Z1;
        count++;
    }
    return count;
}

/* The towers stand from Trigger_4 on; the second draws the first's skin moved by `offset` (same clip and time). */
static inline int factory_demo3_towers(const Factory *f, float offset[3]) {
    if (!f->pattern_count || f->d3.step == D3_IDLE) return 0;
    offset[0] = 0.0f, offset[1] = d3_towers[1][0] - d3_towers[0][0], offset[2] = d3_towers[1][1] - d3_towers[0][1];
    return 1;
}

static inline int factory_demo3_towers_selected(const Factory *f, float camera_y) {
    const float mid = 0.5f * (d3_doors[0][0] + d3_doors[1][0]);
    return f->pattern_count && f->d3.step != D3_IDLE &&
           (!f->bs19.visible || fabsf(camera_y - mid) < fabsf(camera_y - BS19_Y));
}

static inline int factory_locks_input(const Factory *f) {
    return f->bs19.step == BS19_DYING || f->d3.step == D3_WALK || f->d3.step == D3_SCENE;
}

/* MN9SeqEventKismetSkip_2: from SkipCheck until the camera is Returned To Normal. */
static inline int factory_demo3_can_skip(const Factory *f) {
    const FactoryDemo3 *d = &f->d3;
    return d->skip_t < 0.0f && ((d->step == D3_WALK && d->camera_t >= D3_SKIP_CHECK) ||
                                (d->step == D3_SCENE && d->scene < D3S_RETURN));
}

static inline int factory_demo3_skip(Factory *f) {
    if (!factory_demo3_can_skip(f)) return 0;
    f->d3.skip_t = 0.0f;
    return 1;
}

/* The skip's white: out over Skip Start's fade, in before Game Restart. */
static inline float factory_demo3_white(const Factory *f) {
    const FactoryDemo3 *d = &f->d3;
    if (d->skip_t >= 0.0f) return fminf(d->skip_t / D3_SKIP_FADE, 1.0f);
    return d->step == D3_SCENE && d->scene == D3S_SKIP ? fmaxf(0.0f, 1.0f - d->scene_t / D3_SKIP_FADE) : 0.0f;
}

/* Sequence_24's AIMoveToActor: Beck walks (not PlayerDemo) to Note_32. */
static inline int factory_walking(const Factory *f) { return f->d3.step == D3_WALK; }

static inline void factory_input(const Factory *f, PlayerInput *in) {
    if (!factory_locks_input(f)) return;
    memset(in, 0, sizeof(*in));
    if (factory_walking(f)) in->move = 1.0f;
}

/* Sequence_24's view: blended to CameraActor_2 (FOV 45) from the trigger, moved by "Zoom Bs04" (InterpData_10,
   IMF_RelativeToInitial (1482.8, 691.6, 79.8) in its frame, Euler (0, 1.2, -12.1)) and blended back after MS0010.
   Returns the view's sx, 0 when the gameplay view stands. */
static inline float factory_demo3_camera(const Factory *f, Camera *cam) {
    const FactoryDemo3 *d = &f->d3;
    if ((d->step != D3_WALK && d->step != D3_SCENE) || d->scene == D3S_SKIP) return 0.0f;
    const float radians = .017453293f, unit = 360.0f / 65536.0f, yaw2 = 3072.0f * unit;
    static const float ca2[3] = {-1452.9978f, 44401.961f, 896.0f};
    const float w = d->step == D3_SCENE && d->scene == D3S_RETURN ? 1.0f - boss_ease(d->scene_t / D3_CAMERA_BLEND)
                                                                  : boss_ease(d->camera_t / D3_CAMERA_BLEND);
    const float z = d->step != D3_SCENE || d->scene < D3S_ZOOM ? 0.0f
                    : boss_smooth(d->scene == D3S_ZOOM ? d->scene_t / D3_ZOOM_TIME : 1.0f);
    const float cy = cosf(yaw2 * radians), sy = sinf(yaw2 * radians);
    const float target[3] = {ca2[0] + (1482.836f * cy - 691.582f * sy) * z, ca2[1] + (1482.836f * sy + 691.582f * cy) * z,
                             ca2[2] + 79.808f * z};
    for (int k = 0; k < 3; k++) cam->pos[k] += (target[k] - cam->pos[k]) * w;
    cam->yaw += ((yaw2 - 12.1f * z) * radians - cam->yaw) * w;
    cam->pitch += (1.2f * z * radians - cam->pitch) * w;
    cam->roll -= cam->roll * w;
    return VIEW_SX + (1.0f / tanf(45.0f * radians * 0.5f) - VIEW_SX) * w;
}

static inline int factory_bs19_gauge(const Factory *f, int *health, int *recovering, int *weak) {
    const FactoryBs19 *b = &f->bs19;
    *health = b->health;
    *recovering = b->health - (int)b->weaken;
    *weak = b->weak_t > 0.0f;
    return b->step == BS19_BATTLE || b->step == BS19_DYING;
}

static inline void factory_bs19_death_camera(const Factory *f, Camera *cam) {
    const FactoryBs19 *b = &f->bs19;
    if (b->step != BS19_DYING || !b->visible || b->t < BS19_SHAKE_SPAN) return;
    const float t = fmodf(b->t, BS19_SHAKE_SPAN);
    cam->pos[1] += sinf(t * 40.0f);
    cam->pos[2] += 3.0f * sinf(t * 50.0f);
}

/* Bs19's clip (Bs12BG_AnimSet), time and model (Note_2, the mesh component's offset and scale); nearer the camera,
   Demo_3's left tower (BossIdlingTest: Bs12BG_Open; factory_demo3_towers places the right one). */
static inline int factory_bs19_pose(const Factory *f, float camera_y, const char **clip, float *time, int *loop,
                                    float out[12]) {
    static const char *const names[BS19_CLIPS] = {"Bs12BG_Stay", "Bs12BG_OpenStart", "Bs12BG_Open", "Bs12BG_OpenEnd",
                                                  "Bs12BG_Damage"};
    const FactoryBs19 *b = &f->bs19;
    if (factory_demo3_towers_selected(f, camera_y)) {
        *clip = names[BS19_CLIP_OPEN];
        *loop = 1;
        *time = f->d3.t;
        factory_demo3_tower_model(0, out);
        return 1;
    }
    if (!b->visible) return 0;
    *clip = names[b->clip];
    *loop = b->clip == BS19_CLIP_STAY || b->clip == BS19_CLIP_OPEN;
    *time = *loop ? b->clip_t : fminf(b->clip_t, f->bs19_clip_len[b->clip] - 1e-4f);
    const float k = BS19_MESH_SCALE;
    /* MN9Pawn.UpdateRotation: spawned at yaw 0 it faces left (yaw 270), plus the mesh's RotOrigin yaw -90. */
    const float m[12] = {-k, 0, 0, 0, -k, 0, 0, 0, k, 0.0f, BS19_Y, BS19_Z + BS19_MESH_Z};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* The Gm38 door k (0 entrance, 1 exit) of the room nearer the camera: Bs19's or the mid-boss's (tutorial_boss.h). */
static inline int factory_gm38_door_pose(const Factory *f, const TutorialBoss *bs18, float camera_y, int k, float *time,
                                         float out[12]) {
    const float bs19_mid = 0.5f * (bs19_doors[0][0] + bs19_doors[1][0]);
    const float bs18_mid = bs18 && bs18->mid ? 0.5f * (bs18->door_y[0] + bs18->door_y[1]) : 1e30f;
    const float d3_mid = f->pattern_count ? 0.5f * (d3_doors[0][0] + d3_doors[1][0]) : 1e30f;
    if (fabsf(camera_y - d3_mid) < fabsf(camera_y - bs19_mid) && fabsf(camera_y - d3_mid) < fabsf(camera_y - bs18_mid)) {
        *time = fminf(f->d3.door_t[k], f->gm38_len - 1e-4f);
        const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.0f, d3_doors[k][0], f->d3.door_floor[k]};
        memcpy(out, m, sizeof(m));
        return 1;
    }
    if (fabsf(camera_y - bs19_mid) < fabsf(camera_y - bs18_mid)) {
        if (!f->wave_count) return 0;
        *time = fminf(f->bs19.door_t[k], f->gm38_len - 1e-4f);
        const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.0f, bs19_doors[k][0], f->bs19.door_floor[k]};
        memcpy(out, m, sizeof(m));
        return 1;
    }
    if (!bs18 || !bs18->mid) return 0;
    tutorial_boss_door_pose(bs18, k, time, out);
    return 1;
}

/* Bs18Event_Begin (Main_Sequence, until restart id 5): Trigger_15 opens MN9Gm38Pawn_10, Trigger_12 / Trigger_16
   start the fight (Bs18_Normal at Note_13; MN9PlayerOnlyVolume_0/1 move to the doors), its death opens
   MN9Gm38Pawn_5. Bs18_Normal: Health 800, WeakenThreshold 160, HealWeakenValue 20 (the archetype's),
   HomingMissileStartHomingTime 0.78 / 0.74 / 0.66. The floor and ceiling come from the level collision
   under / over Note_13 (AdjustSet's upward trace). */
static inline void factory_bs18_room(BossMidRoom *r, const CollisionGrid *grid, const Level *lv) {
    static const float doors[2] = {31153.0f, 33361.0f}, note13[2] = {32898.93f, 2944.70f};
    static const float open_trigger[4] = {31165.0f, 2960.0f, 200.0f, 300.0f};
    static const float start_triggers[2][4] = {{31599.10f, 2755.43f, 200.0f, 400.0f}, {31432.14f, 2522.50f, 200.0f, 200.0f}};
    memset(r, 0, sizeof(*r));
    CollisionGrid level_grid = *grid;
    level_grid.box_count = 0;
    memcpy(r->door_y, doors, sizeof(doors));
    /* SetGround traces only 64 above/below each authored doorway, not down to the lower battle floor. */
    for (int i = 0; i < 2; i++) {
        const float floor = collide_down(&level_grid, lv, doors[i], 2745.0f + 64.0f, 2745.0f - 64.0f);
        r->door_z[i] = COLLIDE_HIT_GROUND(floor) ? floor : 2745.0f;
    }
    const float floor = collide_down(&level_grid, lv, note13[0], note13[1], note13[1] - 1000.0f);
    r->floor = COLLIDE_HIT_GROUND(floor) ? floor : 2745.0f;
    const float ceiling = collide_up(&level_grid, lv, note13[0], note13[1], note13[1] + 2000.0f);
    r->ceiling = COLLIDE_HIT_CEILING(ceiling) ? ceiling : r->floor + 736.0f;
    r->spawn_y = note13[0];
    memcpy(r->open_trigger, open_trigger, sizeof(open_trigger));
    memcpy(r->start_triggers, start_triggers, sizeof(start_triggers));
    r->health = 800;
    r->weaken = 160.0f, r->heal_weaken = 20.0f;
    r->homing_start[0] = 0.78f, r->homing_start[1] = 0.74f, r->homing_start[2] = 0.66f;
}

/* After crates_update (switch hits) and before player physics of the next frame: switches, shutters, nets,
   generators. Publishes the nearest shutter and boss-room walls together. */
static inline void factory_update(Factory *f, Player *p, Crates *crates, Enemies *enemies, const Level *level,
                                  EffectWorld *fx, const float (*extra)[4], int extra_count, float dt) {
    f->events = 0;
    if (!f->loaded) return;
    for (int e = 0; e < p->event_count; e++)
        if (p->events[e].type == PEV_RESPAWN) factory_reset(f);
    float bs19_walls[4][4];
    int bs19_wall_count = factory_bs19_update(f, p, enemies, level, fx, bs19_walls, 2, dt);
    bs19_wall_count += factory_demo3_update(f, p, enemies, level, fx, bs19_walls + bs19_wall_count, 2, dt);
    for (int e = 0; crates && e < crates->event_count; e++) {
        if (crates->events[e].type != CEV_SWITCH) continue;
        for (int i = 0; i < f->switch_count; i++) {
            FactorySwitch *s = &f->switches[i];
            if (s->crate != crates->events[e].crate) continue;
            if (s->on && !s->timeout) continue;  /* Gm42_OnePush: TakeDamage returns once on */
            if (!s->on) f->events |= FACTORY_EV_SWITCH, f->sound_y = s->pos[0];
            s->on = 1;
            s->t = 0;
        }
    }
    for (int i = 0; i < f->switch_count; i++) {
        FactorySwitch *s = &f->switches[i];
        if (!s->on || !s->timeout || s->time_off <= 0) continue;
        if ((s->t += dt) >= s->time_off) {  /* StateSwitchON: Sleep(TimeSwitchOff) -> StateWait */
            s->on = 0;
            if (crates && s->crate >= 0) crates->c[s->crate].health = crates->kinds[crates->c[s->crate].kind].health;
        }
    }
    for (int i = 0; i < f->door_count; i++) {
        FactoryDoor *d = &f->doors[i];
        const int open = factory_switch_on(f, d->switch_index);
        const float length = f->door_length[d->model];
        switch (d->state) {
        case FDOOR_CLOSED:
            if (open) d->state = FDOOR_OPENING, d->sleep = 0, f->events |= FACTORY_EV_OPEN, f->sound_y = d->pos[1];
            break;
        case FDOOR_OPENING:
            if (!open) {
                d->state = FDOOR_CLOSING, f->events |= FACTORY_EV_CLOSE, f->sound_y = d->pos[1];
                break;
            }
            if ((d->sleep += dt) < FACTORY_DOOR_SLEEP) break;
            if ((d->t += dt) >= length) d->t = length, d->state = FDOOR_OPENED;
            break;
        case FDOOR_OPENED:
            if (!open) d->state = FDOOR_CLOSING, f->events |= FACTORY_EV_CLOSE, f->sound_y = d->pos[1];
            break;
        default:
            if (open) {
                d->state = FDOOR_OPENING, d->sleep = 0, f->events |= FACTORY_EV_OPEN, f->sound_y = d->pos[1];
                break;
            }
            if ((d->t -= dt) <= 0) d->t = 0, d->state = FDOOR_CLOSED;
        }
    }
    /* Laser nets: HAP_Kill in the original (port: damage, as the Capitol's). */
    const float box[4] = {p->y - 34, p->z, p->y + 34, p->z + (p->crouch ? 60.0f : 128.0f)};
    for (int k = 0; k < f->net_count && p->dead_time <= 0 && !p->hidden && !p->demo; k++) {
        if (!factory_net_burning(f, k)) continue;
        for (int i = 0; i < f->nets[k].count; i++) {
            if (!factory_segment_hits(f->nets[k].parts[i], box)) continue;
            if (player_vulnerable(p)) player_hurt(p, FACTORY_NET_DAMAGE, (f->nets[k].parts[i][0] + f->nets[k].parts[i][2]) * 0.5f);
            break;
        }
    }
    /* Generators: Touch / Empty on the TriggerVolume, ActorFactory -> Delay(Boot Duration) -> Delay 0.1 loop. */
    for (int i = 0; i < f->generator_count; i++) {
        FactoryGenerator *g = &f->generators[i];
        int n = 0;
        for (int k = 0; k < g->live_count; k++) {
            const int id = g->live[k];
            const int alive = g->kind ? id < ENEMY_MAX && enemies && enemies->e[id].alive
                                      : crates && id < crates->count && crates->c[id].alive;
            if (alive) g->live[n++] = id;
        }
        g->live_count = n;
        g->touched = p->dead_time <= 0 && factory_point_in(g->trigger, p->y, p->z + 64.0f);
        if ((g->wait -= dt) > 0) continue;
        if (!g->touched || g->live_count >= g->limit) {
            g->wait = FACTORY_POLL;
            continue;
        }
        int id = -1;
        if (g->kind && enemies) {
            id = enemies_spawn_plain(enemies, ENEMY_ZK24, g->spawn[0], g->spawn[1], p->y < g->spawn[0] ? -1 : 1, p);
        } else if (crates) {
            const float at[3] = {level ? level->plane_x : 0.0f, g->spawn[0], g->spawn[1]};
            id = crates_spawn(crates, &p->grid, 0, at);
            if (id >= 0) crates->c[id].grounded = 0;
        }
        if (id >= 0 && g->live_count < FACTORY_GEN_LIVE) g->live[g->live_count++] = id;
        g->wait = g->duration + FACTORY_POLL;
    }
    /* Collect before selecting: distant boss doors must not crowd a nearby shutter out of the shared wall pool. */
    float walls[CRATE_WALLS + 4 + FACTORY_DOORS][4];
    int n = 0;
    for (int i = 0; i < extra_count && i < CRATE_WALLS; i++) memcpy(walls[n++], extra[i], sizeof(walls[0]));
    for (int i = 0; i < bs19_wall_count; i++) memcpy(walls[n++], bs19_walls[i], sizeof(walls[0]));
    for (int i = 0; i < f->door_count; i++) {
        const FactoryDoor *d = &f->doors[i];
        if (fabsf(d->pos[1] - p->y) < FACTORY_DOOR_RANGE && factory_door_wall(f, d, walls[n])) n++;
    }
    float distance[CRATE_WALLS + 4 + FACTORY_DOORS];
    for (int i = 0; i < n; i++) {
        const float dy = fmaxf(fmaxf(walls[i][0] - p->y, p->y - walls[i][2]), 0.0f);
        const float dz = fmaxf(fmaxf(walls[i][1] - (p->z + 64.0f), p->z + 64.0f - walls[i][3]), 0.0f);
        distance[i] = dy * dy + dz * dz;
    }
    for (int i = 0; i < n && i < CRATE_WALLS; i++) {
        int nearest = i;
        for (int j = i + 1; j < n; j++) if (distance[j] < distance[nearest]) nearest = j;
        if (nearest != i) {
            float swap[4];
            memcpy(swap, walls[i], sizeof(swap));
            memcpy(walls[i], walls[nearest], sizeof(swap));
            memcpy(walls[nearest], swap, sizeof(swap));
            distance[nearest] = distance[i];
        }
    }
    if (n > CRATE_WALLS) n = CRATE_WALLS;
    if (crates && (n || f->wall_count)) crates_set_walls(crates, &p->grid, n ? (const float (*)[4])walls : NULL, n);
    f->wall_count = n;
}

/* The k-th shutter nearest the camera: DoorAnim time and model (its mesh frame is the actor's). */
static inline int factory_door_pose(const Factory *f, float camera_y, int k, int *model, float *time, float out[12]) {
    int order[FACTORY_DOORS], n = 0;
    for (int i = 0; i < f->door_count; i++) {
        if (fabsf(f->doors[i].pos[1] - camera_y) > FACTORY_DOOR_RANGE) continue;
        int at = n++;
        for (; at > 0 && fabsf(f->doors[order[at - 1]].pos[1] - camera_y) > fabsf(f->doors[i].pos[1] - camera_y); at--)
            order[at] = order[at - 1];
        order[at] = i;
    }
    if (k >= n) return 0;
    const FactoryDoor *d = &f->doors[order[k]];
    *model = d->model;
    *time = fminf(d->t, f->door_length[d->model] - 1e-4f);
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, d->pos[0], d->pos[1], d->pos[2]};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* The shutter of a model nearest the camera (one model's shutters are never on screen together). */
static inline int factory_door_model_pose(const Factory *f, float camera_y, int model, float *time, float out[12]) {
    const FactoryDoor *best = NULL;
    for (int i = 0; i < f->door_count; i++) {
        const FactoryDoor *d = &f->doors[i];
        if (d->model != model || fabsf(d->pos[1] - camera_y) > FACTORY_DOOR_RANGE) continue;
        if (!best || fabsf(d->pos[1] - camera_y) < fabsf(best->pos[1] - camera_y)) best = d;
    }
    if (!best) return 0;
    *time = fminf(best->t, f->door_length[model] - 1e-4f);
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, best->pos[0], best->pos[1], best->pos[2]};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* Burning laser segments, at their parts' own depth. */
static inline int factory_net_lines(const Factory *f, float out[][2][3], int max, float plane_x) {
    int n = 0;
    for (int k = 0; k < f->net_count; k++) {
        if (!factory_net_burning(f, k)) continue;
        for (int i = 0; i < f->nets[k].count && n < max; i++) {
            const float *l = f->nets[k].parts[i];
            out[n][0][0] = f->net_depth ? f->nets[k].depth[i][0] : plane_x;
            out[n][1][0] = f->net_depth ? f->nets[k].depth[i][1] : plane_x;
            out[n][0][1] = l[0], out[n][0][2] = l[1], out[n][1][1] = l[2], out[n][1][2] = l[3];
            n++;
        }
    }
    return n;
}

static inline uint32_t factory_laser_fx(const Factory *f, float plane_x, const View *view, const Camera *cam, float time,
                                        FxVertex *vertices, uint32_t capacity, FxDraw *draw) {
    float lines[FACTORY_NETS * FACTORY_NET_PARTS][2][3];
    const int count = factory_net_lines(f, lines, FACTORY_NETS * FACTORY_NET_PARTS, plane_x);
    uint32_t used = 0;
    for (int line = 0; line < count; line++) {
        const float *from = lines[line][0], *to = lines[line][1];
        float delta[3], center[3], length_sq = 0.0f, across = 0.0f, up = 0.0f;
        for (int k = 0; k < 3; k++) {
            delta[k] = to[k] - from[k];
            center[k] = (from[k] + to[k]) * 0.5f;
            length_sq += delta[k] * delta[k];
            across += delta[k] * view->right[k];
            up += delta[k] * view->up[k];
        }
        const float length = sqrtf(length_sq);
        if (length < 1.0f || !view_visible(view, cam, center, length * 0.5f + 32.0f)) continue;
        const float projected = hypotf(across, up);
        if (projected < 1.0f) continue;
        float normal[3];
        for (int k = 0; k < 3; k++) normal[k] = (across * view->up[k] - up * view->right[k]) / projected;
        const int steps = (int)fminf(32.0f, fmaxf(6.0f, ceilf(length / 36.0f)));
        if ((uint32_t)steps * 24 > capacity - used) break;
        const float phase = from[0] * 0.031f + from[1] * 0.007f + from[2] * 0.013f;
        FxVertex prev[5], row[5];
        for (int i = 0; i <= steps; i++) {
            const float s = (float)i / (float)steps;
            const float taper = fminf(1.0f, fminf(s, 1.0f - s) * 10.0f);
            const float bend = taper * (5.0f * sinf(s * 25.0f - time * 14.0f + phase) +
                                        2.5f * sinf(s * 57.0f + time * 23.0f - phase));
            const float wave = 0.5f + 0.5f * sinf(s * 33.0f - time * 17.0f + phase);
            const float bright = wave * wave;
            const float width = 0.85f + 0.30f * bright;
            static const float offsets[5] = {-19.0f, -4.5f, 0.0f, 4.5f, 19.0f};
            const uint8_t shoulder_glow = (uint8_t)(43 + 22 * bright);
            const uint8_t shoulder[4] = {shoulder_glow, 5, shoulder_glow, 95};
            const uint8_t core[4] = {82, (uint8_t)(36 + 20 * bright), 82, 255};
            for (int j = 0; j < 5; j++) {
                row[j] = (FxVertex){0};
                for (int k = 0; k < 3; k++)
                    row[j].pos[k] = from[k] + delta[k] * s + normal[k] * (bend + offsets[j] * width);
                if (j > 0 && j < 4) memcpy(row[j].color, j == 2 ? core : shoulder, sizeof(core));
            }
            if (i) for (int j = 0; j < 4; j++) {
                vertices[used++] = prev[j];
                vertices[used++] = row[j];
                vertices[used++] = prev[j + 1];
                vertices[used++] = prev[j + 1];
                vertices[used++] = row[j];
                vertices[used++] = row[j + 1];
            }
            memcpy(prev, row, sizeof(prev));
        }
    }
    if (used) *draw = (FxDraw){.texture = -1, .blend = FX_BLEND_ADDITIVE, .count = used};
    return used;
}

static inline void factory_sounds(const Factory *f, AudioMixer *m) {
    if (!m || !m->cue_bank || !f->events) return;
    if (f->events & FACTORY_EV_SWITCH) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "gm42_switch"), 1.0f);
    if (f->events & FACTORY_EV_OPEN) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "gm53_open"), 1.0f);
    if (f->events & FACTORY_EV_CLOSE) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "gm53_close"), 1.0f);
    if (f->events & FACTORY_EV_BS19_OPEN) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "bs19_open"), 1.0f);
    if (f->events & FACTORY_EV_BS19_CLOSE) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "bs19_close"), 1.0f);
    if (f->events & FACTORY_EV_BS19_BOMB) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "bs19_bomb"), 1.0f);
    if (f->events & FACTORY_EV_WHITE) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "white_fade"), 1.0f);
}

/* Global-bank cues (the Tutorial boss room's door and hit sounds). */
static inline void factory_global_sounds(const Factory *f, AudioMixer *m, const AudioBank *bank) {
    if (!m || !bank || !f->events) return;
    if (f->events & FACTORY_EV_GM38_MOVE) audio_play(m, audio_find_cue(bank, "door_move"), 1.0f);
    if (f->events & FACTORY_EV_GM38_CLOSE) audio_play(m, audio_find_cue(bank, "door_close"), 1.0f);
    if (f->events & FACTORY_EV_BS19_HIT) audio_play(m, audio_find_cue(bank, "hurt"), 1.0f);
    if (f->events & FACTORY_EV_BS19_ABSORB) audio_play(m, audio_find_cue(bank, "xel_pickup"), 1.0f);
}

#endif
