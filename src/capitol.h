#ifndef MN9_CAPITOL_H
#define MN9_CAPITOL_H
/* Capitol Building (Map12_WH_Persistent00, stage 8) scripted state.

   Doors: the rooms (State Dining, Color Room, East Room, Entrance) and the halls between them (A..D) lie side by
   side along Y and loop round; each exit is an MN9HostPlayerTrigger whose touch sets TelepNo and fires
   UIFadeStart_In (SubSeq_UIFade): bActiveChangeState 0 + PlayerDemo, NotifyStartFade (1 s to black), the
   SubSeq_FadeSet for TelepNo teleports Beck to its Note and snaps the camera, names the room (remote events
   StateDining / HallA / ...), then UIFadeEnd_In: Delay (1 s), NotifyStartFade back (1 s) -> PlayerWaiting.
   capitol.bin (asset-importer export/capitol.rs) holds the doors. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "file_io.h"
#include "audio.h"
#include "level.h"
#include "enemy.h"
#include "player.h"
#include "crate.h"
#include "particles.h"

#define CAPITOL_DOORS 16
#define CAPITOL_FADE 1.0f  /* SeqAct_NotifyStartFade FadeTime */
#define CAPITOL_HOLD 1.0f  /* UIFadeEnd_In's SeqAct_Delay */

/* Kismet No_* room numbers. */
enum {
    CAPITOL_STATE_DINING,
    CAPITOL_HALL_A,
    CAPITOL_COLOR_ROOM,
    CAPITOL_HALL_B,
    CAPITOL_EAST_ROOM,
    CAPITOL_HALL_C,
    CAPITOL_ENTRANCE,
    CAPITOL_HALL_D,
    CAPITOL_ROOMS
};

typedef struct {
    int number;
    float trigger[4]; /* y0, z0, y1, z1 */
    float to[2];      /* Note (cylinder centre): y, z */
    int room;
} CapitolDoor;

/* Off the doors' loop: the boss floor (SubSeq_PlToBsRoomTelep's Note and beyond). */
#define CAPITOL_BOSS_FLOOR CAPITOL_ROOMS

/* Events of the last update. */
enum {
    CAPITOL_EV_ROOM = 1,
    CAPITOL_EV_SEARCH = 4,     /* Bs08HelpMessageOn: "Search for Countershade!" */
    CAPITOL_EV_SEARCH_OFF = 8, /* Bs08HelpMessageOff */
    CAPITOL_EV_DOORS_OPEN = 16, /* the Entrance battle's end sets the Gm38 doors' bOpen */
    CAPITOL_EV_BOSS_FLOOR = 32 /* Beck is on the boss floor */
};

/* Sounds of the last update (BS08_SeTbl and the line's loop). */
enum {
    SHADE_SE_JUMP = 1,
    SHADE_SE_HIDE = 2,
    SHADE_SE_APPEAR = 4,
    SHADE_SE_SET_ARM = 8,
    SHADE_SE_SHOT = 16,
    SHADE_SE_BIT = 32,
    SHADE_SE_LINE_ON = 64,
    SHADE_SE_LINE_OFF = 128,
    SHADE_SE_LAND = 256,
    SHADE_SE_COUNT = 9
};

/* MN9Gm36Pawn states (Countershade hiding in the rooms). */
enum {
    SHADE_OFF,
    SHADE_PREPARATION, /* invisible, moving to NextRoom (SubSeq_Bs08GmTelepRoom) */
    SHADE_STAY_SIT,    /* waits for Beck in CurrentRoom */
    SHADE_PRE_ACTION,
    SHADE_MOVE_FRONT, /* rooms 2 and 4: jumps from the background onto the plane */
    SHADE_FIRE_BIT_HERALD,
    SHADE_FIRE_BIT,
    SHADE_ATTACK_HERALD,
    SHADE_DRAW_LINE,
    SHADE_ATTACK,
    SHADE_AFTER_ATTACK,
    SHADE_ATTACK_RETURN,
    SHADE_EVENT /* bStartEvent: beside Beck until the boss floor */
};

#define SHADE_RADIUS 40.0f /* Default__MN9Bs08PawnBase CollisionCylinder */
#define SHADE_HALF 72.0f
#define SHADE_CONTACT_DAMAGE 4
#define SHADE_BULLET_DAMAGE 4   /* MN9Shell_Bs08BulletNormal MyHitAttack */
#define SHADE_BULLET_SPEED 2500 /* MN9Shell_Bs08BulletLine DefaultSpeed */
#define SHADE_LINE_SPEED 2500
/* Default__MN9Gm36Pawn / MN9Gm36PawnBase / MN9Bs08PawnBase */
#define SHADE_SELECT_ROOM_NUM 10
#define SHADE_PRE_ACTION_TIME 3.0f
#define SHADE_BEFORE_FIRE_BIT 1.5f
#define SHADE_FIRE_BIT_WAIT 1.5f
#define SHADE_AFTER_ATTACK_TIME 1.8f
#define SHADE_FIRE_NUM 3
#define SHADE_ATTACK_SPAN 0.2f
#define SHADE_LASER_DAMAGE 60.0f
#define SHADE_EVENT_DAMAGE 120.0f
#define SHADE_EVENT_DISTANCE 300.0f
#define SHADE_MAX_CHAIN 30.0f
#define SHADE_ATTACK_LINE_TIME 2.5f
#define SHADE_HERALD_TIME 0.45f /* SetTimeInAttackHerald */
#define SHADE_STEALTH_DELAY 0.15f
#define SHADE_TURN_RATE 10.0f   /* Default__MN9Bs08PawnBase TurnRate */
#define SHADE_DECOY_FLITS 3     /* Default__MN9Gm36PawnShadow MaxFlitNum */
#define SHADE_DECOY_FLIT_SPEED 5.0f /* AddAlphaSpeedForEffect: 1 -> .5 -> 1 -> .8 -> 1 */
#define SHADE_EVENT_WAIT 2.0f   /* SubSeq_PlToBsRoomTelep Delay_1 */

typedef struct {
    int count;
    float notes[3][3]; /* x, y, z (cylinder centre) */
} ShadeRoom;

typedef struct {
    int state;
    float t;            /* in the state */
    float anim_t;       /* of the current clip */
    const char *clip;   /* current clip */
    int loop;
    int current_room, next_room, player_room; /* Gm36 rooms: 0 hall, 1 State Dining, 2 Color Room, 3 East Room,
                                                 4 Entrance */
    int base_room[5];
    int first_select, phase_after_laser, fin_force_battle, init, search_flag;
    float pos[3];      /* cylinder centre */
    float face;        /* +1: facing +Y */
    float yaw;         /* body yaw in radians (UE: 0 = away from the camera) */
    float body_angle;  /* CalcBodyAngle's turn from the camera towards the bit */
    /* MN9Gm36PawnShadow (NumShadow[1]: Hard): a harmless double at another Note of the room that mirrors his
       states, flickers MaxFlitNum times once fully visible and again when Beck touches it. */
    int decoy, decoy_flits;
    float decoy_pos[3], decoy_face, decoy_yaw, decoy_flit_t;
    float alpha, alpha_target;
    float part_alpha[3], stealth_delay;
    int alpha_phase;
    const Character *model;
    float camera[3];
    float damage, chain; /* WeakenAccumulationDamage, ChainDamage */
    int start_laser, start_event, event_message;
    uint64_t shot_hits;
    float flash;
    /* MN9Gm36Bit (the camera drone the line reflects off) */
    int bit;
    float bit_t, bit_yaw, bit_from[3], bit_to[3], bit_pos[3], bit_waypoints[3][3];
    /* MN9Shell_Bs08BulletLine: Countershade -> bit, then the bit's line towards where Beck was */
    int line;
    float line_t, line_end[3], line_dir[3], line_len;
    int attack_bag[3], bag_count, sets_left, bullets_left;
    float fire_t;
    unsigned sounds;
    uint32_t rng;
} CapitolShade;

/* MN9Gm37Manager laser nets: the parts of the active group light an omen line (OmenTime), then the death line
   (HAP_Kill) between the part and its ChildPart; SwitchTimer after SwitchTime + OmenTime puts every line
   out for SwitchStayTime, then the other group lights (Normal, difficulty index 0). */
#define CAPITOL_NETS 4
#define CAPITOL_NET_PARTS 16
#define NET_SWITCH 2.0f
#define NET_OMEN 1.2f
#define NET_STAY 0.5f
#define NET_LIT (NET_OMEN + NET_SWITCH)
#define NET_DAMAGE 4
enum { NET_LINE_PASSIVE = -1, NET_LINE_OMEN, NET_LINE_ACTIVE };
#define NET_ARC_POINTS 65
#define NET_ARC_VERTICES (6 + (NET_ARC_POINTS - 1) * 18)
typedef struct {
    float pos[2];
    uint32_t color;
} CapitolNetVertex;
typedef struct {
    int group;
    float line[4]; /* part y z, child y z */
} CapitolNetPart;
typedef struct {
    int count, room;
    int off;   /* LaserNet_Off_<room>: Dyna wrecked it */
    int group; /* the group lit now */
    float t;   /* since it was lit */
    CapitolNetPart parts[CAPITOL_NET_PARTS];
} CapitolNet;

/* SubSeq_Entrance_ForcedBattle: the first teleport into the Entrance closes its doors (MN9Gm38Pawn) and creates
   seven Zk32 (Zk32_ForceBattle_*) on their Notes; ForcedBattle_0..2 activate them by phase (1_1, 4 s, 1_2 / 2_1,
   2 s, 2_2 / 3_1, 3_2, 3_3), each phase waiting for its survivors to die; the end opens the doors and lets
   Countershade hide in the Entrance (Bs08_Gm bFinForceBattle). */
#define CAPITOL_BATTLE_SPAWNS 8
typedef struct {
    int phase, big;
    float pos[3];
} CapitolBattleSpawn;
enum { CAP_BATTLE_IDLE, CAP_BATTLE_ON, CAP_BATTLE_DONE };

/* MN9Gm35Pawn (SubSeq_Gm35Gun): while Countershade hides in another room, the gun of Beck's room shoots from that
   side (GunRLCheck). Its MN9Shell_Gm35Muzzle sits 500 past the room's MN9StartActionVolume, at
   Min + 0.9 (Max - MinFireLocationZ). StateStay (StayTime 1), StateDrawAttackLine (2.5 s: every FireLineSpan a
   MN9Shell_Gm35ReflectLine(Short) leaves the muzzle; Gm35_AimingPlayer moves the muzzle to Beck's height first, for
   DrawAttackLineRate1 0.6 of the time), StateAttack (PreAttackTime 2.5, then MaxSetNum 3 sets of MaxFireNum 3
   MN9Shell_Gm35Bullet, AttackSpanTime 0.1 / SetSpanTime 0.8 apart), AfterAttackTime 2. Lines and bullets fly at
   2500 and bounce (ReflectType 2) off the level and the room's MN9Gm35Bits until they leave the fire range: shells
   from one muzzle height share one traced path, so the red line shows exactly where the bullets will go. */
enum { GUN_OFF, GUN_STAY, GUN_LINE, GUN_PRE, GUN_FIRE, GUN_AFTER };
enum { GUN_USE_BIT, GUN_AIMING_PLAYER };
/* MN9Gm35Bit.BitType: lit green by a line, searching (magenta, aiming at Beck) while he is near, off. */
enum { GUN_BIT_ON, GUN_BIT_SEARCH, GUN_BIT_OFF };
#define CAPITOL_GUNS 8
#define CAPITOL_GUN_BITS 8
#define CAPITOL_GUN_LINES 64
#define CAPITOL_GUN_PATHS 24
#define GUN_PATH_POINTS 40
#define CAPITOL_BLOCKING 64
#define GUN_SPEED 2500.0f
#define GUN_MARGIN 500.0f      /* InitFireLocation: the muzzle beyond the volume */
#define GUN_LINE_TIME 2.5f     /* DrawAttackLineTime */
#define GUN_LINE_WAIT 0.1f     /* MN9Shell_Bs08BulletLine.StateDefault: Sleep(0.1) before DefaultSpeed */
#define GUN_SHELL_RADIUS 3.0f
#define GUN_BIT_REACH (GUN_BIT_RADIUS + GUN_SHELL_RADIUS)
#define GUN_SHELL_LIFE 20.0f   /* MN9Shell_Gm35Bullet LifeSpan */
#define GUN_BIT_RADIUS 20.0f   /* MN9Gm35Bit CollisionCylinder */
#define GUN_BIT_SEARCH 500.0f  /* CheckPlayerRadius */
#define GUN_BIT_REACT 0.351f   /* Bs08bit_Reaction: 20 frames at 57 fps */
static const float GUN_LINE_SPAN[2] = {0.1f, 0.05f}; /* FireLineSpan per SetType */

typedef struct {
    float pos[2]; /* y, z */
    int type;
    float react;  /* StateCollisionReaction: seconds of Bs08bit_Reaction left */
} CapitolGunBit;

typedef struct {
    int set_type, room, bit_count;
    int from_right; /* bShootFromRight while Countershade is in no room */
    float y0, y1, min_z, max_z;
    CapitolGunBit bits[CAPITOL_GUN_BITS];
} CapitolGun;

/* A shell's flight from the room's edge: bounce points with the bit hit there (-1: the level), ends where it leaves
   the fire range or, sent at Beck (burst), at the next wall. */
typedef struct {
    int refs, count, burst;
    float key[3]; /* start y, z, direction */
    float pts[GUN_PATH_POINTS][2], len[GUN_PATH_POINTS];
    signed char bit[GUN_PATH_POINTS];
} CapitolGunPath;

typedef struct {
    int active, path, next; /* next: the first path point not yet passed */
    float wait, s;          /* s: distance flown */
} CapitolGunLine;

/* SubSeq_LaserNetStory: Shade's MS0006, Dyna's MS0007..MS0010, then InterpData_0. */
enum { NET_STORY_WAIT, NET_STORY_SHADE, NET_STORY_DYNA, NET_STORY_DYNA_LEAVE, NET_STORY_DONE };
#define CAPITOL_DYNA_NET_STOP 3.5f
#define CAPITOL_DYNA_DEPARTURE 3.0f
#define CAPITOL_DYNA_BITS 6
#define CAPITOL_DYNA_DISCHARGE 4.97f

typedef struct {
    CapitolDoor doors[CAPITOL_DOORS];
    int door_count;
    int door;        /* the door being passed, -1 */
    float door_time; /* 0..2 * CAPITOL_FADE + CAPITOL_HOLD */
    int room;        /* where Beck is (CAPITOL_*) */
    unsigned events;
    ShadeRoom shade_rooms[4];
    float boss_entry[3];
    int has_shade;
    CapitolShade shade;
    /* SubSeq_PlToBsRoomTelep: 0 idle, 1 PlayerDemo + Delay 2, 2 MS0012 open, 3 fading to the boss floor, 4 done */
    int transfer;
    float transfer_t;
    int message_busy; /* the mains: a stage message is open */
    int dyna_dialogue_busy, dyna_reveal_pending;
    /* SubSeq_StateTark's flags: Bs08HallFirstFlag, Bs08SerchFlag_1_AfterHall, LaserStartVitalOn_AfterHall,
       Bs08GmVital_AfterHall; LaserNetStoryFlag */
    int hall_first, search_told, laser_told, story_told, laser_story;
    int messages[6]; /* stage messages (MSxxxx ids) to open, from the last update */
    int message_count;
    int cue[SHADE_SE_COUNT], cues_ready;
    CapitolNet nets[CAPITOL_NETS];
    int net_count, nets_on, net_story, dyna_help; /* dyna_help: the mains, Power Plant cleared (IsStageCleared) */
    float net_story_t, dyna_pos[3], dyna_left, dyna_right, dyna_reveal;
    int dyna_room, dyna_telep, dyna_revealed;
    int dyna_fx_ready, dyna_beam[CAPITOL_DYNA_BITS];
    unsigned net_sounds; /* 1 omen, 2 death line (MN9Gm37Parent loop sounds) */
    unsigned net_playing; /* the net loops capitol_sounds has started */
    int net_cue[2];
    float battle_doors[2][2];
    int battle_door_count, battle_spawn_count, battle, battle_stage, battle_walls;
    CapitolBattleSpawn battle_spawns[CAPITOL_BATTLE_SPAWNS];
    int battle_enemy[CAPITOL_BATTLE_SPAWNS];
    float battle_t;
    float battle_door_t; /* since the battle's end opened the doors (Gm38_BossDoorOpen) */
    int gun, gun_dir, gun_set, gun_shot; /* gun_dir: +1 fires towards +Y (from the left) */
    int gun_shade;                       /* Countershade's CurrentRoom (CAPITOL_*) + 1 the guns were set for */
    float gun_t, gun_z, gun_next;
    unsigned gun_sounds; /* 1 line, 2 shot */
    CapitolGun guns[CAPITOL_GUNS];
    int gun_count, gun_index, gun_used; /* gun_used: bUseLine, its bits may search */
    CapitolGunLine gun_lines[CAPITOL_GUN_LINES];
    CapitolGunPath gun_paths[CAPITOL_GUN_PATHS];
    int gun_bullet[ENEMY_MAX_BULLETS], gun_bullet_next[ENEMY_MAX_BULLETS]; /* path + 1 of a gun bullet, 0 */
    float gun_bullet_s[ENEMY_MAX_BULLETS];
    int bit_sparks;                     /* bullets bounced off bits this frame (MN9Shell_Gm35Bullet RicochetTemplate) */
    float bit_spark[4][2];
    int fx_ready, sys_glow, sys_spark, sys_appear, sys_appear_fake, bit_glow[CAPITOL_GUN_BITS], shade_glow;
    float blocking[CAPITOL_BLOCKING][4]; /* blocking volumes: the shells fly through */
    int blocking_count;
} Capitol;

static inline void capitol_say(Capitol *c, int id) {
    if (c->message_count < 6) c->messages[c->message_count++] = id;
}

static inline int capitol_room_at(const Capitol *c, float y);
static inline int capitol_load(Capitol *c, const char *path) {
    memset(c, 0, sizeof(*c));
    c->door = -1;
    size_t size = 0;
    uint8_t *data = path ? (uint8_t *)file_read_all(path, &size) : NULL;
    if (!data) return 0;
    uint32_t version = 0, count = 0;
    if (size >= 12 && !memcmp(data, "MN9w", 4)) {
        memcpy(&version, data + 4, 4);
        memcpy(&count, data + 8, 4);
    }
    const size_t record = 4 + 6 * 4 + 4, rooms = 4 * (4 + 36) + 12;
    if (version < 2 || count > CAPITOL_DOORS || size < 12 + count * record + rooms) {
        free(data);
        return 0;
    }
    const uint8_t *p = data + 12;
    for (uint32_t k = 0; k < count; k++, p += record) {
        CapitolDoor *d = &c->doors[k];
        memcpy(&d->number, p, 4);
        memcpy(d->trigger, p + 4, 16);
        memcpy(d->to, p + 20, 8);
        memcpy(&d->room, p + 28, 4);
    }
    c->door_count = (int)count;
    for (int r = 0; r < 4; r++, p += 40) {
        uint32_t n;
        memcpy(&n, p, 4);
        c->shade_rooms[r].count = n > 3 ? 3 : (int)n;
        memcpy(c->shade_rooms[r].notes, p + 4, 36);
    }
    memcpy(c->boss_entry, p, 12);
    c->has_shade = 1;
    p += 12;
    uint32_t nets = 0;
    if (version >= 3 && p + 4 <= data + size) memcpy(&nets, p, 4), p += 4;
    for (uint32_t n = 0; n < nets && c->net_count < CAPITOL_NETS && p + 4 <= data + size; n++) {
        uint32_t parts;
        memcpy(&parts, p, 4);
        p += 4;
        if (p + (size_t)parts * 20 > data + size) break;
        CapitolNet *net = &c->nets[c->net_count++];
        for (uint32_t k = 0; k < parts; k++, p += 20) {
            if (net->count >= CAPITOL_NET_PARTS) continue;
            CapitolNetPart *part = &net->parts[net->count++];
            memcpy(&part->group, p, 4);
            memcpy(part->line, p + 4, 16);
        }
    }
    uint32_t doors = 0, spawns = 0;
    if (version >= 4 && p + 4 <= data + size) memcpy(&doors, p, 4), p += 4;
    for (uint32_t k = 0; k < doors && p + 8 <= data + size; k++, p += 8)
        if (c->battle_door_count < 2) memcpy(c->battle_doors[c->battle_door_count++], p, 8);
    if (version >= 4 && p + 4 <= data + size) memcpy(&spawns, p, 4), p += 4;
    for (uint32_t k = 0; k < spawns && p + 20 <= data + size; k++, p += 20) {
        if (c->battle_spawn_count >= CAPITOL_BATTLE_SPAWNS) continue;
        CapitolBattleSpawn *b = &c->battle_spawns[c->battle_spawn_count++];
        memcpy(&b->phase, p, 4);
        memcpy(&b->big, p + 4, 4);
        memcpy(b->pos, p + 8, 12);
    }
    uint32_t guns = 0;
    if (version >= 5 && p + 4 <= data + size) memcpy(&guns, p, 4), p += 4;
    for (uint32_t k = 0; k < guns && p + 24 <= data + size; k++) {
        const size_t head = version >= 6 ? 28 : 24;
        uint32_t bits;
        memcpy(&bits, p + head - 4, 4);
        if (p + head + (size_t)bits * 8 > data + size) break;
        if (c->gun_count < CAPITOL_GUNS) {
            CapitolGun *g = &c->guns[c->gun_count++];
            memcpy(&g->set_type, p, 4);
            g->from_right = 1;
            if (version >= 6) memcpy(&g->from_right, p + 4, 4);
            memcpy(&g->y0, p + head - 20, 16);
            g->bit_count = bits > CAPITOL_GUN_BITS ? CAPITOL_GUN_BITS : (int)bits;
            for (int b = 0; b < g->bit_count; b++) {
                memcpy(g->bits[b].pos, p + head + 8 * b, 8);
                g->bits[b].type = GUN_BIT_OFF;
                g->bits[b].react = 0.0f;
            }
        }
        p += head + (size_t)bits * 8;
    }
    uint32_t boxes = 0;
    if (version >= 5 && p + 4 <= data + size) memcpy(&boxes, p, 4), p += 4;
    if (boxes && p + (size_t)boxes * 16 <= data + size) {
        c->blocking_count = boxes > CAPITOL_BLOCKING ? CAPITOL_BLOCKING : (int)boxes;
        memcpy(c->blocking, p, (size_t)c->blocking_count * 16);
    }
    free(data);
    for (int n = 0; n < c->gun_count; n++)
        c->guns[n].room = capitol_room_at(c, (c->guns[n].y0 + c->guns[n].y1) * 0.5f);
    c->gun_index = -1;
    for (int n = 0; n < c->net_count; n++) {
        float y = 0;
        for (int k = 0; k < c->nets[n].count; k++) y += c->nets[n].parts[k].line[0];
        c->nets[n].room = c->nets[n].count ? capitol_room_at(c, y / (float)c->nets[n].count) : -1;
    }
    return 1;
}

/* Room of a point: the room or hall nearest to it among the doors' destinations, or the boss floor. */
static inline int capitol_room_at(const Capitol *c, float y) {
    if (c->has_shade && y > c->boss_entry[1] - 1000) return CAPITOL_BOSS_FLOOR;
    int best = -1;
    float best_d = 1e30f;
    for (int k = 0; k < c->door_count; k++) {
        const float d = fabsf(c->doors[k].to[0] - y);
        if (d < best_d) {
            best_d = d;
            best = c->doors[k].room;
        }
    }
    return best;
}

/* Sequence_5: PlayerRoom per room event (halls 0). */
static inline int capitol_shade_room(int room) {
    switch (room) {
    case CAPITOL_STATE_DINING: return 1;
    case CAPITOL_COLOR_ROOM: return 2;
    case CAPITOL_EAST_ROOM: return 3;
    case CAPITOL_ENTRANCE: return 4;
    default: return 0;
    }
}

static inline uint32_t capitol_rand(CapitolShade *s, uint32_t n) {
    s->rng = s->rng * 1664525u + 1013904223u;
    return n ? (s->rng >> 8) % n : 0;
}

static inline void capitol_shade_seed(CapitolShade *s, uint64_t seed) {
    s->rng = (uint32_t)seed ^ (uint32_t)(seed >> 32);
    if (!s->rng) s->rng = 0x8f0aU;
}

static inline void capitol_shade_state(CapitolShade *s, int state) {
    s->state = state;
    s->t = 0;
}

static inline void capitol_shade_clip(CapitolShade *s, const char *clip, int loop) {
    if (!s->clip || strcmp(s->clip, clip)) s->anim_t = 0;
    s->clip = clip;
    s->loop = loop;
}

static inline float capitol_shade_duration(const CapitolShade *s, const char *clip, float fallback) {
    const int index = s->model ? character_clip(s->model, clip) : -1;
    return index >= 0 ? character_clip_length(s->model, index) : fallback;
}

static inline void capitol_shade_fade(CapitolShade *s, float dt) {
    if (s->stealth_delay > 0) {
        const float wait = fminf(dt, s->stealth_delay);
        s->stealth_delay -= wait;
        dt -= wait;
    }
    static const float speed[3] = {20, 20, 5};
    while (dt > 0 && s->alpha_phase < 3) {
        const int group = s->alpha_target > 0 ? s->alpha_phase : 2 - s->alpha_phase;
        const float remaining = fabsf(s->alpha_target - s->part_alpha[group]) / speed[group];
        const float step = fminf(dt, remaining);
        s->part_alpha[group] += (s->alpha_target > 0 ? 1 : -1) * speed[group] * step;
        dt -= step;
        if (step >= remaining) {
            s->part_alpha[group] = s->alpha_target;
            s->alpha_phase++;
        }
    }
    s->alpha = fmaxf(s->part_alpha[0], fmaxf(s->part_alpha[1], s->part_alpha[2]));
}

/* Gm36 room loop: BossIdling -> StatePreparation (StartNoTimeStealth, SelectRoom). */
static inline void capitol_shade_reset(Capitol *c) {
    CapitolShade *s = &c->shade;
    const uint32_t rng = s->rng ? s->rng : 0x8f0aU;
    const Character *model = s->model;
    memset(s, 0, sizeof(*s));
    s->model = model;
    s->rng = rng;
    s->base_room[0] = 0;
    for (int r = 1; r < 5; r++) s->base_room[r] = SHADE_SELECT_ROOM_NUM;
    s->first_select = 1;
    s->face = -1;
    s->clip = "Bs08_StaySit";
    s->loop = 1;
    s->state = c->has_shade ? SHADE_PREPARATION : SHADE_OFF;
    s->player_room = capitol_shade_room(c->room);
}

/* MN9Gm36Pawn.MakeTable + SelectRoom. */
static inline void capitol_shade_select_room(CapitolShade *s) {
    int table[64], n = 0;
    if (s->first_select) {
        table[n++] = 2;
        s->first_select = 0;
    } else if (s->damage >= SHADE_LASER_DAMAGE && s->phase_after_laser < 2) {
        table[n++] = s->phase_after_laser++ == 0 ? 3 : 1;
    } else {
        for (int r = 1; r < 5; r++) {
            if ((r == 3 && s->damage < SHADE_LASER_DAMAGE) || (r == 4 && !s->fin_force_battle) ||
                r == s->current_room)
                continue;
            for (int k = 0; k < s->base_room[r] && n < 64; k++) table[n++] = r;
        }
    }
    if (!n) table[n++] = s->current_room == 1 ? 2 : 1;
    s->next_room = table[capitol_rand(s, (uint32_t)n)];
    if (2 < s->base_room[s->next_room]) s->base_room[s->next_room]--;
}

static inline void capitol_shade_kill_attack(CapitolShade *s) {
    if (s->line) s->sounds |= SHADE_SE_LINE_OFF;
    s->line = s->bit = 0;
    s->sets_left = s->bullets_left = 0;
}

static inline void capitol_shade_model(const CapitolShade *s, int decoy, float out[12]) {
    const float yaw = decoy ? s->decoy_yaw : s->yaw;
    const float *pos = decoy ? s->decoy_pos : s->pos;
    const float cosine = cosf(yaw), sine = sinf(yaw);
    const float model[12] = {cosine, sine, 0, -sine, cosine, 0, 0, 0, 1,
                             pos[0], pos[1], pos[2] - SHADE_HALF};
    memcpy(out, model, sizeof(model));
}

static inline AnimLayer capitol_shade_layer(const CapitolShade *s, const Character *model, int decoy) {
    if (decoy && s->state == SHADE_FIRE_BIT_HERALD)
        return (AnimLayer){character_clip(model, "Bs08_BitHerald"), s->t, 0};
    return (AnimLayer){character_clip(model, s->clip), s->anim_t, s->loop};
}

static inline void capitol_shade_muzzle(const CapitolShade *s, int decoy, float out[3]) {
    const float *pos = decoy ? s->decoy_pos : s->pos;
    if (s->model && s->model->bone_count <= 256 && s->clip) {
        float skin[256][12], model[12];
        const AnimLayer layer = capitol_shade_layer(s, s->model, decoy);
        if (layer.clip >= 0) {
            character_pose(s->model, NULL, &layer, 1, NULL, 0, 0, skin);
            capitol_shade_model(s, decoy, model);
            if (character_socket(s->model, "Fire", (const float (*)[12])skin, model, out)) return;
        }
    }
    out[0] = pos[0];
    out[1] = pos[1] + (decoy ? s->decoy_face : s->face) * 50;
    out[2] = pos[2] + 30;
}

static inline void capitol_shade_fire_point(const CapitolShade *s, float out[3]) {
    capitol_shade_muzzle(s, 0, out);
}

/* SubSeq_Bs08GmTelepRoom + SubSeq_Bs08GmTelepEndSet: teleport to a Note of NextRoom, CurrentRoom = NextRoom, then
   StatePreparation.Tick (bFinNextPreparation): visible at once in rooms 2 and 4, StateStaySit. */
static inline void capitol_shade_relocate(Capitol *c, float player_y) {
    CapitolShade *s = &c->shade;
    const ShadeRoom *room = &c->shade_rooms[s->next_room - 1];
    const int pick = room->count > 1 ? (int)capitol_rand(s, (uint32_t)room->count) : 0;
    const float *note = room->notes[pick];
    const int old_room = s->current_room;
    memcpy(s->pos, note, sizeof(s->pos));
    /* Normal is difficulty 0: NumShadow[0] = 0; only Hard / Hyper create the shadow. */
    s->decoy = 0;
    if (s->decoy) {
        int other = room->count > 2 ? (int)capitol_rand(s, (uint32_t)room->count - 1) : 0;
        if (other >= pick) other++;
        memcpy(s->decoy_pos, room->notes[other], sizeof(s->decoy_pos));
        s->decoy_face = s->decoy_pos[1] < player_y ? 1.0f : -1.0f;
        s->decoy_yaw = (s->decoy_face > 0 ? 130.0f : 230.0f) * 3.14159265f / 180.0f;
        s->decoy_flits = SHADE_DECOY_FLITS;
        s->decoy_flit_t = -1.0f;
    }
    s->current_room = s->next_room;
    if (s->init) {
        if (!s->search_flag) {
            s->search_flag = 1;
            if (s->player_room == old_room) capitol_say(c, 2);
        }
        if (s->player_room == old_room) c->events |= CAPITOL_EV_SEARCH;
    }
    s->init = 1;
    s->face = s->pos[1] < player_y ? 1.0f : -1.0f; /* StateStaySit.BeginState: SetFaceLR towards Beck */
    s->yaw = (s->face > 0 ? 130.0f : 230.0f) * 3.14159265f / 180.0f;
    const int front = s->current_room == 2 || s->current_room == 4;
    s->alpha = s->alpha_target = front ? 1.0f : 0.0f;
    for (int group = 0; group < 3; group++) s->part_alpha[group] = s->alpha;
    s->alpha_phase = 3;
    s->stealth_delay = 0;
    capitol_shade_clip(s, "Bs08_StaySit", 1);
    capitol_shade_state(s, SHADE_STAY_SIT);
}

/* MN9Gm36Pawn.StartStealth / EndStealth (the appear emitter and sound, alpha fades). */
static inline void capitol_shade_stealth(CapitolShade *s, int on) {
    s->alpha_target = on ? 0.0f : 1.0f;
    s->alpha_phase = 0;
    s->stealth_delay = SHADE_STEALTH_DELAY;
    s->sounds |= on ? SHADE_SE_HIDE : SHADE_SE_APPEAR;
}

static inline int capitol_shade_hittable(const CapitolShade *s) {
    return s->state > SHADE_STAY_SIT && s->state != SHADE_EVENT && s->alpha_target > 0.5f;
}

static inline void capitol_shade_box(const CapitolShade *s, float box[4]) {
    box[0] = s->pos[1] - SHADE_RADIUS;
    box[1] = s->pos[2] - SHADE_HALF;
    box[2] = s->pos[1] + SHADE_RADIUS;
    box[3] = s->pos[2] + SHADE_HALF;
}

static inline void capitol_shade_hurt(CapitolShade *s, float damage) {
    s->damage += damage;
    s->chain += damage;
    s->flash = .08f;
}

/* Beck's shots (HitController_Boss: buster x .5) and Mighty-form melee, only while he stands on the plane. */
static inline void capitol_shade_shots(CapitolShade *s, Player *player, float plane_x) {
    if (fabsf(s->pos[0] - plane_x) > 64.0f) return;
    float box[4];
    capitol_shade_box(s, box);
    const int hittable = capitol_shade_hittable(s);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!shot->active) { s->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (!hittable) continue;
        if (shot->kind != SHOT_BUSTER) {
            const int damage = player_shot_boss(player, index, box, 20.0f);
            /* Gm36 inherits the controller default for HAK_Spw03 (1.0); the arena overrides it to 0.3. */
            if (damage) capitol_shade_hurt(s, shot->kind == SHOT_BIT && !shot->ray ? damage : damage * .5f);
            continue;
        }
        if (!shot->swept || (s->shot_hits >> index & 1u)) continue;
        if (fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 || fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
            shot->pos[2] < box[1] - 20 || shot->pos[2] > box[3] + 20) continue;
        const int damage = player_shot_damage(shot);
        const float entry = shot->dir > 0 ? box[0] : box[2];
        if (shot->powered) {
            s->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(player, index, entry, shot->pos[2]);
        } else {
            shot->pos[1] = entry;
            player_shot_hit(player, index);
        }
        capitol_shade_hurt(s, damage * .5f);
    }
    float attack[4];
    if (hittable && !player->attack.boss_hit && player_attack_box(player, attack) && attack[0] <= box[2] &&
        attack[2] >= box[0] && attack[1] <= box[3] && attack[3] >= box[1]) {
        player->attack.boss_hit = 1;
        capitol_shade_hurt(s, player_attack_damage(player) * .5f);
        player_ray_tackle_bump(player);
    }
    if (hittable && player->y + 34 > box[0] && player->y - 34 < box[2] && player->z + 128 > box[1] &&
        player->z < box[3])
        player_hurt_combat(player, SHADE_CONTACT_DAMAGE, s->pos[1]);
}

/* MN9Gm36Pawn.SomethingUpdate: 1 sends Countershade back to StatePreparation. */
static inline int capitol_shade_something(Capitol *c) {
    CapitolShade *s = &c->shade;
    if (!s->start_laser && s->damage >= SHADE_LASER_DAMAGE) s->start_laser = 1;
    if (!s->start_event && s->damage >= SHADE_EVENT_DAMAGE) {
        s->start_event = 1;
        return 1;
    }
    if (s->state != SHADE_PREPARATION && s->state != SHADE_STAY_SIT && s->current_room != s->player_room) return 1;
    if (s->chain >= SHADE_MAX_CHAIN) { /* CheckCancelAttack */
        capitol_shade_stealth(s, 1);
        s->chain = 0;
        return 1;
    }
    return 0;
}

/* MN9Gm36Bit.UpdateMoveEndLocation: halfway to the camera between Beck and the bit's start, which projects onto
   the plane 10 % of the way from Countershade to Beck. */
static inline void capitol_shade_bit_end(CapitolShade *s, const Player *p, float plane_x) {
    s->bit_to[0] = s->camera[0] * 0.5f + plane_x * 0.05f + s->bit_from[0] * 0.45f;
    s->bit_to[1] = s->camera[1] * 0.5f + p->y * 0.05f + s->bit_from[1] * 0.45f;
    s->bit_to[2] = s->bit_from[2];
}

static inline void capitol_shade_fire_bit(CapitolShade *s, const Player *p, float plane_x) {
    memcpy(s->bit_from, s->pos, sizeof(s->bit_from));
    capitol_shade_bit_end(s, p, plane_x);
    for (int waypoint = 0; waypoint < 3; waypoint++) {
        float *point = s->bit_waypoints[waypoint];
        point[0] = s->bit_from[0] - 800 - waypoint * (1000.0f / 3);
        point[1] = s->bit_to[1];
        point[2] = s->bit_to[2];
        if (waypoint < 2) {
            const float range_y = 1000 - waypoint * 250, range_z = 500 - waypoint * 125;
            point[1] = s->bit_from[1] + capitol_rand(s, (uint32_t)range_y) - range_y * 0.5f;
            point[2] = s->bit_from[2] + capitol_rand(s, (uint32_t)range_z) - range_z * 0.25f;
        }
    }
    memcpy(s->bit_pos, s->bit_from, sizeof(s->bit_pos));
    s->bit_yaw = 3.14159265f * 0.5f + s->face * (1555.0f * 6.28318531f / 65536.0f);
    s->bit = 1;
    s->bit_t = 0;
    s->sounds |= SHADE_SE_BIT;
}

/* MN9Gm36PawnBase.CalcBodyAngle (UpdateRotForBit): 180 degrees (at the camera) turned by the angle to the bit, which
   hangs halfway to the camera (MN9Gm36Bit.UpdateMoveEndLocation). */
static inline void capitol_shade_body_angle(CapitolShade *s) {
    float local_fire[3] = {0};
    if (s->model && s->model->bone_count <= 256) {
        const AnimLayer layer = {character_clip(s->model, "Bs08_DepthShotStay"), 0, 1};
        if (layer.clip >= 0) {
            float skin[256][12];
            const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
            character_pose(s->model, NULL, &layer, 1, NULL, 0, 0, skin);
            character_socket(s->model, "Fire", (const float (*)[12])skin, identity, local_fire);
        }
    }
    for (int decoy = 0; decoy <= s->decoy; decoy++) {
        const float *pos = decoy ? s->decoy_pos : s->pos;
        const float delta_x = s->bit_to[0] - pos[0], delta_y = s->bit_to[1] - pos[1];
        const float length = hypotf(delta_x, delta_y);
        const float angle = atan2f(delta_y, delta_x);
        float yaw = angle - 1.57079633f + asinf(fminf(1, fmaxf(-1, local_fire[0] / fmaxf(length, 1))));
        if (yaw < 0) yaw += 6.28318531f;
        if (decoy) s->decoy_yaw = yaw;
        else s->yaw = yaw, s->body_angle = angle;
    }
}

static inline void capitol_shade_aim(CapitolShade *s, const Player *p, const Level *level) {
    s->line_end[0] = level->plane_x;
    s->line_end[1] = s->bit_to[1] + fminf(800, fmaxf(-800, p->y - s->bit_to[1]));
    s->line_end[2] = p->z + 64;
    float length = 0;
    for (int axis = 0; axis < 3; axis++) {
        s->line_dir[axis] = s->line_end[axis] - s->bit_to[axis];
        length += s->line_dir[axis] * s->line_dir[axis];
    }
    s->line_len = sqrtf(length);
    for (int axis = 0; axis < 3; axis++) s->line_dir[axis] /= fmaxf(s->line_len, 1);
}

static inline void capitol_shade_fire_bullet(CapitolShade *s, Enemies *enemies) {
    if (!enemies) return;
    float fire[3];
    capitol_shade_fire_point(s, fire);
    const int b = enemies_fire_depth(enemies, fire, s->bit_to, s->line_end, SHADE_BULLET_SPEED, SHADE_BULLET_DAMAGE);
    if (b >= 0) {
        enemies->bullets[b].radius = 15.0f;
        enemies->bullets[b].fx_kind = BULLET_FX_BS08;
    }
    s->sounds |= SHADE_SE_SHOT;
    capitol_shade_clip(s, "Bs08_DepthShotAttack", 0);
    s->anim_t = 0;
}

/* MN9Gm36Pawn.UpdateAttackSets: a shuffled bag of 1..3 sets. */
static inline int capitol_shade_attack_sets(CapitolShade *s) {
    if (s->bag_count < 1) {
        s->bag_count = 3;
        for (int k = 0; k < 3; k++) s->attack_bag[k] = k + 1;
    }
    const int lot = (int)capitol_rand(s, (uint32_t)s->bag_count);
    const int sets = s->attack_bag[lot];
    s->attack_bag[lot] = s->attack_bag[--s->bag_count];
    return sets;
}

/* StateEvent1.MovePlayerSide: beside Beck (the open side), facing him. */
static inline void capitol_shade_event_place(CapitolShade *s, const Player *p, const Level *level) {
    const float right = p->y + SHADE_EVENT_DISTANCE + 50.0f;
    const int blocked = fabsf(collide_side(&p->grid, level, p->z + 64.0f, p->y, right) - right) > 1.0f;
    s->pos[1] = blocked ? p->y - SHADE_EVENT_DISTANCE : p->y + SHADE_EVENT_DISTANCE;
    s->face = blocked ? 1.0f : -1.0f;
    s->pos[0] = level->plane_x;
    s->pos[2] = p->z + SHADE_HALF;
}

static inline void capitol_shade_update(Capitol *c, Player *p, const Level *level, Enemies *enemies, float dt) {
    CapitolShade *s = &c->shade;
    s->sounds = 0;
    if (s->state == SHADE_OFF) return;
    s->player_room = capitol_shade_room(c->room);
    s->anim_t += dt;
    s->flash = fmaxf(0, s->flash - dt);
    capitol_shade_fade(s, dt);
    if (s->bit) {
        const float previous = s->bit_t;
        s->bit_t += dt;
        if (previous < 0.9f && s->bit_t >= 0.9f) capitol_shade_bit_end(s, p, level->plane_x);
        const int leg = s->bit_t < 0.7f ? (int)(s->bit_t / (0.7f / 3)) : 3;
        const float *from = leg ? s->bit_waypoints[leg - 1] : s->bit_from;
        const float *to = leg < 3 ? s->bit_waypoints[leg] : s->bit_to;
        const float fraction = leg < 3 ? (s->bit_t - leg * (0.7f / 3)) / (0.7f / 3) :
                                        fmaxf(0, fminf(1, (s->bit_t - 0.9f) / 0.3f));
        for (int axis = 0; axis < 3; axis++)
            s->bit_pos[axis] = from[axis] + (to[axis] - from[axis]) * fraction * fraction;
    }
    if (s->state != SHADE_EVENT && s->state > SHADE_STAY_SIT) capitol_shade_shots(s, p, level->plane_x);
    s->t += dt;
    if (s->state > SHADE_STAY_SIT && s->state != SHADE_EVENT && capitol_shade_something(c)) {
        capitol_shade_kill_attack(s);
        if (s->alpha_target > 0) capitol_shade_stealth(s, 1);
        capitol_shade_state(s, SHADE_PREPARATION);
    }
    const int front = s->current_room == 2 || s->current_room == 4;
    switch (s->state) {
    case SHADE_PREPARATION:
        /* StatePreparation.BeginState: StartNoTimeStealth; bStartEvent -> StateEvent1. The Shadow is destroyed. */
        s->decoy = 0;
        s->alpha_target = 0;
        if (s->alpha > 0) break;
        if (s->start_event) {
            capitol_shade_event_place(s, p, level);
            capitol_shade_stealth(s, 0);
            capitol_shade_clip(s, "Bs08_Stay", 1);
            capitol_shade_state(s, SHADE_EVENT);
            break;
        }
        capitol_shade_select_room(s);
        capitol_shade_relocate(c, p->y);
        break;
    case SHADE_STAY_SIT:
        /* PlayerRoom changes with the room event at the teleport, still behind the black fade. */
        if (s->current_room == s->player_room) {
            s->chain = 0;
            capitol_shade_state(s, SHADE_PRE_ACTION);
        }
        break;
    case SHADE_PRE_ACTION:
        if (!front && s->t - dt < SHADE_PRE_ACTION_TIME * .7f && s->t >= SHADE_PRE_ACTION_TIME * .7f)
            capitol_shade_stealth(s, 0);
        if (s->t >= SHADE_PRE_ACTION_TIME) {
            capitol_shade_state(s, front ? SHADE_MOVE_FRONT : SHADE_FIRE_BIT_HERALD);
            if (front) {
                capitol_shade_clip(s, "Bs08_JumpSitHerald", 0);
            }
        }
        break;
    case SHADE_MOVE_FRONT: {
        /* StateMoveForFront: JumpSitHerald, StartStealth + jump, 0.7 s in the air, X = 0, EndStealth, landing. */
        const float herald = capitol_shade_duration(s, "Bs08_JumpSitHerald", 0.333f);
        const float takeoff = herald + capitol_shade_duration(s, "Bs08_JumpStart", 0.3f);
        const float air = takeoff + 0.7f;
        const float land = air + capitol_shade_duration(s, "Bs08_JumpLandingNormal", 0.5f);
        if (s->t - dt < herald && s->t >= herald) {
            capitol_shade_stealth(s, 1);
            s->sounds |= SHADE_SE_JUMP;
            capitol_shade_clip(s, "Bs08_JumpStart", 0);
        }
        if (s->t - dt < takeoff && s->t >= takeoff)
            capitol_shade_clip(s, "Bs08_JumpTop", 1);
        if (s->t - dt < air && s->t >= air) {
            s->pos[0] = level->plane_x;
            s->decoy_pos[0] = level->plane_x;
            capitol_shade_stealth(s, 0);
            s->sounds |= SHADE_SE_LAND;
            capitol_shade_clip(s, "Bs08_JumpLandingNormal", 0);
        }
        if (s->t >= land) {
            capitol_shade_state(s, SHADE_FIRE_BIT_HERALD);
        }
        break;
    }
    case SHADE_FIRE_BIT_HERALD:
        if (s->t >= SHADE_BEFORE_FIRE_BIT && strcmp(s->clip, "Bs08_BitHerald"))
            capitol_shade_clip(s, "Bs08_BitHerald", 0);
        if (s->t >= SHADE_BEFORE_FIRE_BIT + capitol_shade_duration(s, "Bs08_BitHerald", 0.567f)) {
            capitol_shade_fire_bit(s, p, level->plane_x);
            s->face = s->pos[1] < s->bit_to[1] ? 1.0f : -1.0f;
            s->decoy_face = s->decoy_pos[1] < s->bit_to[1] ? 1.0f : -1.0f;
            capitol_shade_clip(s, "Bs08_BitAttack", 0);
            capitol_shade_state(s, SHADE_FIRE_BIT);
        }
        break;
    case SHADE_FIRE_BIT:
        if (s->t >= capitol_shade_duration(s, "Bs08_BitAttack", 1.667f) && strcmp(s->clip, "Bs08_StaySit"))
            capitol_shade_clip(s, "Bs08_StaySit", 1);
        if (s->t >= capitol_shade_duration(s, "Bs08_BitAttack", 1.667f) + SHADE_FIRE_BIT_WAIT) {
            s->sounds |= SHADE_SE_SET_ARM;
            s->face = s->pos[1] < p->y ? 1.0f : -1.0f;
            capitol_shade_body_angle(s);
            capitol_shade_clip(s, "Bs08_DepthShotHerald", 0);
            capitol_shade_state(s, SHADE_ATTACK_HERALD);
        }
        break;
    case SHADE_ATTACK_HERALD:
        if (s->t >= SHADE_HERALD_TIME) {
            capitol_shade_aim(s, p, level);
            s->line = 1;
            s->line_t = 0;
            s->sounds |= SHADE_SE_LINE_ON;
            capitol_shade_state(s, SHADE_DRAW_LINE);
        }
        break;
    case SHADE_DRAW_LINE:
        capitol_shade_aim(s, p, level);
        s->line_t += dt;
        if (s->anim_t >= capitol_shade_duration(s, "Bs08_DepthShotHerald", 1.5f) && strcmp(s->clip, "Bs08_DepthShotStay"))
            capitol_shade_clip(s, "Bs08_DepthShotStay", 1);
        if (s->t >= SHADE_ATTACK_LINE_TIME) {
            s->line = 0;
            s->sounds |= SHADE_SE_LINE_OFF;
            s->sets_left = capitol_shade_attack_sets(s);
            s->bullets_left = SHADE_FIRE_NUM;
            s->fire_t = 0;
            capitol_shade_state(s, SHADE_ATTACK);
        }
        break;
    case SHADE_ATTACK:
        /* StateAttack: 3 shots 0.2 s apart per set, 0.6 s between sets. */
        s->fire_t -= dt;
        if (s->fire_t <= 0) {
            capitol_shade_fire_bullet(s, enemies);
            if (--s->bullets_left > 0) s->fire_t = SHADE_ATTACK_SPAN;
            else if (--s->sets_left > 0) {
                s->bullets_left = SHADE_FIRE_NUM;
                s->fire_t = SHADE_ATTACK_SPAN * 3;
            } else {
                capitol_shade_state(s, SHADE_AFTER_ATTACK);
            }
        }
        break;
    case SHADE_AFTER_ATTACK:
        if (s->anim_t >= capitol_shade_duration(s, "Bs08_DepthShotAttack", 0.8f) &&
            !strcmp(s->clip, "Bs08_DepthShotAttack"))
            capitol_shade_clip(s, "Bs08_DepthShotStay", 1);
        if (s->t >= SHADE_AFTER_ATTACK_TIME) {
            capitol_shade_clip(s, "Bs08_DepthShotReturnStart", 0);
            capitol_shade_state(s, SHADE_ATTACK_RETURN);
        }
        break;
    case SHADE_ATTACK_RETURN: {
        const float returning = capitol_shade_duration(s, "Bs08_DepthShotReturnStart", 1.333f);
        if (s->t - dt < returning && s->t >= returning) {
            s->bit = 0;
            capitol_shade_stealth(s, 1);
            capitol_shade_clip(s, "Bs08_DepthShotReturn", 0);
        }
        if (s->t >= returning && s->alpha <= 0) capitol_shade_state(s, SHADE_PREPARATION);
        break;
    }
    case SHADE_EVENT:
        s->face = s->pos[1] < p->y ? 1.0f : -1.0f;
        break;
    }
    /* MN9Gm36PawnBase.UpdateRotation: outside the attack (whose angle UpdateRotForBit set) the body turns to
       130 / 230 degrees, three-quarters towards the camera. */
    if (s->state < SHADE_FIRE_BIT || s->state > SHADE_ATTACK_RETURN) {
        const float target = (s->face > 0 ? 130.0f : 230.0f) * 3.14159265f / 180.0f;
        const float decoy = (s->decoy_face > 0 ? 130.0f : 230.0f) * 3.14159265f / 180.0f;
        s->yaw += (target - s->yaw) * fminf(1.0f, SHADE_TURN_RATE * dt);
        s->decoy_yaw += (decoy - s->decoy_yaw) * fminf(1.0f, SHADE_TURN_RATE * dt);
    }
    /* MN9Gm36PawnShadow.UpdateStealth / CheckTouchPlayer: a flicker once fully visible (MaxFlitNum times) and
       whenever Beck touches it. */
    if (s->decoy && s->alpha_target >= 1.0f && s->alpha_phase == 3) {
        const int touching = fabsf(p->y - s->decoy_pos[1]) < SHADE_RADIUS + 34.0f &&
                             fabsf(s->decoy_pos[0] - level->plane_x) < 64.0f && p->z + 128.0f > s->decoy_pos[2] - SHADE_HALF &&
                             p->z < s->decoy_pos[2] + SHADE_HALF;
        if (s->decoy_flit_t < 0 && (s->decoy_flits > 0 || touching)) {
            if (!touching) s->decoy_flits--;
            s->decoy_flit_t = 0;
        }
    }
    if (s->decoy_flit_t >= 0) {
        s->decoy_flit_t += dt;
        if (s->decoy_flit_t >= 1.4f / SHADE_DECOY_FLIT_SPEED) s->decoy_flit_t = -1.0f;
    }
}

/* The model's pose (Bs08_Body1, MeshOriginPoint bottom), 0 while invisible. */
static inline int capitol_shade_pose(const Capitol *c, const char **clip, float *time, int *loop, float *alpha,
                                     float model[12]) {
    const CapitolShade *s = &c->shade;
    if (s->state == SHADE_OFF || s->alpha <= 0.0f) return 0;
    *clip = s->clip;
    *time = s->anim_t;
    *loop = s->loop;
    *alpha = s->alpha;
    /* Skeletal meshes import with yaw -90: the model's +X faces along the body yaw. */
    capitol_shade_model(s, 0, model);
    return 1;
}

static inline float capitol_shade_flit(const CapitolShade *s) {
    float flit = 1.0f;
    if (s->decoy_flit_t >= 0) {
        const float u = s->decoy_flit_t * SHADE_DECOY_FLIT_SPEED;
        flit = u < 0.5f ? 1.0f - u : u < 1.0f ? u : u < 1.2f ? 2.0f - u : u - 0.4f;
    }
    return flit;
}

static inline void capitol_shade_opacity(const CapitolShade *s, int decoy, float out[4]) {
    out[0] = s->alpha;
    for (int group = 0; group < 3; group++) out[group + 1] = s->part_alpha[group];
    if (decoy) {
        const float flit = capitol_shade_flit(s);
        for (int group = 0; group < 4; group++) out[group] *= flit;
    }
}

static inline int capitol_shade_decoy(const Capitol *c, float model[12]) {
    const CapitolShade *s = &c->shade;
    if (!s->decoy || s->state == SHADE_OFF || s->alpha <= 0) return 0;
    capitol_shade_model(s, 1, model);
    return 1;
}

static inline int capitol_bit_pose(const Capitol *c, float model[12]) {
    const CapitolShade *s = &c->shade;
    if (!s->bit) return 0;
    const float cosine = cosf(s->bit_yaw), sine = sinf(s->bit_yaw);
    const float m[12] = {cosine, sine, 0, -sine, cosine, 0, 0, 0, 1,
                         s->bit_pos[0], s->bit_pos[1], s->bit_pos[2]};
    memcpy(model, m, sizeof(m));
    return 1;
}

#define CAPITOL_TARGET_DASHES 128

static inline int capitol_target_dashes(const float from[3], const float to[3], float time,
                                       float out[][2][3], int max) {
    float direction[3], length = 0;
    for (int axis = 0; axis < 3; axis++) {
        direction[axis] = to[axis] - from[axis];
        length += direction[axis] * direction[axis];
    }
    length = sqrtf(length);
    if (length < 0.001f) return 0;
    const float spacing = SHADE_LINE_SPEED * 0.1f, dash = spacing * 0.5f;
    const float phase = fmodf(fmaxf(time, 0) * SHADE_LINE_SPEED, spacing);
    int count = 0;
    for (float start = phase - spacing; start < length && count < max; start += spacing) {
        const float end = fminf(start + dash, length);
        if (end <= 0) continue;
        for (int axis = 0; axis < 3; axis++) {
            out[count][0][axis] = from[axis] + direction[axis] * fmaxf(start, 0) / length;
            out[count][1][axis] = from[axis] + direction[axis] * end / length;
        }
        count++;
    }
    return count;
}

static inline int capitol_shade_lines(const Capitol *c, float out[3][2][3]) {
    const CapitolShade *s = &c->shade;
    if (!s->line) return 0;
    const float travel = s->line_t * SHADE_LINE_SPEED;
    float fire[3], length = 0;
    capitol_shade_muzzle(s, 0, fire);
    for (int axis = 0; axis < 3; axis++) {
        const float delta = s->bit_to[axis] - fire[axis];
        length += delta * delta;
    }
    length = sqrtf(length);
    const float fraction = fminf(1, travel / fmaxf(length, 1));
    memcpy(out[0][0], fire, sizeof(fire));
    for (int axis = 0; axis < 3; axis++)
        out[0][1][axis] = fire[axis] + (s->bit_to[axis] - fire[axis]) * fraction;
    int count = 1;
    if (travel > length) {
        memcpy(out[count][0], s->bit_to, sizeof(s->bit_to));
        memcpy(out[count][1], s->line_end, sizeof(s->line_end));
        count++;
    }
    return count;
}

/* The stage (re)starts or Beck respawns: the room is found from where he stands. */
static inline void capitol_reset(Capitol *c, const Player *p) {
    c->door = -1;
    c->door_time = 0;
    c->room = c->door_count ? capitol_room_at(c, p->y) : CAPITOL_STATE_DINING;
    c->events = CAPITOL_EV_ROOM;
    if (c->room == CAPITOL_BOSS_FLOOR) c->events |= CAPITOL_EV_BOSS_FLOOR;
    c->transfer = c->room == CAPITOL_BOSS_FLOOR ? 4 : 0;
    c->transfer_t = 0;
    capitol_shade_reset(c);
    if (c->room == CAPITOL_BOSS_FLOOR) c->shade.state = SHADE_OFF;
}

static inline int capitol_dyna_visible(const Capitol *c) {
    return c->net_story == NET_STORY_DYNA || c->net_story == NET_STORY_DYNA_LEAVE;
}

static inline int capitol_locks_input(const Capitol *c) {
    return c->door >= 0 || (c->transfer > 0 && c->transfer < 4) || capitol_dyna_visible(c);
}

static inline void capitol_input(const Capitol *c, PlayerInput *in) {
    if (capitol_locks_input(c)) memset(in, 0, sizeof(*in));
}

static inline float capitol_fade(const Capitol *c) {
    float a = 0;
    if (c->door >= 0) {
        const float t = c->door_time;
        a = t < CAPITOL_FADE ? t / CAPITOL_FADE
            : t < CAPITOL_FADE + CAPITOL_HOLD ? 1.0f
                                              : fmaxf(0, (2 * CAPITOL_FADE + CAPITOL_HOLD - t) / CAPITOL_FADE);
    }
    if (c->transfer == 3) {
        const float t = c->transfer_t;
        a = fmaxf(a, t < CAPITOL_FADE ? t / CAPITOL_FADE
                     : t < CAPITOL_FADE + CAPITOL_HOLD ? 1.0f
                                                       : fmaxf(0, (2 * CAPITOL_FADE + CAPITOL_HOLD - t) / CAPITOL_FADE));
    }
    return a;
}

static inline int capitol_touching(const Player *p, const float box[4]) {
    return p->y + 34 > box[0] && p->y - 34 < box[2] && p->z + 128 > box[1] && p->z < box[3];
}

/* SeqAct_Teleport of Beck to a Note (cylinder centre), onto the floor below it. */
static inline void capitol_place(Player *p, const Level *level, float y, float z) {
    const float floor = collide_down(&p->grid, level, y, z + 32, z - 600);
    p->y = p->previous_y = y;
    p->z = p->previous_z = floor > COLLIDE_NO_GROUND / 2 ? floor : z - 64;
    p->vy = p->vz = 0;
    p->dashing = p->swoop = p->hang = 0;
    p->ladder = -1;
    memset(&p->attack, 0, sizeof(p->attack));
    player_add_event(p, PEV_WARP, p->y, p->z, level->plane_x);
}

/* SubSeq_PlToBsRoomTelep: bStartEvent -> PlayerDemo, Delay 2, MS0012 (EndPage0: BossNotifyState 1), EndMessage:
   fade, teleport to the boss floor, fade in, PlayerWaiting. */
static inline void capitol_transfer_update(Capitol *c, Player *p, const Level *level, float dt) {
    if (c->transfer == 0) {
        if (c->shade.state != SHADE_EVENT) return;
        c->transfer = 1;
        c->transfer_t = 0;
        c->events |= CAPITOL_EV_SEARCH_OFF;
    }
    if (c->transfer >= 4) return;
    p->demo = 1;
    p->vy = 0;
    c->transfer_t += dt;
    if (c->transfer == 1 && c->transfer_t >= SHADE_EVENT_WAIT) {
        c->transfer = 2;
        c->transfer_t = 0;
        capitol_say(c, 12);
    } else if (c->transfer == 2 && c->transfer_t > 0.5f && !c->message_busy) {
        c->transfer = 3;
        c->transfer_t = 0;
    } else if (c->transfer == 3) {
        if (c->transfer_t - dt < CAPITOL_FADE && c->transfer_t >= CAPITOL_FADE) {
            capitol_place(p, level, c->boss_entry[1], c->boss_entry[2]);
            c->room = CAPITOL_BOSS_FLOOR;
            c->shade.state = SHADE_OFF;
            capitol_shade_kill_attack(&c->shade);
            c->events |= CAPITOL_EV_ROOM | CAPITOL_EV_BOSS_FLOOR;
        }
        if (c->transfer_t >= 2 * CAPITOL_FADE + CAPITOL_HOLD) {
            c->transfer = 4;
            p->demo = 0;
        }
    }
}

/* MN9Gm37Manager.SwitchTimer / MN9Gm37Parent StateOmenLine (OmenTime) -> StateDeathLine (SearchPlayerForDeathLine:
    HAP_Kill). Segments of the net in Beck's room: passive wire, omen, or active line. */
static inline int capitol_net_lines(const Capitol *c, float out[][2][3], int *kind, int max, float plane_x) {
    int n = 0;
    for (int k = 0; k < c->net_count; k++) {
        const CapitolNet *net = &c->nets[k];
        if (!c->nets_on || net->off || net->room != c->room) continue;
        const int active = net->t >= NET_OMEN;
        for (int i = 0; i < net->count && n < max; i++) {
            const float *l = net->parts[i].line;
            out[n][0][0] = out[n][1][0] = plane_x;
            out[n][0][1] = l[0], out[n][0][2] = l[1], out[n][1][1] = l[2], out[n][1][2] = l[3];
            kind[n++] = net->parts[i].group != net->group || net->t >= NET_LIT ? NET_LINE_PASSIVE :
                        active ? NET_LINE_ACTIVE : NET_LINE_OMEN;
        }
    }
    return n;
}

static inline int capitol_net_arc(const float from[3], const float to[3], float time, int strand,
                                  float points[NET_ARC_POINTS][3]) {
    const float delta_y = to[1] - from[1], delta_z = to[2] - from[2];
    const float length = hypotf(delta_y, delta_z);
    if (length < 0.001f) return 0;
    const int segments = (int)fminf(NET_ARC_POINTS - 1, fmaxf(2, ceilf(length / 24.0f)));
    const uint32_t tick = (uint32_t)(fmaxf(time, 0) * 30);
    uint32_t noise = (uint32_t)(fabsf(from[1]) + fabsf(to[2])) ^ (tick * 747796405u) ^
                     ((uint32_t)strand * 2891336453u);
    for (int point = 0; point <= segments; point++) {
        noise = noise * 1664525u + 1013904223u;
        const float fraction = (float)point / segments;
        const float taper = fminf(1, fminf(fraction, 1 - fraction) * 12);
        const float displacement = ((float)(noise >> 8) / 16777215.0f * 2 - 1) *
                                   (strand ? 16.0f : 10.0f) * taper;
        points[point][0] = from[0] + (to[0] - from[0]) * fraction;
        points[point][1] = from[1] + delta_y * fraction - delta_z / length * displacement;
        points[point][2] = from[2] + delta_z * fraction + delta_y / length * displacement;
    }
    return segments + 1;
}

static inline int capitol_net_mesh(const float points[][2], int count, int kind,
                                   CapitolNetVertex out[NET_ARC_VERTICES]) {
    if (count < 2 || count > NET_ARC_POINTS) return 0;
    static const float widths[4] = {1.2f, 12.0f, 5.0f, 1.8f};
    static const uint32_t colors[4] = {0xff19151au, 0x20ff00dcu, 0x90ff00ebu, 0xefff6effu};

    static const int corners[6] = {0, 1, 2, 2, 1, 3};
    const int layers = kind == NET_LINE_PASSIVE ? 1 : kind == NET_LINE_OMEN ? 2 : 4;
    int vertices = 0;
    for (int layer = 0; layer < layers; layer++) {
        const float width = kind == NET_LINE_OMEN && layer ? 1.0f : widths[layer];
        const uint32_t color = kind == NET_LINE_OMEN && layer ? 0x70d050c0u : colors[layer];
        const int segments = layer ? count - 1 : 1;
        for (int segment = 0; segment < segments; segment++) {
            const float *start = points[layer ? segment : 0];
            const float *end = points[layer ? segment + 1 : count - 1];
            const float delta_x = end[0] - start[0], delta_y = end[1] - start[1];
            const float length = hypotf(delta_x, delta_y);
            if (length < 0.001f) continue;
            const float normal_x = -delta_y / length * width * 0.5f;
            const float normal_y = delta_x / length * width * 0.5f;
            for (int vertex = 0; vertex < 6; vertex++) {
                const int corner = corners[vertex];
                const float *point = corner >= 2 ? end : start;
                const float side = corner & 1 ? -1.0f : 1.0f;
                out[vertices++] = (CapitolNetVertex){{point[0] + normal_x * side,
                                                     point[1] + normal_y * side}, color};
            }
        }
    }
    return vertices;
}

static inline int capitol_segment_hits(const float l[4], const float box[4]) {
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

static inline void capitol_nets_update(Capitol *c, Player *p, const Level *level, float dt) {
    (void)level;
    c->net_sounds = 0;
    if (!c->nets_on && c->shade.start_laser) c->nets_on = 1; /* SubSeq_Gm37LaserNet polls StartLaserFlag */
    if (!c->nets_on) return;
    const float box[4] = {p->y - 34, p->z, p->y + 34, p->z + (p->crouch ? 60.0f : 128.0f)};
    for (int k = 0; k < c->net_count; k++) {
        CapitolNet *net = &c->nets[k];
        if (net->off) continue;
        net->t += dt;
        if (net->t >= NET_LIT + NET_STAY) {
            net->t -= NET_LIT + NET_STAY;
            net->group ^= 1;
        }
        if (net->room != c->room || net->t >= NET_LIT) continue;
        int lit = 0;
        for (int i = 0; i < net->count; i++) lit |= net->parts[i].group == net->group;
        if (!lit) continue;
        c->net_sounds |= net->t < NET_OMEN ? 1u : 2u;
        if (net->t < NET_OMEN || p->dead_time > 0 || p->hidden || p->demo) continue;
        for (int i = 0; i < net->count; i++)
            if (net->parts[i].group == net->group && capitol_segment_hits(net->parts[i].line, box)) {
                player_hurt(p, NET_DAMAGE, (net->parts[i].line[0] + net->parts[i].line[2]) * 0.5f);
                return;
            }
    }
}

/* SubSeq_Bs03DemoTelep: the R/L spawn Notes also bound StateStay_Homing's Y movement.
   TelepNo 9, 13 and 0 send the respective *TelepR event (RLFlag = true). */
static inline void capitol_dyna_start(Capitol *c) {
    static const struct { float left, right; int from_right; } rooms[3] = {
        {20324.146f, 23222.459f, 9},    /* Color Room: Note_76 / Note_75 */
        {41728.215f, 43721.270f, 13},   /* East Room: Note_78 / Note_77 */
        {61030.875f, 62085.238f, 0}     /* Entrance: Note_25 / Note_3 */
    };
    const int room = (c->dyna_room - CAPITOL_COLOR_ROOM) / 2;
    c->dyna_left = rooms[room].left;
    c->dyna_right = rooms[room].right;
    c->dyna_pos[0] = -1621.409f;
    c->dyna_pos[1] = c->dyna_telep == rooms[room].from_right ? c->dyna_right : c->dyna_left;
    c->dyna_pos[2] = 2828.865f;
    c->net_story = NET_STORY_DYNA;
    c->net_story_t = 0;
    c->dyna_reveal = 0;
    c->dyna_revealed = 0;
}

static inline void capitol_net_story(Capitol *c, Player *p, const Level *level, float dt) {
    if (c->net_story == NET_STORY_WAIT) {
        const int room = c->room;
        if (c->door < 0 || !c->shade.start_laser || c->door_time < CAPITOL_FADE ||
            (room != CAPITOL_COLOR_ROOM && room != CAPITOL_EAST_ROOM && room != CAPITOL_ENTRANCE))
            return;
        c->dyna_room = room;
        c->dyna_telep = c->doors[c->door].number;
        c->net_story = NET_STORY_SHADE;
        c->net_story_t = 0;
        capitol_say(c, 6);
        return;
    }
    if (c->net_story == NET_STORY_DONE) return;
    const float previous = c->net_story_t;
    c->net_story_t += dt;
    if (c->net_story == NET_STORY_SHADE) {
        if (c->net_story_t < 0.5f || c->message_busy) return;
        if (c->dyna_help && c->room == c->dyna_room) {
            capitol_dyna_start(c);
            for (int id = 7; id <= 10; id++) capitol_say(c, id);
            p->demo = 1;
        } else {
            c->net_story = NET_STORY_DONE;
        }
        return;
    }
    p->demo = 1;
    if (c->net_story == NET_STORY_DYNA_LEAVE) {
        if (c->net_story_t >= CAPITOL_DYNA_DEPARTURE) {
            c->net_story = NET_STORY_DONE;
            c->laser_story = 1;
            p->demo = 0;
        }
        return;
    }
    if (previous < CAPITOL_DYNA_NET_STOP && c->net_story_t >= CAPITOL_DYNA_NET_STOP)
        for (int k = 0; k < c->net_count; k++)
            if (c->nets[k].room == c->dyna_room) c->nets[k].off = 1;
    if (!c->dyna_reveal_pending) c->dyna_reveal += dt; /* MS0009 EndMessage -> Delay_1 */
    if ((c->net_story_t >= 2.1f && c->net_story_t < 3.1f) || c->net_story_t >= 9.0f) {
        const float target[3] = {level->plane_x - 600.0f, p->y, p->z + 220.0f};
        const float gain = fminf(1, 0.04f * 60 * dt);
        for (int i = 0; i < 3; i++) c->dyna_pos[i] += (target[i] - c->dyna_pos[i]) * gain;
        c->dyna_pos[1] = fmaxf(c->dyna_left, fminf(c->dyna_right, c->dyna_pos[1]));
    }
    if (!c->dyna_dialogue_busy && c->door < 0 && c->net_story_t >= CAPITOL_DYNA_NET_STOP) {
        c->net_story = NET_STORY_DYNA_LEAVE;
        c->net_story_t = 0;
    }
}

static inline int capitol_dyna_pose(const Capitol *c, const char **clip, float *time, int *loop, float out[12]) {
    if (!capitol_dyna_visible(c)) return 0;
    const float t = c->net_story_t, diagonal = 0.70710678f; /* Pawn yaw 24576, mesh yaw offset -16384 */
    const float model[12] = {diagonal, diagonal, 0, -diagonal, diagonal, 0, 0, 0, 1,
                             c->dyna_pos[0], c->dyna_pos[1], c->dyna_pos[2] - 110.0f};
    memcpy(out, model, sizeof(model));
    if (c->net_story == NET_STORY_DYNA_LEAVE) {
        /* InterpData_0: CurveAuto from zero to local (0, 1072, 2448), with zero end tangents. */
        const float a = fminf(t / CAPITOL_DYNA_DEPARTURE, 1), f = a * a * (3 - 2 * a);
        out[9] -= f * 1072 * diagonal;
        out[10] -= f * 1072 * diagonal;
        out[11] += f * 2448;
        *clip = "Bs03_Move", *time = t, *loop = 1;
        return 1;
    }
    /* Bs03_DemoType_WhiteHouse's stay, bit open, move, homing, attack and discharge actions. */
    static const struct { float t; const char *clip; int loop; } poses[] = {
        {0, "Bs03_Stay", 1}, {0.1f, "Bs03_BitHerald", 0}, {0.35f, "Bs03_Bit", 0},
        {1.1f, "Bs03_Move", 1}, {2.1f, "Bs03_Stay", 1}, {3.4f, "Bs03_BitAttackHerald", 0},
        {3.8f, "Bs03_BitAttackStart", 0}, {4.5f, "Bs03_SuctionStart", 0}, {4.75f, "Bs03_DischargeHerald", 0},
        {4.9f, "Bs03_DischargeStart", 0}, {CAPITOL_DYNA_DISCHARGE, "Bs03_Discharge", 1},
        {CAPITOL_DYNA_DISCHARGE + 1, "Bs03_DischargeEnd", 0}, {7.34f, "Bs03_Stay", 1}
    };
    unsigned i = 0;
    while (i + 1 < sizeof(poses) / sizeof(*poses) && t >= poses[i + 1].t) i++;
    *clip = poses[i].clip, *time = t - poses[i].t, *loop = poses[i].loop;
    return 1;
}

static inline int capitol_dyna_bit(const Capitol *c, int i, float out[12]) {
    const float t = c->net_story_t;
    if (c->net_story != NET_STORY_DYNA || t < 0.1f || t >= CAPITOL_DYNA_DISCHARGE + 1 || i >= CAPITOL_DYNA_BITS)
        return 0;
    const float a = 6.2831853f * i / CAPITOL_DYNA_BITS;
    const float orbit = a + t * 1.5707963f;
    float r = 180, y = cosf(orbit), z = sinf(orbit);
    if (t >= 3.1f && t < 3.5f) r *= fmaxf(0, 1 - (t - 3.1f) / 0.3f);
    if (t >= 3.5f) {
        const float f = fminf(1, (t - 3.5f) / 0.3f);
        r = 180 * f * (2 - f) + 2000 * fmaxf(0, t - 3.8f);
        y = -sinf(a), z = cosf(a);
    }
    const float model[12] = {0, 1, 0, -1, 0, 0, 0, 0, 1,
                             c->dyna_pos[0], c->dyna_pos[1] + r * y, c->dyna_pos[2] + r * z};
    memcpy(out, model, sizeof(model));
    return 1;
}

/* The cameo's MN9Shell_Bs03SparkBeam has no HitAttack. These are render effects, not enemy projectiles. */
static inline void capitol_dyna_beams(Capitol *c, EffectWorld *w, const float *head) {
    if (!c->dyna_fx_ready) {
        if (!head) return;
        for (int i = 0; i < CAPITOL_DYNA_BITS; i++) c->dyna_beam[i] = -1;
        c->dyna_fx_ready = 1;
    }
    const int show = head && c->net_story_t >= CAPITOL_DYNA_DISCHARGE;
    for (int i = 0; i < CAPITOL_DYNA_BITS; i++) {
        float bit[12];
        if (!show || !capitol_dyna_bit(c, i, bit)) {
            fx_kill(w, c->dyna_beam[i]);
            c->dyna_beam[i] = -1;
            continue;
        }
        if (!fx_alive(w, c->dyna_beam[i]))
            c->dyna_beam[i] = fx_spawn_projectile(w, effects_find(w->lib, "bs03_rays"), head);
        fx_move(w, c->dyna_beam[i], head);
        fx_set_beam_z(w, c->dyna_beam[i], head, bit + 9, 800.0f);
    }
}

static inline void capitol_battle_walls(Capitol *c, Crates *crates, CollisionGrid *grid) {
    float walls[2][4];
    int n = 0;
    for (int k = 0; c->battle == CAP_BATTLE_ON && k < c->battle_door_count; k++) {
        const float y = c->battle_doors[k][0], z = c->battle_doors[k][1];
        const float wall[4] = {y - 32.0f, z - 16.0f, y + 32.0f, z + 584.0f};
        memcpy(walls[n++], wall, sizeof(wall));
    }
    if (crates) crates_set_walls(crates, grid, n ? (const float (*)[4])walls : NULL, n);
    c->battle_walls = n;
}

/* ModifyProperty bActive: the phase's Zk32 jump in from the background (StateStay -> StateApproachHerald). */
static inline void capitol_battle_activate(Capitol *c, Enemies *enemies, int phase) {
    for (int k = 0; k < c->battle_spawn_count; k++) {
        const int i = c->battle_enemy[k];
        if (c->battle_spawns[k].phase == phase && i >= 0 && enemies->e[i].alive) enemies->e[i].start_move = 1;
    }
}

static inline int capitol_battle_alive(const Capitol *c, const Enemies *enemies, int first, int last) {
    for (int k = 0; k < c->battle_spawn_count; k++) {
        const int i = c->battle_enemy[k], ph = c->battle_spawns[k].phase;
        if (ph >= first && ph <= last && i >= 0 && enemies->e[i].alive && enemies->e[i].type == ENEMY_ZK32) return 1;
    }
    return 0;
}

/* MN9Gm38Pawn_0 / _1, the Entrance's doors: shut (Gm38_BossDoorOpen at 0) until the battle's end sets bOpen, open
   once Bs08_Gm has bFinForceBattle. Slot k is door k within 2500 of the camera; 0 = nothing to draw. */
static inline int capitol_door_pose(const Capitol *c, float camera_y, int k, float door_len, float *time,
                                    float model[12]) {
    if (k >= c->battle_door_count || fabsf(c->battle_doors[k][0] - camera_y) > 2500.0f) return 0;
    const float open = fmaxf(door_len - 1e-4f, 0.0f);
    *time = c->battle == CAP_BATTLE_DONE ? fminf(c->battle_door_t, open) : c->shade.fin_force_battle ? open : 0.0f;
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.0f, c->battle_doors[k][0], c->battle_doors[k][1]};
    memcpy(model, m, sizeof(m));
    return 1;
}

static inline void capitol_battle_update(Capitol *c, const Player *p, const Level *level, Enemies *enemies,
                                         Crates *crates, float dt) {
    if (c->battle == CAP_BATTLE_IDLE) {
        if (c->door < 0 || c->room != CAPITOL_ENTRANCE || c->door_time < CAPITOL_FADE || c->shade.fin_force_battle ||
            !c->battle_spawn_count)
            return;
        c->battle = CAP_BATTLE_ON;
        c->battle_stage = 0;
        c->battle_t = 0;
        for (int k = 0; k < c->battle_spawn_count; k++) { /* SubSeq_CreateEnemy */
            const CapitolBattleSpawn *b = &c->battle_spawns[k];
            const int i = enemies_spawn_plain(enemies, ENEMY_ZK32, b->pos[1], b->pos[2], -1, p);
            c->battle_enemy[k] = i;
            if (i < 0) continue;
            Enemy *e = &enemies->e[i];
            e->x = b->pos[0] - level->plane_x;
            e->variant = b->big ? 4 : 3;
            e->head = 1 + (k & 3);
            e->story = 0;
        }
        capitol_battle_walls(c, crates, (CollisionGrid *)&p->grid);
        return;
    }
    if (c->battle == CAP_BATTLE_DONE) c->battle_door_t += dt;
    if (c->battle != CAP_BATTLE_ON) return;
    c->battle_t += dt;
    switch (c->battle_stage) {
    case 0: /* SeqAct_Delay 0.1, then ForcedBattle_0 */
        if (c->battle_t >= 0.1f) capitol_battle_activate(c, enemies, 0), c->battle_stage = 1, c->battle_t = 0;
        break;
    case 1:
        if (c->battle_t >= 4.0f) capitol_battle_activate(c, enemies, 1), c->battle_stage = 2;
        break;
    case 2:
        if (!capitol_battle_alive(c, enemies, 0, 1)) capitol_battle_activate(c, enemies, 2), c->battle_stage = 3, c->battle_t = 0;
        break;
    case 3:
        if (c->battle_t >= 2.0f) capitol_battle_activate(c, enemies, 3), c->battle_stage = 4;
        break;
    case 4:
        if (!capitol_battle_alive(c, enemies, 2, 3)) {
            for (int ph = 4; ph <= 6; ph++) capitol_battle_activate(c, enemies, ph);
            c->battle_stage = 5;
        }
        break;
    default:
        if (!capitol_battle_alive(c, enemies, 4, 6)) {
            c->battle = CAP_BATTLE_DONE;
            c->battle_door_t = 0;
            c->events |= CAPITOL_EV_DOORS_OPEN;
            c->shade.fin_force_battle = 1;
            capitol_battle_walls(c, crates, (CollisionGrid *)&p->grid);
        }
        break;
    }
}

/* MN9Shell_Bs08BulletLine.CalcReflectionForWall (ReflectType 2): the normal snapped to its main axis; mirror, except
   that the first reflection off a side leaves at 45 degrees upwards. */
static inline void capitol_gun_reflect(float d[2], const float normal[2], int *reflections) {
    if (*reflections == 0 && normal[1] == 0.0f) {
        d[0] = normal[0] * 0.70710678f;
        d[1] = 0.70710678f;
    } else {
        const float k = 2.0f * (d[0] * normal[0] + d[1] * normal[1]);
        d[0] -= k * normal[0];
        d[1] -= k * normal[1];
    }
    (*reflections)++;
}

static inline void capitol_snap_normal(float ny, float nz, const float d[2], float normal[2]) {
    if (fabsf(ny) > fabsf(nz)) {
        normal[0] = ny < 0 ? -1.0f : 1.0f;
        normal[1] = 0;
    } else if (fabsf(nz) > fabsf(ny)) {
        normal[0] = 0;
        normal[1] = nz < 0 ? -1.0f : 1.0f;
    } else {
        const float length = fmaxf(hypotf(ny, nz), 1e-6f);
        normal[0] = ny / length;
        normal[1] = nz / length;
    }
    if (normal[0] * d[0] + normal[1] * d[1] > 0) normal[0] = -normal[0], normal[1] = -normal[1];
}

/* A point on a face of a blocking volume (the shells pass them). */
static inline int capitol_on_blocking(const Capitol *c, float y, float z) {
    for (int k = 0; k < c->blocking_count; k++) {
        const float *b = c->blocking[k];
        if (y < b[0] - 0.5f || y > b[2] + 0.5f || z < b[1] - 0.5f || z > b[3] + 0.5f) continue;
        if (fabsf(y - b[0]) < 0.5f || fabsf(y - b[2]) < 0.5f || fabsf(z - b[1]) < 0.5f || fabsf(z - b[3]) < 0.5f)
            return 1;
    }
    return 0;
}

static inline float capitol_gun_segment(const float segment[4], const float position[2], const float direction[2],
                                         float limit, float normal[2]) {
    const float axes[3][2] = {{1, 0}, {0, 1}, {segment[1] - segment[3], segment[2] - segment[0]}};
    float enter = -1e30f, leave = limit;
    for (int axis = 0; axis < 3; axis++) {
        const float *basis = axes[axis];
        const float start = segment[0] * basis[0] + segment[1] * basis[1];
        const float end = segment[2] * basis[0] + segment[3] * basis[1];
        const float extent = GUN_SHELL_RADIUS * (fabsf(basis[0]) + fabsf(basis[1]));
        const float low = fminf(start, end) - extent, high = fmaxf(start, end) + extent;
        const float origin = position[0] * basis[0] + position[1] * basis[1];
        const float velocity = direction[0] * basis[0] + direction[1] * basis[1];
        if (fabsf(velocity) < 1e-6f) {
            if (origin < low || origin > high) return limit;
            continue;
        }
        const float first = (low - origin) / velocity, last = (high - origin) / velocity;
        const float near = fminf(first, last), far = fmaxf(first, last);
        if (near > enter) {
            enter = near;
            capitol_snap_normal(basis[0], basis[1], direction, normal);
        }
        leave = fminf(leave, far);
        if (enter > leave) return limit;
    }
    return enter > 0.5f && enter < limit ? enter : limit;
}

/* The nearest hit along p + t d, t in (0, tmax): returns t (tmax: none), the snapped normal, what was hit (-2 a
    collision segment, k >= 0 bit k) and the segment. */
static inline float capitol_gun_ray(const Capitol *c, const CapitolGun *g, const Level *lv, const float p[2],
                                    const float d[2], float tmax, int skip_seg, int skip_bit, int bits, float normal[2],
                                    int *what, int *seg) {
    float best = tmax;
    *what = -1;
    const float ry0 = fminf(p[0], p[0] + d[0] * tmax), ry1 = fmaxf(p[0], p[0] + d[0] * tmax);
    const float rz0 = fminf(p[1], p[1] + d[1] * tmax), rz1 = fmaxf(p[1], p[1] + d[1] * tmax);
    for (uint32_t i = 0; i < lv->segment_count; i++) {
        const float *q = lv->segments[i];
        if ((int)i == skip_seg || fmaxf(q[0], q[2]) < ry0 - GUN_SHELL_RADIUS || fminf(q[0], q[2]) > ry1 + GUN_SHELL_RADIUS ||
            fmaxf(q[1], q[3]) < rz0 - GUN_SHELL_RADIUS || fminf(q[1], q[3]) > rz1 + GUN_SHELL_RADIUS)
            continue;
        float hit_normal[2] = {0};
        const float t = capitol_gun_segment(q, p, d, best, hit_normal);
        if (t >= best) continue;
        const float contact_y = fminf(fmaxf(p[0] + d[0] * t, fminf(q[0], q[2])), fmaxf(q[0], q[2]));
        const float contact_z = fminf(fmaxf(p[1] + d[1] * t, fminf(q[1], q[3])), fmaxf(q[1], q[3]));
        if (capitol_on_blocking(c, contact_y, contact_z)) continue;
        best = t;
        *what = -2;
        *seg = (int)i;
        normal[0] = hit_normal[0];
        normal[1] = hit_normal[1];
    }
    for (int k = 0; bits && k < g->bit_count; k++) {
        if (k == skip_bit) continue;
        const float *b = g->bits[k].pos;
        float t0 = -1e30f, t1 = 1e30f;
        int axis = 1;
        for (int a = 1; a >= 0; a--) {
            const float lo = b[a] - GUN_BIT_REACH, hi = b[a] + GUN_BIT_REACH;
            if (fabsf(d[a]) < 1e-6f) {
                if (p[a] < lo || p[a] > hi) t0 = 1e30f;
                continue;
            }
            float ta = (lo - p[a]) / d[a], tb = (hi - p[a]) / d[a];
            if (ta > tb) { const float x = ta; ta = tb; tb = x; }
            if (ta > t0) t0 = ta, axis = a;
            if (tb < t1) t1 = tb;
        }
        if (t0 > t1 || t0 <= 0.0f || t0 >= best) continue;
        best = t0;
        *what = k;
        capitol_snap_normal(axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, d, normal);
    }
    return *what == -2 ? fmaxf(0, best - fminf(fmaxf(0.1f * tmax, 0.1f), 4.0f)) : best;
}

/* Traces a shell's flight. to_wall: sent at Beck (bTouchAssaultBit), it ends at the first wall and passes the
   bits. */
static inline void capitol_gun_trace(const Capitol *c, const CapitolGun *g, const Level *lv, CapitolGunPath *path,
                                     float y, float z, float dy, float dz, int to_wall) {
    float p[2] = {y, z}, d[2] = {dy, dz};
    const float dl = sqrtf(dy * dy + dz * dz);
    if (dl < 1e-6f) d[0] = 1, d[1] = 0;
    else d[0] /= dl, d[1] /= dl;
    int reflections = 0, skip_seg = -1, skip_bit = -1;
    float total = 0, budget = GUN_SHELL_LIFE * GUN_SPEED;
    path->count = 1;
    path->burst = 0;
    path->pts[0][0] = y, path->pts[0][1] = z, path->len[0] = 0, path->bit[0] = -1;
    while (path->count < GUN_PATH_POINTS) {
        const float limit = d[0] > 0 ? g->y1 + GUN_MARGIN : g->y0 - GUN_MARGIN;
        float tmax = fabsf(d[0]) > 1e-6f ? (limit - p[0]) / d[0] : budget;
        tmax = fminf(fmaxf(tmax, 0.0f), budget - total);
        float normal[2];
        int what, seg = -1;
        const float t = capitol_gun_ray(c, g, lv, p, d, tmax, skip_seg, skip_bit, !to_wall, normal, &what, &seg);
        const int n = path->count++;
        p[0] += d[0] * t, p[1] += d[1] * t, total += t;
        path->pts[n][0] = p[0], path->pts[n][1] = p[1], path->len[n] = total;
        path->bit[n] = (signed char)(what >= 0 ? what : -1);
        if (what == -1) return;
        if (to_wall && what == -2) {
            path->burst = 1;
            return;
        }
        capitol_gun_reflect(d, normal, &reflections);
        skip_seg = what == -2 ? seg : -1;
        if (what >= 0) skip_bit = what;
    }
}

/* The shared path from (y, z) in direction dy (a straight shot from the muzzle), or a fresh one (unique: a bullet
   sent at Beck); -1 when the pool is full. */
static inline int capitol_gun_path(Capitol *c, const CapitolGun *g, const Level *lv, float y, float z, float dy,
                                   float dz, int unique) {
    int free_slot = -1;
    for (int k = 0; k < CAPITOL_GUN_PATHS; k++) {
        CapitolGunPath *q = &c->gun_paths[k];
        if (!q->refs) {
            if (free_slot < 0) free_slot = k;
            continue;
        }
        if (!unique && !q->burst && q->key[0] == y && q->key[1] == z && q->key[2] == dy) {
            q->refs++;
            return k;
        }
    }
    if (free_slot < 0) return -1;
    CapitolGunPath *q = &c->gun_paths[free_slot];
    capitol_gun_trace(c, g, lv, q, y, z, dy, dz, unique);
    q->key[0] = y, q->key[1] = z, q->key[2] = unique ? 0.0f : dy;
    q->refs = 1;
    return free_slot;
}

static inline void capitol_gun_release(Capitol *c, int path) {
    if (path >= 0 && path < CAPITOL_GUN_PATHS && c->gun_paths[path].refs > 0) c->gun_paths[path].refs--;
}

/* Position (y, z) and unit direction at distance s along a path. */
static inline void capitol_gun_point(const CapitolGunPath *q, float s, float pos[2], float dir[2]) {
    int i = 0;
    while (i + 2 < q->count && q->len[i + 1] <= s) i++;
    const float dy = q->pts[i + 1][0] - q->pts[i][0], dz = q->pts[i + 1][1] - q->pts[i][1];
    const float l = fmaxf(q->len[i + 1] - q->len[i], 1e-3f), k = fminf(fmaxf((s - q->len[i]) / l, 0.0f), 1.0f);
    pos[0] = q->pts[i][0] + dy * k, pos[1] = q->pts[i][1] + dz * k;
    dir[0] = dy / l, dir[1] = dz / l;
}

/* Countershade's CurrentRoom (MN9Gm36Pawn, kept while he moves on) as a CAPITOL_* room, or -1 (none yet). */
static inline int capitol_shade_current_room(const Capitol *c) {
    static const int rooms[5] = {-1, CAPITOL_STATE_DINING, CAPITOL_COLOR_ROOM, CAPITOL_EAST_ROOM, CAPITOL_ENTRANCE};
    const int r = c->has_shade && c->shade.state != SHADE_OFF ? c->shade.current_room : 0;
    return r >= 1 && r <= 4 ? rooms[r] : -1;
}

/* The gun of a room (CAPITOL_*), or -1. */
static inline int capitol_room_gun(const Capitol *c, int room) {
    for (int n = 0; n < c->gun_count; n++)
        if (c->guns[n].room == room) return n;
    return -1;
}

/* The muzzle gone (StateDisActive): its lines with it, the bits off; its bullets vanish with Beck's room. */
static inline void capitol_gun_off(Capitol *c, Enemies *enemies, int bullets) {
    c->gun = GUN_OFF;
    c->gun_used = 0;
    for (int k = 0; k < CAPITOL_GUN_LINES; k++)
        if (c->gun_lines[k].active) capitol_gun_release(c, c->gun_lines[k].path);
    memset(c->gun_lines, 0, sizeof(c->gun_lines));
    for (int n = 0; n < c->gun_count; n++)
        for (int b = 0; b < c->guns[n].bit_count; b++) c->guns[n].bits[b].type = GUN_BIT_OFF, c->guns[n].bits[b].react = 0;
    for (int i = 0; bullets && i < ENEMY_MAX_BULLETS; i++) {
        if (!c->gun_bullet[i]) continue;
        if (enemies && enemies->bullets[i].active && enemies->bullets[i].reflect) enemies->bullets[i].life = 0;
        capitol_gun_release(c, c->gun_bullet[i] - 1);
        c->gun_bullet[i] = 0;
    }
}

/* MN9Shell_Gm35Muzzle.Fire: a line (type 0) or a bullet from the muzzle; both come out of the room's edge
   GUN_MARGIN / GUN_SPEED later. */
static inline void capitol_gun_fire(Capitol *c, const CapitolGun *g, const Level *lv, Enemies *enemies, int bullet) {
    const float y = c->gun_dir > 0 ? g->y0 : g->y1, dy = (float)c->gun_dir;
    const float delay = GUN_MARGIN / GUN_SPEED;
    if (bullet) {
        if (!enemies) return;
        const int path = capitol_gun_path(c, g, lv, y, c->gun_z, dy, 0.0f, 0);
        const int b = path < 0 ? -1 : enemies_fire_reflect(enemies, y, c->gun_z, dy * GUN_SPEED, 0.0f, delay,
                                                             GUN_SHELL_LIFE, 2);
        if (b < 0) {
            capitol_gun_release(c, path);
            return;
        }
        if (c->gun_bullet[b]) capitol_gun_release(c, c->gun_bullet[b] - 1);
        enemies->bullets[b].fx_kind = BULLET_FX_BS08;
        c->gun_bullet[b] = path + 1;
        c->gun_bullet_next[b] = 1;
        c->gun_bullet_s[b] = 0;
        return;
    }
    for (int k = 0; k < CAPITOL_GUN_LINES; k++) {
        CapitolGunLine *l = &c->gun_lines[k];
        if (l->active) continue;
        const int path = capitol_gun_path(c, g, lv, y, c->gun_z, dy, 0.0f, 0);
        if (path < 0) return;
        memset(l, 0, sizeof(*l));
        l->active = 1;
        l->path = path;
        l->next = 1;
        l->wait = GUN_LINE_WAIT + delay;
        return;
    }
}

/* MN9Shell_Gm35ReflectLine flight; a line passing an unlit bit lights it (ChangeBitType(0)). */
static inline void capitol_gun_lines_update(Capitol *c, CapitolGun *g, float dt) {
    for (int k = 0; k < CAPITOL_GUN_LINES; k++) {
        CapitolGunLine *l = &c->gun_lines[k];
        if (!l->active) continue;
        if (l->wait > 0) {
            l->wait -= dt;
            continue;
        }
        const CapitolGunPath *q = &c->gun_paths[l->path];
        l->s += GUN_SPEED * dt;
        for (; l->next < q->count && q->len[l->next] <= l->s; l->next++) {
            const int b = q->bit[l->next];
            if (b < 0 || b >= g->bit_count) continue;
            if (g->bits[b].type == GUN_BIT_OFF) g->bits[b].type = GUN_BIT_ON;
            g->bits[b].react = GUN_BIT_REACT;
        }
        if (l->s >= q->len[q->count - 1]) {
            capitol_gun_release(c, l->path);
            l->active = 0;
        }
    }
}

/* MN9Gm35Bit.Tick (search while Beck is within CheckPlayerRadius) and the bullets along their paths: at a searching
   bit (MN9Shell_Bs08BulletLine.SetNextBit) a bullet turns straight at Beck (bTouchAssaultBit: the next wall ends
   it), at any other bit it keeps its traced bounce. */
static inline void capitol_gun_bits_update(Capitol *c, CapitolGun *g, const Player *p, const Level *lv,
                                           Enemies *enemies, float dt) {
    c->bit_sparks = 0;
    for (int b = 0; b < g->bit_count; b++) {
        CapitolGunBit *bit = &g->bits[b];
        bit->react = fmaxf(bit->react - dt, 0.0f);
        if (bit->type == GUN_BIT_OFF) continue;
        const float dy = p->y - bit->pos[0], dz = p->z + 64.0f - bit->pos[1];
        const int near = dy * dy + dz * dz < GUN_BIT_SEARCH * GUN_BIT_SEARCH;
        if (c->gun_used && bit->type == GUN_BIT_ON && near) bit->type = GUN_BIT_SEARCH;
        else if (bit->type == GUN_BIT_SEARCH && !near) bit->type = GUN_BIT_ON;
    }
    for (int i = 0; enemies && i < ENEMY_MAX_BULLETS; i++) {
        if (!c->gun_bullet[i]) continue;
        EnemyBullet *s = &enemies->bullets[i];
        int path = c->gun_bullet[i] - 1;
        if (!s->active || s->reflect != 1) {
            capitol_gun_release(c, path);
            c->gun_bullet[i] = 0;
            continue;
        }
        if (s->delay > 0) continue;
        c->gun_bullet_s[i] += GUN_SPEED * dt;
        const CapitolGunPath *q = &c->gun_paths[path];
        while (c->gun_bullet_next[i] < q->count && q->len[c->gun_bullet_next[i]] <= c->gun_bullet_s[i]) {
            const int n = c->gun_bullet_next[i]++, b = q->bit[n];
            if (b < 0 || b >= g->bit_count) continue;
            g->bits[b].react = GUN_BIT_REACT;
            if (c->bit_sparks < 4) {
                c->bit_spark[c->bit_sparks][0] = q->pts[n][0];
                c->bit_spark[c->bit_sparks++][1] = q->pts[n][1];
            }
            if (g->bits[b].type != GUN_BIT_SEARCH) continue;
            const float at[2] = {q->pts[n][0], q->pts[n][1]};
            const int sent = capitol_gun_path(c, g, lv, at[0], at[1], p->y - at[0], p->z + 64.0f - at[1], 1);
            if (sent < 0) break;
            c->gun_bullet_s[i] -= q->len[n];
            capitol_gun_release(c, path);
            path = sent;
            c->gun_bullet[i] = path + 1;
            c->gun_bullet_next[i] = 1;
            q = &c->gun_paths[path];
        }
        float pos[2], dir[2];
        capitol_gun_point(q, c->gun_bullet_s[i], pos, dir);
        s->pos[1] = pos[0], s->pos[2] = pos[1];
        s->vy = dir[0] * GUN_SPEED, s->vz = dir[1] * GUN_SPEED;
        s->dir = s->vy < 0 ? -1 : 1;
        if (c->gun_bullet_s[i] >= q->len[q->count - 1]) {
            if (q->burst) s->reflect = 2;
            else s->life = 0;
            capitol_gun_release(c, path);
            c->gun_bullet[i] = 0;
        }
    }
}

static inline void capitol_gun_update(Capitol *c, const Player *p, const Level *level, Enemies *enemies, float dt) {
    c->gun_sounds = 0;
    /* SubSeq_Gm35Gun: every room's gun is on (bStageDisable) except in Countershade's CurrentRoom, the Entrance's
       until its forced battle is over; none while a door fades (bIsMoveRoom). */
    const int shade = capitol_shade_current_room(c), index = capitol_room_gun(c, c->room);
    const int room_gun = c->room == CAPITOL_STATE_DINING || c->room == CAPITOL_COLOR_ROOM ||
                         c->room == CAPITOL_EAST_ROOM || c->room == CAPITOL_ENTRANCE;
    const int disabled = (room_gun && shade == c->room) || (c->room == CAPITOL_ENTRANCE && c->battle != CAP_BATTLE_DONE);
    const int on = index >= 0 && !disabled && c->room != CAPITOL_BOSS_FLOOR && c->door < 0 &&
                   c->battle != CAP_BATTLE_ON && c->transfer == 0 && !capitol_dyna_visible(c) &&
                   p->dead_time <= 0;
    if (!on || index != c->gun_index) {
        if (c->gun != GUN_OFF) capitol_gun_off(c, enemies, 1);
        c->gun_index = -1;
        if (!on) return;
    }
    /* Bs08GmTelepEnd -> SubSeq_GunRLCheck_*: Gm35_L / Gm35_R restart every gun (bIsActive 0) on the side nearer to
       Countershade round the rooms' loop. */
    if (shade + 1 != c->gun_shade) {
        if (c->gun != GUN_OFF) capitol_gun_off(c, enemies, 0);
        c->gun_shade = shade + 1;
    }
    CapitolGun *g = &c->guns[index];
    if (c->gun == GUN_OFF) { /* StateDisActive.Tick: InitFireLocation */
        const int d = (shade - c->room + CAPITOL_ROOMS) % CAPITOL_ROOMS;
        const int from_right = shade < 0 || d == 0 ? g->from_right : d <= CAPITOL_ROOMS / 2;
        c->gun_index = index;
        c->gun = GUN_STAY;
        c->gun_t = 0;
        c->gun_z = g->min_z + (g->max_z - g->min_z) * 0.9f;
        c->gun_dir = from_right ? -1 : 1;
    }
    c->gun_t += dt;
    capitol_gun_lines_update(c, g, dt);
    capitol_gun_bits_update(c, g, p, level, enemies, dt);
    switch (c->gun) {
    case GUN_STAY:
        if (c->gun_t >= 1.0f) {
            c->gun = GUN_LINE;
            c->gun_t = c->gun_next = 0;
            c->gun_sounds |= 1;
        }
        break;
    case GUN_LINE:
        for (; c->gun_next <= c->gun_t && c->gun_next < GUN_LINE_TIME; c->gun_next += GUN_LINE_SPAN[g->set_type & 1]) {
            /* FireLineSpanTimer: UpdateMuzzleHeight while the muzzle is in StateMoveUpDown */
            if (g->set_type == GUN_AIMING_PLAYER && c->gun_next < GUN_LINE_TIME * 0.6f)
                c->gun_z = fminf(g->max_z, fmaxf(g->min_z, p->z + 64.0f));
            capitol_gun_fire(c, g, level, enemies, 0);
            c->gun_used = 1;
        }
        if (c->gun_t >= GUN_LINE_TIME) c->gun = GUN_PRE, c->gun_t = 0;
        break;
    case GUN_PRE:
        if (c->gun_t >= 2.5f) c->gun = GUN_FIRE, c->gun_t = 0, c->gun_set = c->gun_shot = 0;
        break;
    case GUN_FIRE:
        if (c->gun_t < (c->gun_shot ? 0.1f : c->gun_set ? 0.8f : 0.0f)) break;
        c->gun_t = 0;
        capitol_gun_fire(c, g, level, enemies, 1);
        c->gun_sounds |= 2;
        if (++c->gun_shot >= 3) {
            c->gun_shot = 0;
            if (++c->gun_set >= 3) c->gun = GUN_AFTER;
        }
        break;
    default:
        if (c->gun_t >= 2.0f) c->gun = GUN_STAY, c->gun_t = 0;
        break;
    }
}

/* The flying lines as dashes (bs08_Omen / _short, half the spacing of the shells): up to 3 segments each (x, y, z
   pairs), bent at the bounces. */
static inline int capitol_gun_lines(const Capitol *c, float plane_x, float out[][2][3], int max) {
    if (c->gun_index < 0) return 0;
    const float dash = GUN_LINE_SPAN[c->guns[c->gun_index].set_type & 1] * GUN_SPEED * 0.5f;
    int n = 0;
    for (int k = 0; k < CAPITOL_GUN_LINES && n + 3 <= max; k++) {
        const CapitolGunLine *l = &c->gun_lines[k];
        if (!l->active || l->wait > 0) continue;
        const CapitolGunPath *q = &c->gun_paths[l->path];
        const float s1 = fminf(l->s, q->len[q->count - 1]), s0 = fmaxf(s1 - dash, 0.0f);
        float a[2], dir[2];
        capitol_gun_point(q, s1, a, dir);
        int i = 0;
        while (i + 2 < q->count && q->len[i + 1] < s1) i++;
        for (int piece = 0; piece < 3; piece++, i--) {
            float b[2];
            if (i < 0 || q->len[i] <= s0) capitol_gun_point(q, s0, b, dir);
            else b[0] = q->pts[i][0], b[1] = q->pts[i][1];
            out[n][0][0] = out[n][1][0] = plane_x;
            out[n][0][1] = a[0], out[n][0][2] = a[1];
            out[n][1][1] = b[0], out[n][1][2] = b[1];
            n++;
            if (i < 0 || q->len[i] <= s0) break;
            a[0] = b[0], a[1] = b[1];
        }
    }
    return n;
}

/* The bits of the gun's room (x, y, z and type) and, for a searching one, its MN9Shell_Bs08BulletLineAssault aim at
   Beck up to the first wall (aim[k] = the end, valid when type is GUN_BIT_SEARCH). */
static inline int capitol_gun_bits(const Capitol *c, const Player *p, const Level *level, float pos[][3],
                                   float aim[][3], int *type, int max) {
    const int index = c->room == CAPITOL_BOSS_FLOOR ? -1 : capitol_room_gun(c, c->room);
    if (index < 0) return 0;
    const CapitolGun *g = &c->guns[index];
    int n = 0;
    for (int b = 0; b < g->bit_count && n < max; b++, n++) {
        const CapitolGunBit *bit = &g->bits[b];
        pos[n][0] = aim[n][0] = level->plane_x;
        pos[n][1] = bit->pos[0];
        pos[n][2] = bit->pos[1];
        type[n] = bit->type;
        float dy = p->y - bit->pos[0], dz = p->z + 64.0f - bit->pos[1];
        const float len = sqrtf(dy * dy + dz * dz);
        float reach = len;
        if (len > 1.0f) {
            dy /= len, dz /= len;
            for (float d = 32.0f; d < len; d += 32.0f) {
                const float y = bit->pos[0] + dy * d, z = bit->pos[1] + dz * d;
                if (COLLIDE_HIT_GROUND(collide_down(&p->grid, level, y, z + 16.0f, z - 16.0f)) ||
                    fabsf(collide_side(&p->grid, level, z, y - dy * 32.0f, y) - y) > 0.5f) {
                    reach = d;
                    break;
                }
            }
        }
        aim[n][1] = bit->pos[0] + dy * reach;
        aim[n][2] = bit->pos[1] + dz * reach;
    }
    return n;
}

/* A bit's mesh (Bs08_Camera1; MySkeletalMeshComponent yaw 32768 turns the lens to the camera). */
static inline void capitol_gun_bit_model(const float pos[3], float model[12]) {
    const float m[12] = {0, 1, 0, -1, 0, 0, 0, 0, 1, pos[0], pos[1], pos[2]};
    memcpy(model, m, sizeof(m));
}

/* Seconds into Bs08bit_Reaction of the room gun's k-th bit (capitol_gun_bits order), -1 when it isn't reacting. */
static inline float capitol_gun_bit_react(const Capitol *c, int k) {
    const int index = c->room == CAPITOL_BOSS_FLOOR ? -1 : capitol_room_gun(c, c->room);
    if (index < 0 || k < 0 || k >= c->guns[index].bit_count || c->guns[index].bits[k].react <= 0) return -1.0f;
    return GUN_BIT_REACT - c->guns[index].bits[k].react;
}

/* The reaction's rigid bone (bind-relative skin matrix) applied under the bit's model. */
static inline void capitol_gun_bit_bounce(const float bone[12], float model[12]) {
    float out[12];
    for (int j = 0; j < 3; j++) {
        for (int i = 0; i < 3; i++)
            out[i * 3 + j] = bone[i * 3] * model[j] + bone[i * 3 + 1] * model[3 + j] + bone[i * 3 + 2] * model[6 + j];
        out[9 + j] = bone[9] * model[j] + bone[10] * model[3 + j] + bone[11] * model[6 + j] + model[9 + j];
    }
    memcpy(model, out, sizeof(out));
}

/* ChangeBitType_Actual's ph_color: green when lit, magenta while searching, black when off. */
static inline void capitol_gun_bit_photon(int type, float out[3]) {
    static const float on[3] = {0.04f, 0.45f, 0.06f}, search[3] = {0.45f, 0.05f, 0.25f};
    for (int i = 0; i < 3; i++) out[i] = type == GUN_BIT_ON ? on[i] : type == GUN_BIT_SEARCH ? search[i] : 0.0f;
}

/* The reference mesh is skinned once unrotated: the light goes into the bits' local frame (inverse of the model). */
static inline void capitol_gun_bit_light(float to_light[3]) {
    const float l[3] = {to_light[1], -to_light[0], to_light[2]};
    memcpy(to_light, l, sizeof(l));
}

/* The camera in the bits' local frame, seen from straight ahead (the lens shading of every bit). */
static inline void capitol_gun_bit_eye(const Level *level, const float cam[3], float eye[3]) {
    eye[0] = 0.0f;
    eye[1] = level->plane_x - cam[0];
    eye[2] = 0.0f;
}

/* port: the original's bloom around a lit lens, as an additive camera-facing glow just in front of the bit. */
#define GUN_BIT_GLOW_SIZE 64
#define GUN_BIT_GLOW_RADIUS 34.0f
#define GUN_BIT_GLOW_FRONT 26.0f
static inline int capitol_gun_bit_glow(const float pos[3], int type, LevelVertex out[4], float tint[3]) {
    static const float on[3] = {0.4f, 1.0f, 0.35f}, search[3] = {1.0f, 0.3f, 0.65f};
    if (type != GUN_BIT_ON && type != GUN_BIT_SEARCH) return 0;
    memcpy(tint, type == GUN_BIT_ON ? on : search, sizeof(on));
    static const float corner[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (int c = 0; c < 4; c++) {
        memset(&out[c], 0, sizeof(out[c]));
        out[c].pos[0] = pos[0] - GUN_BIT_GLOW_FRONT;
        out[c].pos[1] = pos[1] + corner[c][0] * GUN_BIT_GLOW_RADIUS;
        out[c].pos[2] = pos[2] + corner[c][1] * GUN_BIT_GLOW_RADIUS;
        out[c].uv0[0] = corner[c][0] * 0.5f + 0.5f;
        out[c].uv0[1] = 0.5f - corner[c][1] * 0.5f;
    }
    return 1;
}

/* White radial falloff (RGBA8, premultiplied): 60% in the centre, a small bright core, soft to the rim. */
static inline void capitol_gun_bit_glow_texture(uint8_t pixels[GUN_BIT_GLOW_SIZE * GUN_BIT_GLOW_SIZE * 4],
                                                LevelTexture *out) {
    for (int y = 0; y < GUN_BIT_GLOW_SIZE; y++)
        for (int x = 0; x < GUN_BIT_GLOW_SIZE; x++) {
            const float dx = (x + 0.5f) / GUN_BIT_GLOW_SIZE * 2.0f - 1.0f, dy = (y + 0.5f) / GUN_BIT_GLOW_SIZE * 2.0f - 1.0f;
            const float d = fminf(sqrtf(dx * dx + dy * dy), 1.0f), core = fmaxf(1.0f - d * 3.0f, 0.0f);
            const float a = fminf(0.6f * (1.0f - d) * (1.0f - d) + 0.35f * core * core, 1.0f);
            uint8_t *p = pixels + (y * GUN_BIT_GLOW_SIZE + x) * 4;
            p[0] = p[1] = p[2] = p[3] = (uint8_t)(a * 255.0f + 0.5f);
        }
    memset(out, 0, sizeof(*out));
    out->format = TEX_RGBA8;
    out->width = out->height = GUN_BIT_GLOW_SIZE;
    out->mips = 1;
    out->size = GUN_BIT_GLOW_SIZE * GUN_BIT_GLOW_SIZE * 4;
    out->data = pixels;
}

/* After player_update. */
static inline void capitol_update(Capitol *c, Player *p, const Level *level, Enemies *enemies, Crates *crates,
                                  float dt) {
    c->events = 0;
    c->message_count = 0;
    if (p->dead_time > 0 || player_has_event(p, PEV_RESPAWN)) {
        if (c->battle == CAP_BATTLE_ON) { /* the Kismet battle starts over on the next entry */
            c->battle = CAP_BATTLE_IDLE;
            capitol_battle_walls(c, crates, &p->grid);
        }
        if (capitol_locks_input(c)) p->demo = 0;
        if (capitol_dyna_visible(c)) c->net_story = NET_STORY_DONE;
        if (c->gun != GUN_OFF) capitol_gun_off(c, enemies, 1); /* EventPlayerDie: Gm35NotActive */
        const int had_line = c->shade.line;
        capitol_reset(c, p);
        if (had_line) c->shade.sounds = SHADE_SE_LINE_OFF;
        return;
    }
    if (c->door < 0 && !p->demo && !p->hidden) {
        for (int k = 0; k < c->door_count; k++) {
            if (!capitol_touching(p, c->doors[k].trigger)) continue;
            c->door = k;
            c->door_time = 0;
            c->events |= CAPITOL_EV_SEARCH_OFF;
            break;
        }
    }
    if (c->door >= 0) {
        p->demo = 1;
        p->vy = 0;
        const float before = c->door_time;
        c->door_time += dt;
        if (before < CAPITOL_FADE && c->door_time >= CAPITOL_FADE) {
            const CapitolDoor *d = &c->doors[c->door];
            capitol_place(p, level, d->to[0], d->to[1]);
            c->room = d->room;
            c->events |= CAPITOL_EV_ROOM;
            if (c->room & 1 && c->has_shade) { /* the halls: SubSeq_StateTark */
                if (c->shade.search_flag && !c->search_told) {
                    c->search_told = 1;
                    capitol_say(c, 3); /* MS0004 follows its EndMessage */
                }
                if (!c->hall_first) {
                    c->hall_first = 1;
                    capitol_say(c, 1);
                }
                if (c->shade.start_laser && !c->laser_told) {
                    c->laser_told = 1;
                    capitol_say(c, 5);
                }
                if (c->laser_story && !c->story_told) {
                    c->story_told = 1;
                    capitol_say(c, 11);
                }
            }
        }
        if (c->door_time >= 2 * CAPITOL_FADE + CAPITOL_HOLD) {
            c->door = -1;
            p->demo = 0;
            if (c->shade.state != SHADE_OFF && c->shade.state != SHADE_EVENT) c->events |= CAPITOL_EV_SEARCH;
        }
    }
    capitol_net_story(c, p, level, dt);
    capitol_shade_update(c, p, level, enemies, dt);
    if (capitol_dyna_visible(c) && !c->dyna_revealed && c->dyna_reveal >= 0.4f) {
        c->dyna_revealed = 1;
        if (c->shade.state >= SHADE_STAY_SIT && c->shade.current_room == capitol_shade_room(c->dyna_room) &&
            c->shade.alpha_target == 0)
            capitol_shade_stealth(&c->shade, 0);
    }
    capitol_transfer_update(c, p, level, dt);
    capitol_nets_update(c, p, level, dt);
    capitol_battle_update(c, p, level, enemies, crates, dt);
    capitol_gun_update(c, p, level, enemies, dt);
}

/* A searching bit's SearchComponent (bs08_beacon), the bullets' ricochets off bits (bs08_spark) and Countershade's
   stealth bursts (bs08_appearOmen_true). */
static inline void capitol_effects(Capitol *c, EffectWorld *w, const EffectLibrary *lib, const Player *p,
                                   const Level *level) {
    if (!w || !lib) return;
    if (!c->fx_ready) {
        c->fx_ready = 1;
        c->sys_glow = effects_find(lib, "bs08_beacon");
        c->sys_spark = effects_find(lib, "bs08_spark");
        c->sys_appear = effects_find(lib, "bs08_appear");
        c->sys_appear_fake = effects_find(lib, "bs08_appear_fake");
        for (int k = 0; k < CAPITOL_GUN_BITS; k++) c->bit_glow[k] = -1;
        c->shade_glow = -1;
    }
    if (c->shade.bit && c->shade.bit_t >= 1.2f && c->sys_glow >= 0) {
        if (c->shade_glow < 0 || !fx_alive(w, c->shade_glow))
            c->shade_glow = fx_spawn(w, c->sys_glow, c->shade.bit_pos);
        fx_move(w, c->shade_glow, c->shade.bit_pos);
    } else {
        if (c->shade_glow >= 0) fx_kill(w, c->shade_glow);
        c->shade_glow = -1;
    }
    float pos[CAPITOL_GUN_BITS][3], aim[CAPITOL_GUN_BITS][3];
    int type[CAPITOL_GUN_BITS];
    const int bits = capitol_gun_bits(c, p, level, pos, aim, type, CAPITOL_GUN_BITS);
    for (int k = 0; k < CAPITOL_GUN_BITS; k++) {
        if (k >= bits || type[k] != GUN_BIT_SEARCH || c->sys_glow < 0) {
            if (c->bit_glow[k] >= 0) fx_kill(w, c->bit_glow[k]);
            c->bit_glow[k] = -1;
            continue;
        }
        if (c->bit_glow[k] < 0 || !fx_alive(w, c->bit_glow[k])) c->bit_glow[k] = fx_spawn(w, c->sys_glow, pos[k]);
        fx_move(w, c->bit_glow[k], pos[k]);
    }
    for (int k = 0; k < c->bit_sparks && c->sys_spark >= 0; k++) {
        const float at[3] = {level->plane_x, c->bit_spark[k][0], c->bit_spark[k][1]};
        fx_spawn(w, c->sys_spark, at);
    }
    c->bit_sparks = 0;
    /* MN9Gm36PawnBase.StartStealth / EndStealth: AppearTemplate at Countershade's Location */
    if ((c->shade.sounds & (SHADE_SE_HIDE | SHADE_SE_APPEAR)) && c->shade.state != SHADE_OFF) {
        if (c->sys_appear >= 0) fx_spawn(w, c->sys_appear, c->shade.pos);
        if (c->shade.decoy && c->sys_appear_fake >= 0) fx_spawn(w, c->sys_appear_fake, c->shade.decoy_pos);
    }
}

/* BS08_SeTbl through the stage bank (stages.rs "wh" cues); the line's loop stops with it. */
static inline void capitol_sounds(Capitol *c, AudioMixer *mixer, const AudioBank *bank) {
    if (!mixer || !bank) return;
    if (!c->cues_ready) {
        static const char *const names[SHADE_SE_COUNT] = {"bs08_jump", "bs08_hide", "bs08_appear",
                                                         "bs08_set_arm", "bs08_shot", "bs08_bit_spread",
                                                         "bs08_line", NULL, "bs08_land"};
        for (int k = 0; k < SHADE_SE_COUNT; k++) c->cue[k] = names[k] ? audio_find_cue(bank, names[k]) : -1;
        c->net_cue[0] = audio_find_cue(bank, "gm37_ready");
        c->net_cue[1] = audio_find_cue(bank, "gm37_killnet");
        c->cues_ready = 1;
    }
    /* MN9Gm37Parent GM37_LoopSeTbl through one SoundUnifyActor per loop: Killnet_Ready_LP while a part of Beck's
       room shows its omen line (StateOmenLine), Killnet_LP while one burns (StateDeathLine). */
    for (int k = 0; k < 2; k++) {
        const unsigned bit = 1u << k;
        if (c->net_cue[k] < 0 || !((c->net_sounds ^ c->net_playing) & bit)) continue;
        if (c->net_sounds & bit) audio_play_bank_cue(mixer, c->net_cue[k], 1.0f);
        else audio_stop_cue(mixer, AUDIO_BANK_CUE + c->net_cue[k]);
        c->net_playing ^= bit;
    }
    const unsigned sounds = c->shade.sounds;
    const int line = c->cue[6];
    if ((sounds & SHADE_SE_LINE_OFF) && line >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + line);
    for (int k = 0; k < SHADE_SE_COUNT; k++)
        if ((sounds & (1u << k)) && c->cue[k] >= 0) audio_play_bank_cue(mixer, c->cue[k], 1.0f);
    /* MN9Gm35Pawn SeLine / MN9Shell_Gm35Muzzle SeBullet: Countershade's own arm and shot cues */
    if ((c->gun_sounds & 1) && c->cue[3] >= 0) audio_play_bank_cue(mixer, c->cue[3], 1.0f);
    if ((c->gun_sounds & 2) && c->cue[4] >= 0) audio_play_bank_cue(mixer, c->cue[4], 1.0f);
}

#endif
