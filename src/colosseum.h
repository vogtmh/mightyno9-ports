#ifndef MN9_COLOSSEUM_H
#define MN9_COLOSSEUM_H
/* The Battle Colosseum (Map15_COLO): its MN9Gm45Pawn blocks, level movers under their actor names. A block placed
   with bEnableMove starts at once (StateIdling -> StateMoveStart): LightOn for LightSwitchTime, then StateMove eases
   it from BasePoint by MoveValue over MoveTime ((1 - cos(pi t)) / 2, MoveDirection flipping at each end);
   Gm45_MoveType_Loop rests IntervalTime (StateMoveDelay) and goes back, the one-shot type stops (StateMoveEnd).
   The others wait for a Gm45_MoveStart remote event: Gimmicks' MN9HostPlayerTriggers start chains of them
   (GM45MoveBeginInterval apart), and the end of the start battle starts the two blocks out of the arena.
   Beck follows the block or elevator he stands on or hangs from (UE3 Base).
   Forced battles (the challenges' wave runner, src/challenge.h): StartForceBattle once the stage intro is over
   (Delays, then four sets; SeqAct_ForcedBattleTimeClear), ElevatorBattle when Beck steps onto the MN9Gm47Pawn
   elevator: it lowers (StateMoveStart: MoveSignTime, then StateMove1st / 2nd at MoveVelocity, a MoveStopTime rest
   after each, StateMoveFinal at FallVelocity; each accelerates over its AccelerateTime) with Amb_Descent_Floor_LP
   playing, and the Triggers in the shaft start the other sets. Killing EnemiesToKill of them before the exit trigger
   is SeqAct_ForcedBattleKillCount's reward.
   stages/colo/blocks.bin: MN9K v1 (blocks) or v2 (+ the Kismet; see asset-importer colo.rs). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "challenge.h"
#include "enemy.h"
#include "file_io.h"
#include "highway.h"
#include "level.h"
#include "particles.h"

#define COLO_BLOCKS 96
#define COLO_CLUSTERS 64
#define COLO_EVENTS 24
#define COLO_EVENT_STARTS 16
#define COLO_BATTLES 8
#define COLO_WINDS 5

enum { COLO_BLOCK_START, COLO_BLOCK_MOVE, COLO_BLOCK_DELAY, COLO_BLOCK_END };
enum { COLO_EVENT_TOUCH, COLO_EVENT_START_BATTLE };
enum { COLO_BATTLE_START, COLO_BATTLE_ELEVATOR };
enum { COLO_LIFT_IDLE, COLO_LIFT_SIGN, COLO_LIFT_MOVE1, COLO_LIFT_STOP1, COLO_LIFT_MOVE2, COLO_LIFT_STOP2,
       COLO_LIFT_FINAL, COLO_LIFT_END };
/* colosseum_take_rewards bits */
#define COLO_REWARD_TIME_CLEAR 1u
#define COLO_REWARD_KILL_COUNT 2u

typedef struct {
    int mover;
    int enabled, loop;
    float move[3];
    float move_time, interval, light_time, direction, direction0;
    int state;
    float t;
    float rate;  /* 0 at BasePoint .. 1 at BasePoint + MoveValue */
    float box[4];  /* its unmoved collision: y0, z0, y1, z1 */
} ColoBlock;

/* Gm45_MoveStart chains: block indices (into blocks[]) and their delays after the event. */
typedef struct {
    int kind, count, fired;
    float box[4], t;
    int block[COLO_EVENT_STARTS];
    float time[COLO_EVENT_STARTS];
    unsigned started;
} ColoEvent;

typedef struct {
    int kind, ran;
    float clear, elapsed;  /* SecondsToClear; time since its first set began */
    ChallengeWaves waves;
} ColoBattle;

typedef struct {
    int loaded, mover, state, kills_needed;
    int chip_fx;  /* FX handle + 1; snapshotted with the lift */
    float base_z, velocity, accel, fall, fall_accel, distance[3], sign, stop[2];
    float start_box[4], end_box[4];
    float t, speed, z, from_z;  /* z: its Location.Z now; from_z: BaseHeight */
} ColoLift;

typedef struct {
    int count;
    ColoBlock blocks[COLO_BLOCKS];
    /* MN9Gm46Pawn: the virus cluster enemy (enemy.c ENEMY_GM46) and its block mover, paired by Location. */
    int clusters, clusters_bound;
    int cluster_enemy[COLO_CLUSTERS], cluster_mover[COLO_CLUSTERS];
    int event_count, battle_count;
    ColoEvent events[COLO_EVENTS];
    ColoBattle battles[COLO_BATTLES];
    ColoLift lift;
    int live_checked;      /* the start battle looked for Beck at the opening PlayerStart */
    int kill_count, kill_active, kills;
    unsigned rewards, sounds;  /* sounds: 1 start the descent loop, 2 stop it */
    uint8_t tracked[ENEMY_MAX];  /* an elevator battle's enemy, alive last frame */
} Colosseum;

typedef struct {
    LevelWind winds[COLO_WINDS];
    float origin[3], inner, outer, gain_min, gain_max;
    int cue, playing;
    float last_gain;
} ColoUpdraft;

/* MN9U v1: the five persistent-map brushes followed by AmbientSoundSimple_19. */
static inline int colosseum_updraft_parse(ColoUpdraft *u, Level *level, const uint8_t *data, size_t size) {
    const size_t header = 12, wind_bytes = COLO_WINDS * sizeof(LevelWind);
    if (!data || size != header + wind_bytes + 7 * 4 || memcmp(data, "MN9U", 4)) return 0;
    uint32_t version, count;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 || count != COLO_WINDS) return 0;
    /* Check the encoded IEEE-754 fields before float operations under -ffast-math. */
    for (size_t at = header; at < size; at += 4) {
        uint32_t bits;
        memcpy(&bits, data + at, 4);
        if ((bits & 0x7f800000u) == 0x7f800000u) return 0;
    }
    ColoUpdraft parsed = {.cue = -1};
    memcpy(parsed.winds, data + header, wind_bytes);
    for (unsigned i = 0; i < count; i++) {
        const LevelWind *w = &parsed.winds[i];
        for (int k = 0; k < 3; k++) if (w->min[k] >= w->max[k]) return 0;
    }
    float sound[7];
    memcpy(sound, data + header + wind_bytes, sizeof(sound));
    if (sound[3] < 0 || sound[4] < sound[3] || sound[5] < 0 || sound[6] < sound[5]) return 0;
    memcpy(parsed.origin, sound, 3 * sizeof(float));
    parsed.inner = sound[3], parsed.outer = sound[4];
    parsed.gain_min = sound[5], parsed.gain_max = sound[6];
    *u = parsed;
    level->winds = u->winds;
    level->wind_count = count;
    return 1;
}

static inline int colosseum_updraft_load(ColoUpdraft *u, Level *level, const char *path, const AudioBank *bank) {
    size_t size = 0;
    uint8_t *data = path ? file_read_all(path, &size) : NULL;
    const int loaded = colosseum_updraft_parse(u, level, data, size);
    free(data);
    if (loaded && bank) u->cue = audio_find_cue(bank, "colo_updraft");
    return loaded;
}

static inline void colosseum_updraft_audio(ColoUpdraft *u, AudioMixer *m, const float listener[3]) {
    if (u->cue < 0) return;
    const int id = AUDIO_BANK_CUE + u->cue;
    float distance = u->outer;
    if (listener) {
        const float dx = listener[0] - u->origin[0], dy = listener[1] - u->origin[1], dz = listener[2] - u->origin[2];
        distance = sqrtf(dx * dx + dy * dy + dz * dz);
    }
    if (distance >= u->outer) {
        if (u->playing) audio_stop_cue(m, id);
        u->playing = 0;
        return;
    }
    /* The retail ambient node varies loop volume. Use its midpoint for a steady bed. */
    const float attenuation = distance <= u->inner ? 1 : (u->outer - distance) / (u->outer - u->inner);
    const float gain = (.5f * u->gain_min + .5f * u->gain_max) * attenuation;
    if (!u->playing) audio_play_bank_cue(m, u->cue, gain);
    else if (fabsf(gain - u->last_gain) >= .001f) audio_cue_volume(m, id, gain);
    else return;
    u->last_gain = gain;
    u->playing = 1;
}

/* With the mixer locked, reconcile with the loop actually restored from the checkpoint. */
static inline void colosseum_updraft_sync(ColoUpdraft *u, const AudioMixer *m) {
    u->playing = 0;
    if (u->cue < 0) return;
    for (int i = 0; i < AUDIO_VOICES; i++) {
        const AudioVoice *v = &m->voices[i];
        if (v->cue == AUDIO_BANK_CUE + u->cue && (v->pcm || v->stream)) {
            u->playing = 1;
            u->last_gain = v->multiplier;
            return;
        }
    }
}

static inline int colosseum_parse_kismet(Colosseum *c, const Level *level, const uint8_t *data, size_t size,
                                         size_t at, const int *index_of, uint32_t file_blocks) {
#define COLO_READ(dst, n)                 \
    do {                                  \
        if (at + (n) > size) return 0;    \
        memcpy((dst), data + at, (n));    \
        at += (n);                        \
    } while (0)
    uint32_t count;
    COLO_READ(&count, 4);
    if (count > COLO_EVENTS) return 0;
    for (uint32_t k = 0; k < count; k++) {
        ColoEvent *e = &c->events[c->event_count];
        uint32_t kind, starts;
        COLO_READ(&kind, 4);
        COLO_READ(e->box, 16);
        COLO_READ(&starts, 4);
        if (kind > COLO_EVENT_START_BATTLE || starts > COLO_EVENT_STARTS) return 0;
        e->kind = (int)kind;
        e->count = 0;
        for (uint32_t s = 0; s < starts; s++) {
            uint32_t block;
            float time;
            COLO_READ(&block, 4);
            COLO_READ(&time, 4);
            if (block >= file_blocks || !(time >= 0 && time < 60)) return 0;
            if (index_of[block] < 0) continue;
            e->block[e->count] = index_of[block];
            e->time[e->count++] = time;
        }
        c->event_count++;
    }
    COLO_READ(&count, 4);
    if (count > COLO_BATTLES) return 0;
    for (uint32_t k = 0; k < count; k++) {
        ColoBattle *b = &c->battles[k];
        uint32_t kind, blob;
        COLO_READ(&kind, 4);
        COLO_READ(&b->clear, 4);
        COLO_READ(&blob, 4);
        if (kind > COLO_BATTLE_ELEVATOR || at + blob > size || challenge_waves_parse(&b->waves, data + at, blob) != 0)
            return 0;
        at += blob;
        b->kind = (int)kind;
        c->battle_count++;
    }
    COLO_READ(&count, 4);
    if (count > 1) return 0;
    if (count) {
        ColoLift *l = &c->lift;
        char name[33] = {0};
        float v[13];
        uint32_t kills;
        COLO_READ(name, 32);
        COLO_READ(v, sizeof(v));
        COLO_READ(l->start_box, 16);
        COLO_READ(l->end_box, 16);
        COLO_READ(&kills, 4);
        l->mover = level_mover_find(level, name);
        l->base_z = v[2];
        l->velocity = v[3], l->accel = fmaxf(v[4], 1e-3f), l->fall = v[5], l->fall_accel = fmaxf(v[6], 1e-3f);
        memcpy(l->distance, v + 7, sizeof(l->distance));
        l->sign = v[10], l->stop[0] = v[11], l->stop[1] = v[12];
        l->kills_needed = (int)kills;
        l->loaded = l->mover >= 0;
    }
#undef COLO_READ
    return at == size;
}

/* Returns the number of blocks bound to level movers (0 without the file). */
static inline int colosseum_load(Colosseum *c, const Level *level, const uint8_t *data, size_t size) {
    memset(c, 0, sizeof(*c));
    if (!data || size < 12 || memcmp(data, "MN9K", 4)) return 0;
    uint32_t version, n;
    memcpy(&version, data + 4, 4);
    memcpy(&n, data + 8, 4);
    if ((version != 1 && version != 2) || n > COLO_BLOCKS || size < 12 + (size_t)n * 76) return 0;
    int index_of[COLO_BLOCKS];
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *r = data + 12 + (size_t)i * 76;
        char name[33] = {0};
        memcpy(name, r, 32);
        uint32_t flags;
        float v[10];
        memcpy(&flags, r + 32, 4);
        memcpy(v, r + 36, sizeof(v));
        const int mover = level_mover_find(level, name);
        index_of[i] = -1;
        if (mover < 0) continue;
        index_of[i] = c->count;
        ColoBlock *b = &c->blocks[c->count++];
        b->mover = mover;
        b->enabled = flags & 1;
        b->loop = (flags >> 1) & 1;
        memcpy(b->move, v + 3, sizeof(b->move));
        b->move_time = v[6] > 0.0f ? v[6] : 1.0f;
        b->interval = v[7] >= 0.0f ? v[7] : 1.0f;
        b->light_time = v[8] >= 0.0f ? v[8] : 0.5f;
        b->direction = b->direction0 = v[9] < 0.0f ? -1.0f : 1.0f;
        b->box[0] = b->box[1] = 1e30f, b->box[2] = b->box[3] = -1e30f;
        for (uint32_t s = 0; s < level->movers[mover].segment_count; s++) {
            const float *q = level->movers[mover].segments[s];
            for (int k = 0; k < 4; k++) {
                b->box[k & 1] = fminf(b->box[k & 1], q[k]);
                b->box[2 + (k & 1)] = fmaxf(b->box[2 + (k & 1)], q[k]);
            }
        }
    }
    if (version == 2 && !colosseum_parse_kismet(c, level, data, size, 12 + (size_t)n * 76, index_of, n)) {
        const int blocks = c->count;
        c->event_count = c->battle_count = 0;
        memset(c->battles, 0, sizeof(c->battles));
        memset(&c->lift, 0, sizeof(c->lift));
        return blocks;
    }
    return c->count;
}

static inline int colosseum_load_file(Colosseum *c, const Level *level, const char *path) {
    size_t size = 0;
    uint8_t *data = path ? file_read_all(path, &size) : NULL;
    const int count = colosseum_load(c, level, data, size);
    free(data);
    return count;
}

static inline void colosseum_lift_place(Colosseum *c, Level *level) {
    if (!c->lift.loaded) return;
    level->mover_state[c->lift.mover].offset[2] = c->lift.z - c->lift.base_z;
}

/* Retail's MovingEffect starts after the sign and stays active through both rests. */
static inline void colosseum_lift_fx(ColoLift *l, const Level *level, EffectWorld *fx) {
    if (!l->loaded || l->state < COLO_LIFT_MOVE1 || l->state >= COLO_LIFT_END) {
        if (l->chip_fx) fx_deactivate(fx, l->chip_fx - 1);
        l->chip_fx = 0;
        return;
    }
    const float *base = level->movers[l->mover].location;
    const float origin[3] = {base[0], base[1], l->z};
    if (fx_active(fx, l->chip_fx - 1)) {
        fx_move(fx, l->chip_fx - 1, origin);
    } else {
        const int system = fx->lib ? effects_find(fx->lib, "gm47_chip") : -1;
        l->chip_fx = system >= 0 ? fx_spawn(fx, system, origin) + 1 : 0;
    }
}

static inline void colosseum_lift_reset(Colosseum *c, Level *level) {
    ColoLift *l = &c->lift;
    if (!l->loaded) return;
    if (l->state > COLO_LIFT_IDLE && l->state < COLO_LIFT_END) c->sounds |= 2;
    l->state = COLO_LIFT_IDLE;
    l->t = l->speed = 0;
    l->z = l->from_z = l->base_z;
    colosseum_lift_place(c, level);
}

static inline void colosseum_battles_reset(Colosseum *c, int all) {
    for (int k = 0; k < c->battle_count; k++) {
        ColoBattle *b = &c->battles[k];
        if (!all && b->waves.step == CHALLENGE_WAVES_DONE) continue;
        challenge_waves_reset(&b->waves);
        b->ran = 0;
        b->elapsed = 0;
    }
    memset(c->tracked, 0, sizeof(c->tracked));
}

static inline void colosseum_reset(Colosseum *c, Level *level) {
    for (int i = 0; i < c->count; i++) {
        ColoBlock *b = &c->blocks[i];
        b->direction = b->direction0;
        b->state = b->enabled ? COLO_BLOCK_START : COLO_BLOCK_END;
        b->t = 0.0f;
        b->rate = b->direction > 0.0f ? 0.0f : 1.0f;
        memset(level->mover_state[b->mover].offset, 0, sizeof(level->mover_state[b->mover].offset));
    }
    for (int k = 0; k < c->event_count; k++) c->events[k].fired = 0, c->events[k].t = 0, c->events[k].started = 0;
    colosseum_battles_reset(c, 1);
    colosseum_lift_reset(c, level);
    c->live_checked = 0;
    c->kill_count = c->kill_active = c->kills = 0;
    c->rewards = 0;
    if (c->count || c->lift.loaded) level_movers_update(level);
}

/* ModifyState StateMoveStart (bForceEvents): LightOn, then the move. */
static inline void colosseum_block_start(Colosseum *c, int block) {
    if (block < 0 || block >= c->count) return;
    c->blocks[block].state = COLO_BLOCK_START;
    c->blocks[block].t = 0.0f;
}

static inline int colosseum_touching(const Player *p, const float box[4]) {
    return p->dead_time <= 0 && !p->hidden && p->y + 34 > box[0] && p->y - 34 < box[2] && p->z + 128 > box[1] &&
           p->z < box[3];
}

/* MN9Gm47Pawn.MoveUpdate: accelerate to `top` over `accel` seconds, go down; arrived after `distance`. */
static inline int colosseum_lift_move(ColoLift *l, float top, float accel, float distance, float dt) {
    l->speed = fminf(l->speed + top / accel * dt, top);
    l->z -= l->speed * dt;
    if (l->from_z - l->z < distance) return 0;
    l->z = l->from_z - distance;
    l->from_z = l->z;
    l->speed = 0;
    l->t = 0;
    return 1;
}

static inline void colosseum_lift_update(ColoLift *l, float dt) {
    l->t += dt;
    switch (l->state) {
    case COLO_LIFT_SIGN:
        if (l->t >= l->sign) l->state = COLO_LIFT_MOVE1, l->t = 0;
        break;
    case COLO_LIFT_MOVE1:
        if (colosseum_lift_move(l, l->velocity, l->accel, l->distance[0], dt))
            l->state = l->stop[0] > 0 ? COLO_LIFT_STOP1 : COLO_LIFT_MOVE2;
        break;
    case COLO_LIFT_STOP1:
        if (l->t >= l->stop[0]) l->state = COLO_LIFT_MOVE2, l->t = 0;
        break;
    case COLO_LIFT_MOVE2:
        if (colosseum_lift_move(l, l->velocity, l->accel, l->distance[1], dt))
            l->state = l->stop[1] > 0 ? COLO_LIFT_STOP2 : COLO_LIFT_FINAL;
        break;
    case COLO_LIFT_STOP2:
        if (l->t >= l->stop[1]) l->state = COLO_LIFT_FINAL, l->t = 0;
        break;
    case COLO_LIFT_FINAL:
        if (colosseum_lift_move(l, l->fall, l->fall_accel, l->distance[2], dt)) l->state = COLO_LIFT_END;
        break;
    default:
        break;
    }
}

/* Resolve the ledge against last frame's geometry, before moving the blocks. */
static inline void colosseum_update(Colosseum *c, Level *level, Player *player, float dt) {
    int moved = 0, ledge = -1;
    float slid[COLO_BLOCKS] = {0};
    if (player && player->dead_time <= 0 && !player->hidden &&
        (player->hang == HANG_HOLD || player->hang == HANG_CLIMB || player->hang == HANG_ROLL)) {
        const int mover = highway_support_at(level, player->ledge_y + player->facing * 6.0f, player->ledge_z, 8.0f);
        if (mover >= 0) {
            if (c->lift.loaded && c->lift.mover == mover) ledge = mover;
            for (int i = 0; i < c->count && ledge < 0; i++)
                if (c->blocks[i].mover == mover) ledge = mover;
        }
    }
    const int support = ledge >= 0 ? ledge : player ? highway_support_mover(player, level) : -1;
    float previous[3] = {0};
    if (support >= 0) memcpy(previous, level->mover_state[support].offset, sizeof(previous));
    for (int k = 0; k < c->event_count; k++) {
        ColoEvent *e = &c->events[k];
        if (!e->fired && e->kind == COLO_EVENT_TOUCH && player && colosseum_touching(player, e->box)) e->fired = 1;
        if (!e->fired) continue;
        e->t += dt;
        for (int s = 0; s < e->count; s++)
            if (!(e->started & (1u << s)) && e->t + 1e-4f >= e->time[s]) {
                e->started |= 1u << s;
                colosseum_block_start(c, e->block[s]);
            }
    }
    for (int i = 0; i < c->count; i++) {
        ColoBlock *b = &c->blocks[i];
        b->t += dt;
        switch (b->state) {
        case COLO_BLOCK_START:  /* LightOn: the block lights up before it moves */
            if (b->t >= b->light_time) b->state = COLO_BLOCK_MOVE, b->t = 0.0f;
            break;
        case COLO_BLOCK_MOVE: {
            const float position = fminf(b->t / b->move_time, 1.0f);
            const float eased = 0.5f * (1.0f - cosf(position * 3.14159265f));
            b->rate = fminf(fmaxf(b->direction > 0.0f ? eased : 1.0f - eased, 0.0f), 1.0f);
            slid[i] = b->move[1] * b->rate - level->mover_state[b->mover].offset[1];
            for (int k = 0; k < 3; k++) level->mover_state[b->mover].offset[k] = b->move[k] * b->rate;
            moved = 1;
            if (position >= 1.0f) {
                b->direction = -b->direction;
                b->t = 0.0f;
                b->state = b->loop ? COLO_BLOCK_DELAY : COLO_BLOCK_END;
            }
            break;
        }
        case COLO_BLOCK_DELAY:  /* IntervalTime, then StateMoveStart again */
            if (b->t >= b->interval) b->state = COLO_BLOCK_START, b->t = 0.0f;
            break;
        default:
            break;
        }
    }
    ColoLift *l = &c->lift;
    if (l->loaded && l->state > COLO_LIFT_IDLE && l->state < COLO_LIFT_END) {
        colosseum_lift_update(l, dt);
        colosseum_lift_place(c, level);
        moved = 1;
    }
    if (moved) level_movers_update(level);
    if (player) player->hang_moving = ledge >= 0;
    if (ledge >= 0) {
        const float *offset = level->mover_state[ledge].offset;
        const float dy = offset[1] - previous[1], dz = offset[2] - previous[2];
        player->y += dy;
        player->z += dz;
        player->ledge_y += dy;
        player->ledge_z += dz;
        player->hang_from[0] += dy;
        player->hang_from[1] += dz;
    } else if (support >= 0) highway_carry(player, level, support, previous);
    /* The blocks slide through the arena: one that reaches Beck pushes him along, or stays where it was while a wall
       holds him (UE3 refuses the Move; the state goes on, so the block opens again on time). */
    for (int i = 0; player && i < c->count; i++) {
        const ColoBlock *b = &c->blocks[i];
        if (slid[i] == 0.0f || b->mover == ledge || level->mover_state[b->mover].destroyed) continue;
        float *offset = level->mover_state[b->mover].offset;
        if (player_push_side(player, level, b->box[slid[i] > 0.0f ? 2 : 0] + offset[1], b->box[1] + offset[2],
                             b->box[3] + offset[2], slid[i]) >= 0) continue;
        offset[1] -= slid[i];
        level_movers_update(level);
    }
}

/* The enemy types the battles spawn (bit per ENEMY_*). */
static inline uint64_t colosseum_types(const Colosseum *c) {
    uint64_t types = 0;
    for (int k = 0; k < c->battle_count; k++) types |= challenge_waves_types(&c->battles[k].waves);
    return types;
}

/* After enemies_update. live: Beck is in control (the stage intro is over). */
static inline void colosseum_battles(Colosseum *c, Enemies *e, const Player *p, int live, float dt) {
    if (!live) return;
    ColoLift *l = &c->lift;
    for (int k = 0; k < c->battle_count; k++) {
        ColoBattle *b = &c->battles[k];
        ChallengeWaves *w = &b->waves;
        /* StartForceBattle runs when the stage begins at its opening PlayerStart (Common's Finish). */
        if (b->kind == COLO_BATTLE_START && w->step == CHALLENGE_WAVES_WAIT && c->live_checked) continue;
        if (b->kind == COLO_BATTLE_START && !c->live_checked && w->step == CHALLENGE_WAVES_WAIT &&
            !(p->y >= w->trigger[0] && p->y <= w->trigger[2] && p->z + 64.0f >= w->trigger[1] && p->z <= w->trigger[3]))
            continue;
        const int before = w->step;
        challenge_waves_update(w, e, p, dt);
        if (w->step == CHALLENGE_WAVES_SET || w->step == CHALLENGE_WAVES_GAP) b->ran = 1, b->elapsed += dt;
        if (before != CHALLENGE_WAVES_DONE && w->step == CHALLENGE_WAVES_DONE && b->ran &&
            b->kind == COLO_BATTLE_START) {
            if (b->clear > 0 && b->elapsed < b->clear) c->rewards |= COLO_REWARD_TIME_CLEAR;
            for (int n = 0; n < c->event_count; n++)
                if (c->events[n].kind == COLO_EVENT_START_BATTLE) c->events[n].fired = 1;
        }
        /* ElevatorBattle: the first set's trigger sets ElevatorForcedBattleFlag and starts the elevator. */
        if (b->kind == COLO_BATTLE_ELEVATOR && before == CHALLENGE_WAVES_WAIT && w->step != CHALLENGE_WAVES_WAIT &&
            l->loaded && l->state == COLO_LIFT_IDLE && memcmp(w->trigger, l->start_box, sizeof(l->start_box)) == 0) {
            l->state = COLO_LIFT_SIGN;
            l->t = 0;
            c->kill_active = 1;
            c->sounds |= 1;
        }
    }
    c->live_checked = 1;
    /* MN9SeqEventEnemyKilledByPlayer -> ElevatorForcedBattleKilledByPlayer -> KillCount while the flag is set */
    for (int i = 0; i < ENEMY_MAX && i < e->count; i++)
        if (c->tracked[i] && !e->e[i].alive) {
            c->tracked[i] = 0;
            if (c->kill_active && ++c->kills == l->kills_needed && l->kills_needed > 0)
                c->rewards |= COLO_REWARD_KILL_COUNT;
        }
    for (int k = 0; k < c->battle_count; k++) {
        const ChallengeWaves *w = &c->battles[k].waves;
        if (c->battles[k].kind != COLO_BATTLE_ELEVATOR) continue;
        for (int n = 0; n < w->live_count; n++)
            if (w->live[n] >= 0 && w->live[n] < ENEMY_MAX && e->e[w->live[n]].alive) c->tracked[w->live[n]] = 1;
    }
    /* Port: retail leaves the survivors running for the rest of the stage, holding effect slots and vertices. Past
       the exit they sleep out of range; back before it they are awake again, as the battle needs. */
    for (int i = 0; i < ENEMY_MAX && i < e->count; i++)
        if (c->tracked[i]) e->e[i].may_rest = l->loaded && p->y >= l->end_box[0];
    /* The exit trigger clears the flag and stops the descent loop. */
    if (l->loaded && c->kill_active && colosseum_touching(p, l->end_box)) {
        c->kill_active = 0;
        c->sounds |= 2;
    }
}

static inline int colosseum_lift_needs_reset(const ColoLift *lift, const Player *p) {
    return lift->loaded && lift->state != COLO_LIFT_IDLE && p->y < lift->end_box[0];
}


/* PEV_RESPAWN: the spawned enemies are gone (enemies_reset). The opening battle starts over unless won;
   the elevator and its waves start over when Beck restarts before the lift exit. */
static inline void colosseum_respawn(Colosseum *c, Level *level, const Player *p) {
    const int lift_back = colosseum_lift_needs_reset(&c->lift, p);
    for (int k = 0; k < c->battle_count; k++) {
        ColoBattle *b = &c->battles[k];
        if (b->kind == COLO_BATTLE_ELEVATOR ? !lift_back : b->waves.step == CHALLENGE_WAVES_DONE) continue;
        challenge_waves_reset(&b->waves);
        b->ran = 0;
        b->elapsed = 0;
    }
    memset(c->tracked, 0, sizeof(c->tracked));
    c->live_checked = 0;
    if (lift_back) {
        colosseum_lift_reset(c, level);
        level_movers_update(level);
        c->kill_active = 0;
        c->kills = 0;
    }
}

static inline unsigned colosseum_take_rewards(Colosseum *c) {
    const unsigned rewards = c->rewards;
    c->rewards = 0;
    return rewards;
}

static inline void colosseum_sounds(Colosseum *c, AudioMixer *mixer, const AudioBank *bank) {
    const unsigned sounds = c->sounds;
    c->sounds = 0;
    if (!mixer || !bank || !sounds) return;
    const int cue = audio_find_cue(bank, "gm47_descent");
    if (cue < 0) return;
    if (sounds & 2) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    if (sounds & 1) audio_play_bank_cue(mixer, cue, 1.0f);
}

/* The Vita draws the lift shaft and the updrafts with Simple bloom: the GPU sits just over 16.7 ms there. One stretch
   from the lift's trigger to past the last updraft (its sheets fill the screen until then); on: last frame's answer,
   so standing on the edge doesn't flicker. */
#define COLO_SIMPLE_BLOOM_START 31385.0f
#define COLO_SIMPLE_BLOOM_END 46000.0f
#define COLO_SIMPLE_BLOOM_MARGIN 200.0f
static inline int colosseum_simple_bloom(float y, int on) {
    const float margin = on ? COLO_SIMPLE_BLOOM_MARGIN : 0.0f;
    return y >= COLO_SIMPLE_BLOOM_START - margin && y <= COLO_SIMPLE_BLOOM_END + margin;
}

/* Gm46: the block mover is drawn only as the block (ChangeBlockMesh .. PlayDying) and solid unless broken. */
static inline void colosseum_clusters(Colosseum *c, Level *level, const Enemies *s) {
    if (!c->clusters_bound) {
        c->clusters_bound = 1;
        c->clusters = 0;
        for (int i = 0; i < s->count && c->clusters < COLO_CLUSTERS; i++) {
            if (s->e[i].type != ENEMY_GM46) continue;
            for (uint32_t m = 0; m < level->mover_count; m++) {
                const float *at = level->movers[m].location;
                if (!strstr(level->movers[m].name, "Gm46") || fabsf(at[1] - s->e[i].spawn_y) > 1.0f ||
                    fabsf(at[2] - s->e[i].spawn_z) > 1.0f) continue;
                c->cluster_enemy[c->clusters] = i;
                c->cluster_mover[c->clusters++] = (int)m;
                break;
            }
        }
    }
    int changed = 0;
    for (int k = 0; k < c->clusters; k++) {
        const Enemy *e = &s->e[c->cluster_enemy[k]];
        LevelMoverState *state = &level->mover_state[c->cluster_mover[k]];
        const int hidden = !e->alive || e->state != EST_BACK, destroyed = !e->alive || e->state == EST_GENERATE;
        if (state->hidden != hidden || state->destroyed != destroyed) {
            state->hidden = hidden;
            state->destroyed = destroyed;
            changed = 1;
        }
    }
    if (changed) level_movers_update(level);
}

#endif
