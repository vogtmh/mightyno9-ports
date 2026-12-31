#ifndef MN9_POWER_PLANT_H
#define MN9_POWER_PLANT_H
/* The Power Plant's two forced battle rooms (Map06_EGP06 / Map06_EGP12 Kismet with the persistent level's receivers).
   Each room: the entry door (MN9Gm38Pawn, Gm38_TypeStandard) is open at load and the exit closed. Touching the
   MN9HostPlayerTrigger (once): DemoStart (the blackout volumes stop cycling), the entry door closes, PlayerDemo; after
   SeqAct_Delay (1 s) AIMoveToActor walks Beck to a Note. Then ForceBattle0N_Lights_OFF (the room's lights flicker
   out), the CameraActor's Matinee cranes up for 3 s (the view blends to it over 1 s), the decor Zk16 wake
   (bPhotonOn), eff_lamp_event lamps and the alarm loop start and the scripted message opens; the crane reverses, and
   when it is down the view returns (1 s), the lights come back, the decor and lamps go, the alarm stops and Beck has
   control again. The waves (GenerateEnemySet: each spawn waits for the previous one, a set ends when it has spawned
   everything and all of it is dead) follow; the last kill lock-opens the exit door, sends DemoEnd and, under
   SecondsToClear 30 since the first set, plays QUICK CLEAR (SeqAct_ForcedBattleTimeClear). A restart before the
   room is cleared arms it again (the sublevel's LevelLoaded reopens the entry); a cleared room keeps its decor
   destroyed (SetStageFlag / Flag_Enemy). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "crate.h"
#include "enemy.h"
#include "level.h"
#include "map_lights.h"
#include "particles.h"
#include "player.h"
#include "power_plant_cameo.h"
#include "viewer.h"

#define PP_ROOMS 2
#define PP_DOOR_LEN 0.91667f        /* Gm38_BossDoorOpen */
#define PP_WALK_DELAY 1.0f          /* SeqAct_Delay_6 */
#define PP_CRANE_TIME 3.0f          /* InterpData_2 length */
#define PP_CAMERA_BLEND 1.0f        /* MN9SeqActCamInterpToCamActor BlendTime / ReturnBlendTime */
#define PP_CAMERA_SX 2.4142136f     /* CameraActor FOVAngle 45 */
#define PP_TIME_CLEAR 30.0f         /* SecondsToClear */
#define PP_MAX_SPAWNS 10
#define PP_MAX_SET 7
#define PP_LAMPS 5

typedef struct {
    int type, turn, appear;  /* bTurnForPlayer, bCanGotoStateForceBattle */
    float y, z, delay;       /* delay: after the previous spawn's ActorAdded */
} PowerPlantSpawn;

typedef struct {
    float trigger[4];        /* MN9HostPlayerTrigger cylinder: y, z, radius, half height */
    float door_x, door_y[2], door_z;  /* [0] entry, [1] exit (Location) */
    float note_y;            /* AIMoveToActor destination */
    float camera[3], crane[3];  /* CameraActor Location, its Matinee's relative end key */
    float wake, reverse, control, battle;  /* after the walk: decor wake / Interp Reverse / Reversed / first set */
    int message;             /* MSnnnn opened at the wake */
    float decor[4];          /* the decor robots' box (y0, z0, y1, z1) */
    float box[4];            /* the room (its light area) */
    float drop_through;      /* MN9PlayerOnlyVolume bottom the Zk16 spawns fall through (0: none) */
    int set_count, set_size[3];
    float set_delay[3];      /* before set k: SeqAct_Delay after the previous set's Out */
    PowerPlantSpawn spawns[PP_MAX_SPAWNS + 6];
    int lamp_count;
    float lamps[PP_LAMPS][3];
} PowerPlantRoom;

static const PowerPlantRoom power_plant_rooms[PP_ROOMS] = {
    {   /* Map06_EGP06: MN9HostPlayerTrigger_0, MN9Gm38Pawn_1 / _0, Note_4, CameraActor_0 */
        {44806.1953f, 1126.9272f, 194.6875f, 565.625f}, -33.1148f, {44475.3086f, 46144.1602f}, 823.1841f,
        44800.8906f, {-2182.01f, 45314.2578f, 1104.53f}, {560.0015f, -0.082f, 979.9999f},
        4.0f, 5.0f, 8.0f, 8.0f, 2, {44850.0f, 1900.0f, 45750.0f, 2300.0f}, {44476.0f, 637.3f, 46152.6f, 1630.9f},
        1629.3f, 3, {4, 5, 7}, {0.0f, 0.0f, 0.5f},
        {   /* GenerateEnemySet_0 */
            {ENEMY_ZK16, 1, 0, 45873.1406f, 1929.5532f, 0.0f}, {ENEMY_ZK16, 1, 0, 45993.2188f, 1974.8337f, 0.0f},
            {ENEMY_ZK16, 1, 0, 44611.2891f, 1964.8491f, 2.0f}, {ENEMY_ZK16, 1, 0, 44725.3906f, 1927.7825f, 0.0f},
            /* GenerateEnemySet_2 */
            {ENEMY_ZK16, 1, 0, 45873.1406f, 1929.5532f, 0.0f}, {ENEMY_ZK16, 1, 0, 44725.3906f, 1927.7825f, 1.0f},
            {ENEMY_ZK16, 1, 0, 45993.2188f, 1974.8337f, 0.5f}, {ENEMY_ZK16, 1, 0, 44611.2891f, 1964.8491f, 0.5f},
            {ENEMY_ZK16, 1, 0, 45943.7031f, 1850.1498f, 0.5f},
            /* GenerateEnemySet_1: Zk01_Left_DontMove first */
            {ENEMY_ZK01, 0, 1, 45961.5547f, 928.017f, 0.0f}, {ENEMY_ZK16, 1, 0, 44611.2891f, 1964.8491f, 1.0f},
            {ENEMY_ZK16, 1, 0, 44663.3555f, 1855.8175f, 0.0f}, {ENEMY_ZK16, 1, 0, 44725.3906f, 1927.7825f, 0.0f},
            {ENEMY_ZK16, 1, 0, 45873.1406f, 1929.5532f, 1.5f}, {ENEMY_ZK16, 1, 0, 45943.7031f, 1850.1498f, 0.0f},
            {ENEMY_ZK16, 1, 0, 45993.2188f, 1974.8337f, 0.0f}},
        5, {{179.5239f, 45875.3203f, 2127.1873f}, {179.5239f, 45619.3203f, 2127.1873f},
            {179.5239f, 45363.3203f, 2127.1873f}, {179.5239f, 45107.3203f, 2127.1873f},
            {179.5239f, 44851.3203f, 2127.1873f}}},
    {   /* Map06_EGP12: MN9HostPlayerTrigger_3, MN9Gm38Pawn_4 / _3, Note_7, CameraActor_0 */
        {79163.6563f, 6176.2163f, 194.6875f, 565.625f}, -31.1742f, {78844.5469f, 80512.8828f}, 5817.1465f,
        79213.9844f, {-2169.01f, 79676.5938f, 6161.0293f}, {448.0017f, -0.0938f, 1107.999f},
        3.0f, 4.0f, 7.0f, 8.0f, 6, {79400.0f, 6850.0f, 79950.0f, 7700.0f}, {78840.0f, 5608.0f, 80520.0f, 7608.0f},
        0.0f, 2, {4, 6, 0}, {0.0f, 1.0f, 0.0f},
        {   /* GenerateEnemySet_3 */
            {ENEMY_ZK18, 0, 1, 80276.5859f, 5973.4341f, 0.0f}, {ENEMY_ZK16, 1, 0, 79545.9063f, 6751.9624f, 1.0f},
            {ENEMY_ZK16, 1, 0, 79630.8984f, 6752.1963f, 0.0f}, {ENEMY_ZK16, 1, 0, 79721.875f, 6752.1963f, 0.0f},
            /* GenerateEnemySet_5 */
            {ENEMY_ZK18, 0, 1, 79046.3125f, 5975.5552f, 0.0f}, {ENEMY_ZK18, 0, 1, 80276.5859f, 5973.4341f, 1.0f},
            {ENEMY_ZK16, 1, 0, 79467.8203f, 6753.8867f, 1.0f}, {ENEMY_ZK16, 1, 0, 79630.8984f, 6752.1963f, 0.5f},
            {ENEMY_ZK16, 1, 0, 79802.3516f, 6752.1963f, 0.5f}, {ENEMY_ZK16, 1, 0, 79545.9063f, 6751.9624f, 0.5f}},
        4, {{-0.0045f, 79794.2578f, 7560.9028f}, {-0.0057f, 79512.1484f, 7417.6821f},
            {-0.0063f, 79794.2578f, 7192.4668f}, {0.001f, 79512.1484f, 7004.3491f}}},
};

enum { PP_ARMED, PP_WALK, PP_DEMO, PP_BATTLE, PP_CLEARED };
enum { PP_EV_MESSAGE = 1, PP_EV_HELP_OPEN = 2, PP_EV_HELP_CLOSE = 4 };

/* MN9RangeHelpInfoVolume_0 (HelpInfoPowerStation.DownDash): its box (y0, z0, y1, z1) and OpenDelayTime. While Beck
   stays inside for the delay the hint opens; it closes when he leaves (bTime false: no timer). */
static const float pp_help_box[4] = {76816.0f, 3264.0f, 78864.0f, 4032.0f};
#define PP_HELP_DELAY 3.0f

/* Map06_EGP13's boss door, MN9Gm38Pawn_0 (Gm38_TypeBoss) Location: closed at load; Dynatron's start scene opens it
   and closes it behind Beck (src/boss_bs03.h). Not a wall: the arena's walls block the doorway. */
static const float pp_boss_door[3] = {-32.0f, 86976.0f, 5824.0f};

typedef struct {
    int open;
    float t;  /* Gm38_BossDoorOpen time: 0 closed .. door_len open */
} PowerPlantDoor;

typedef struct {
    int ready, room;               /* room: the one running (state WALK..BATTLE), -1 none */
    int state[PP_ROOMS];
    float t;                       /* WALK: since the touch; DEMO / BATTLE: since the walk ended */
    int set, next, slots[PP_MAX_SET], count;
    float wait;                    /* until the next spawn may happen */
    float elapsed;                 /* since the first set started */
    int quick_clear, events, message;
    int lamps_on, alarm_playing, walls_dirty;
    int light_area[PP_ROOMS];
    float door_len, door_floor[PP_ROOMS][2];
    PowerPlantDoor doors[PP_ROOMS][2];
    PowerPlantDoor boss_door;
    float boss_door_floor;
    int cue_move, cue_close, cue_alarm;  /* main bank door cues; stage bank "alert" (-1 = silent) */
    int lamp_fx[PP_LAMPS], sys_lamp;
    float help_t;                  /* in the help volume, until the hint opens */
    int help_open;
    PowerPlantCameo cameo;         /* reset (not ready) with the stage: the swarm and Brandish's cameo */
} PowerPlant;

/* A fresh stage: door_len from the door model (<= 0: the default), the door and alarm cues. */
static inline void power_plant_reset(PowerPlant *pp, float door_len, int cue_move, int cue_close, int cue_alarm) {
    memset(pp, 0, sizeof(*pp));
    pp->door_len = door_len > 0.0f ? door_len : PP_DOOR_LEN;
    pp->cue_move = cue_move;
    pp->cue_close = cue_close;
    pp->cue_alarm = cue_alarm;
    pp->room = -1;
    pp->sys_lamp = -1;
    for (int k = 0; k < PP_LAMPS; k++) pp->lamp_fx[k] = -1;
}

static inline void power_plant_door(PowerPlant *pp, AudioMixer *mixer, int room, int door, int open) {
    PowerPlantDoor *d = &pp->doors[room][door];
    if (d->open == open) return;
    const int moving = d->t > 0.0f && d->t < pp->door_len;
    d->open = open;
    pp->walls_dirty = 1;
    const int cue = open ? pp->cue_move : pp->cue_close;
    if (!moving && mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* The boss door: open while the boss's start scene walks Beck in (its arena walls stand in for it). */
static inline void power_plant_boss_door(PowerPlant *pp, AudioMixer *mixer, int open) {
    PowerPlantDoor *d = &pp->boss_door;
    if (!pp->ready || d->open == open) return;
    const int moving = d->t > 0.0f && d->t < pp->door_len;
    d->open = open;
    const int cue = open ? pp->cue_move : pp->cue_close;
    if (!moving && mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* Closed doors block Beck and the enemies: the entry once the room started, the exit until it is cleared. */
static inline void power_plant_walls(PowerPlant *pp, Crates *crates, CollisionGrid *grid) {
    float walls[CRATE_WALLS][4];
    int n = 0;
    for (int r = 0; r < PP_ROOMS; r++)
        for (int k = 0; k < 2 && n < CRATE_WALLS; k++) {
            if (pp->doors[r][k].open) continue;
            const float y = power_plant_rooms[r].door_y[k], z = pp->door_floor[r][k];
            const float wall[4] = {y - 32.0f, z - 16.0f, y + 32.0f, z + 584.0f};
            memcpy(walls[n++], wall, sizeof(wall));
        }
    crates_set_walls(crates, grid, n ? (const float (*)[4])walls : NULL, n);
    pp->walls_dirty = 0;
}

/* LevelLoaded: a room not yet cleared opens its entry; the decor of cleared rooms is destroyed (Flag_Enemy). */
static inline void power_plant_arm(PowerPlant *pp, Enemies *enemies) {
    for (int r = 0; r < PP_ROOMS; r++) {
        const int cleared = pp->state[r] == PP_CLEARED;
        pp->doors[r][0] = (PowerPlantDoor){!cleared, cleared ? 0.0f : pp->door_len};
        pp->doors[r][1] = (PowerPlantDoor){cleared, cleared ? pp->door_len : 0.0f};
        if (!cleared) pp->state[r] = PP_ARMED;
        const float *b = power_plant_rooms[r].decor;
        for (int i = 0; cleared && i < enemies->count; i++) {
            const Enemy *e = &enemies->e[i];
            if (e->alive && e->type == ENEMY_ZK16 && (e->variant & 2) && e->spawn_y >= b[0] && e->spawn_y <= b[2] &&
                e->spawn_z >= b[1] && e->spawn_z <= b[3])
                enemy_remove(enemies, i);
        }
    }
    pp->walls_dirty = 1;
}

static inline void power_plant_init(PowerPlant *pp, const Level *level, const CollisionGrid *grid, Enemies *enemies) {
    for (int r = 0; r < PP_ROOMS; r++) {
        const PowerPlantRoom *room = &power_plant_rooms[r];
        for (int k = 0; k < 2; k++) {
            /* SetGround: a line trace Location +-64. */
            const float z = room->door_z, y = room->door_y[k];
            const float floor = grid ? collide_down(grid, level, y, z + 64.0f, z - 64.0f) : -1e30f;
            pp->door_floor[r][k] = COLLIDE_HIT_GROUND(floor) ? floor : z;
        }
        pp->light_area[r] = map_lights_area_near(level, room->box);
    }
    const float floor = grid ? collide_down(grid, level, pp_boss_door[1], pp_boss_door[2] + 64.0f,
                                            pp_boss_door[2] - 64.0f) : -1e30f;
    pp->boss_door_floor = COLLIDE_HIT_GROUND(floor) ? floor : pp_boss_door[2];
    power_plant_arm(pp, enemies);
    pp->ready = 1;
}

/* PlayerDemo from the touch until control returns; AIMoveToActor walks Beck. */
static inline int power_plant_locks_input(const PowerPlant *pp) {
    if (pp->room < 0) return 0;
    const int state = pp->state[pp->room];
    return state == PP_WALK || (state == PP_DEMO && pp->t < power_plant_rooms[pp->room].control);
}

static inline int power_plant_walking(const PowerPlant *pp, const Player *player) {
    return pp->room >= 0 && pp->state[pp->room] == PP_WALK && pp->t >= PP_WALK_DELAY &&
           player->y < power_plant_rooms[pp->room].note_y;
}

static inline void power_plant_input(const PowerPlant *pp, const Player *player, PlayerInput *in) {
    if (!power_plant_locks_input(pp)) return;
    memset(in, 0, sizeof(*in));
    if (power_plant_walking(pp, player)) in->move = 1.0f;
}

static inline void power_plant_decor(Enemies *enemies, const PowerPlantRoom *room, int wake) {
    const float *b = room->decor;
    for (int i = 0; i < enemies->count; i++) {
        const Enemy *e = &enemies->e[i];
        if (!e->alive || e->type != ENEMY_ZK16 || !(e->variant & 2) || e->spawn_y < b[0] || e->spawn_y > b[2] ||
            e->spawn_z < b[1] || e->spawn_z > b[3])
            continue;
        if (wake) enemy_wake(enemies, i);
        else enemy_remove(enemies, i);
    }
}

static inline void power_plant_alarm(PowerPlant *pp, AudioMixer *mixer, int on) {
    if (pp->alarm_playing == on) return;
    pp->alarm_playing = on;
    if (!mixer || pp->cue_alarm < 0) return;
    if (on) audio_play_bank_cue(mixer, pp->cue_alarm, 1.0f);
    else audio_stop_cue(mixer, AUDIO_BANK_CUE + pp->cue_alarm);
}

/* MN9SeqAct_ActorFactoryForceBattle: Zk16 face Beck and drop in at once; Zk01 / Zk18 appear facing left. */
static inline int power_plant_spawn(PowerPlant *pp, const PowerPlantRoom *room, const PowerPlantSpawn *sp,
                                    Enemies *enemies, const Player *player) {
    const int facing = sp->turn ? (player->y >= sp->y ? 1 : -1) : -1;
    const int i = sp->appear ? enemies_spawn(enemies, sp->type, sp->y, sp->z, facing, 0)
                             : enemies_spawn_plain(enemies, sp->type, sp->y, sp->z, facing, player);
    if (i < 0) return 0;
    Enemy *e = &enemies->e[i];
    if (sp->type == ENEMY_ZK01) e->dont_move = 1;  /* Zk01_Left_DontMove */
    if (sp->type == ENEMY_ZK16) e->drop_through = room->drop_through;
    e->light_area = 31;  /* touching no MN9MapLightsVolume */
    pp->slots[pp->count++] = i;
    return 1;
}

static inline int power_plant_can_skip(const PowerPlant *pp) {
    return pp->room >= 0 && (pp->state[pp->room] == PP_WALK || pp->state[pp->room] == PP_DEMO);
}

static inline void power_plant_begin_battle(PowerPlant *pp) {
    const int room = pp->room;
    pp->state[room] = PP_BATTLE;
    pp->t = power_plant_rooms[room].battle;
    pp->set = pp->next = pp->count = 0;
    pp->wait = power_plant_rooms[room].set_delay[0];
    pp->elapsed = 0.0f;
}

static inline int power_plant_skip(PowerPlant *pp, Player *player, Enemies *enemies, MapLights *lights,
                                   AudioMixer *mixer) {
    if (!power_plant_can_skip(pp)) return 0;
    const int room = pp->room;
    if (pp->state[room] == PP_WALK) {
        player->y = player->previous_y = power_plant_rooms[room].note_y;
        player->vy = 0.0f;
    }
    if (pp->light_area[room] >= 0) map_lights_force(lights, (uint32_t)pp->light_area[room], 1);
    power_plant_decor(enemies, &power_plant_rooms[room], 0);
    pp->lamps_on = 0;
    power_plant_alarm(pp, mixer, 0);
    pp->events &= ~PP_EV_MESSAGE;
    player->demo = 0;
    power_plant_begin_battle(pp);
    return 1;
}

static inline void power_plant_update(PowerPlant *pp, const Player *player, const Level *level, Enemies *enemies,
                                      Crates *crates, CollisionGrid *grid, MapLights *lights, AudioMixer *mixer,
                                      float dt) {
    pp->events = 0;
    if (!pp->ready) power_plant_init(pp, level, grid, enemies);
    for (int r = 0; r < PP_ROOMS; r++)
        for (int k = 0; k < 2; k++) {
            PowerPlantDoor *d = &pp->doors[r][k];
            d->t = fminf(fmaxf(d->t + (d->open ? dt : -dt), 0.0f), pp->door_len);
        }
    pp->boss_door.t = fminf(fmaxf(pp->boss_door.t + (pp->boss_door.open ? dt : -dt), 0.0f), pp->door_len);
    if (player_has_event(player, PEV_RESPAWN)) {
        pp->boss_door = (PowerPlantDoor){0, 0.0f};
        if (pp->room >= 0) {
            const int r = pp->room;
            lights->suspended = 0;
            if (pp->light_area[r] >= 0) map_lights_force(lights, (uint32_t)pp->light_area[r], 1);
            power_plant_alarm(pp, mixer, 0);
            pp->lamps_on = 0;
            pp->room = -1;
        }
        power_plant_arm(pp, enemies);
    }
    if (pp->room < 0 && player->dead_time <= 0.0f && !player->hidden)
        for (int r = 0; r < PP_ROOMS; r++) {
            const float *g = power_plant_rooms[r].trigger;
            if (pp->state[r] != PP_ARMED || fabsf(player->y - g[0]) >= g[2] + 34.0f ||
                fabsf(player->z + 64.0f - g[1]) >= g[3] + 64.0f)
                continue;
            pp->room = r;
            pp->state[r] = PP_WALK;
            pp->t = 0.0f;
            lights->suspended = 1;  /* DemoStart */
            power_plant_door(pp, mixer, r, 0, 0);
            break;
        }
    if (pp->room >= 0) {
        const int r = pp->room;
        const PowerPlantRoom *room = &power_plant_rooms[r];
        const float before = pp->t;
        pp->t += dt;
        const float t = pp->t;
        if (pp->state[r] == PP_WALK) {
            if (t >= PP_WALK_DELAY && player->y >= room->note_y - 1.0f) {
                pp->state[r] = PP_DEMO;
                pp->t = 0.0f;
                if (pp->light_area[r] >= 0) map_lights_force(lights, (uint32_t)pp->light_area[r], 0);
            }
        } else if (pp->state[r] == PP_DEMO) {
            if (before < room->wake && t >= room->wake) {
                power_plant_decor(enemies, room, 1);
                pp->lamps_on = 1;
                power_plant_alarm(pp, mixer, 1);
                pp->events |= PP_EV_MESSAGE;
                pp->message = room->message;
            }
            if (before < room->control && t >= room->control) {
                if (pp->light_area[r] >= 0) map_lights_force(lights, (uint32_t)pp->light_area[r], 1);
                power_plant_decor(enemies, room, 0);
                pp->lamps_on = 0;
                power_plant_alarm(pp, mixer, 0);
            }
            if (t >= room->battle) {
                power_plant_begin_battle(pp);
            }
        }
        if (pp->state[r] == PP_BATTLE) {
            pp->elapsed += dt;
            pp->wait -= dt;
            int first = 0;
            for (int k = 0; k < pp->set; k++) first += room->set_size[k];
            const int end = first + room->set_size[pp->set];
            while (pp->next < end && pp->wait <= 0.0f) {
                if (!power_plant_spawn(pp, room, &room->spawns[pp->next], enemies, player)) break;
                /* The next Delay counts from this ActorAdded. */
                if (++pp->next < end) pp->wait += room->spawns[pp->next].delay;
            }
            int alive = 0;
            for (int k = 0; k < pp->count; k++) alive |= enemies->e[pp->slots[k]].alive;
            if (pp->next == end && !alive) {
                pp->count = 0;
                if (++pp->set < room->set_count) {
                    pp->wait = room->set_delay[pp->set];
                } else {
                    pp->state[r] = PP_CLEARED;
                    pp->quick_clear = pp->elapsed < PP_TIME_CLEAR;
                    power_plant_door(pp, mixer, r, 1, 1);
                    lights->suspended = 0;  /* DemoEnd */
                    pp->room = -1;
                }
            }
        }
    }
    if (pp->walls_dirty) power_plant_walls(pp, crates, grid);
    const int touching = !player->hidden && player->dead_time <= 0.0f && player->y + 34.0f > pp_help_box[0] &&
                         player->y - 34.0f < pp_help_box[2] && player->z + 128.0f > pp_help_box[1] &&
                         player->z < pp_help_box[3];
    if (touching && !pp->help_open && (pp->help_t += dt) >= PP_HELP_DELAY) {
        pp->help_open = 1;
        pp->events |= PP_EV_HELP_OPEN;
    } else if (!touching) {
        if (pp->help_open) pp->events |= PP_EV_HELP_CLOSE;
        pp->help_open = 0;
        pp->help_t = 0.0f;
    }
}

/* The CameraActor shot: blends in over 1 s from the walk's end, cranes up and back, blends out over 1 s once the
   crane is down. Returns the horizontal focal length to draw with. */
static inline float power_plant_ease(float a) {  /* VTBlend_EaseInOut (exponent 2) */
    a = fminf(fmaxf(a, 0.0f), 1.0f);
    return a < 0.5f ? 2.0f * a * a : 1.0f - 2.0f * (1.0f - a) * (1.0f - a);
}

static inline float power_plant_camera(const PowerPlant *pp, Camera *camera) {
    if (pp->room < 0 || pp->state[pp->room] < PP_DEMO) return VIEW_SX;
    const PowerPlantRoom *room = &power_plant_rooms[pp->room];
    const float t = pp->t;
    if (t >= room->control + PP_CAMERA_BLEND) return VIEW_SX;
    const float blend = t < room->control ? power_plant_ease(t / PP_CAMERA_BLEND)
                                          : power_plant_ease(1.0f - (t - room->control) / PP_CAMERA_BLEND);
    /* InterpTrackMove: CurveAuto keys with zero tangents. */
    float crane = t < room->reverse ? fminf(t / PP_CRANE_TIME, 1.0f) : 1.0f - (t - room->reverse) / PP_CRANE_TIME;
    crane = fminf(fmaxf(crane, 0.0f), 1.0f);
    crane = crane * crane * (3.0f - 2.0f * crane);
    for (int k = 0; k < 3; k++) {
        const float target = room->camera[k] + room->crane[k] * crane;
        camera->pos[k] += (target - camera->pos[k]) * blend;
    }
    camera->yaw -= camera->yaw * blend;
    camera->pitch -= camera->pitch * blend;
    return VIEW_SX + (PP_CAMERA_SX - VIEW_SX) * blend;
}

/* SubSeq_WatariGlassBreak_Set on the exported movers: Init hides the shards; Break destroys the panes ("WatariGlass")
   and shows the shards, which fly off on SubSeq_Near_Glass_Break (InterpData_3) / SubSeq_Far_Glass_Break
   (InterpData_0) and are destroyed when it completes. IMF_RelativeToInitial turns the key offset with the shard's
   Rotation, which the mover name carries ("WatariNear <pitch> <yaw> <roll>"). The keys are CurveAuto. */
typedef struct {
    float t, pos[3], tangent[3];
} PpGlassKey;

static const PpGlassKey pp_glass_near[4] = {
    {0.0f, {0.000122f, -0.007813f, -0.000122f}, {0.0f, 0.0f, 0.0f}},
    {0.28693f, {-1230.826f, 143.9102f, -415.368f}, {-1815.95f, -0.04105068f, -1748.694f}},
    {0.9515678f, {-1728.0f, -0.046875f, -1664.001f}, {-418.1851f, -113.7637f, -2225.876f}},
    {1.552334f, {-1759.999f, -0.046875f, -3232.0f}, {0.0f, 0.0f, 0.0f}}};
static const PpGlassKey pp_glass_far[5] = {
    {0.0f, {0.000122f, -0.007813f, -0.000122f}, {0.0f, 0.0f, 0.0f}},
    {0.137644f, {337.8947f, 67.56641f, 58.10242f}, {2234.597f, 501.6604f, -1001.525f}},
    {0.28693f, {641.173f, 143.9336f, -287.3677f}, {506.2534f, -58.00565f, -1518.577f}},
    {1.303277f, {928.0002f, -0.046875f, -1712.001f}, {197.1584f, -89.03551f, -1820.92f}},
    {1.904043f, {960.0004f, -0.046875f, -3232.0f}, {0.0f, 0.0f, 0.0f}}};

static inline void pp_glass_track(const PpGlassKey *k, int n, float t, float out[3]) {
    int i = 0;
    while (i + 2 < n && t >= k[i + 1].t) i++;
    const float d = k[i + 1].t - k[i].t, a = fminf(fmaxf((t - k[i].t) / d, 0.0f), 1.0f), a2 = a * a, a3 = a2 * a;
    const float h00 = 2.0f * a3 - 3.0f * a2 + 1.0f, h10 = a3 - 2.0f * a2 + a, h01 = 3.0f * a2 - 2.0f * a3, h11 = a3 - a2;
    for (int j = 0; j < 3; j++)
        out[j] = h00 * k[i].pos[j] + h10 * d * k[i].tangent[j] + h01 * k[i + 1].pos[j] + h11 * d * k[i + 1].tangent[j];
}

static inline void power_plant_glass(Level *level, const PowerPlantCameo *c) {
    const float t = power_plant_cameo_glass_time(c);
    int changed = 0;
    for (uint32_t m = 0; m < level->mover_count; m++) {
        const char *name = level->movers[m].name;
        if (strncmp(name, "Watari", 6)) continue;
        LevelMoverState *s = &level->mover_state[m];
        int destroyed = t >= 0.0f, hidden = 0;
        memset(s->offset, 0, sizeof(s->offset));
        if (strcmp(name, "WatariGlass")) {
            const int near = !strncmp(name, "WatariNear ", 11);
            const PpGlassKey *k = near ? pp_glass_near : pp_glass_far;
            const int n = near ? 4 : 5;
            hidden = t < 0.0f;
            destroyed = t >= k[n - 1].t;
            if (!hidden && !destroyed) {
                char *p = (char *)name + (near ? 11 : 10);
                float r[3];
                for (int j = 0; j < 3; j++) r[j] = (float)strtol(p, &p, 10) * (6.2831853f / 65536.0f);
                float o[3];
                pp_glass_track(k, n, t, o);
                /* FRotationMatrix rows X, Y, Z. */
                const float sp = sinf(r[0]), cp = cosf(r[0]), sy = sinf(r[1]), cy = cosf(r[1]), sr = sinf(r[2]),
                            cr = cosf(r[2]);
                const float rows[3][3] = {{cp * cy, cp * sy, sp},
                                          {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
                                          {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
                for (int j = 0; j < 3; j++) s->offset[j] = o[0] * rows[0][j] + o[1] * rows[1][j] + o[2] * rows[2][j];
            }
        }
        if (s->destroyed != destroyed) s->destroyed = destroyed, changed = 1;
        s->hidden = hidden;
    }
    if (changed) level_movers_update(level);
}

/* The eff_lamp_event emitters while the alarm runs. */
static inline void power_plant_effects(PowerPlant *pp, EffectWorld *fx, const EffectLibrary *lib) {
    if ((pp->cameo.events & PPB_EV_PUT_OUT) && lib) {
        /* Each bs07_HelpSlash spans the whole screen (~16k vertices at its peak): only the one nearer Beck fits the
           frame's effect budget beside the rest. */
        const int sys = effects_find(lib, "bs07_help_slash");
        const int k = fabsf(brand_help_slash[0][1] - pp->cameo.beck_y) < fabsf(brand_help_slash[1][1] - pp->cameo.beck_y)
                          ? 0 : 1;
        if (sys >= 0) fx_spawn(fx, sys, brand_help_slash[k]);
    }
    if (pp->lamps_on && pp->sys_lamp < 0 && lib) pp->sys_lamp = effects_find(lib, "eff_lamp_event");
    const int room = pp->room;
    for (int k = 0; k < PP_LAMPS; k++) {
        if (pp->lamp_fx[k] >= 0 && !fx_alive(fx, pp->lamp_fx[k])) pp->lamp_fx[k] = -1;  /* the world was reset */
        const int on = pp->lamps_on && room >= 0 && k < power_plant_rooms[room].lamp_count && pp->sys_lamp >= 0;
        if (on && pp->lamp_fx[k] < 0) pp->lamp_fx[k] = fx_spawn(fx, pp->sys_lamp, power_plant_rooms[room].lamps[k]);
        else if (!on && pp->lamp_fx[k] >= 0) {
            fx_kill(fx, pp->lamp_fx[k]);
            pp->lamp_fx[k] = -1;
        }
    }
}

/* Door draw slot k (the nearest doors within 2500 of the camera); 0 = nothing to draw. */
static inline int power_plant_door_pose(const PowerPlant *pp, float camera_y, int k, float *time, float model[12]) {
    int found = 0;
    for (int r = 0; r < PP_ROOMS && pp->ready; r++)
        for (int d = 0; d < 2; d++) {
            const PowerPlantRoom *room = &power_plant_rooms[r];
            if (fabsf(room->door_y[d] - camera_y) > 2500.0f || found++ != k) continue;
            *time = fminf(pp->doors[r][d].t, pp->door_len - 1e-4f);
            const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, room->door_x, room->door_y[d], pp->door_floor[r][d]};
            memcpy(model, m, sizeof(m));
            return 1;
        }
    if (pp->ready && fabsf(pp_boss_door[1] - camera_y) <= 2500.0f && found == k) {
        *time = fminf(pp->boss_door.t, pp->door_len - 1e-4f);
        const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, pp_boss_door[0], pp_boss_door[1], pp->boss_door_floor};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    return 0;
}

static inline int power_plant_take_reward(PowerPlant *pp) {
    const int reward = pp->quick_clear;
    pp->quick_clear = 0;
    return reward;
}

#endif
