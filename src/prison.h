#ifndef MN9_PRISON_H
#define MN9_PRISON_H
/* The Prison (Map08_CallStage, played as Call): its MN9Gm39Pawn security doors and the card keys that open them.
   Every placed door is the keylocked Gm39_TypeNormal (bKeyLock, UnlockKeys 1): touching its CollisionCylinder
   (200 x 150, 180 up) with a card (MN9PickupItem Item_CardKey, ItemType Item_CardKey -> GRI.CardKeys) spends it,
   SEUnLock plays and the shutter opens (Gm39_DoorOpen, SEOpen); until then its physics asset blocks the way.
    Checkpoint retries reload these actors: cards and supports return, shutters relock, and GRI.CardKeys resets.
   A card's GroupNumber only picks the "Got a Security Card! (n/m)" pop-up (MN9PickupItem.TriggerEvent_CardKey ->
   MN9SeqEventCardKeyItemGet -> SubSeq_HelpInfoMessage); the doors spend GRI.CardKeys whatever its group.
   stages/prison/doors.bin: the Gm39_Model character plus MN9D v3 (door, card and patch support Locations, by Y, then
   each card's GroupNumber). */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "crate.h"
#include "enemy.h"
#include "particles.h"
#include "player.h"

#define PRISON_DOORS 8
#define PRISON_CARDS 8
#define PRISON_DOORS_DRAWN 3      /* the three doors of the 3/3 card room are within one screen */
#define PRISON_DOOR_RANGE 6000.0f
#define PRISON_TOUCH_RADIUS 200.0f
#define PRISON_TOUCH_HALF 150.0f
#define PRISON_TOUCH_Z 180.0f
#define PRISON_DOOR_HALF 61.0f    /* Gm39_Model: 122 thick along the corridor */
#define PRISON_DOOR_TOP 384.0f
#define PRISON_CARD_RADIUS 40.0f  /* port: the pickup's touch cylinder */
/* MN9Spt02Pawn patch supports (stages/prison/cut0.bin): Default__MN9Spt02Pawn CollisionCylinder 32 x 32, its mesh
   32 down; Pl02setSP_Exchange's spt01_reduction (Center) and VernierOn (SEExit) notifies. */
#define PRISON_SUPPORTS 8
#define PRISON_SUPPORT_RADIUS 32.0f
#define PRISON_SUPPORT_REDUCTION 0.0412f
#define PRISON_SUPPORT_VERNIER 0.3864f
enum { PACK_PLACED, PACK_TAKEN, PACK_EXCHANGE, PACK_GONE };

typedef struct {
    int count;
    float pos[PRISON_SUPPORTS][3];
    int state[PRISON_SUPPORTS], facing[PRISON_SUPPORTS], fx[PRISON_SUPPORTS];
    float time[PRISON_SUPPORTS], y[PRISON_SUPPORTS];
    float exchange_length, flight_length;
    /* MN9Pl02SupportEject: the drained pack flying off Call's back */
    int eject, eject_facing;
    float eject_time, eject_pos[3];
    /* this update: PACK_EV_* bits, and where the union effect goes */
    int events;
    float reduction_pos[3], union_pos[3];
    float clock;
} PrisonSupports;
enum { PACK_EV_REDUCTION = 1, PACK_EV_EXIT = 2, PACK_EV_UNION = 4 };

typedef struct {
    int door_count, card_count;
    float doors[PRISON_DOORS][3], cards[PRISON_CARDS][3];
    int open[PRISON_DOORS];
    float open_time[PRISON_DOORS];
    int taken[PRISON_CARDS];
    int groups[PRISON_CARDS];         /* MN9PickupItem GroupNumber */
    int group_count[3];               /* the Kismet's Group01_Count / Group02_Count */
    int keys, collected;
    float clip_length;
    int unlocked, picked;             /* this update: bit masks of doors unlocked / cards taken */
    int notices;                      /* this update: bit n = HelpInfoCallStage.GetCardKey0n opens */
    int card_fx[PRISON_CARDS][2];     /* Itm09_pass, ItemEffect */
    int walls_published;
    float room_walls[3][4];           /* closed Gm38 doors of Dr. Sanda's room and the boss room (src/prison_sanda.h) */
    int room_wall_mask;
    PrisonSupports sup;
    uint64_t containers_open[CRATE_MAX / 64];  /* MN9Zk35Container crates whose Zk35 is out */
} Prison;

/* Parses the model's MN9D tail; returns 0 when it is missing or invalid. */
static inline int prison_load(Prison *p, const Character *model) {
    memset(p, 0, sizeof(*p));
    for (int i = 0; i < PRISON_CARDS; i++) p->card_fx[i][0] = p->card_fx[i][1] = -1;
    for (int i = 0; i < PRISON_SUPPORTS; i++) p->sup.fx[i] = -1;
    p->sup.exchange_length = 0.9333f;
    p->sup.flight_length = 1.0f;
    if (!model || !model->extra || model->extra_size < 16 || memcmp(model->extra, "MN9D", 4)) return 0;
    const uint8_t *at = model->extra + 4, *end = model->extra + model->extra_size;
    uint32_t version, n;
    memcpy(&version, at, 4);
    at += 4;
    if (version < 1 || version > 3) return 0;
    for (int list = 0; list < (version >= 2 ? 3 : 2); list++) {
        const uint32_t cap = list == 0 ? PRISON_DOORS : list == 1 ? PRISON_CARDS : PRISON_SUPPORTS;
        if (at + 4 > end) return 0;
        memcpy(&n, at, 4);
        at += 4;
        if (n > cap || at + n * 12 > end) return 0;
        memcpy(list == 0 ? p->doors : list == 1 ? p->cards : p->sup.pos, at, n * 12);
        at += n * 12;
        if (list == 2) p->sup.count = (int)n;
        else if (list) p->card_count = (int)n;
        else p->door_count = (int)n;
    }
    if (version >= 3) {
        if (at + p->card_count * 4 > end) return 0;
        memcpy(p->groups, at, (size_t)p->card_count * 4);
    }
    const int clip = character_clip(model, "Gm39_DoorOpen");
    p->clip_length = clip >= 0 ? character_clip_length(model, clip) : 0.9f;
    return p->door_count > 0;
}

/* The support model's clip lengths (cut0.bin); its placements come with the doors. */
static inline void prison_supports_load(Prison *p, const Character *model) {
    PrisonSupports *s = &p->sup;
    int clip = character_clip(model, "Pl02setSP_Exchange");
    if (clip >= 0) s->exchange_length = character_clip_length(model, clip);
    clip = character_clip(model, "Pl02setSP_ExchangeFlight");
    if (clip >= 0) s->flight_length = character_clip_length(model, clip);
}

/* MN9Zk35Container (crate kinds flagged CRATE_ENEMY): however it breaks, PlayDying spawns its Zk35_EnemyInContainer at
   its Location, once until a restart stands it up again. Call after crates_update. */
static inline void prison_container_enemies(Prison *pr, const Crates *crates, Enemies *enemies, const Player *player) {
    for (int i = 0; i < crates->count && i < CRATE_MAX; i++) {
        const Crate *c = &crates->c[i];
        const uint64_t bit = UINT64_C(1) << (i & 63);
        if (c->alive) {
            pr->containers_open[i >> 6] &= ~bit;
            continue;
        }
        if (!(crates->kinds[c->kind].flags & CRATE_ENEMY) || (pr->containers_open[i >> 6] & bit)) continue;
        pr->containers_open[i >> 6] |= bit;
        enemies_zk35_container(enemies, c->y, c->z, player);
    }
}

/* A fresh stage run: every card back, every door shut. Placements and clip lengths stay loaded. */
static inline void prison_reset(Prison *p) {
    memset(p->open, 0, sizeof(p->open));
    memset(p->open_time, 0, sizeof(p->open_time));
    memset(p->taken, 0, sizeof(p->taken));
    p->keys = p->collected = 0;
    p->unlocked = p->picked = 0;
    p->notices = 0;
    memset(p->group_count, 0, sizeof(p->group_count));
    p->walls_published = -1;
    memset(p->sup.state, 0, sizeof(p->sup.state));
    memset(p->sup.time, 0, sizeof(p->sup.time));
    memset(p->sup.y, 0, sizeof(p->sup.y));
    memset(p->sup.facing, 0, sizeof(p->sup.facing));
    memset(p->containers_open, 0, sizeof(p->containers_open));
    memset(p->room_walls, 0, sizeof(p->room_walls));
    p->room_wall_mask = 0;
    for (int i = 0; i < PRISON_CARDS; i++) p->card_fx[i][0] = p->card_fx[i][1] = -1;
    for (int i = 0; i < PRISON_SUPPORTS; i++) p->sup.fx[i] = -1;
    p->sup.eject = 0;
    p->sup.eject_time = p->sup.clock = 0;
    p->sup.eject_facing = 0;
    memset(p->sup.eject_pos, 0, sizeof(p->sup.eject_pos));
    memset(p->sup.reduction_pos, 0, sizeof(p->sup.reduction_pos));
    memset(p->sup.union_pos, 0, sizeof(p->sup.union_pos));
    p->sup.events = 0;
}

/* Map08 PlayerStart ExtraCost (RestartID), not the export's volume order. ID 4 is Kismet-only. */
#define PRISON_CHECKPOINT4 (-2)
static const float prison_restart_y[6] = {3804.0f, 10635.929f, 15445.852f, 19859.119f, 21648.738f, 33365.836f};
static inline int prison_restart_id(const Player *p, const Level *level) {
    if (p->checkpoint_volume == PRISON_CHECKPOINT4) return 4;
    float y = p->checkpoint[0];
    if (p->checkpoint_volume >= 0 && (unsigned)p->checkpoint_volume < level->volume_count) {
        const LevelVolume *v = &level->volumes[p->checkpoint_volume];
        if (v->type == VOLUME_CHECKPOINT) y = (v->box[0] + v->box[2]) * 0.5f;
    }
    /* Old saves stored the player's position within the trigger rather than PlayerStart.Location. */
    int best = 0;
    for (int id = 1; id < 6; id++)
        if (fabsf(y - prison_restart_y[id]) < fabsf(y - prison_restart_y[best])) best = id;
    return best;
}

/* Retry is a world reload, not applying a manual save. Placed cards use Checkpoint 20, bPickOnce false. */
static inline void prison_retry(Prison *p) {
    int cards[PRISON_CARDS][2], supports[PRISON_SUPPORTS];
    memcpy(cards, p->card_fx, sizeof(cards));
    memcpy(supports, p->sup.fx, sizeof(supports));
    prison_reset(p);
    /* The effect world survives death; let prison_effects reuse/retire its live handles. */
    memcpy(p->card_fx, cards, sizeof(cards));
    memcpy(p->sup.fx, supports, sizeof(supports));
}

/* StatePlace.Touch -> MN9Pl02Pawn.ReplaceSupport; StartReplace moves the support to Call's Y and facing, its
   Pl02setSP_Exchange plays and it is destroyed; Pl02sp_Exchange's SupportEject spawns the old pack. */
static inline void prison_supports_update(Prison *p, Player *pl, const float box[4], float dt) {
    PrisonSupports *s = &p->sup;
    s->events = 0;
    s->clock += dt;
    for (int i = 0; i < s->count; i++) {
        const float *c = s->pos[i];
        if (s->state[i] == PACK_PLACED && pl->dead_time <= 0.0f && box[0] <= c[1] + PRISON_SUPPORT_RADIUS &&
            box[2] >= c[1] - PRISON_SUPPORT_RADIUS && box[1] <= c[2] + PRISON_SUPPORT_RADIUS &&
            box[3] >= c[2] - PRISON_SUPPORT_RADIUS && player_start_exchange(pl))
            s->state[i] = PACK_TAKEN;
        if (s->state[i] == PACK_TAKEN && !pl->exchange) s->state[i] = PACK_PLACED;  /* died before landing */
    }
    for (int e = 0; e < pl->event_count; e++) {
        const PlayerEvent *ev = &pl->events[e];
        if (ev->type != PEV_EXCHANGE) continue;
        if (ev->shot == EXCHANGE_EV_START) {
            for (int i = 0; i < s->count; i++)
                if (s->state[i] == PACK_TAKEN) {
                    s->state[i] = PACK_EXCHANGE;
                    s->time[i] = 0.0f;
                    s->y[i] = pl->y;
                    s->facing[i] = pl->facing;
                }
        } else if (ev->shot == EXCHANGE_EV_EJECT) {
            s->eject = 1;
            s->eject_time = 0.0f;
            s->eject_facing = pl->facing;
            memcpy(s->eject_pos, ev->pos, sizeof(s->eject_pos));
        } else if (ev->shot == EXCHANGE_EV_EFFECT) {
            s->events |= PACK_EV_UNION;
            memcpy(s->union_pos, ev->pos, sizeof(s->union_pos));
        }
    }
    for (int i = 0; i < s->count; i++) {
        if (s->state[i] != PACK_EXCHANGE) continue;
        const float before = s->time[i];
        s->time[i] += dt;
        if (before < PRISON_SUPPORT_REDUCTION && s->time[i] >= PRISON_SUPPORT_REDUCTION) {
            s->events |= PACK_EV_REDUCTION;
            s->reduction_pos[0] = s->pos[i][0];
            s->reduction_pos[1] = s->y[i];
            s->reduction_pos[2] = s->pos[i][2];
        }
        if (before < PRISON_SUPPORT_VERNIER && s->time[i] >= PRISON_SUPPORT_VERNIER) s->events |= PACK_EV_EXIT;
        if (s->time[i] >= s->exchange_length) s->state[i] = PACK_GONE;
    }
    if (s->eject && (s->eject_time += dt) >= s->flight_length) s->eject = 0;
}

/* Slot 0: the support nearest the camera (placed or exchanging); slot 1: the ejected pack. Facing left mirrors Y
   (Spt02_AnimTree's AnimNodeMirror): draw it without culling. */
static inline int prison_support_pose(const Prison *p, float camera_y, int slot, const char **clip, float *time,
                                      int *loop, float model[12]) {
    const PrisonSupports *s = &p->sup;
    float x, y, z;
    int facing;
    if (slot == 1) {
        if (!s->eject) return 0;
        *clip = "Pl02setSP_ExchangeFlight";
        *time = fminf(s->eject_time, s->flight_length - 1e-4f);
        *loop = 0;
        x = s->eject_pos[0], y = s->eject_pos[1], z = s->eject_pos[2], facing = s->eject_facing;
    } else {
        int best = -1;
        for (int i = 0; i < s->count; i++) {
            if (s->state[i] == PACK_GONE) continue;
            const float sy = s->state[i] == PACK_EXCHANGE ? s->y[i] : s->pos[i][1];
            if (fabsf(sy - camera_y) < 2500.0f &&
                (best < 0 || fabsf(sy - camera_y) < fabsf((s->state[best] == PACK_EXCHANGE ? s->y[best] :
                                                           s->pos[best][1]) - camera_y))) best = i;
        }
        if (best < 0) return 0;
        const int exchanging = s->state[best] == PACK_EXCHANGE;
        *clip = exchanging ? "Pl02setSP_Exchange" : "Pl02setSP_Stay";
        *time = exchanging ? fminf(s->time[best], s->exchange_length - 1e-4f) : s->clock;
        *loop = !exchanging;
        x = s->pos[best][0], y = exchanging ? s->y[best] : s->pos[best][1], z = s->pos[best][2] - 32.0f;
        facing = exchanging ? s->facing[best] : 1;
    }
    const float m[12] = {1, 0, 0, 0, (float)facing, 0, 0, 0, 1, x, y, z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* The shutter blocks until it is half way up. */
static inline int prison_door_blocks(const Prison *p, int i) {
    return !p->open[i] || p->open_time[i] < p->clip_length * 0.5f;
}

/* SubSeq_HelpInfoMessage for a card of `group`: 0 -> GetCardKey00 (1/1); 1 -> Group01 (01 (1/2) first, then
   02 (2/2)); 2 -> Group02 (03 (1/3), then SeqAct_Switch on the count: 04 (2/3), 05 (3/3)); 3 -> 06; 4 -> 07 (both
   1/1). -1: no pop-up. */
static inline int prison_card_notice(Prison *p, int group) {
    switch (group) {
    case 0: return 0;
    case 1: return p->group_count[1]++ == 0 ? 1 : 2;
    case 2: {
        const int count = p->group_count[2]++;
        return count == 0 ? 3 : count == 1 ? 4 : count == 2 ? 5 : -1;
    }
    case 3: return 6;
    case 4: return 7;
    default: return -1;
    }
}

static inline void prison_publish_walls(Prison *p, const Player *pl, Crates *crates, CollisionGrid *grid);

static inline void prison_update(Prison *p, Player *pl, Crates *crates, CollisionGrid *grid, float dt) {
    p->unlocked = p->picked = p->notices = 0;
    float box[4];
    player_box(pl, box);
    const int alive = pl->dead_time <= 0.0f;
    prison_supports_update(p, pl, box, dt);
    for (int i = 0; i < p->card_count && alive; i++) {
        const float *c = p->cards[i];
        if (p->taken[i] || box[0] > c[1] + PRISON_CARD_RADIUS || box[2] < c[1] - PRISON_CARD_RADIUS ||
            box[1] > c[2] + PRISON_CARD_RADIUS || box[3] < c[2] - PRISON_CARD_RADIUS) continue;
        p->taken[i] = 1;
        p->keys++;
        p->collected++;
        p->picked |= 1 << i;
        const int notice = prison_card_notice(p, p->groups[i]);
        if (notice >= 0) p->notices |= 1 << notice;
    }
    for (int i = 0; i < p->door_count; i++) {
        const float *d = p->doors[i];
        if (p->open[i]) {
            p->open_time[i] = fminf(p->open_time[i] + dt, p->clip_length);
            continue;
        }
        /* Touch -> Unlocking: GRI.CardKeys >= UnlockKeys spends them. */
        const float z0 = d[2] + PRISON_TOUCH_Z - PRISON_TOUCH_HALF, z1 = d[2] + PRISON_TOUCH_Z + PRISON_TOUCH_HALF;
        if (alive && p->keys > 0 && box[2] >= d[1] - PRISON_TOUCH_RADIUS && box[0] <= d[1] + PRISON_TOUCH_RADIUS &&
            box[3] >= z0 && box[1] <= z1) {
            p->keys--;
            p->open[i] = 1;
            p->open_time[i] = 0.0f;
            p->unlocked |= 1 << i;
        }
    }
    prison_publish_walls(p, pl, crates, grid);
}

/* The Sanda room's closed doors, then the blocking doors nearest Call, as the crates' walls. */
static inline void prison_publish_walls(Prison *p, const Player *pl, Crates *crates, CollisionGrid *grid) {
    float walls[CRATE_WALLS][4];
    int n = 0, mask = 0;
    for (int k = 0; k < 3; k++)
        if (p->room_wall_mask >> k & 1) memcpy(walls[n++], p->room_walls[k], sizeof(walls[0]));
    for (int pass = n; pass < CRATE_WALLS; pass++) {
        int best = -1;
        for (int i = 0; i < p->door_count; i++)
            if (!(mask & (1 << i)) && prison_door_blocks(p, i) && fabsf(p->doors[i][1] - pl->y) < 4000.0f &&
                (best < 0 || fabsf(p->doors[i][1] - pl->y) < fabsf(p->doors[best][1] - pl->y))) best = i;
        if (best < 0) break;
        mask |= 1 << best;
        const float *d = p->doors[best];
        walls[n][0] = d[1] - PRISON_DOOR_HALF;
        walls[n][1] = d[2] - 15.0f;
        walls[n][2] = d[1] + PRISON_DOOR_HALF;
        walls[n][3] = d[2] + PRISON_DOOR_TOP;
        n++;
    }
    mask |= p->room_wall_mask << 16;
    if (crates && grid && mask != p->walls_published) {
        crates_set_walls(crates, grid, (const float (*)[4])walls, n);
        p->walls_published = mask;
    }
}

/* Door slot k: the k-th nearest door to the camera (zoomed-out rooms frame doors from far away). */
static inline int prison_door_pose(const Prison *p, float camera_y, int k, float *time, float model[12]) {
    int order[PRISON_DOORS], n = 0;
    for (int i = 0; i < p->door_count; i++) {
        if (fabsf(p->doors[i][1] - camera_y) > PRISON_DOOR_RANGE) continue;
        int at = n++;
        for (; at > 0 && fabsf(p->doors[order[at - 1]][1] - camera_y) > fabsf(p->doors[i][1] - camera_y); at--)
            order[at] = order[at - 1];
        order[at] = i;
    }
    if (k >= n) return 0;
    const int i = order[k];
    *time = p->open[i] ? fminf(p->open_time[i], p->clip_length - 1e-4f) : 0.0f;
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, p->doors[i][0], p->doors[i][1], p->doors[i][2]};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* Cards: Item_CardKey's Itm09_pass where they lie; xel_pickup on taking one (main bank); the door's SEUnLock and
   SEOpen (stage cue bank). */
static inline void prison_effects(Prison *p, EffectWorld *w, AudioMixer *m, const AudioBank *bank, float camera_y) {
    if (m) {
        if (p->picked && bank) audio_play(m, audio_find_cue(bank, "xel_pickup"), 1.0f);
        if (p->unlocked && m->cue_bank) {
            audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "gm39_unlock"), 1.0f);
            audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "gm39_open"), 1.0f);
        }
        if ((p->sup.events & PACK_EV_UNION) && m->cue_bank)
            audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "call_charge"), 1.0f);
        if ((p->sup.events & PACK_EV_EXIT) && m->cue_bank)
            audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "spt02_exit"), 1.0f);
    }
    if (!w || !w->lib) return;
    if (p->sup.events & PACK_EV_UNION) fx_spawn(w, effects_find(w->lib, "call_union"), p->sup.union_pos);
    if (p->sup.events & PACK_EV_REDUCTION) {
        const float at[3] = {p->sup.reduction_pos[0], p->sup.reduction_pos[1], p->sup.reduction_pos[2]};
        fx_spawn(w, effects_find(w->lib, "spt02_reduction"), at);
    }
    /* ItemEffect (eff_item) while a support waits */
    const int glow = effects_find(w->lib, "item_glow");
    for (int i = 0; i < p->sup.count; i++) {
        const int shown = glow >= 0 && p->sup.state[i] <= PACK_TAKEN && fabsf(p->sup.pos[i][1] - camera_y) < 2500.0f;
        if (!shown) {
            if (fx_alive(w, p->sup.fx[i])) fx_kill(w, p->sup.fx[i]);
            p->sup.fx[i] = -1;
        } else if (!fx_alive(w, p->sup.fx[i])) {
            p->sup.fx[i] = fx_spawn(w, glow, p->sup.pos[i]);
        }
    }
    /* Item_CardKey: the card mesh particle plus the class-default ItemEffect (eff_item) at Translation z 40 */
    const int systems[2] = {effects_find(w->lib, "card_key"), glow};
    for (int i = 0; i < p->card_count; i++)
        for (int k = 0; k < 2; k++) {
            int *fx = &p->card_fx[i][k];
            const int shown = systems[k] >= 0 && !p->taken[i] && fabsf(p->cards[i][1] - camera_y) < 2500.0f;
            if (!shown) {
                if (fx_alive(w, *fx)) fx_kill(w, *fx);
                *fx = -1;
            } else if (!fx_alive(w, *fx)) {
                const float at[3] = {p->cards[i][0], p->cards[i][1], p->cards[i][2] + (k ? 40.0f : 0.0f)};
                *fx = fx_spawn(w, systems[k], at);
                if (k) fx_warm(w, *fx, 1.0f);
            }
        }
}

#endif
