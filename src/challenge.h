#ifndef MN9_CHALLENGE_H
#define MN9_CHALLENGE_H
/* EX Mode solo challenges (MN9GameInfo_Challenge, docs/ex-challenge-research.md): a challenge map plays as stage
   STAGE_CHALLENGE + n - 1 with its MN9MapInfo_Challenge rules (challenge.bin, asset-importer challenges.rs). The
   clock runs once Beck is controllable (PlayChallenge); the goal / kill count / combo clears it (GameCleared), the
   clock running out or Beck's death fails it (GameFailed: retry or quit). Records (cleared, best time) live in
   challenges.dat next to the save files, like the original's system data. */
#include "fs_compat.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "enemy.h"
#include "file_io.h"
#include "player.h"
#include "stage_select.h"

/* MN9MapInfo_Challenge flags (challenge.bin bits). */
#define CHALLENGE_CAN_SHOOT 1u
#define CHALLENGE_CAN_WALK 2u
#define CHALLENGE_CAN_ROTATE 4u
#define CHALLENGE_CAN_DASH 8u
#define CHALLENGE_CAN_JUMP 16u
#define CHALLENGE_CAN_JUMP_DOWN 32u
#define CHALLENGE_HEALTH_STOCK 64u
#define CHALLENGE_POWERED_UP 128u
#define CHALLENGE_FORCED_LADDER 256u
#define CHALLENGE_RANGE_EXTEND 512u
/* EClearCondition / EExtraFailCondition. */
enum { CHALLENGE_CLEAR_GOAL, CHALLENGE_CLEAR_KILL_ALL, CHALLENGE_CLEAR_KILL_20, CHALLENGE_CLEAR_COMBO,
       CHALLENGE_CLEAR_TIME, CHALLENGE_CLEAR_STAGE /* 24-36 (bIsStoryMap): the stage's clear, src/time_attack.h */ };
enum { CHALLENGE_FAIL_NONE, CHALLENGE_FAIL_TIME, CHALLENGE_FAIL_BULLETS };
enum { CHALLENGE_READY, CHALLENGE_PLAY, CHALLENGE_CLEARED, CHALLENGE_FAILED };
/* Why it failed (the result line). */
enum { CHALLENGE_LOST_TIME = 1, CHALLENGE_LOST_LIFE, CHALLENGE_LOST_BULLETS };
/* What the result screen asks for. */
enum { CHALLENGE_EV_NONE, CHALLENGE_EV_RETRY, CHALLENGE_EV_QUIT };
#define CHALLENGE_RECORDS 36
#define CHALLENGE_COMBO_GOAL 10  /* EReach10Combo */
#define CHALLENGE_KILL_GOAL 20   /* EKill20Enemies */
#define CHALLENGE_BULLETS_WAIT 2.0f  /* NoMoreBullets: SetTimer(2, 'GoToGameFailedIfNotCleared') */

typedef struct {
    float limit_time;
    int starting_health, lives, max_bullets;
    uint32_t flags;
    int clear, fail, total_enemies;
    int has_goal;
    float goal[4];   /* MN9ChallengeGoalVolume: y0, z0, y1, z1 */
    uint32_t forms;  /* usable special weapons: bit = PLAYER_WEAPON_* (0: the buster only) */
    int result_type, clear_bonus, damage_points;
} ChallengeRules;
/* EResultType: what SetResultData records. */
enum { CHALLENGE_RESULT_SCORE, CHALLENGE_RESULT_TIME, CHALLENGE_RESULT_BOTH };

typedef struct {
    uint64_t cleared;  /* bit per challenge */
    float best_time[CHALLENGE_RECORDS];
    uint64_t scored;   /* bit per challenge with a best score */
    int32_t best_score[CHALLENGE_RECORDS];
    float boss_rush_best;  /* Boss Rush (src/boss_rush.h): best time, 0 = none */
    /* Opened by any save file so far (MN9_SystemData.ChallengeSingleOpenFlag / EXModeOpenFlag): never closed again. */
    uint64_t opened;
    uint32_t boss_rush_open;
} ChallengeRecords;

/* waves.bin (asset-importer challenges.rs write_waves): Kismet's chain of GenerateEnemySets, started once Beck touched
   the trigger and its Delay ran out. Each set is a graph: its start nodes, spawners (a Sequence's ActorFactory, then
   ActorAdded), Delays, the GenerateEnd and TimeEndFlag SetBools; links carry ActivateDelay. A set ends at a death that
   leaves at most `threshold` of its enemies alive once GenerateEnd is set (SurviverNum <= B), or when its TimeEndFlag
   runs after GenerateEnd; the next set follows after `gap` (-1: none). Nodes, spawns and edges share flat pools. */
#define CHALLENGE_MAX_SETS 24
#define CHALLENGE_MAX_NODES 256
#define CHALLENGE_MAX_SPAWNS 192
#define CHALLENGE_MAX_EDGES 384
#define CHALLENGE_PENDING 64
#define CHALLENGE_LIVE 64
enum { CHALLENGE_NODE_SPAWN, CHALLENGE_NODE_DELAY, CHALLENGE_NODE_GENERATE_END, CHALLENGE_NODE_TIME_END };
typedef struct {
    int kind, spawn, spawn_count, edge, edge_count;
    float value;  /* a Delay's Duration */
} ChallengeNode;

typedef struct {
    int target;
    float delay;
} ChallengeEdge;

typedef struct {
    int threshold, next, node, node_count, start, start_count;  /* starts: edges into the set's nodes */
    float gap;
} ChallengeSet;

/* step: waiting for the trigger, its Delay, a set running, the gap before the next set, the chain done */
enum { CHALLENGE_WAVES_WAIT, CHALLENGE_WAVES_DELAY, CHALLENGE_WAVES_SET, CHALLENGE_WAVES_GAP, CHALLENGE_WAVES_DONE };
typedef struct {
    int loaded, set_count, node_count, spawn_count, edge_count;
    float trigger[4], delay;
    ChallengeSet sets[CHALLENGE_MAX_SETS];
    ChallengeNode nodes[CHALLENGE_MAX_NODES];
    EnemyPlacement spawns[CHALLENGE_MAX_SPAWNS];
    ChallengeEdge edges[CHALLENGE_MAX_EDGES];
    int step, set, generated, live_count, alive, pending_count;
    float timer;
    int live[CHALLENGE_LIVE];
    struct {
        int node;
        float t;
    } pending[CHALLENGE_PENDING];
} ChallengeWaves;

/* nets.bin (challenges.rs write_nets): MN9Gm37Manager laser nets (as src/capitol.h's): the parts of the lit group
   show an omen line for OmenTime, then the death line; SwitchTimer puts them out for SwitchStayTime, then the other
   group lights, unless either SwitchTime is 0 (the start group stays lit). */
#define CHALLENGE_NETS 8
#define CHALLENGE_NET_PARTS 24
#define CHALLENGE_NET_DAMAGE 4  /* the Capitol port's NET_DAMAGE */
#define CHALLENGE_NET_STAY 0.5f  /* SwitchStayTime[0]; the managers that override it never switch */
typedef struct {
    int group;
    float line[4];  /* part y z, child y z */
} ChallengeNetPart;

typedef struct {
    int start, count, group;
    float switch_time[2], omen[2], t;
    ChallengeNetPart parts[CHALLENGE_NET_PARTS];
} ChallengeNet;

typedef struct {
    int count;
    ChallengeNet nets[CHALLENGE_NETS];
} ChallengeNets;

typedef struct {
    ChallengeRules rules;
    ChallengeWaves waves;
    ChallengeNets nets;
    int number;      /* 1-based */
    int state, lost, kills, choice, new_record;
    int stopped;     /* a story map's clock after its EffectClear (ClearedChallenge) */
    float time, state_time, bullets_wait;
    int bullets_left;  /* the player's, for the HUD */
    /* Score results: DamageCount (SetResultAddDamage per hit taken), the game score when the clock started, the
       ResultScore-added total at the clear. */
    int damage, last_health, score;
    unsigned score_base;
    uint8_t alive[ENEMY_MAX];
} Challenge;

static inline int challenge_rules_parse(ChallengeRules *r, const uint8_t *data, size_t size) {
    memset(r, 0, sizeof(*r));
    if (!data || size != 76 || memcmp(data, "MNCH", 4)) return -1;
    uint32_t version;
    memcpy(&version, data + 4, 4);
    if (version != 1) return -1;
    int32_t ints[3], conditions[3];
    uint32_t goal;
    memcpy(&r->limit_time, data + 8, 4);
    memcpy(ints, data + 12, 12);
    memcpy(&r->flags, data + 24, 4);
    memcpy(conditions, data + 28, 12);
    memcpy(&goal, data + 40, 4);
    memcpy(r->goal, data + 44, 16);
    memcpy(&r->forms, data + 60, 4);
    int32_t result[3];
    memcpy(result, data + 64, 12);
    r->starting_health = ints[0];
    r->lives = ints[1];
    r->max_bullets = ints[2];
    r->clear = conditions[0];
    r->fail = conditions[1];
    r->total_enemies = conditions[2];
    r->has_goal = goal != 0;
    r->result_type = result[0];
    r->clear_bonus = result[1];
    r->damage_points = result[2];
    if (!(r->limit_time > 0 && r->limit_time < 3600) || r->starting_health < 1 || r->clear < 0 ||
        r->clear > CHALLENGE_CLEAR_TIME || r->fail < 0 || r->fail > CHALLENGE_FAIL_BULLETS ||
        (r->clear == CHALLENGE_CLEAR_GOAL && !(r->has_goal && r->goal[0] < r->goal[2] && r->goal[1] < r->goal[3])) ||
        (r->forms & ~0x1feu))
        return -1;
    return 0;
}

static inline int challenge_rules_load(ChallengeRules *r, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int result = challenge_rules_parse(r, data, size);
    free(data);
    return result;
}

static inline void challenge_waves_reset(ChallengeWaves *w);
static inline void challenge_nets_reset(ChallengeNets *n);

/* (Re)starts the loaded challenge; its rules, waves and nets stay. */
static inline void challenge_begin(Challenge *c, int number) {
    c->number = number;
    c->state = CHALLENGE_READY;
    c->lost = c->kills = c->choice = c->new_record = c->stopped = 0;
    c->damage = c->last_health = c->score = 0;
    c->score_base = 0;
    c->time = c->state_time = c->bullets_wait = 0;
    memset(c->alive, 0, sizeof(c->alive));
    challenge_waves_reset(&c->waves);
    challenge_nets_reset(&c->nets);
}

/* "MNCW", 3, trigger y0 z0 y1 z1, delay, set count; per set threshold, next, gap, starts (count + node indices),
   node count; per node kind, value, spawns (count, 36-byte records: type[8], location, facing, flags, two params as
   enemies.bin v2, then an i32 Health override per spawn), edges (count, target node + delay). */
static inline int challenge_waves_parse(ChallengeWaves *w, const uint8_t *data, size_t size) {
    memset(w, 0, sizeof(*w));
    uint32_t version, sets;
    if (!data || size < 32 || memcmp(data, "MNCW", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(w->trigger, data + 8, 16);
    memcpy(&w->delay, data + 24, 4);
    memcpy(&sets, data + 28, 4);
    if (version != 3 || !sets || sets > CHALLENGE_MAX_SETS || !(w->trigger[0] <= w->trigger[2]) ||
        !(w->trigger[1] <= w->trigger[3]) || !(w->delay >= 0 && w->delay < 60))
        return -1;
    size_t at = 32;
#define WAVES_READ(dst, n)                    \
    do {                                      \
        if (at + (n) > size) goto bad;        \
        memcpy((dst), data + at, (n));        \
        at += (n);                            \
    } while (0)
    for (uint32_t k = 0; k < sets; k++) {
        ChallengeSet *set = &w->sets[k];
        uint32_t starts, nodes;
        WAVES_READ(&set->threshold, 4);
        WAVES_READ(&set->next, 4);
        WAVES_READ(&set->gap, 4);
        WAVES_READ(&starts, 4);
        if (set->next < -1 || set->next >= (int)sets || !(set->gap >= 0 && set->gap < 60) ||
            starts > (uint32_t)(CHALLENGE_MAX_EDGES - w->edge_count))
            goto bad;
        set->start = w->edge_count;
        set->start_count = (int)starts;
        set->node = w->node_count;
        for (uint32_t i = 0; i < starts; i++) {
            ChallengeEdge *e = &w->edges[w->edge_count++];
            WAVES_READ(&e->target, 4);
            e->delay = 0;
        }
        WAVES_READ(&nodes, 4);
        if (!nodes || nodes > (uint32_t)(CHALLENGE_MAX_NODES - w->node_count)) goto bad;
        set->node_count = (int)nodes;
        for (int i = set->start; i < set->start + set->start_count; i++)
            if (w->edges[i].target < 0 || w->edges[i].target >= set->node_count) goto bad;
        for (uint32_t n = 0; n < nodes; n++) {
            ChallengeNode *node = &w->nodes[w->node_count++];
            uint32_t kind, count;
            WAVES_READ(&kind, 4);
            WAVES_READ(&node->value, 4);
            WAVES_READ(&count, 4);
            if (kind > CHALLENGE_NODE_TIME_END || !(node->value >= 0 && node->value < 60) ||
                count > (uint32_t)(CHALLENGE_MAX_SPAWNS - w->spawn_count))
                goto bad;
            node->kind = (int)kind;
            node->spawn = w->spawn_count;
            node->spawn_count = (int)count;
            for (uint32_t i = 0; i < count; i++) {
                EnemyPlacement *sp = &w->spawns[w->spawn_count++];
                memset(sp, 0, sizeof(*sp));
                WAVES_READ(sp->type, 8);
                WAVES_READ(sp->pos, 12);
                WAVES_READ(&sp->facing, 4);
                WAVES_READ(&sp->flags, 4);
                WAVES_READ(sp->param, 8);
            }
            for (int i = node->spawn; i < node->spawn + node->spawn_count; i++) WAVES_READ(&w->spawns[i].health, 4);
            WAVES_READ(&count, 4);
            if (count > (uint32_t)(CHALLENGE_MAX_EDGES - w->edge_count)) goto bad;
            node->edge = w->edge_count;
            node->edge_count = (int)count;
            for (uint32_t i = 0; i < count; i++) {
                ChallengeEdge *e = &w->edges[w->edge_count++];
                WAVES_READ(&e->target, 4);
                WAVES_READ(&e->delay, 4);
                if (e->target < 0 || e->target >= (int)nodes || !(e->delay >= 0 && e->delay < 60)) goto bad;
            }
        }
    }
#undef WAVES_READ
    if (at != size) goto bad;
    w->set_count = (int)sets;
    w->loaded = 1;
    return 0;
bad:
    memset(w, 0, sizeof(*w));
    return -1;
}

static inline int challenge_waves_load(ChallengeWaves *w, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int result = challenge_waves_parse(w, data, size);
    free(data);
    return result;
}

static inline void challenge_waves_reset(ChallengeWaves *w) {
    w->step = CHALLENGE_WAVES_WAIT;
    w->set = w->generated = w->live_count = w->alive = w->pending_count = 0;
    w->timer = 0;
}

/* The enemy types the waves spawn (bit per ENEMY_*: models to load). */
static inline uint64_t challenge_waves_types(const ChallengeWaves *w) {
    uint64_t types = 0;
    char name[9] = {0};
    for (int i = 0; w->loaded && i < w->spawn_count; i++) {
        memcpy(name, w->spawns[i].type, 8);
        const int type = enemy_type_named(name);
        if (type >= 0) types |= 1ull << type;
        if (type == ENEMY_ZK06 && (w->spawns[i].flags >> 8 & ZK06_DRUM)) types |= 1ull << ENEMY_DRUM;
    }
    return types;
}

/* A node of the running set fires after `t` seconds (absolute node index). */
static inline void challenge_waves_schedule(ChallengeWaves *w, int node, float t) {
    if (w->pending_count < CHALLENGE_PENDING) {
        w->pending[w->pending_count].node = node;
        w->pending[w->pending_count++].t = t;
    }
}

static inline void challenge_waves_begin_set(ChallengeWaves *w, int set) {
    const ChallengeSet *s = &w->sets[set];
    w->step = CHALLENGE_WAVES_SET;
    w->set = set;
    w->generated = w->live_count = w->alive = w->pending_count = 0;
    for (int i = s->start; i < s->start + s->start_count; i++) challenge_waves_schedule(w, s->node + w->edges[i].target, 0);
}

static inline void challenge_waves_end_set(ChallengeWaves *w) {
    const ChallengeSet *s = &w->sets[w->set];
    w->pending_count = 0;
    if (s->next < 0) {
        w->step = CHALLENGE_WAVES_DONE;
        return;
    }
    w->step = CHALLENGE_WAVES_GAP;
    w->timer = s->gap;
    w->set = s->next;
}

/* Runs a node: spawns its enemies (MN9SeqAct_ActorFactoryForceBattle), sets GenerateEnd, or (TimeEndFlag) ends a set
   already generated; then its links. Returns 1 when the set ended. */
static inline int challenge_waves_fire(ChallengeWaves *w, Enemies *e, int index) {
    const ChallengeNode *node = &w->nodes[index];
    const int base = w->sets[w->set].node;
    char name[9] = {0};
    if (node->kind == CHALLENGE_NODE_TIME_END) {
        if (!w->generated) return 0;
        challenge_waves_end_set(w);
        return 1;
    }
    if (node->kind == CHALLENGE_NODE_GENERATE_END) w->generated = 1;
    for (int i = node->spawn; i < node->spawn + node->spawn_count; i++) {
        const EnemyPlacement *sp = &w->spawns[i];
        memcpy(name, sp->type, 8);
        const int type = enemy_type_named(name);
        if (type < 0 || !e->models[type]) continue;
        const int id = enemies_spawn_variant(e, type, sp->pos[1], sp->pos[2], sp->facing, (int)(sp->flags >> 8),
                                             sp->param[0], sp->param[1]);
        if (id < 0) continue;
        e->e[id].dont_move = (sp->flags & 1u) != 0;
        enemy_override_health(e, id, sp->health);
        int listed = 0;  /* a slot freed by an earlier death of this set */
        for (int k = 0; k < w->live_count; k++) listed |= w->live[k] == id;
        if (!listed && w->live_count < CHALLENGE_LIVE) w->live[w->live_count++] = id;
        w->alive++;
    }
    const float wait = node->kind == CHALLENGE_NODE_DELAY ? node->value : 0.0f;
    for (int i = node->edge; i < node->edge + node->edge_count; i++)
        challenge_waves_schedule(w, base + w->edges[i].target, wait + w->edges[i].delay);
    return 0;
}

/* "MNCN", 1, count; per net start group, SwitchTime[2], OmenTime[2], part count, parts (group, y z, child y z). */
static inline int challenge_nets_parse(ChallengeNets *n, const uint8_t *data, size_t size) {
    memset(n, 0, sizeof(*n));
    uint32_t version, count;
    if (!data || size < 12 || memcmp(data, "MNCN", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 || count > CHALLENGE_NETS) return -1;
    size_t at = 12;
    for (uint32_t k = 0; k < count; k++) {
        ChallengeNet *net = &n->nets[k];
        uint32_t parts;
        if (at + 24 > size) return -1;
        memcpy(&net->start, data + at, 4);
        memcpy(net->switch_time, data + at + 4, 8);
        memcpy(net->omen, data + at + 12, 8);
        memcpy(&parts, data + at + 20, 4);
        at += 24;
        if (parts > CHALLENGE_NET_PARTS || at + parts * 20 > size || (net->start != 0 && net->start != 1)) return -1;
        for (uint32_t i = 0; i < parts; i++, at += 20) {
            memcpy(&net->parts[i].group, data + at, 4);
            memcpy(net->parts[i].line, data + at + 4, 16);
        }
        net->count = (int)parts;
        net->group = net->start;
    }
    if (at != size) return -1;
    n->count = (int)count;
    return 0;
}

static inline int challenge_nets_load(ChallengeNets *n, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int result = challenge_nets_parse(n, data, size);
    free(data);
    return result;
}

static inline void challenge_nets_reset(ChallengeNets *n) {
    for (int k = 0; k < n->count; k++) n->nets[k].group = n->nets[k].start, n->nets[k].t = 0;
}

static inline int challenge_net_switches(const ChallengeNet *net) {
    return net->switch_time[0] > 0 && net->switch_time[1] > 0;
}

/* Between SwitchTimer (ClearEffect) and SwitchStayTimer (ChangeGroup) no line is lit. */
static inline int challenge_net_dark(const ChallengeNet *net) {
    return challenge_net_switches(net) && net->t >= net->switch_time[net->group];
}

static inline int challenge_segment_hits(const float l[4], const float box[4]) {
    float t0 = 0, t1 = 1;
    const float a[2] = {l[0], l[1]}, d[2] = {l[2] - l[0], l[3] - l[1]};
    for (int axis = 0; axis < 2; axis++) {
        const float lo = box[axis], hi = box[axis + 2];
        if (fabsf(d[axis]) < 1e-6f) {
            if (a[axis] < lo || a[axis] > hi) return 0;
            continue;
        }
        float u0 = (lo - a[axis]) / d[axis], u1 = (hi - a[axis]) / d[axis];
        if (u0 > u1) {
            const float t = u0;
            u0 = u1;
            u1 = t;
        }
        t0 = fmaxf(t0, u0);
        t1 = fminf(t1, u1);
        if (t0 > t1) return 0;
    }
    return 1;
}

static inline void challenge_nets_update(ChallengeNets *n, Player *p, float dt) {
    const float box[4] = {p->y - 34, p->z, p->y + 34, p->z + (p->crouch ? 60.0f : 128.0f)};
    for (int k = 0; k < n->count; k++) {
        ChallengeNet *net = &n->nets[k];
        net->t += dt;
        if (challenge_net_switches(net) && net->t >= net->switch_time[net->group] + CHALLENGE_NET_STAY) {
            net->t -= net->switch_time[net->group] + CHALLENGE_NET_STAY;
            net->group ^= 1;
        }
        if (challenge_net_dark(net) || net->t < net->omen[net->group] || p->dead_time > 0 || p->hidden || p->demo) continue;
        for (int i = 0; i < net->count; i++)
            if (net->parts[i].group == net->group && challenge_segment_hits(net->parts[i].line, box)) {
                player_hurt(p, CHALLENGE_NET_DAMAGE, (net->parts[i].line[0] + net->parts[i].line[2]) * 0.5f);
                return;
            }
    }
}

/* The net segments on the plane: kind -1 passive wire, 0 omen line, 1 active line (capitol.h's NET_LINE_*). */
static inline int challenge_net_lines(const ChallengeNets *n, float out[][2][3], int *kind, int max, float plane_x) {
    int count = 0;
    for (int k = 0; k < n->count; k++) {
        const ChallengeNet *net = &n->nets[k];
        const int active = net->t >= net->omen[net->group], dark = challenge_net_dark(net);
        for (int i = 0; i < net->count && count < max; i++) {
            const float *l = net->parts[i].line;
            out[count][0][0] = out[count][1][0] = plane_x;
            out[count][0][1] = l[0], out[count][0][2] = l[1], out[count][1][1] = l[2], out[count][1][2] = l[3];
            kind[count++] = net->parts[i].group != net->group || dark ? -1 : active ? 1 : 0;
        }
    }
    return count;
}

/* Kismet's chain: the trigger, its Delay, then the sets with their spawn graphs. */
static inline void challenge_waves_update(ChallengeWaves *w, Enemies *e, const Player *p, float dt) {
    if (!w->loaded) return;
    switch (w->step) {
    case CHALLENGE_WAVES_WAIT:
        if (p->y >= w->trigger[0] && p->y <= w->trigger[2] && p->z + 64.0f >= w->trigger[1] && p->z <= w->trigger[3]) {
            w->step = CHALLENGE_WAVES_DELAY;
            w->timer = w->delay;
        }
        return;
    case CHALLENGE_WAVES_DELAY:
    case CHALLENGE_WAVES_GAP:
        if ((w->timer -= dt) > 0) return;
        challenge_waves_begin_set(w, w->step == CHALLENGE_WAVES_DELAY ? 0 : w->set);
        break;
    case CHALLENGE_WAVES_SET: break;
    default: return;
    }
    for (int i = 0; i < w->pending_count; i++) w->pending[i].t -= dt;
    /* Fire the due nodes (their zero-delay links run the same frame). */
    for (int guard = 0; guard < CHALLENGE_MAX_NODES && w->step == CHALLENGE_WAVES_SET; guard++) {
        int due = -1;
        for (int i = 0; i < w->pending_count && due < 0; i++)
            if (w->pending[i].t <= 0) due = i;
        if (due < 0) break;
        const int node = w->pending[due].node;
        w->pending[due] = w->pending[--w->pending_count];
        if (challenge_waves_fire(w, e, node)) return;
    }
    if (w->step != CHALLENGE_WAVES_SET) return;
    /* SeqEvent_Death -> SeqCond_CompareInt (SurviverNum <= B) -> CompareBool GenerateEnd */
    int alive = 0;
    for (int i = 0; i < w->live_count; i++) alive += e->e[w->live[i]].alive;
    const int died = alive < w->alive;
    w->alive = alive;
    if (died && w->generated && alive <= w->sets[w->set].threshold) challenge_waves_end_set(w);
}

/* The first allowed form (StartTransformation: SPW_No9, the buster, when it is allowed), or the buster (0). */
static inline int challenge_start_weapon(const ChallengeRules *r) {
    if (r->forms & 1u) return PLAYER_WEAPON_BUSTER;
    for (int w = 1; w < PLAYER_WEAPON_COUNT; w++)
        if (r->forms >> w & 1u) return w;
    return PLAYER_WEAPON_BUSTER;
}

/* The MapInfo switches on the player each frame (after the game set its weapons): bCanWalk / bForcedLadder /
   bAttackRangeExtend, a single form instead of the buster, bAlwaysPoweredUp once the challenge runs (ResorptionTimer[0]
   held at its full time). */
static inline void challenge_apply_rules(const Challenge *c, Player *p) {
    const ChallengeRules *r = &c->rules;
    const int start = challenge_start_weapon(r);
    p->walk_lock = !(r->flags & CHALLENGE_CAN_WALK);
    p->forced_ladder = (r->flags & CHALLENGE_FORCED_LADDER) != 0;
    p->range_extend = (r->flags & CHALLENGE_RANGE_EXTEND) != 0;
    p->buster_locked = start != PLAYER_WEAPON_BUSTER;
    if (p->weapon != start && p->buster_locked && !p->change) player_select_weapon(p, start);
    if (p->forced_ladder && p->dead_time <= 0.0f && !p->hidden) player_force_ladder(p);
    if ((r->flags & CHALLENGE_POWERED_UP) && c->state != CHALLENGE_READY) p->xel_time[ACXEL_POWER] = ACXEL_DURATION;
}

/* SpawnDefaultPawnFor: StartingHealth, the special weapons the challenge allows (spawned as the first: SpwArchetyped
   [StartTransformation()]), SetMaxBullets. */
static inline void challenge_setup_player(const Challenge *c, Player *p) {
    p->health = c->rules.starting_health < PLAYER_MAX_HEALTH ? c->rules.starting_health : PLAYER_MAX_HEALTH;
    p->no_boost = !(c->rules.flags & CHALLENGE_HEALTH_STOCK);
    player_set_weapons(p, c->rules.forms);
    p->bullets_limited = c->rules.max_bullets > 0;
    p->bullets = c->rules.max_bullets;
    challenge_apply_rules(c, p);
}

/* MN9PlayerController's bCan* switches (bCanWalk without bCanRotate stops turning too; the rule turns without walking
   otherwise); nothing once the challenge has ended. One form: no tray. */
static inline PlayerInput challenge_filter_input(const Challenge *c, PlayerInput in) {
    const uint32_t f = c->rules.flags;
    if (c->state == CHALLENGE_CLEARED || c->state == CHALLENGE_FAILED) return (PlayerInput){0};
    if (!(f & CHALLENGE_CAN_SHOOT)) in.shoot_pressed = in.shoot_held = 0;
    if (!(f & CHALLENGE_CAN_DASH)) in.dash_pressed = in.dash_held = 0;
    if (!(f & CHALLENGE_CAN_JUMP)) in.jump_pressed = in.jump_held = 0;
    if (!(f & CHALLENGE_CAN_WALK) && !(f & CHALLENGE_CAN_ROTATE)) in.move = 0;
    if (!(c->rules.forms & (c->rules.forms - 1))) in.form_select = in.form_apply = 0;
    return in;
}

static inline void challenge_finish(Challenge *c, int state, int lost) {
    c->state = state;
    c->lost = lost;
    c->state_time = 0;
    c->choice = 0;
}

/* One frame. running: Beck controllable and the game not paused (the clock and the conditions);
   combo: the absorb combo (ChallengeCombo). */
static inline void challenge_update(Challenge *c, const Player *p, const Enemies *e, int combo, int running, float dt) {
    c->state_time += dt;
    c->bullets_left = p->bullets_limited ? (p->bullets > 0 ? p->bullets : 0) : 0;
    if (c->state == CHALLENGE_READY) {
        if (!running) return;
        c->state = CHALLENGE_PLAY;
        c->score_base = e->score;
        c->last_health = p->health;
        for (int i = 0; i < e->count && i < ENEMY_MAX; i++) c->alive[i] = (uint8_t)e->e[i].alive;
    }
    if (c->state != CHALLENGE_PLAY) return;
    for (int i = 0; i < e->count && i < ENEMY_MAX; i++) {
        if (c->alive[i] && !e->e[i].alive && e->e[i].type != ENEMY_DRUM) c->kills++;
        c->alive[i] = (uint8_t)e->e[i].alive;
    }
    if (p->health < c->last_health) c->damage++;
    c->last_health = p->health;
    if (p->dead_time > 0.0f) {
        challenge_finish(c, CHALLENGE_FAILED, CHALLENGE_LOST_LIFE);
        return;
    }
    const ChallengeRules *r = &c->rules;
    /* a story map's clock runs through its scenes too (PlayChallenge.Tick once SetStarted) */
    if ((running || r->clear == CHALLENGE_CLEAR_STAGE) && !c->stopped) c->time = fminf(c->time + dt, 99999.0f);
    const int cleared = r->clear == CHALLENGE_CLEAR_STAGE ? 0 :
        r->clear == CHALLENGE_CLEAR_GOAL ? p->y >= r->goal[0] && p->y <= r->goal[2] && p->z + 64.0f >= r->goal[1] &&
                                               p->z <= r->goal[3] :
        r->clear == CHALLENGE_CLEAR_KILL_ALL ? c->kills >= (r->total_enemies > 0 ? r->total_enemies : 1) :
        r->clear == CHALLENGE_CLEAR_KILL_20 ? c->kills >= CHALLENGE_KILL_GOAL :
        r->clear == CHALLENGE_CLEAR_COMBO ? combo >= CHALLENGE_COMBO_GOAL :
        c->time >= r->limit_time;
    if (cleared) {
        if (c->time > r->limit_time) c->time = r->limit_time;
        /* GameCleared: ResultScore = DamageCount * DamageCountPoints + ClearBonusPoints onto the score. */
        const long long score = (long long)(e->score - c->score_base) + (long long)c->damage * r->damage_points +
                                r->clear_bonus;
        c->score = score < 0 ? 0 : score > INT32_MAX ? INT32_MAX : (int)score;
        challenge_finish(c, CHALLENGE_CLEARED, 0);
    } else if (r->fail == CHALLENGE_FAIL_TIME && c->time >= r->limit_time) {
        c->time = r->limit_time;
        challenge_finish(c, CHALLENGE_FAILED, CHALLENGE_LOST_TIME);
    } else if (r->fail == CHALLENGE_FAIL_BULLETS && p->bullets_limited && p->bullets <= 0) {
        /* AddAmmo: the last shell gone with no bullets left -> NoMoreBullets, failed 2 s later unless cleared */
        int flying = 0;
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++) flying |= p->shots[i].active;
        if ((!flying || c->bullets_wait > 0) && (c->bullets_wait += dt) >= CHALLENGE_BULLETS_WAIT)
            challenge_finish(c, CHALLENGE_FAILED, CHALLENGE_LOST_BULLETS);
    }
}

/* Keeps a fallen Beck gone (no respawn at the checkpoint) behind the result. */
static inline void challenge_hold_player(const Challenge *c, Player *p) {
    if (c->state == CHALLENGE_FAILED && p->dead_time > 0.0f && p->dead_time < 2.0f) p->dead_time = 2.0f;
}

static inline float challenge_time_left(const Challenge *c) {
    const float left = c->rules.limit_time - c->time;
    return left > 0 ? left : 0;
}

/* m:ss.cc */
static inline void challenge_format_time(char *out, size_t size, float seconds) {
    if (seconds < 0) seconds = 0;
    const int centis = (int)(seconds * 100.0f + .5f);
    snprintf(out, size, "%d:%02d.%02d", centis / 6000, centis / 100 % 60, centis % 100);
}

/* The result screen: confirm continues once it can be read; a failure chooses Retry / Quit (move flips). */
static inline int challenge_result_update(Challenge *c, int move, int confirm, int cancel) {
    if (c->state == CHALLENGE_CLEARED) return (confirm && c->state_time > 1.5f) || c->state_time > 6.0f ?
                                              CHALLENGE_EV_QUIT : CHALLENGE_EV_NONE;
    if (c->state != CHALLENGE_FAILED || c->state_time < 1.0f) return CHALLENGE_EV_NONE;
    if (move) c->choice = !c->choice;
    if (cancel) return CHALLENGE_EV_QUIT;
    if (confirm) return c->choice ? CHALLENGE_EV_QUIT : CHALLENGE_EV_RETRY;
    return CHALLENGE_EV_NONE;
}

/* challenges.dat: "MNCR", 4, u64 cleared mask, CHALLENGE_RECORDS best times (0: none), u64 scored mask,
   CHALLENGE_RECORDS best scores (i32), the Boss Rush best time, u64 opened mask, u32 Boss Rush opened. Version 1 ends
   after the times, 2 after the scores, 3 after the Boss Rush time. */
#define CHALLENGE_RECORDS_V1_SIZE (16 + CHALLENGE_RECORDS * 4)
#define CHALLENGE_RECORDS_V2_SIZE (CHALLENGE_RECORDS_V1_SIZE + 8 + CHALLENGE_RECORDS * 4)
#define CHALLENGE_RECORDS_V3_SIZE (CHALLENGE_RECORDS_V2_SIZE + 4)
#define CHALLENGE_RECORDS_V4_SIZE (CHALLENGE_RECORDS_V3_SIZE + 12)
static inline void challenge_records_load(ChallengeRecords *r, const char *dir) {
    memset(r, 0, sizeof(*r));
    char path[1024];
    if (snprintf(path, sizeof(path), "%schallenges.dat", dir) >= (int)sizeof(path)) return;
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    uint32_t version = 0;
    if (data && size >= 8 && !memcmp(data, "MNCR", 4)) memcpy(&version, data + 4, 4);
    if ((version == 1 && size == CHALLENGE_RECORDS_V1_SIZE) || (version == 2 && size == CHALLENGE_RECORDS_V2_SIZE) ||
        (version == 3 && size == CHALLENGE_RECORDS_V3_SIZE) || (version == 4 && size == CHALLENGE_RECORDS_V4_SIZE)) {
        memcpy(&r->cleared, data + 8, 8);
        r->cleared &= (1ull << CHALLENGE_RECORDS) - 1;
        memcpy(r->best_time, data + 16, sizeof(r->best_time));
        for (int k = 0; k < CHALLENGE_RECORDS; k++)
            if (!(r->best_time[k] >= 0 && r->best_time[k] < 100000)) r->best_time[k] = 0;
        if (version == 4) {
            memcpy(&r->opened, data + CHALLENGE_RECORDS_V3_SIZE, 8);
            memcpy(&r->boss_rush_open, data + CHALLENGE_RECORDS_V3_SIZE + 8, 4);
            r->opened &= (1ull << CHALLENGE_RECORDS) - 1;
            r->boss_rush_open = !!r->boss_rush_open;
        }
        if (version >= 3) {
            memcpy(&r->boss_rush_best, data + CHALLENGE_RECORDS_V2_SIZE, 4);
            if (!(r->boss_rush_best >= 0 && r->boss_rush_best < 100000)) r->boss_rush_best = 0;
        }
        if (version >= 2) {
            memcpy(&r->scored, data + CHALLENGE_RECORDS_V1_SIZE, 8);
            r->scored &= r->cleared;
            memcpy(r->best_score, data + CHALLENGE_RECORDS_V1_SIZE + 8, sizeof(r->best_score));
            for (int k = 0; k < CHALLENGE_RECORDS; k++)
                if (!(r->scored >> k & 1u) || r->best_score[k] < 0) r->best_score[k] = 0;
        }
    }
    free(data);
}

static inline int challenge_records_save(const ChallengeRecords *r, const char *dir) {
    char path[1024], tmp[1024];
    if (snprintf(path, sizeof(path), "%schallenges.dat", dir) >= (int)sizeof(path) ||
        snprintf(tmp, sizeof(tmp), "%schallenges.dat.tmp", dir) >= (int)sizeof(tmp))
        return -1;
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    const uint32_t version = 4;
    int ok = fwrite("MNCR", 1, 4, f) == 4 && fwrite(&version, 4, 1, f) == 1 && fwrite(&r->cleared, 8, 1, f) == 1 &&
             fwrite(r->best_time, sizeof(r->best_time), 1, f) == 1 && fwrite(&r->scored, 8, 1, f) == 1 &&
             fwrite(r->best_score, sizeof(r->best_score), 1, f) == 1 && fwrite(&r->boss_rush_best, 4, 1, f) == 1 &&
             fwrite(&r->opened, 8, 1, f) == 1 && fwrite(&r->boss_rush_open, 4, 1, f) == 1;
    if (fclose(f)) ok = 0;
    if (!ok) {
        mn9_fs_remove(tmp);
        return -1;
    }
#ifdef __vita__
    mn9_fs_remove(path);  /* the Vita's rename does not replace */
#endif
    if (mn9_fs_rename(tmp, path)) {
        mn9_fs_remove(tmp);
        return -1;
    }
    return 0;
}

/* SetResultData (ResultType ETime): a clear and its best time; 1 for a new record. */
static inline int challenge_records_clear(ChallengeRecords *r, int number, float time) {
    if (number < 1 || number > CHALLENGE_RECORDS) return 0;
    const int k = number - 1;
    r->cleared |= 1ull << k;
    if (r->best_time[k] > 0 && r->best_time[k] <= time) return 0;
    r->best_time[k] = time > 0.01f ? time : 0.01f;
    return 1;
}

/* SetResultData (ResultType EScore): a clear and its best score; 1 for a new record. */
static inline int challenge_records_score(ChallengeRecords *r, int number, int score) {
    if (number < 1 || number > CHALLENGE_RECORDS) return 0;
    const int k = number - 1;
    r->cleared |= 1ull << k;
    if ((r->scored >> k & 1u) && r->best_score[k] >= score) return 0;
    r->scored |= 1ull << k;
    r->best_score[k] = score > 0 ? score : 0;
    return 1;
}

/* The cleared challenge's result by its ResultType (score, time or both); 1 for a new record. */
static inline int challenge_records_result(ChallengeRecords *r, const Challenge *c) {
    int record = 0;
    if (c->rules.result_type != CHALLENGE_RESULT_TIME) record |= challenge_records_score(r, c->number, c->score);
    if (c->rules.result_type != CHALLENGE_RESULT_SCORE) record |= challenge_records_clear(r, c->number, c->time);
    return record;
}

#endif
