#ifndef MN9_ITEMS_H
#define MN9_ITEMS_H
/* Placed MN9PickupItem actors: touch gives health, an AcXel boost or a full refill (standalone Item_1Up).
   Health and AcXel pickups return on a checkpoint restart; the bPickOnce 1-Ups stay taken for this stage run.
   Meshes loop Item_Stay; Item_1Up uses only particles (items_fx.h). */
#include <math.h>
#include <string.h>

#include "character.h"
#include "player.h"
#include "viewer.h"

#define ITEM_STANDARD_MAX 16  /* original placement/drop budget, excluding standalone 1-Ups */
#define ITEM_MAX 32           /* fits the visibility and save masks */
#define ITEM_ROT_ORIGIN -1.5707963f  /* skeletal mesh RotOrigin yaw -16384 */
#define ITEM_BODY_SPEED CHAR_BODY_SWOOP  /* Item_Speed: GiveTo -> StartResorptionEffect(1, ItemToGive1) */
/* The patch robots' other drops (items.bin sections tagged with a form bit): Item_HealthL (HealDamage), Item_Stock2
   (StartItemStock: the patch health stock), Item_Attack / Item_Defense (StartResorptionEffect 0 / 2, seconds). */
#define ITEM_BODY_HEALTH_L CHAR_FORM(1)
#define ITEM_BODY_STOCK CHAR_FORM(2)
#define ITEM_BODY_ATTACK CHAR_FORM(3)
#define ITEM_BODY_DEFENSE CHAR_FORM(4)
#define ITEM_BODY_ONE_UP CHAR_FORM(5)  /* standalone Item_1Up, never a support drop */
#define ITEM_ONE_UP_CYLINDER_Z 30.0f   /* archetype's CollisionCylinder.Translation */

enum { IEV_PICKUP };

typedef struct {
    uint32_t body;            /* pickup kind, and mesh selector except for particle-only 1-Ups */
    int heal, taken;          /* heal: ItemToGive1 (health, or the speed item's seconds) */
    float pos[3];             /* actor location (1-Up cylinder is offset above it) */
    float radius, height;     /* collision cylinder; height is the half height */
    float scale, yaw;         /* mesh component Scale, actor + component yaw (radians) */
    /* Dropped by a patch robot (items_drop): gone on a restart; hidden for delay, then falling until it lands. */
    int dropped, falling;
    float delay, vel[2];
} Item;

typedef struct {
    int type, item;
    float pos[3];
} ItemEvent;

typedef struct {
    Item it[ITEM_MAX];
    int count, placed, placed_one_ups, clip;
    float time;
    ItemEvent events[ITEM_MAX];
    int event_count;
} Items;

typedef struct {
    uint32_t body;
    int32_t heal;
    float pos[3], radius, height, scale, yaw;
} ItemRecord;

static inline void items_reset(Items *s) {
    s->count = s->placed;
    for (int i = 0; i < s->count; i++)
        if (s->it[i].body != ITEM_BODY_ONE_UP) s->it[i].taken = 0;
}

/* Snapshot only pick-once placements, by MN9I ordinal. Drops and regular pickups aren't persisted. */
static inline uint32_t items_one_ups_taken(const Items *s) {
    uint32_t taken = 0;
    for (int i = 0; i < s->placed; i++)
        if (s->it[i].body == ITEM_BODY_ONE_UP && s->it[i].taken) taken |= 1u << i;
    return taken;
}

static inline void items_restore_one_ups(Items *s, uint32_t taken) {
    for (int i = 0; i < s->placed; i++)
        if (s->it[i].body == ITEM_BODY_ONE_UP) s->it[i].taken = (taken >> i) & 1u;
}

/* MN9Spt01Pawn.SpawnItem -> MN9PickupItem.Init: state DropWait hides it for delay, Drop launches it (PHYS_Falling)
   and Landed switches to Pickup. kind supplies the mesh, heal and cylinder. Returns the item or -1 when full. */
static inline int items_drop(Items *s, const Item *kind, float y, float z, float vy, float vz, float delay) {
    if (s->count >= ITEM_MAX || s->count - s->placed_one_ups >= ITEM_STANDARD_MAX) return -1;
    Item *it = &s->it[s->count];
    *it = *kind;
    it->taken = 0;
    it->pos[1] = y;
    it->pos[2] = z;
    it->dropped = it->falling = 1;
    it->delay = delay;
    it->vel[0] = vy;
    it->vel[1] = vz;
    return s->count++;
}

/* Drop: world gravity until the cylinder's bottom meets the floor (walls are ignored). */
static inline void items_fall(Items *s, const CollisionGrid *g, const Level *lv, float dt) {
    for (int i = s->placed; i < s->count; i++) {
        Item *it = &s->it[i];
        if (!it->falling) continue;
        if (it->delay > 0.0f) {
            it->delay -= dt;
            continue;
        }
        it->vel[1] += -1800.0f * dt;  /* WorldInfo.DefaultGravityZ */
        const float bottom = it->pos[2] - it->height, next = bottom + it->vel[1] * dt;
        it->pos[1] += it->vel[0] * dt;
        const float floor = it->vel[1] < 0.0f ? collide_down(g, lv, it->pos[1], bottom + 1.0f, next) : COLLIDE_NO_GROUND;
        if (floor > COLLIDE_NO_GROUND) {
            it->pos[2] = floor + it->height;
            it->falling = 0;
        } else it->pos[2] = next + it->height;
        if (it->pos[2] < -20000.0f) it->taken = 1;  /* fell out of the world */
    }
}

/* Placements from items.bin (the model's MN9I section). Returns 0 on success. */
static inline int items_init(Items *s, const Character *model) {
    memset(s, 0, sizeof(*s));
    s->clip = -1;
    uint32_t head[3];
    if (!model || !model->extra || model->extra_size < sizeof(head)) return -1;
    memcpy(head, model->extra, sizeof(head));
    if (memcmp(head, "MN9I", 4) != 0 || head[1] != 1 || model->extra_size < sizeof(head) + head[2] * sizeof(ItemRecord))
        return -1;
    s->count = s->placed = head[2] < ITEM_MAX ? (int)head[2] : ITEM_MAX;
    for (int i = 0; i < s->count; i++) {
        ItemRecord r;
        memcpy(&r, model->extra + sizeof(head) + (size_t)i * sizeof(r), sizeof(r));
        s->placed_one_ups += r.body == ITEM_BODY_ONE_UP;
        s->it[i] = (Item){.body = r.body, .heal = r.heal, .pos = {r.pos[0], r.pos[1], r.pos[2]}, .radius = r.radius,
                          .height = r.height, .scale = r.scale, .yaw = r.yaw};
    }
    s->clip = character_clip(model, "Item_Stay");
    return 0;
}

/* After player_update: restart, pickup by touch. */
static inline void items_update(Items *s, Player *p, float dt) {
    s->event_count = 0;
    s->time += dt;
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_RESPAWN) items_reset(s);
    if (p->dead_time > 0.0f || p->hidden) return;
    float pb[4];
    player_box(p, pb);
    for (int i = 0; i < s->count; i++) {
        Item *it = &s->it[i];
        const float z = it->pos[2] + (it->body == ITEM_BODY_ONE_UP ? ITEM_ONE_UP_CYLINDER_Z : 0.0f);
        if (it->taken || it->falling || pb[2] < it->pos[1] - it->radius || pb[0] > it->pos[1] + it->radius ||
            pb[3] < z - it->height || pb[1] > z + it->height) continue;
        it->taken = 1;
        if (it->body == ITEM_BODY_SPEED) player_give_acxel(p, ACXEL_SPEED, (float)it->heal);
        else if (it->body == ITEM_BODY_ATTACK) player_give_acxel(p, ACXEL_POWER, (float)it->heal);
        else if (it->body == ITEM_BODY_DEFENSE) player_give_acxel(p, ACXEL_ARMOR, (float)it->heal);
        else if (it->body == ITEM_BODY_STOCK) player_give_xel(p, ACXEL_RECOVERY_PATCH);
        else if (it->body == ITEM_BODY_ONE_UP) player_refill_health(p);
        else player_heal(p, it->heal);
        if (s->event_count < (int)(sizeof(s->events) / sizeof(s->events[0])))
            s->events[s->event_count++] = (ItemEvent){IEV_PICKUP, i, {it->pos[0], it->pos[1], it->pos[2]}};
    }
}

static inline uint32_t items_visible(const Items *items, float plane_x, const View *view, const Camera *camera) {
    uint32_t visible = 0;
    for (int index = 0; index < items->count; index++) {
        const Item *item = &items->it[index];
        const float center[3] = {plane_x, item->pos[1], item->pos[2]};
        if (item->body != ITEM_BODY_ONE_UP && !item->taken && item->delay <= 0.0f &&
            view_visible(view, camera, center, 80.0f)) visible |= 1u << index;
    }
    return visible;
}

/* Row-vector 4x3 model matrix; the level plane replaces the placement's X like the other Tutorial actors. */
static inline void item_model(const Item *it, float plane_x, float out[12]) {
    const float a = it->yaw + ITEM_ROT_ORIGIN, c = cosf(a) * it->scale, sn = sinf(a) * it->scale;
    const float m[12] = {c, sn, 0, -sn, c, 0, 0, 0, it->scale, plane_x, it->pos[1], it->pos[2]};
    memcpy(out, m, sizeof(m));
}

#endif
