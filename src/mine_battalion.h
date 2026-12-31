#ifndef MINE_BATTALION_H
#define MINE_BATTALION_H
/* Battalion's help in the Mine (persistent Kismet, Military Base cleared, Beck: SeqCond_PlayerType Beck +
   SeqAct_IsStageCleared(StageID_MilitaryBase) True). Model stages/mine/cut3.bin (the demo MN9SkeletalMeshActorMAT's
   Bs05_Body1, arms as Sequence_85 / SubSeq_Bs05Init attach them: piles on R_Wpn1, R_Wpn2, L_Wpn1, the gatling on
   L_Wpn2, the spare pile P_3 there for SubSeq_Bs05_Wpn_GtoP).
   - SubSeq_Gm23_Round_2.SubSeq_Bs05_Help_0 replaces SubSeq_Gm23_Round (drills 10..13 stay put): its Init destroys
     10_Gm23 and lights eff_blaze_foreground_hight on the broken 14_Gm23 (Note_70 / _3 / _4); 0_Bs05
     (MN9SkeletalMeshActorMAT_1) loops Bs05_Stay. Trigger_2 opens MS0009 and plays Bs05_Gatling (Bs05_GatlingDemo
     shells from Note_2 every .06 s), SeqAct_Delay (1 s), Bs05_Missile (three Bs05_FootMissileDemo from Note_9; .5 s
     after the first, 14_Gm23 rattles between ceiling and floor: InterpData_78, eff_Landingsmoke, MN9_Gm23_Explo_Cue,
     a CameraShake), at MissileEnd Bs05_Win, then Bs05_WinAfter_Stay. MS0010 waits for MS0009 and the win, MS0011
     follows with Bs05_Turn (yaw +56.25), SeqAct_Delay .4 and Bs05_End_Jump (MN9_bs5_Jump_Cue), then SeqAct_Destroy.
   - SubSeq_Last_Gm23.SubSeq_Bs05_Help_1: MN9HostPlayerTrigger_7 starts the last drill's Gm23_Move matinee and
     SubSeq_Bs05_Wpn_GtoP; its Bs05_Help event (12 s) opens MS0014 (MS0015 queued behind it) and after SeqAct_Delay
     (1 s) Bs05_Gm23_Break: 1_Bs05 (MN9SkeletalMeshActorMAT_4) drops 1370 onto the floor (eff_Landingsmoke at Note_0),
     charges the main gun (bs05_Shot_omen at Note_68) and fires Bs05_MainGunDemo_L back at the drill: .2 s later the
     drill is knocked back (InterpData_8), stops (MoveDirection / AnimSpeedRate 0, HitAttack None) and burns,
     MN9PlayerOnlyVolume_1 moves to Note_69. Bs05_Gm24_Break turns him round (+146.25) and Bs05_MainGunDemo_R breaks
     the four Gm24 rocks (bBreakFlag, .2 s after the shot) ahead of Beck; WpnPtoG. Once MS0015 has closed: MS0016
     and Bs05_End_Jump. */
#include <math.h>
#include <string.h>
#include "audio.h"
#include "character.h"
#include "crate.h"
#include "mine_machines.h"
#include "particles.h"
#include "player.h"
#include "stage_dialogue.h"

typedef struct {
    float t, v[3], arrive[3], leave[3];
    int linear;
} MbatKey;

typedef struct {
    float start;
    const char *clip;
    float rate;
    int loop;
} MbatAnim;

/* UE3 InterpCurve: linear or Hermite with the stored tangents between keys, held outside. */
static inline void mbat_curve(const MbatKey *k, int n, float t, float out[3]) {
    if (t <= k[0].t || n == 1) {
        memcpy(out, k[0].v, 3 * sizeof(float));
        return;
    }
    if (t >= k[n - 1].t) {
        memcpy(out, k[n - 1].v, 3 * sizeof(float));
        return;
    }
    int i = 0;
    while (i + 2 < n && t >= k[i + 1].t) i++;
    const float d = k[i + 1].t - k[i].t, u = (t - k[i].t) / d;
    for (int a = 0; a < 3; a++) {
        if (k[i].linear) {
            out[a] = k[i].v[a] + (k[i + 1].v[a] - k[i].v[a]) * u;
            continue;
        }
        const float u2 = u * u, u3 = u2 * u;
        out[a] = (2 * u3 - 3 * u2 + 1) * k[i].v[a] + (u3 - 2 * u2 + u) * d * k[i].leave[a] +
                 (-2 * u3 + 3 * u2) * k[i + 1].v[a] + (u3 - u2) * d * k[i + 1].arrive[a];
    }
}

/* The anim track's key at t: clip and its time. */
static inline const MbatAnim *mbat_anim(const MbatAnim *a, int n, float t, float *time) {
    int i = 0;
    while (i + 1 < n && t >= a[i + 1].start) i++;
    *time = fmaxf(0.0f, t - a[i].start) * a[i].rate;
    return &a[i];
}

#define MBAT_DEG 0.017453293f
#define MBAT_UNIT (3.14159265f / 32768.0f)  /* rotator units to radians */
#define MBAT_ORIGIN_Z -100.0f               /* MN9SkeletalMeshActorMAT OriginZ */

/* Actors, notes and the trigger. */
static const float mbat_pos0[3] = {211.554f, 23007.936f, 5468.0f}, mbat_yaw0 = 22528.0f * MBAT_UNIT;
static const float mbat_pos1[3] = {-288.0f, 37846.0f, 2070.0f}, mbat_yaw1 = -13312.0f * MBAT_UNIT;
static const float mbat_trigger_box[4] = {22003.873f - 352.5f, 6326.47f - 81.25f, 22003.873f + 352.5f, 6326.47f + 81.25f};
static const float mbat_note2[3] = {92.74f, 23182.797f, 5452.905f};    /* Bs05_Gatling_Spawn_Note */
static const float mbat_note9[3] = {156.17f, 23041.578f, 5399.845f};   /* Bs05_FootMissile_Spawn_Note */
static const float mbat_fires0[3][3] = {{-115.403f, 23687.271f, 5577.6f}, {-70.358f, 23529.391f, 5440.577f},
                                        {145.008f, 23507.205f, 5557.777f}};  /* Note_70, _3, _4 */
static const float mbat_ceil_smoke[2][3] = {{-25.717f, 23508.688f, 5764.182f}, {-25.718f, 23668.318f, 5764.182f}};
static const float mbat_land_smoke[2][3] = {{-25.714f, 23508.688f, 5392.987f}, {-25.714f, 23658.404f, 5392.987f}};
static const float mbat_note0[3] = {-450.086f, 37842.906f, 615.28f};   /* Bs05_MainGun_Spawn_Note (landing) */
static const float mbat_note68[3] = {-237.0f, 37686.0f, 719.33f};      /* the shot at the drill, its omen */
static const float mbat_note67[3] = {-237.0f, 38006.0f, 719.33f};      /* the shot at the rocks */
static const float mbat_rocks[4][2] = {{38502.5f, 650.0f}, {38502.5f, 838.0f}, {38711.0f, 650.0f}, {38711.0f, 838.0f}};
static const float mbat_wall[4] = {37273.441f - 128.0f, 920.0f - 1024.0f, 37273.441f + 128.0f, 920.0f + 1024.0f};

/* SubSeq_Bs05_Help_0 */
#define MBAT_GATLING_TIME 1.0f     /* SeqAct_Delay_178 (default Duration) */
#define MBAT_GATLING_LOOP .24f     /* InterpData_84 */
#define MBAT_MISSILE_END 2.5f      /* InterpData_76 MissileEnd */
#define MBAT_WIN_TIME 2.29575f     /* InterpData_80 */
#define MBAT_TURN_TIME 3.0f        /* InterpData_81 */
#define MBAT_JUMP_DELAY .4f        /* SeqAct_Delay_3 */
#define MBAT_JUMP0_TIME 1.3f       /* InterpData_97 */
#define MBAT_RATTLE_DELAY .5f      /* SeqAct_Delay_177 */
#define MBAT_RATTLE_TIME .8f       /* InterpData_78 */
#define MBAT_SHELL_SPEED 1500.0f   /* MN9Shell_Bs05GatlingDemo / FootMissileDemo MoveSpeed */
#define MBAT_GUN_SPEED 2000.0f     /* Bs05_MainGunDemo_L / _R MoveSpeed */
#define MBAT_SHAKE_SCALE .2f
static const float mbat_missile_t[3] = {.8918f, 1.05f, 1.21f};
static const MbatAnim mbat_gatling_a[1] = {{0, "Bs05_GatlingNormalShotSide", 1, 1}};
static const MbatAnim mbat_missile_a[7] = {
    {0, "Bs05_GatlingNormalReturn", 1, 0}, {.2333f, "BS05_FootMissileHerald", 1, 0},
    {.8833f, "BS05_FootMissileShot", 1, 0}, {1.035f, "BS05_FootMissileShot", 1, 0},
    {1.19f, "BS05_FootMissileShot", 1, 0},  {1.35f, "BS05_FootMissileReturn", 1, 0}, {2.11f, "BS05_Stay", 1, 1}};
static const MbatAnim mbat_win_a[2] = {{0, "Bs05_DemoExplode", 1, 0}, {1.9958f, "BS05_ExplodeReturn", 1, 0}};
static const MbatAnim mbat_turn_a[3] = {
    {0, "Bs05_ReversionFirst", 1, 0}, {.235f, "Bs05_ReversionSecond", 1, 0}, {.455f, "BS05_Stay", 1, 1}};
static const MbatKey mbat_turn_yaw[3] = {{0, {0}, {0}, {0}, 1}, {.235f, {0}, {0}, {0}, 1}, {.455f, {56.25f}, {0}, {0}, 0}};
static const MbatAnim mbat_jump0_a[5] = {
    {0, "Bs05_JumpHerald", 1, 0}, {.2366f, "Bs05_JumpStart", 1, 0}, {.4205f, "Bs05_JumpUp", 1, 1},
    {.5554f, "Bs05_JumpTop", 1, 0}, {.7908f, "Bs05_JumpDown", 1, 1}};
static const MbatKey mbat_jump0_pos[5] = {
    {0, {0, 0, 0}, {0}, {0}, 1},
    {.2366f, {-0.006f, 0.016f, -0.004f}, {0}, {0}, 0},
    {.4205f, {312.701f, -132.453f, 129.991f}, {2661.178f, -1089.862f, 243.088f}, {2661.178f, -1089.862f, 243.088f}, 0},
    {.6721f, {1158.889f, -474.6f, 105.856f}, {2725.193f, -1079.086f, -1804.546f}, {2725.193f, -1079.086f, -1804.546f}, 0},
    {1.3f, {2709.383f, -1081.46f, -1457.024f}, {0}, {0}, 1}};
static const MbatKey mbat_jump0_yaw[5] = {{0, {0}, {0}, {0}, 1},
                                          {.2366f, {-56.25f}, {0}, {0}, 0},
                                          {.4205f, {-52.998f}, {8.325f}, {8.325f}, 0},
                                          {.6721f, {-52.625f}, {0}, {0}, 0},
                                          {1.3f, {-52.998f}, {0}, {0}, 1}};
/* InterpData_78 on 14_Gm23: its roll (degrees); Ceil_Col_0 / Land_Col_0 / Ceil_Col_1 / Completed puff
   eff_Landingsmoke at the ceiling or floor notes. */
static const MbatKey mbat_rattle_roll[6] = {{0, {0}, {0}, {0}, 0},
                                            {.15f, {16.875f}, {46.875f}, {46.875f}, 0},
                                            {.36f, {16.875f}, {0}, {0}, 1},
                                            {.5f, {-3.56f}, {-30.615f}, {-30.615f}, 0},
                                            {.65f, {7.69f}, {0}, {0}, 0},
                                            {.8f, {-3.56f}, {0}, {0}, 0}};
static const float mbat_rattle_t[4] = {.15f, .5f, .65f, .8f};

/* SubSeq_Bs05_Help_1 */
#define MBAT_HELP_EVENT 12.0f      /* InterpData_91 Bs05_Help */
#define MBAT_HELP_DELAY 1.0f       /* SeqAct_Delay_13 */
#define MBAT_MS15_DELAY .2f        /* SeqAct_Delay_27 */
#define MBAT_BREAK23_TIME 5.16f    /* InterpData_11 */
#define MBAT_BREAK24_TIME 3.1312f  /* InterpData_12 */
#define MBAT_JUMP1_TIME 4.7636f    /* InterpData_0 */
#define MBAT_SHOT_DELAY .2f        /* SubSeq_Bs05MainGunShot_*: SeqAct_Delay */
#define MBAT_GUN_LIFE 5.0f         /* SeqAct_Delay_24: Destroy MainGun */
static const MbatAnim mbat_break23_a[4] = {
    {0, "Bs05_DemoMainGunJumpDown", 1, 1}, {.5f, "Bs05_DemoMainGunHerald", 1.5f, 0},
    {3.9f, "Bs05_DemoMainGunShot", 1, 0}, {5.01f, "Bs05_DemoMainGunShotEnd", 1, 0}};
static const MbatAnim mbat_break24_a[6] = {
    {0, "Bs05_DemoMainGunTurn", 1, 0},          {.3288f, "Bs05_DemoMainGunHerald", 1, 0},
    {1.4854f, "Bs05_DemoMainGunShot", 1, 0},    {2.6012f, "Bs05_DemoMainGunShotEnd", 1, 0},
    {2.7716f, "Bs05_DemoMainGunReturnFirst", 1, 0}, {2.8812f, "Bs05_DemoMainGunReturnSecond", 1, 0}};
static const MbatKey mbat_break24_yaw[2] = {{0, {0}, {0}, {0}, 0}, {.3288f, {146.25f}, {0}, {0}, 0}};
/* InterpData_0: SlotB (Stay, the gatling's setup) fades into SlotA (the jump) over 2.62..3.11. */
static const MbatAnim mbat_jump1_b[3] = {
    {0, "BS05_Stay", 1, 0}, {1.0008f, "Bs05_GatlingNormalSetup", .7f, 0}, {1.6933f, "Bs05_GatlingNormalHerald", .7f, 0}};
static const MbatAnim mbat_jump1_a[6] = {
    {2.9989f, "Bs05_GatlingNormalReturn", 1, 0}, {3.2339f, "Bs05_JumpHerald", .7f, 0}, {3.5745f, "Bs05_JumpStart", .7f, 0},
    {3.8414f, "Bs05_JumpUp", .7f, 1},            {3.9495f, "Bs05_JumpTop", .7f, 0},    {4.2836f, "Bs05_JumpDown", 1, 1}};
static const MbatKey mbat_jump1_pos[8] = {
    {0, {0, 0, 0}, {0}, {0}, 1},
    {3.5745f, {0.004f, -0.003f, 0}, {0}, {0}, 1},
    {3.6337f, {49.207f, 19.986f, 196.064f}, {0}, {0}, 0},
    {3.7507f, {180.523f, 80.777f, 346.647f}, {1359.448f, 625.489f, 765.873f}, {1359.448f, 625.489f, 765.873f}, 0},
    {3.9183f, {436.043f, 197.972f, 413.996f}, {1544.462f, 722.656f, -84.779f}, {1544.462f, 722.656f, -84.779f}, 0},
    {4.065f, {666.063f, 307.962f, 319.995f}, {1471.655f, 760.83f, -1102.212f}, {1471.655f, 760.83f, -1102.212f}, 0},
    {4.2757f, {962.109f, 469.942f, 19.993f}, {970.645f, 498.153f, -2825.896f}, {970.645f, 498.153f, -2825.896f}, 0},
    {4.7636f, {1344.098f, 655.942f, -1654.008f}, {0}, {0}, 0}};

enum { MBAT0_IDLE, MBAT0_GATLING, MBAT0_MISSILE, MBAT0_WIN, MBAT0_WAIT, MBAT0_TURN, MBAT0_JUMP, MBAT0_GONE };
enum { MBAT1_IDLE, MBAT1_MOVE, MBAT1_DELAY, MBAT1_BREAK23, MBAT1_BREAK24, MBAT1_WAIT, MBAT1_JUMP, MBAT1_GONE };
enum { MBAT_SHOT_GATLING = 1, MBAT_SHOT_MISSILE, MBAT_SHOT_GUN };
#define MBAT_SHOTS 24
#define MBAT_SOUNDS 8

typedef struct {
    int kind;
    float pos[3], vel[3], t, life;
    int fx, fx2;   /* effect handles + 1 */
    int hit_fx;    /* bs05_hit + 1: its lifetime-0 rocks last as long as the shell (BootEffects on HitWall) */
    int hit;       /* the shell has hit: hit_pos holds where */
    float hit_pos[3];
} MbatShot;

typedef struct {
    int active;    /* Military Base cleared, not Ray */
    float clock;   /* the looping Stay matinees */
    /* Help_0 */
    int step0;
    float t0;
    int shots0;    /* gatling shells / missiles fired */
    float rattle;  /* 14_Gm23's InterpData_78 clock; < 0 not started */
    int puffs;     /* rattle smoke events done */
    int win_done, said9, ms10, said10;
    /* Help_1 */
    int step1;
    float t1;
    int ms15, said15, gun_fired, gun_hit, piles;
    float gun_t;                    /* since the current main-gun shot */
    int rocks_broken;
    float yaw1;                      /* 1_Bs05's yaw at the current matinee's start */
    float pos1[3];
    MbatShot shots[MBAT_SHOTS];
    float shake_t;                   /* CameraShake clock; < 0 none */
    float shake_phase[3];
    unsigned rng;
    /* effects / sounds queued for mine_battalion_effects */
    float bursts[8][4];              /* x, y, z, kind (0 smoke, 1 shell hit, 2 big blast, 3 muzzle flash, 4 gun hit) */
    int burst_count;
    const char *sounds[MBAT_SOUNDS];
    int sound_count;
    int charge, charge_playing, omen;      /* bs05_charge loop wanted / playing; omen effect wanted */
    int omen_fx, fires0[3], fires1[3];     /* handles + 1 */
    float fires1_pos[3][3];
    int fires1_on;
} MineBattalion;

static inline void mine_battalion_reset(MineBattalion *b, MineMachines *m, int active) {
    memset(b, 0, sizeof(*b));
    b->active = active;
    b->rattle = -1.0f;
    b->shake_t = -1.0f;
    b->rng = 0x2545f491u;
    memcpy(b->pos1, mbat_pos1, sizeof(b->pos1));
    b->yaw1 = mbat_yaw1;
    if (m) m->help = active;
}

static inline void mbat_sound(MineBattalion *b, const char *cue) {
    if (b->sound_count < MBAT_SOUNDS) b->sounds[b->sound_count++] = cue;
}

static inline void mbat_burst(MineBattalion *b, const float pos[3], int kind) {
    if (b->burst_count >= 8) return;
    memcpy(b->bursts[b->burst_count], pos, 3 * sizeof(float));
    b->bursts[b->burst_count++][3] = (float)kind;
}

static inline void mbat_fire(MineBattalion *b, int kind, const float from[3], float dx, float dy, float speed,
                             float life) {
    for (int i = 0; i < MBAT_SHOTS; i++) {
        MbatShot *s = &b->shots[i];
        if (s->kind) continue;
        const float len = sqrtf(dx * dx + dy * dy);
        memset(s, 0, sizeof(*s));
        s->kind = kind;
        memcpy(s->pos, from, sizeof(s->pos));
        s->vel[0] = dx / len * speed;
        s->vel[1] = dy / len * speed;
        s->life = life;
        return;
    }
}

static inline void mbat_shake(MineBattalion *b) {
    b->shake_t = 0.0f;
    for (int k = 0; k < 3; k++) {
        b->rng = b->rng * 1103515245u + 12345u;
        b->shake_phase[k] = (float)(b->rng >> 8) * (6.2831853f / 16777216.0f);
    }
}

/* Message id has closed this frame, or the stage has no such message to wait for. */
static inline int mbat_said(const StageDialogueRun *run, int id) {
    return !run || !run->data || dialogue_index(run->data, id) < 0 || run->ended_id == id;
}

static inline void mbat_trigger(StageDialogueRun *run, int id) {
    if (!run) return;
    run->conditions |= DIALOGUE_MILITARYBASE;  /* before the frame's own conditions update */
    stage_dialogue_trigger(run, id);
}

/* The four Gm24 rocks Bs05_MainGunDemo_R breaks (and keeps broken after a restart). */
static inline void mbat_break_rocks(Crates *crates, CollisionGrid *grid, int quiet) {
    int changed = 0;
    for (int i = 0; crates && i < crates->count; i++) {
        Crate *c = &crates->c[i];
        if (!c->alive || fabsf(c->x) > 50.0f) continue;
        for (int r = 0; r < 4; r++) {
            if (fabsf(c->y - mbat_rocks[r][0]) > 4.0f || fabsf(c->z - mbat_rocks[r][1]) > 4.0f) continue;
            if (quiet) c->alive = 0, changed = 1;
            else crates_break(crates, grid, i);
        }
    }
    if (changed) crates_refresh(crates, grid);
}

/* After mine_machines_update: the two helps, the shells, the drill and rock hits. run: the stage dialogue. */
static inline void mine_battalion_update(MineBattalion *b, Player *p, MineMachines *m, Crates *crates,
                                         CollisionGrid *grid, StageDialogueRun *run, AudioMixer *mixer, float dt) {
    b->burst_count = b->sound_count = 0;
    if (!b->active) return;
    b->clock += dt;
    float pbox[4];
    player_box(p, pbox);
    if (mbat_said(run, 9)) b->said9 = 1;
    if (mbat_said(run, 10)) b->said10 = 1;
    if (mbat_said(run, 15)) b->said15 = 1;
    /* Help_0 */
    const float prev0 = b->t0;
    b->t0 += dt;
    switch (b->step0) {
    case MBAT0_IDLE:
        b->t0 = 0.0f;
        if (p->dead_time <= 0.0f && !p->hidden && mine_boxes_overlap(pbox, mbat_trigger_box)) {
            b->step0 = MBAT0_GATLING;
            mbat_trigger(run, 9);
        }
        break;
    case MBAT0_GATLING: {  /* Shot_0..3 every .06 s of the .24 s loop */
        const int due = (int)floorf(b->t0 / .06f) + 1;
        while (b->shots0 < due && b->shots0 * .06f < MBAT_GATLING_TIME) {
            mbat_fire(b, MBAT_SHOT_GATLING, mbat_note2, -0.75f, 2.0f, MBAT_SHELL_SPEED, 2.0f);
            mbat_sound(b, "bs05_shot");
            b->shots0++;
        }
        if (b->t0 >= MBAT_GATLING_TIME) b->step0 = MBAT0_MISSILE, b->t0 -= MBAT_GATLING_TIME, b->shots0 = 0;
        break;
    }
    case MBAT0_MISSILE:
        for (int i = b->shots0; i < 3 && b->t0 >= mbat_missile_t[i]; i = ++b->shots0) {
            mbat_fire(b, MBAT_SHOT_MISSILE, mbat_note9, -0.75f, 2.0f, MBAT_SHELL_SPEED, 4.0f);
            mbat_sound(b, "bs05_missile");
        }
        if (b->rattle < 0.0f && prev0 < mbat_missile_t[0] + MBAT_RATTLE_DELAY &&
            b->t0 >= mbat_missile_t[0] + MBAT_RATTLE_DELAY) {
            b->rattle = 0.0f;
            mbat_shake(b);
            mbat_sound(b, "gm23_explode");
        }
        if (b->t0 >= MBAT_MISSILE_END) b->step0 = MBAT0_WIN, b->t0 -= MBAT_MISSILE_END;
        break;
    case MBAT0_WIN:
        if (b->t0 >= MBAT_WIN_TIME) b->step0 = MBAT0_WAIT, b->win_done = 1, b->t0 = 0.0f;
        break;
    case MBAT0_WAIT:  /* MS0009's end polls 0_Bs05_Win_End, then MS0010; MS0010's end opens MS0011 */
        if (b->said9 && b->win_done && !b->ms10) {
            b->ms10 = 1;
            b->said10 = 0;
            mbat_trigger(run, 10);
        }
        if (b->ms10 && b->said10) {
            mbat_trigger(run, 11);
            b->step0 = MBAT0_TURN;
            b->t0 = 0.0f;
        }
        break;
    case MBAT0_TURN:
        if (b->t0 >= MBAT_TURN_TIME + MBAT_JUMP_DELAY) {
            b->step0 = MBAT0_JUMP;
            b->t0 -= MBAT_TURN_TIME + MBAT_JUMP_DELAY;
            mbat_sound(b, "bs05_jump");
        }
        break;
    case MBAT0_JUMP:
        if (b->t0 >= MBAT_JUMP0_TIME) b->step0 = MBAT0_GONE;
        break;
    default:
        break;
    }
    if (b->rattle >= 0.0f && b->rattle < MBAT_RATTLE_TIME + 1.0f) {
        b->rattle += dt;
        for (; b->puffs < 4 && b->rattle >= mbat_rattle_t[b->puffs]; b->puffs++)
            for (int k = 0; k < 2; k++)
                mbat_burst(b, (b->puffs & 1) ? mbat_land_smoke[k] : mbat_ceil_smoke[k], 0);
    }
    if (m && b->rattle >= 0.0f) {
        float roll[3];
        mbat_curve(mbat_rattle_roll, 6, b->rattle, roll);
        m->broken_roll = roll[0];
    }
    /* Help_1: the last drill's matinee is mine_machines' MINE_GM23 */
    const float drill_t = m ? m->t[MINE_GM23] : 0.0f;
    const float prev1 = b->t1;
    b->t1 += dt;
    switch (b->step1) {
    case MBAT1_IDLE:
        b->t1 = 0.0f;
        if (m && m->state[MINE_GM23] != MINE_WAIT) b->step1 = MBAT1_MOVE, b->piles = 1;  /* SubSeq_Bs05_Wpn_GtoP */
        break;
    case MBAT1_MOVE:
        b->t1 = 0.0f;
        if (drill_t >= MBAT_HELP_EVENT) {
            b->step1 = MBAT1_DELAY;
            mbat_trigger(run, 14);
        }
        break;
    case MBAT1_DELAY:
        if (!b->ms15 && b->t1 >= MBAT_MS15_DELAY) {  /* the same CokMessage: MS0015 replaces MS0014 */
            b->ms15 = 1;
            if (run) stage_dialogue_close(run, mixer, 14);
            mbat_trigger(run, 15);
        }
        if (b->t1 >= MBAT_HELP_DELAY) b->step1 = MBAT1_BREAK23, b->t1 -= MBAT_HELP_DELAY;
        break;
    case MBAT1_BREAK23: {
        const float t = b->t1;
        if (prev1 < .5f && t >= .5f) mbat_burst(b, mbat_note0, 0), mbat_sound(b, "bs05_land");
        if (prev1 < .63f && t >= .63f) mbat_sound(b, "bs05_transform");
        b->omen = t >= 1.38f && t < 3.0f;
        b->charge = t >= 1.38f && t < 4.5f;
        if (!b->gun_fired && t >= 3.92f) {
            b->gun_fired = 1, b->gun_t = 0.0f, b->gun_hit = 0;
            mbat_fire(b, MBAT_SHOT_GUN, mbat_note68, 0.6f, -2.0f, MBAT_GUN_SPEED, MBAT_GUN_LIFE);
            mbat_burst(b, mbat_note68, 3);
            mbat_sound(b, "bs05_cannon");
        }
        if (t >= MBAT_BREAK23_TIME) {
            b->step1 = MBAT1_BREAK24;
            b->t1 -= MBAT_BREAK23_TIME;
            b->pos1[2] = mbat_pos1[2] - 1370.0f;
            b->gun_fired = 0;
        }
        break;
    }
    case MBAT1_BREAK24: {
        const float t = b->t1;
        b->omen = b->charge = 0;
        if (prev1 < .5f && t >= .5f) mbat_sound(b, "bs05_transform");
        if (!b->gun_fired && t >= 1.504f) {
            b->gun_fired = 1, b->gun_t = 0.0f, b->gun_hit = 0;
            mbat_fire(b, MBAT_SHOT_GUN, mbat_note67, 0.7f, 2.0f, MBAT_GUN_SPEED, MBAT_GUN_LIFE);
            mbat_burst(b, mbat_note67, 3);
            mbat_sound(b, "bs05_cannon");
        }
        if (t >= 2.8713f) b->piles = 0;  /* WpnPtoG */
        if (t >= MBAT_BREAK24_TIME) {
            b->step1 = MBAT1_WAIT;
            b->t1 = 0.0f;
            b->yaw1 = mbat_yaw1 + 146.25f * MBAT_DEG;
        }
        break;
    }
    case MBAT1_WAIT:  /* MS0015's end sets Bool_22, polled after Bs05_Gm24_Break */
        b->t1 = 0.0f;
        if (b->said15) {
            mbat_trigger(run, 16);
            b->step1 = MBAT1_JUMP;
        }
        break;
    case MBAT1_JUMP:
        if (prev1 < 1.0f && b->t1 >= 1.0f) mbat_sound(b, "bs05_set_arm");
        if (prev1 < 3.57f && b->t1 >= 3.57f) mbat_sound(b, "bs05_jump");
        if (b->t1 >= MBAT_JUMP1_TIME) b->step1 = MBAT1_GONE;
        break;
    default:
        break;
    }
    /* SubSeq_Bs05MainGunShot_*: .2 s after the shot the drill is knocked back / the rocks break */
    if (b->gun_fired && !b->gun_hit) {
        b->gun_t += dt;
        if (b->gun_t >= MBAT_SHOT_DELAY) {
            b->gun_hit = 1;
            mbat_shake(b);
            for (int i = 0; i < MBAT_SHOTS; i++)
                if (b->shots[i].kind == MBAT_SHOT_GUN && !b->shots[i].hit) {
                    b->shots[i].hit = 1;
                    memcpy(b->shots[i].hit_pos, b->shots[i].pos, sizeof(b->shots[i].hit_pos));
                }
            if (b->step1 == MBAT1_BREAK23 && m) {
                mine_machines_stop_last(m);
                mbat_sound(b, "gm23_explode");
            } else if (b->step1 == MBAT1_BREAK24) {
                mbat_break_rocks(crates, grid, 0);
                b->rocks_broken = 1;
            }
        }
    }
    if (b->rocks_broken) mbat_break_rocks(crates, grid, 1);
    /* the knocked-back drill burns (SubSeq_Last_Gm23_Fire_0..2) behind MN9PlayerOnlyVolume_1 */
    if (m && m->last_stop && m->last_stop_t >= .3f && !b->fires1_on) {
        float at[3];
        mine_machines_last_location(m, at);
        const float offsets[3][3] = {{-32.0f, -240.0f, -100.0f}, {-160.0f, 0.0f, -100.0f}, {-128.0f, 180.0f, 0.0f}};
        for (int k = 0; k < 3; k++)
            for (int a = 0; a < 3; a++) b->fires1_pos[k][a] = at[a] + offsets[k][a];
        b->fires1_on = 1;
        if (crates) {
            const float wall[1][4] = {{mbat_wall[0], mbat_wall[1], mbat_wall[2], mbat_wall[3]}};
            crates_set_walls(crates, grid, wall, 1);
        }
        if (pbox[2] > mbat_wall[0] && pbox[0] < mbat_wall[2]) p->y = mbat_wall[2] + 35.0f;
    }
    for (int i = 0; i < MBAT_SHOTS; i++) {
        MbatShot *s = &b->shots[i];
        if (!s->kind) continue;
        s->t += dt;
        for (int a = 0; a < 3; a++) s->pos[a] += s->vel[a] * dt;
        int end = s->t >= s->life;
        if (s->kind != MBAT_SHOT_GUN) {  /* the shells hit the broken drill */
            const float dy = s->pos[1] - mine_broken_pos[1], dz = s->pos[2] - mine_broken_pos[2];
            if (dy * dy + dz * dz < 200.0f * 200.0f) {
                end = 1;
                mbat_burst(b, s->pos, s->kind == MBAT_SHOT_MISSILE ? 2 : 1);
                if (s->kind == MBAT_SHOT_MISSILE) mbat_sound(b, "zk21_bomb");
            }
        }
        if (end) s->kind = -s->kind;  /* mine_battalion_effects lets its effects go */
    }
    if (b->shake_t >= 0.0f && (b->shake_t += dt) >= 1.0f) b->shake_t = -1.0f;
}

/* SeqAct_CameraShake (Default__SeqAct_CameraShake.Shake0 at ShakeScale .2): pitch, yaw, roll in radians. */
static inline void mine_battalion_shake(const MineBattalion *b, float out[3]) {
    static const float amp[3] = {150.0f, 75.0f, 150.0f}, freq[3] = {40.0f, 30.0f, 60.0f};
    if (b->shake_t < 0.0f) return;
    const float left = 1.0f - b->shake_t, w = MBAT_SHAKE_SCALE * (left < .2f ? left / .2f : 1.0f);
    for (int k = 0; k < 3; k++)
        out[k] += w * amp[k] * sinf(b->shake_phase[k] + freq[k] * b->shake_t) * (6.2831853f / 65536.0f);
}

/* The Battalion on screen: position, yaw (UE3, radians), body clips (from -> to by blend) and the arms' clip mode. */
typedef struct {
    float pos[3], yaw;
    const MbatAnim *from, *to;
    float from_t, to_t, blend;
    int help;   /* 0 / 1 */
    int piles;  /* the gatling swapped for the spare pile */
} MbatPose;

static inline int mbat_pose(const MineBattalion *b, MbatPose *out) {
    if (!b->active) return 0;
    memset(out, 0, sizeof(*out));
    out->blend = 1.0f;
    static const MbatAnim stay = {0, "BS05_Stay", 1, 1};
    if (b->step0 != MBAT0_GONE) {
        memcpy(out->pos, mbat_pos0, sizeof(out->pos));
        out->yaw = mbat_yaw0;
        const float t = b->t0;
        switch (b->step0) {
        case MBAT0_GATLING: out->to = mbat_anim(mbat_gatling_a, 1, fmodf(t, MBAT_GATLING_LOOP), &out->to_t); break;
        case MBAT0_MISSILE: out->to = mbat_anim(mbat_missile_a, 7, t, &out->to_t); break;
        case MBAT0_WIN: out->to = mbat_anim(mbat_win_a, 2, t, &out->to_t); break;
        case MBAT0_TURN: {
            float yaw[3];
            mbat_curve(mbat_turn_yaw, 3, t, yaw);
            out->yaw += yaw[0] * MBAT_DEG;
            out->to = mbat_anim(mbat_turn_a, 3, fminf(t, MBAT_TURN_TIME), &out->to_t);
            if (t > MBAT_TURN_TIME) out->to_t += t - MBAT_TURN_TIME;
            break;
        }
        case MBAT0_JUMP: {
            float off[3], yaw[3];
            const float base = mbat_yaw0 + 56.25f * MBAT_DEG, c = cosf(base), s = sinf(base);
            mbat_curve(mbat_jump0_pos, 5, t, off);
            mbat_curve(mbat_jump0_yaw, 5, t, yaw);
            out->pos[0] += off[0] * c - off[1] * s;
            out->pos[1] += off[0] * s + off[1] * c;
            out->pos[2] += off[2];
            out->yaw = base + yaw[0] * MBAT_DEG;
            out->to = mbat_anim(mbat_jump0_a, 5, t, &out->to_t);
            break;
        }
        default: out->to = &stay, out->to_t = b->clock; break;  /* Bs05_Stay / Bs05_WinAfter_Stay loop */
        }
        return 1;
    }
    return 0;
}

static inline int mbat_pose1(const MineBattalion *b, MbatPose *out) {
    if (!b->active || b->step1 < MBAT1_BREAK23 || b->step1 >= MBAT1_GONE) return 0;
    static const MbatAnim stay = {0, "BS05_Stay", 1, 1};
    memset(out, 0, sizeof(*out));
    out->help = 1;
    out->blend = 1.0f;
    out->piles = b->piles;
    memcpy(out->pos, b->pos1, sizeof(out->pos));
    out->yaw = b->yaw1;
    const float t = b->t1;
    switch (b->step1) {
    case MBAT1_BREAK23:
        out->pos[2] = mbat_pos1[2] - 1370.0f * fminf(t / .5f, 1.0f);
        out->to = mbat_anim(mbat_break23_a, 4, t, &out->to_t);
        break;
    case MBAT1_BREAK24: {
        float yaw[3];
        mbat_curve(mbat_break24_yaw, 2, t, yaw);
        out->yaw += yaw[0] * MBAT_DEG;
        out->to = mbat_anim(mbat_break24_a, 6, t, &out->to_t);
        break;
    }
    case MBAT1_JUMP: {
        float off[3];
        const float c = cosf(b->yaw1), s = sinf(b->yaw1);
        mbat_curve(mbat_jump1_pos, 8, t, off);
        out->pos[0] += off[0] * c - off[1] * s;
        out->pos[1] += off[0] * s + off[1] * c;
        out->pos[2] += off[2];
        out->from = mbat_anim(mbat_jump1_b, 3, t, &out->from_t);
        if (t >= mbat_jump1_a[0].start) out->to = mbat_anim(mbat_jump1_a, 6, t, &out->to_t);
        else out->to = out->from, out->to_t = out->from_t;
        const float u = fminf(fmaxf((t - 2.6204f) / (3.1062f - 2.6204f), 0.0f), 1.0f);
        out->blend = u * u * (3.0f - 2.0f * u);
        break;
    }
    default: out->to = &stay, out->to_t = b->clock; break;  /* Bs05_EndWait_Stay */
    }
    return 1;
}

/* The Battalion nearest Beck: model matrix (UE3 yaw + 90: the mesh faces -Y at identity), section mask. */
static inline int mine_battalion_model(const MineBattalion *b, float player_y, float model[12], uint32_t *body,
                                       MbatPose *pose) {
    MbatPose a, c;
    const int has0 = mbat_pose(b, &a), has1 = mbat_pose1(b, &c);
    if (!has0 && !has1) return 0;
    *pose = has0 && (!has1 || fabsf(a.pos[1] - player_y) < fabsf(c.pos[1] - player_y)) ? a : c;
    const float yaw = pose->yaw + 1.5707963f, cy = cosf(yaw), sy = sinf(yaw);
    const float m[12] = {cy, sy, 0, -sy, cy, 0, 0, 0, 1, pose->pos[0], pose->pos[1], pose->pos[2] + MBAT_ORIGIN_Z};
    memcpy(model, m, sizeof(m));
    *body = pose->piles ? CHAR_BODY_NORMAL | CHAR_WEAPON_HIDDEN | CHAR_FORM(2) : CHAR_BODY_NORMAL;
    return 1;
}

/* The skeleton: the body clip with the arms' Bs05WpnP1_ / Bs05WpnG_ counterparts (w0..w2 and w4 piles, w3 the
   gatling): Help_0's piles hold Basic (Explode while he gloats), Help_1's follow the body. */
static inline void mine_battalion_skin(const MbatPose *pose, const Character *ch, float (*skin)[12]) {
    const char *body = pose->to->clip;
    const char *suffix = strchr(body, '_');
    suffix = suffix ? suffix + 1 : "Stay";
    if (!strcmp(suffix, "DemoExplode")) suffix = "Explode";
    AnimLayer arms[5];
    const float weights[5] = {1, 1, 1, 1, 1};
    const uint8_t masks[5] = {8, 16, 32, 64, 128};
    for (int arm = 0; arm < 5; arm++) {
        char name[40];
        const int gatling = arm == 3;
        int index = -1;
        if (gatling || pose->help || !strcmp(suffix, "Explode")) {
            snprintf(name, sizeof(name), "w%d_%s_%s", arm, gatling ? "G" : "P1", suffix);
            index = character_clip(ch, name);
        }
        if (index < 0) {
            snprintf(name, sizeof(name), "w%d_%s", arm, gatling ? "G_Stay" : "P1_Basic");
            index = character_clip(ch, name);
        }
        arms[arm] = (AnimLayer){index, pose->to_t, pose->to->loop};
    }
    const AnimLayer to = {character_clip(ch, body), pose->to_t, pose->to->loop};
    const AnimLayer from = {pose->from ? character_clip(ch, pose->from->clip) : -1, pose->from_t,
                            pose->from ? pose->from->loop : 0};
    character_pose_layers(ch, from.clip >= 0 ? &from : NULL, &to, from.clip >= 0 ? pose->blend : 1.0f, arms, weights,
                          masks, 5, skin);
}

/* Effects and sounds: the shells' flight, the bursts, the fires (ambient), the main gun's omen and charge loop. */
static inline void mine_battalion_effects(MineBattalion *b, EffectWorld *fx, EffectWorld *ambient, AudioMixer *mixer,
                                          float player_y, float player_z) {
    if (!b->active) return;
    for (int i = 0; fx && i < MBAT_SHOTS; i++) {
        MbatShot *s = &b->shots[i];
        if (!s->kind) continue;
        if (s->kind < 0) {  /* the shell's own lifetime-0 mesh particles go with it; the trail fades */
            if (s->fx > 0 && fx_alive(fx, s->fx - 1)) fx_kill(fx, s->fx - 1);
            if (s->fx2 > 0 && fx_alive(fx, s->fx2 - 1)) fx_deactivate(fx, s->fx2 - 1);
            if (s->hit_fx > 0 && fx_alive(fx, s->hit_fx - 1)) fx_kill(fx, s->hit_fx - 1);
            s->kind = 0;
            continue;
        }
        if (s->hit && !s->hit_fx) {
            const int id = effects_find(fx->lib, "bs05_hit");
            s->hit_fx = id >= 0 ? fx_spawn(fx, id, s->hit_pos) + 1 : -1;
        }
        if (!s->fx) {
            const char *name = s->kind == MBAT_SHOT_GATLING ? "enemy_bullet"
                             : s->kind == MBAT_SHOT_MISSILE ? "bs05_missile" : "bs05_bullet";
            const int id = effects_find(fx->lib, name);
            s->fx = id >= 0 ? fx_spawn_projectile(fx, id, s->pos) + 1 : -1;
            if (s->kind == MBAT_SHOT_GUN) {  /* BootEffects: Bs05MainBullteEffect */
                const int gun = effects_find(fx->lib, "bs05_gun");
                s->fx2 = gun >= 0 ? fx_spawn_projectile(fx, gun, s->pos) + 1 : -1;
            }
        }
        const float yaw = atan2f(s->vel[1], s->vel[0]);
        if (s->fx > 0) fx_move(fx, s->fx - 1, s->pos), fx_set_yaw(fx, s->fx - 1, yaw);
        if (s->fx2 > 0) fx_move(fx, s->fx2 - 1, s->pos), fx_set_yaw(fx, s->fx2 - 1, yaw);
    }
    static const char *const bursts[5] = {"landing_smoke", "shot_hit", "explode_large", "bs05_flash", "bs05_hit"};
    for (int i = 0; fx && i < b->burst_count; i++) {
        const int id = effects_find(fx->lib, bursts[(int)b->bursts[i][3]]);
        if (id >= 0) fx_spawn_impact(fx, id, b->bursts[i]);
    }
    if (fx) {  /* bs05_Shot_omen at Note_68, turned to yaw 49152 */
        const int alive = b->omen_fx > 0 && fx_alive(fx, b->omen_fx - 1);
        if (b->omen && !alive) {
            const int id = effects_find(fx->lib, "bs05_charge");
            b->omen_fx = id >= 0 ? fx_spawn(fx, id, mbat_note68) + 1 : -1;
            if (b->omen_fx > 0) fx_set_yaw(fx, b->omen_fx - 1, -1.5707963f);
        } else if (!b->omen && alive) {
            fx_deactivate(fx, b->omen_fx - 1);
            b->omen_fx = 0;
        }
    }
    /* the fires burn while Beck is around */
    for (int set = 0; ambient && set < 2; set++)
        for (int k = 0; k < 3; k++) {
            int *h = set ? &b->fires1[k] : &b->fires0[k];
            const float *pos = set ? b->fires1_pos[k] : mbat_fires0[k];
            const int want = (set ? b->fires1_on : 1) && fabsf(pos[1] - player_y) < 4000.0f &&
                             fabsf(pos[2] - player_z) < 2500.0f;
            const int alive = *h > 0 && fx_alive(ambient, *h - 1);
            if (want && !alive) {
                const int id = effects_find(ambient->lib, "eff_blaze_foreground_hight");
                *h = id >= 0 ? fx_spawn(ambient, id, pos) + 1 : -1;
            } else if (!want && alive) {
                fx_kill(ambient, *h - 1);
                *h = 0;
            }
        }
    if (!mixer || !mixer->cue_bank) return;
    for (int i = 0; i < b->sound_count; i++)
        audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, b->sounds[i]), 1.0f);
    b->sound_count = 0;
    if (b->charge != b->charge_playing) {  /* MN9_SE_bs5_charge_LP_Cue: 1.38 .. 4.5 */
        const int cue = audio_find_cue(mixer->cue_bank, "bs05_charge");
        if (b->charge) audio_play_bank_cue(mixer, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        b->charge_playing = b->charge;
    }
}

#endif
