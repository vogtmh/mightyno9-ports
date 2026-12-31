#ifndef MN9_TUTORIAL_BATTLE2_H
#define MN9_TUTORIAL_BATTLE2_H
/* The Tutorial's second forced battle (Map10_Tutorial_Persistent00 Main_Sequence, MN9HostPlayerTrigger_7 Host Player
   Touch):
   - Touch: DynamicBlockingVolume_1 / _0 teleported to Note_65 / Note_27, HelpInfo_ForcedBattle01; SeqAct_Delay_6
     (Default__SeqAct_Delay 1 s) -> GenerateEnemySet_1 (+ SeqAct_ForcedBattleTimeClear_1 Start; its Finish is
     GenerateEnemySet_4 Out: under 30 s -> PlayForcedBattleTimeClear, QUICK CLEAR!).
   - Each GenerateEnemySet spawns its members (MN9SeqAct_ActorFactoryForceBattle: StateForceBattle appear; plain
     SeqAct_ActorFactory: none), keeps their count in N_SurviverNum and finishes on an ActorDeath once the count is
     <= 0 and N_GenerateEnd is set:
     GenerateEnemySet_1: Zk08_Normal at Note_73, +2 s Zk08_Normal_R at Note_70, +2 s Zk08_Normal at Note_73;
     GenerateEnemySet_Zk06_0: a Zk06_Container_EnemyNone + Zk06_FrontMap_Default_Container_Zk08 pair at Note_72,
       +2 s another at Note_62 (each pair counts 2: the Zk06 and what its container releases);
     GenerateEnemySet_Zk06_1: a Zk06_FrontMap_Default_Container_Zk01 pair at Note_78;
     GenerateEnemySet_4: Zk07_Normal at Note_77, 76, 69, 75 and 74 (Kismet: at once; here 2 s apart, user tuning).
   - A container's SeqEvent_Death: SeqAct_ActorFactory at its Location + Zk08 CollisionHeight; Zk08_Normal / Zk01_Left
     if Beck's Y <= the container's, else Zk08_Normal_R / Zk01_Right.
   - GenerateEnemySet_4 Out: MN9CameraLimits_16 bLimitLeft/Right 0, the walls (and MN9PlayerOnlyVolume_3) destroyed,
     SubSeq_SetRestartId_1, ForceBattle_Flag_1. */
#include <math.h>
#include <string.h>

#include "crate.h"
#include "enemy.h"
#include "player.h"

/* MN9HostPlayerTrigger_7: Location (0, 40479.87, 1170.40), CylinderComponent radius 118.125, half-height 837.5. */
#define BATTLE2_TRIGGER_Y 40479.87f
#define BATTLE2_TRIGGER_Z 1170.40f
#define BATTLE2_TRIGGER_RADIUS 118.125f
#define BATTLE2_TRIGGER_HALF 837.5f
#define BATTLE2_DELAY_START 1.0f  /* SeqAct_Delay_6 */
#define BATTLE2_DELAY_NEXT 2.0f   /* SeqAct_Delay_17 / _9 (GenerateEnemySet_1), SeqAct_Delay_1 (Zk06_0) */
#define BATTLE2_ZK08_HEIGHT 70.0f /* Zk08_Normal CylinderComponent.CollisionHeight (also used for the Zk01) */
#define BATTLE2_TIME_CLEAR 30.0f  /* SeqAct_ForcedBattleTimeClear_1 SecondsToClear */
/* tutorial_camera_zones[8] = MN9CameraLimits_16 (Location (512, 40996, 640)). */
#define BATTLE2_CAMERA_ZONE 8
/* DynamicBlockingVolume_1 at Note_65 (y 39835) and _0 at Note_27 (y 42088): brush extent (1000, 250, 2500), z 640. */
static const float battle2_walls[2][4] = {{39585.0f, -1860.0f, 40085.0f, 3140.0f}, {41838.0f, -1860.0f, 42338.0f, 3140.0f}};

enum { B2_FORCE, B2_PAIR };  /* MN9SeqAct_ActorFactoryForceBattle member, or a Zk06 + container pair */
typedef struct {
    int kind, type;   /* B2_FORCE: enemy type; B2_PAIR: what the container releases (ENEMY_ZK08 / ENEMY_ZK01) */
    float y, z;       /* spawn point (Note Location) */
    int facing;
    float delay;      /* after the previous member's ActorAdded */
} Battle2Member;

#define BATTLE2_SETS 4
static const Battle2Member battle2_members[] = {
    /* GenerateEnemySet_1 */
    {B2_FORCE, ENEMY_ZK08, 41494.0f, 448.0f, -1, 0.0f},  /* Note_73, Zk08_Normal */
    {B2_FORCE, ENEMY_ZK08, 40408.0f, 448.0f, 1, 2.0f},   /* Note_70, Zk08_Normal_R (MoveDirection 1) */
    {B2_FORCE, ENEMY_ZK08, 41494.0f, 448.0f, -1, 2.0f},  /* Note_73 */
    /* GenerateEnemySet_Zk06_0 */
    {B2_PAIR, ENEMY_ZK08, 41366.08f, 768.0f, -1, 0.0f},  /* Note_72 */
    {B2_PAIR, ENEMY_ZK08, 40536.93f, 720.0f, -1, 2.0f},  /* Note_62 */
    /* GenerateEnemySet_Zk06_1 */
    {B2_PAIR, ENEMY_ZK01, 40982.0f, 768.0f, -1, 0.0f},   /* Note_78 */
    /* GenerateEnemySet_4: Zk07_Normal; user tuning: one after the other, 2 s apart (Kismet chains them at once). */
    {B2_FORCE, ENEMY_ZK07, 41414.0f, 752.0f, -1, 0.0f},  /* Note_77 */
    {B2_FORCE, ENEMY_ZK07, 41206.0f, 864.0f, -1, 2.0f},  /* Note_76 */
    {B2_FORCE, ENEMY_ZK07, 40982.0f, 976.0f, -1, 2.0f},  /* Note_69 */
    {B2_FORCE, ENEMY_ZK07, 40726.0f, 864.0f, -1, 2.0f},  /* Note_75 */
    {B2_FORCE, ENEMY_ZK07, 40488.0f, 752.0f, -1, 2.0f},  /* Note_74 */
};
/* First member and member count of each GenerateEnemySet. */
static const int battle2_sets[BATTLE2_SETS][2] = {{0, 3}, {3, 2}, {5, 1}, {6, 5}};

enum { BATTLE2_IDLE, BATTLE2_FIGHT, BATTLE2_DONE };
/* This frame's moments: the trigger was touched (HelpInfo_ForcedBattle01), GenerateEnemySet_4 Out. */
enum { BATTLE2_EV_START = 1, BATTLE2_EV_END = 2 };

#define BATTLE2_TRACK 12
typedef struct {
    int state;
    float t;              /* since the touch */
    int set;              /* current GenerateEnemySet, -1 before SeqAct_Delay_6 */
    int next;             /* next member of the set to spawn */
    float next_t;         /* its delay left */
    int generated;        /* N_GenerateEnd */
    int survivors;        /* N_SurviverNum */
    int tracked[BATTLE2_TRACK], tracked_count;  /* enemies whose death counts */
    int boxes[3], box_type[3], box_count;       /* containers still to release their enemy */
    int events;           /* BATTLE2_EV_* */
    int quick_clear;      /* PlayForcedBattleTimeClear still to show (tutorial_battle2_take_reward) */
} TutorialBattle2;

static inline void tutorial_battle2_init(TutorialBattle2 *b) {
    memset(b, 0, sizeof(*b));
    b->set = -1;
}

static inline int battle2_touching(const Player *p) {
    const float cz = p->z + 64.0f;
    return fabsf(p->y - BATTLE2_TRIGGER_Y) < BATTLE2_TRIGGER_RADIUS + 34.0f &&
           fabsf(cz - BATTLE2_TRIGGER_Z) < BATTLE2_TRIGGER_HALF + 64.0f;
}

static inline void battle2_track(TutorialBattle2 *b, int enemy) {
    if (enemy >= 0 && b->tracked_count < BATTLE2_TRACK) b->tracked[b->tracked_count++] = enemy;
}

static inline void battle2_spawn(TutorialBattle2 *b, Enemies *s, const Player *p, const Battle2Member *m) {
    if (m->kind == B2_FORCE) {
        const int i = enemies_spawn(s, m->type, m->y, m->z, m->facing, 0);
        if (i >= 0) {
            b->survivors++;
            battle2_track(b, i);
        }
        return;
    }
    const int i = enemies_spawn_plain(s, ENEMY_ZK06, m->y, m->z, -1, p);
    if (i < 0) return;
    b->survivors += 2;  /* SeqAct_AddInt (B 2) */
    battle2_track(b, i);
    if (b->box_count < 3 && s->e[i].carry >= 0) {
        b->boxes[b->box_count] = s->e[i].carry;
        b->box_type[b->box_count++] = m->type;
    } else {
        b->survivors--;
    }
}

static inline void battle2_start_set(TutorialBattle2 *b, int set) {
    b->set = set;
    b->next = 0;
    b->next_t = battle2_members[battle2_sets[set][0]].delay;
    b->generated = 0;
    b->survivors = 0;
}

static inline void battle2_reset(TutorialBattle2 *b, Crates *crates, CollisionGrid *grid) {
    tutorial_battle2_init(b);
    crates_set_walls(crates, grid, NULL, 0);
}

/* Once per simulated frame before player_update; p is the player as of the previous frame. */
static inline void tutorial_battle2_update(TutorialBattle2 *b, const Player *p, Enemies *s, Crates *crates,
                                           CollisionGrid *grid, int allowed, float dt) {
    b->events = 0;
    if (b->state == BATTLE2_IDLE && allowed && p->dead_time <= 0.0f && battle2_touching(p)) {
        b->state = BATTLE2_FIGHT;
        b->t = 0.0f;
        b->events |= BATTLE2_EV_START;
        crates_set_walls(crates, grid, battle2_walls, 2);
    }
    if (b->state != BATTLE2_FIGHT) return;
    const float prev = b->t;
    b->t += dt;
    if (b->set < 0) {
        if (prev < BATTLE2_DELAY_START && b->t >= BATTLE2_DELAY_START) battle2_start_set(b, 0);
        else return;
    }
    const int first = battle2_sets[b->set][0], count = battle2_sets[b->set][1];
    if (b->next < count) b->next_t -= dt;
    while (b->next < count && b->next_t <= 0.0f) {
        battle2_spawn(b, s, p, &battle2_members[first + b->next]);
        if (++b->next < count) b->next_t += battle2_members[first + b->next].delay;
        else b->generated = 1;
    }
}

/* After enemies_update: deaths, released containers, and a restart (the battle is set up again). */
static inline void tutorial_battle2_events(TutorialBattle2 *b, const Player *p, Enemies *s, Crates *crates,
                                           CollisionGrid *grid) {
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_RESPAWN && b->state == BATTLE2_FIGHT) {
            battle2_reset(b, crates, grid);
            return;
        }
    if (b->state != BATTLE2_FIGHT || b->set < 0) return;
    const int n = s->event_count;  /* spawns below may not add events we read */
    for (int i = 0; i < n; i++) {
        const EnemyEvent ev = s->events[i];
        if (ev.type == EEV_BOX_BREAK) {
            for (int k = 0; k < b->box_count; k++) {
                if (b->boxes[k] != ev.enemy) continue;
                const int type = b->box_type[k];
                const int facing = p->y <= ev.pos[1] ? -1 : 1;  /* Zk08_Normal / Zk01_Left, else the _R / _Right */
                /* EEV_BOX_BREAK pos is the mesh middle: Location (its origin) is 90 lower. */
                const float z = ev.pos[2] - 90.0f + BATTLE2_ZK08_HEIGHT;
                const int e = enemies_spawn_plain(s, type, ev.pos[1], z, facing, p);
                if (e >= 0) battle2_track(b, e);
                else b->survivors--;
                b->boxes[k] = b->boxes[--b->box_count];
                b->box_type[k] = b->box_type[b->box_count];
                break;
            }
        } else if (ev.type == EEV_ABSORB || ev.type == EEV_EXPLODE) {
            int counted = 0;
            for (int k = 0; k < b->tracked_count; k++)
                if (b->tracked[k] == ev.enemy) {
                    b->tracked[k] = b->tracked[--b->tracked_count];
                    counted = 1;
                    break;
                }
            if (!counted) continue;
            b->survivors--;
            if (b->survivors > 0 || !b->generated) continue;
            if (b->set + 1 < BATTLE2_SETS) {
                battle2_start_set(b, b->set + 1);
            } else {
                b->state = BATTLE2_DONE;
                b->events |= BATTLE2_EV_END;
                b->quick_clear = b->t - BATTLE2_DELAY_START < BATTLE2_TIME_CLEAR;
                crates_set_walls(crates, grid, NULL, 0);
                return;
            }
        }
    }
}

/* Camera zones whose left/right limits Kismet has switched off. */
static inline uint64_t tutorial_battle2_unlimited(const TutorialBattle2 *b) {
    return b->state == BATTLE2_DONE ? 1ull << BATTLE2_CAMERA_ZONE : 0;
}

static inline int tutorial_battle2_take_reward(TutorialBattle2 *b) {
    const int reward = b->quick_clear;
    b->quick_clear = 0;
    return reward;
}

#endif
