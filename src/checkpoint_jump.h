#ifndef MN9_CHECKPOINT_JUMP_H
#define MN9_CHECKPOINT_JUMP_H

#include "save_game.h"

/* Authored restart order and PlayerStart indices in the campaign exports. The trigger centre identifies a
   restart, not its landing position: the Radio Tower route doubles back, and Ray's second start is upstream
   of its trigger. Resolve the real volume index at runtime so asset exports can reorder the volumes. */
typedef struct {
    float trigger_y;
    int spawn, synthetic;
} CheckpointStop;

#define CP(y, spawn) {y, spawn, 0}
#define SCRIPT_CP(id, spawn) {0, spawn, id}
enum { CHECKPOINT_ROUTE_MAX = 9 };
static const CheckpointStop checkpoint_stops[SELECT_STAGE_COUNT][CHECKPOINT_ROUTE_MAX] = {
    [STAGE_CITY] = {CP(3456, 0), CP(34362, 3), CP(38906, 1), CP(48039, 9), CP(56632, 4), CP(62236, 7)},
    [STAGE_OIL_PLATFORM] = {CP(3110, 0), CP(17433, 1), CP(34065, 2), CP(51437, 4), CP(65789, 5), CP(76504, 6)},
    [STAGE_WATER_WORKS] = {CP(1294, 0), CP(16713, 1), CP(23665, 2), CP(31610, 3), CP(42785, 5), CP(53763, 7)},
    [STAGE_POWER_PLANT] = {CP(2685, 0), CP(24350, 1), CP(43694, 2), CP(46738, 3), CP(68772, 4), CP(75643, 5),
                           CP(78078, 6), CP(86385, 7)},
    [STAGE_MILITARY_BASE] = {CP(929, 0), CP(27374, 1), CP(43939, 2), CP(58163, 4), CP(71724, 5), CP(79837, 6), CP(94585, 7)},
    [STAGE_XEL_MINE] = {CP(1026, 0), CP(14169, 1), CP(22329, 2), CP(23027, 3), CP(31360, 4), CP(41674, 5)},
    [STAGE_HIGHWAY] = {CP(2034, 0), CP(23658, 1), SCRIPT_CP(HIGHWAY_CHECKPOINT_TUNNEL, 2), CP(46554, 3),
                       SCRIPT_CP(HIGHWAY_CHECKPOINT_SUNSET, 4), CP(78048, 5)},
    [STAGE_RADIO_TOWER] = {CP(585, 0), CP(5453, 1), CP(1236, 2), CP(1819, 3), CP(-753, 4), CP(-44, 5),
                           CP(6143, 6), CP(5219, 7)},
    [STAGE_PRISON] = {CP(3804, 0), CP(10636, 1), CP(15446, 2), CP(19859, 3), SCRIPT_CP(PRISON_CHECKPOINT4, 4), CP(33366, 5)},
    [STAGE_ROBOT_FACTORY] = {CP(3728, 0), CP(15351, 1), CP(22011, 2), CP(25264, 3), CP(30237, 4), CP(33849, 5),
                             CP(43468, 6), CP(47566, 7), CP(54932, 8)},
    [STAGE_COLOSSEUM] = {CP(1664, 0), CP(10214, 1), CP(21398, 2), CP(29841, 3), CP(33670, 4), CP(46406, 5), CP(50344, 6)},
    [STAGE_RAY] = {SCRIPT_CP(-1, 0), CP(12736, 1), CP(37695, 2)},
};
#undef SCRIPT_CP
#undef CP

typedef struct {
    float y, z;
    int volume, stop;
} CheckpointJump;

static inline int checkpoint_stop_matches(const CheckpointStop *stop, const LevelVolume *volume) {
    return !stop->synthetic && volume->type == VOLUME_CHECKPOINT &&
           fabsf((volume->box[0] + volume->box[2]) * .5f - stop->trigger_y) < 2;
}

static inline int checkpoint_jump_target(int stage, const Level *level, const Player *p, CheckpointJump *jump) {
    if (stage < 0 || stage >= SELECT_STAGE_COUNT) return 0;
    const CheckpointStop *route = checkpoint_stops[stage];
    int current = -1;
    if (p->checkpoint_volume == -1) current = 0;
    for (int i = 0; current < 0 && i < CHECKPOINT_ROUTE_MAX && (route[i].trigger_y || route[i].synthetic); i++) {
        if (p->checkpoint_volume < 0 ? route[i].synthetic == p->checkpoint_volume :
            (unsigned)p->checkpoint_volume < level->volume_count &&
            checkpoint_stop_matches(&route[i], &level->volumes[p->checkpoint_volume])) current = i;
    }
    if (current < 0 || current + 1 >= CHECKPOINT_ROUTE_MAX) return 0;
    const CheckpointStop *next = &route[current + 1];
    if ((!next->trigger_y && !next->synthetic) || (unsigned)next->spawn >= level->spawn_count) return 0;
    const float *spawn = level->spawns[next->spawn];
    int volume = next->synthetic;
    if (!volume) {
        /* Water Works has two heights for the same restart. Use the one closest to its PlayerStart. */
        float closest = 1e30f;
        volume = -1;
        for (unsigned i = 0; i < level->volume_count; i++) {
            const LevelVolume *v = &level->volumes[i];
            if (!checkpoint_stop_matches(next, v)) continue;
            const float distance = fabsf((v->box[1] + v->box[3]) * .5f - spawn[2]);
            if (distance < closest) closest = distance, volume = (int)i;
        }
        if (volume < 0) return 0;
    }
    float z;
    static const float offsets[] = {0, 24, -24, 48, -48};
    for (unsigned i = 0; i < sizeof(offsets) / sizeof(*offsets); i++) {
        const float y = spawn[1] + offsets[i];
        if (!player_checkpoint_floor(p, level, y, spawn[2], &z)) continue;
        *jump = (CheckpointJump){y, z, volume, current + 1};
        return 1;
    }
    /* The carrier's RestartID 2 PlayerStart is over the gap. Its trigger crosses the adjacent tower catwalk. */
    if (stage == STAGE_RADIO_TOWER && current + 1 == 2 &&
        player_checkpoint_floor(p, level, next->trigger_y, spawn[2] - 124.0f, &z)) {
        *jump = (CheckpointJump){next->trigger_y, z, volume, current + 1};
        return 1;
    }
    return 0;
}

/* A follow-up to a scripted line still belongs to that sequence, even if it is waiting to open. */
static inline int checkpoint_jump_scripted_message(const StageDialogueRun *run, int index) {
    for (int left = run->data->message_count; index >= 0 && left > 0; left--) {
        const DialogueMessage *m = &run->data->messages[index];
        if (m->boss || run->manual[index]) return 1;
        if (m->kind == DIALOGUE_START || m->kind == DIALOGUE_TOUCH) return 0;
        if (m->kind != DIALOGUE_AFTER) return 1;
        index = dialogue_index(run->data, m->after);
    }
    return 1;
}

static inline int checkpoint_jump_dialogue_idle(const StageDialogueRun *run, int stage) {
    /* Radio Tower's scene guards and checkpoint handler already handle its live dialogue. */
    if (stage == STAGE_RADIO_TOWER || !run || !run->data) return 1;
    if (message_active(&run->msg)) return 0;
    for (int i = 0; i < run->data->message_count; i++)
        if (run->wait[i] >= 0 && checkpoint_jump_scripted_message(run, i)) return 0;
    return 1;
}

/* The jump keeps the live world, so disk-save limits and pending ambient dialogue do not apply. */
static inline int checkpoint_jump_find(const SaveWorld *world, CheckpointJump *jump) {
    const Player *p = world->player;
    const int stage = world->stage ? *world->stage : STAGE_CITY;
    if (!p->grounded || p->demo || p->hidden || p->exchange || p->change || p->noclip > 0 ||
        p->dead_time > 0 || p->health <= 0 || fabsf(p->plane_x - world->level->plane_x) > 128 ||
        (world->arena_boss && world->arena_boss->state != BS05_IDLE) || !checkpoint_scripts_idle(world, stage) ||
        !checkpoint_jump_dialogue_idle(world->dialogue, stage)) return 0;
    switch (stage) {
    case STAGE_CITY:
        if (world->calls && tutorial_calls_message(world->calls)) return 0;
        break;
    case STAGE_HIGHWAY:
        if (highway_input_locked(world->highway) || world->highway->checkpoint_pending) return 0;
        break;
    case STAGE_WATER_WORKS:
        if (water_works_locks_input(world->water_works)) return 0;
        break;
    case STAGE_PRISON:
        if (world->prison_sanda && prison_sanda_locks_input(world->prison_sanda)) return 0;
        break;
    }
    return checkpoint_jump_target(stage, world->level, p, jump);
}

#endif
