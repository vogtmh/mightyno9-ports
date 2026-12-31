#include "crate.h"

#include <math.h>
#include <string.h>

#define GRAVITY -1800.0f     /* WorldInfo.DefaultGravityZ */
#define MAX_FALL 2400.0f
/* Placed crates overlap their support by a few units; lift them onto it. The second Tutorial stack's top crate
   overlaps 4.6 plus the 4 its supports are lifted out of the floor. */
#define SETTLE 16.0f
#define LAND_SOUND_FALL 24.0f  /* shorter settles at the start are silent */

typedef struct {
    char magic[4];
    uint32_t version, count;
    float half_width, bottom, top, mesh_z;
    int32_t health, broken_health;
} CrateHeader;

static int read_header(const Character *model, CrateHeader *h, uint32_t *flags, size_t *offset) {
    if (!model || !model->extra || model->extra_size < sizeof(*h)) return -1;
    memcpy(h, model->extra, sizeof(*h));
    if (memcmp(h->magic, "MN9G", 4) != 0 || h->version < 1 || h->version > 3 || h->count > CRATE_MAX)
        return -1;
    *offset = sizeof(*h) + (h->version >= 2 ? sizeof(*flags) : 0);
    if (model->extra_size < *offset + (size_t)h->count * (h->version >= 3 ? 16u : 12u)) return -1;
    *flags = 0;
    if (h->version >= 2) memcpy(flags, model->extra + sizeof(*h), sizeof(*flags));
    if (*flags & ~(uint32_t)(CRATE_FIXED | CRATE_BEDROCK | CRATE_MACHINE_ONLY | CRATE_ROCK | CRATE_BARREL | CRATE_SHUTTER |
                             CRATE_TANK | CRATE_ENEMY | CRATE_SWITCH | CRATE_PROP | CRATE_MINE | CRATE_CARRIED | CRATE_SLIPPERY)) return -1;
    return 0;
}

/* Placement i of a crate tail: x y z (v1/v2) or x y z roll (v3). */
static void placement(const Character *model, const CrateHeader *h, size_t offset, uint32_t i, float pos[3],
                      float *roll) {
    const size_t stride = h->version >= 3 ? 16u : 12u;
    memcpy(pos, model->extra + offset + i * stride, 12);
    *roll = 0.0f;
    if (h->version >= 3) memcpy(roll, model->extra + offset + i * stride + 12, 4);
}

int crates_init(Crates *s, const Character *model) {
    memset(s, 0, sizeof(*s));
    CrateHeader h;
    uint32_t flags;
    size_t offset;
    if (read_header(model, &h, &flags, &offset)) return -1;
    float pos[CRATE_MAX][3], rolls[CRATE_MAX];
    const int count = h.count < CRATE_MAX ? (int)h.count : CRATE_MAX;
    for (int i = 0; i < count; i++) placement(model, &h, offset, (uint32_t)i, pos[i], &rolls[i]);
    crates_setup(s, h.half_width, h.bottom, h.top, h.mesh_z, h.health, h.broken_health, (const float (*)[3])pos, count);
    for (int i = 0; i < s->count; i++) s->c[i].roll = rolls[i];
    s->kinds[0].flags = flags;
    return 0;
}

int crates_add_kind(Crates *s, const Character *model) {
    CrateHeader h;
    uint32_t flags;
    size_t offset;
    if (s->kind_count < 1 || s->kind_count >= CRATE_KINDS || read_header(model, &h, &flags, &offset)) return -1;
    const int kind = s->kind_count++;
    s->kinds[kind] = (CrateKind){.half_width = h.half_width, .bottom = h.bottom, .top = h.top, .mesh_z = h.mesh_z,
                                 .health = h.health > 0 ? h.health : 1, .broken_health = h.broken_health, .flags = flags};
    for (uint32_t i = 0; i < h.count && s->count < CRATE_MAX; i++) {
        Crate *c = &s->c[s->count++];
        placement(model, &h, offset, i, c->spawn, &c->roll);
        c->kind = kind;
    }
    s->placed = s->count;
    crates_reset(s);
    return kind;
}

void crates_setup(Crates *s, float half_width, float bottom, float top, float mesh_z, int health, int broken_health,
                  const float (*pos)[3], int count) {
    memset(s, 0, sizeof(*s));
    s->half_width = half_width;
    s->bottom = bottom;
    s->top = top;
    s->mesh_z = mesh_z;
    s->health = health > 0 ? health : 1;
    s->broken_health = broken_health;
    s->kinds[0] = (CrateKind){.half_width = half_width, .bottom = bottom, .top = top, .mesh_z = mesh_z,
                              .health = s->health, .broken_health = broken_health};
    s->kind_count = 1;
    s->count = count < CRATE_MAX ? count : CRATE_MAX;
    for (int i = 0; i < s->count; i++) memcpy(s->c[i].spawn, pos[i], sizeof(s->c[i].spawn));
    s->placed = s->count;
    crates_reset(s);
}

static int crate_cryo_pass(const CrateKind *kind) {
    /* HitTouched excludes Gm24 (including its Zk21Rock subclass), Gm27 barrels and Gm28 mines. */
    return (kind->flags & (CRATE_ROCK | CRATE_BARREL | CRATE_MINE)) || kind->cryo_stage_explosive;
}

static void refresh_boxes(Crates *s) {
    s->box_count = s->pillar_ice_count = 0;
    /* Keep pillar ice first for Zk14 and slippery footing, and carried boxes last for crates_hide_carried. */
    for (int pass = s->count > s->placed ? 0 : 1; pass < 3; pass++) {
        if (pass == 2) {
            for (int i = 0; i < s->wall_count; i++) {
                s->box_slippery[s->box_count] = 0;
                s->box_cryo_pass[s->box_count] = i + 1 == s->cryo_wall_plus_one;
                memcpy(s->boxes[s->box_count++], s->walls[i], sizeof(s->walls[i]));
            }
            s->carried_boxes = s->box_count;
        }
        for (int i = pass == 0 ? s->placed : 0; i < s->count; i++) {
            const Crate *c = &s->c[i];
            if (!c->alive || c->held || c->thrown || (c->carried ? 2 : c->pillar_ice ? 0 : 1) != pass) continue;
            const CrateKind *k = &s->kinds[c->kind];
            if ((k->flags & CRATE_PROP) ||
                ((k->flags & CRATE_SWITCH) && crate_factory_pyro_switch(c->y, c->z))) continue;
            /* Background ones (Mine's Gm23_25 rocks at x -442 / -682, the Oil Platform's piles): their cylinder misses the plane. */
            if (fabsf(c->x - s->plane_x) > k->half_width * crate_scale(c, k)) continue;
            s->box_slippery[s->box_count] = c->pillar_ice || (k->flags & CRATE_SLIPPERY);
            s->box_cryo_pass[s->box_count] = crate_cryo_pass(k);
            crate_collision_box(c, k, s->boxes[s->box_count++]);
        }
        if (pass == 0) s->pillar_ice_count = s->box_count;
    }
    s->carried_boxes = s->box_count - s->carried_boxes;
}

void crates_reset(Crates *s) {
    s->count = s->placed;
    for (int i = 0; i < s->count; i++) {
        Crate *c = &s->c[i];
        c->alive = 1;
        c->grounded = 1;
        c->health = s->kinds[c->kind].health;
        c->x = c->spawn[0];
        c->y = c->spawn[1];
        c->z = c->fall_from = c->spawn[2];
        c->vz = 0;
        c->fuse = 0.0f;
        c->blast_started = 0;
    }
    refresh_boxes(s);
}

void crates_attach(Crates *s, CollisionGrid *g) {
    g->boxes = (const float (*)[4])s->boxes;
    g->box_count = s->box_count;
    g->box_slippery = s->box_slippery;
    g->box_cryo_pass = s->box_cryo_pass;
    g->box_cryo_pass_count = s->box_count;
    g->pillar_ice_count = s->pillar_ice_count;
}

void crates_refresh(Crates *crates, CollisionGrid *grid) {
    refresh_boxes(crates);
    crates_attach(crates, grid);
}

void crates_hide_carried(const Crates *s, CollisionGrid *g) {
    if (g->boxes == (const float (*)[4])s->boxes)
        g->box_cryo_pass_count = g->box_count = s->box_count - s->carried_boxes;
}

int crates_carried_kind(const Crates *s) {
    for (int k = 0; k < s->kind_count; k++)
        if (s->kinds[k].flags & CRATE_CARRIED) return k;
    return -1;
}

void crates_set_walls(Crates *s, CollisionGrid *g, const float (*walls)[4], int n) {
    s->wall_count = n < CRATE_WALLS ? n : CRATE_WALLS;
    if (s->wall_count > 0) memcpy(s->walls, walls, sizeof(s->walls[0]) * (size_t)s->wall_count);
    s->cryo_wall_plus_one = 0;
    if (g->cryo_guardian_wall_set)
        for (int i = 0; i < s->wall_count; i++)
            if (!memcmp(s->walls[i], g->cryo_guardian_wall, sizeof(s->walls[i]))) {
                s->cryo_wall_plus_one = i + 1;
                break;
            }
    refresh_boxes(s);
    crates_attach(s, g);
}

static void add_event(Crates *s, int type, int crate, float y, float z) {
    if (s->event_count >= (int)(sizeof(s->events) / sizeof(s->events[0]))) return;
    const Crate *c = &s->c[crate];
    s->events[s->event_count++] = (CrateEvent){type, crate, {c->x, y, z}};
}

static void destroy(Crates *s, int i) {
    Crate *c = &s->c[i];
    const CrateKind *k = &s->kinds[c->kind];
    if (k->blast_damage > 0) {  /* explosives: TakeDamage -> StartWarning; the fuse burns, then the blast */
        if (c->fuse <= 0.0f) c->fuse = k->fuse > 0.0f ? k->fuse : 0.01f;
        return;
    }
    c->alive = 0;
    add_event(s, CEV_BREAK, i, c->y,
              c->z + ((c->pillar_ice || (k->flags & (CRATE_ROCK | CRATE_SHUTTER | CRATE_TANK))) ? 0 : CRATE_EFFECT_HEIGHT));
}

static void damage(Crates *s, int i, int amount, float y, float z) {
    Crate *c = &s->c[i];
    const CrateKind *k = &s->kinds[c->kind];
    if (k->flags & CRATE_SWITCH) {  /* MN9Gm42Pawn.TakeDamage: StateSwitchON (factory.h owns the time-out) */
        c->health = k->broken_health;
        add_event(s, CEV_SWITCH, i, y, z);
        return;
    }
    const int before = c->health;
    c->health -= amount;
    add_event(s, CEV_HIT, i, y, z);
    /* MN9Gm60Pawn / MN9Gm61Pawn.TakeDamage: 'Break' 1 at BreakHp[1], 2 at BreakHp[0], each with SeTable[1]. */
    if ((k->flags & (CRATE_SHUTTER | CRATE_TANK)) && c->health > 0 &&
        ((before > k->broken_health && c->health <= k->broken_health) ||
         (before > CRATE_CRACK_HEALTH && c->health <= CRATE_CRACK_HEALTH)))
        add_event(s, CEV_CRACK, i, c->y, c->z);
    if (c->health <= 0) destroy(s, i);
}

static int spawn_crate(Crates *s, int kind, const float pos[3]) {
    int i = s->placed;
    while (i < s->count && s->c[i].alive) i++;
    if (i >= CRATE_MAX || kind < 0 || kind >= s->kind_count) return -1;
    if (i == s->count) s->count++;
    Crate *c = &s->c[i];
    memset(c, 0, sizeof(*c));
    memcpy(c->spawn, pos, sizeof(c->spawn));
    c->kind = kind;
    c->alive = c->grounded = 1;
    c->health = s->kinds[kind].health;
    c->x = pos[0];
    c->y = pos[1];
    c->z = c->fall_from = pos[2];
    return i;
}

int crates_spawn(Crates *s, CollisionGrid *g, int kind, const float pos[3]) {
    const int i = spawn_crate(s, kind, pos);
    if (i >= 0) crates_refresh(s, g);
    return i;
}

void crates_break(Crates *s, CollisionGrid *g, int i) {
    if (i < 0 || i >= s->count || !s->c[i].alive) return;
    destroy(s, i);
    crates_refresh(s, g);
}

void crates_set_blast(Crates *s, int kind, float radius, float height, float center, int damage, float fuse, int touch,
                      int cylinder) {
    if (kind < 0 || kind >= s->kind_count) return;
    CrateKind *k = &s->kinds[kind];
    k->blast_radius = radius;
    k->blast_height = height;
    k->blast_center = center;
    k->blast_damage = damage;
    k->fuse = fuse;
    k->blast_delay = 0.0f;
    k->touch = touch;
    k->cylinder = cylinder;
    if (k->cryo_stage_explosive) refresh_boxes(s);
}

/* DoDamage (HurtRadius / HurtCylinder): Beck inside takes the player damage; crates take ExplosionDamageEnemy and
   other explosives light up. */
#define BLAST_CRATE_DAMAGE 24  /* MN9Gm27Pawn.ExplosionDamageEnemy */
static void explode_damage(Crates *s, int i, Player *p) {
    Crate *c = &s->c[i];
    const CrateKind *k = &s->kinds[c->kind];
    c->alive = 0;
    c->fuse = 0.0f;
    const float cz = c->z + k->blast_center;
    const float py = p->y, pz = p->z + 64.0f;
    const int inside = k->cylinder ? fabsf(py - c->y) < k->blast_radius + 34.0f && p->z < c->z + k->blast_height &&
                                         p->z + 128.0f > c->z + k->bottom
                                   : (py - c->y) * (py - c->y) + (pz - cz) * (pz - cz) <
                                         (k->blast_radius + 34.0f) * (k->blast_radius + 34.0f);
    if (inside && p->dead_time <= 0.0f && !p->hidden && player_vulnerable(p)) player_hurt(p, k->blast_damage, c->y);
    for (int j = 0; j < s->count; j++) {
        Crate *o = &s->c[j];
        if (j == i || !o->alive) continue;
        const CrateKind *ok = &s->kinds[o->kind];
        const float oy = o->y, oz = o->z + 0.5f * (ok->bottom + ok->top);
        const int reached = k->cylinder ? fabsf(oy - c->y) < k->blast_radius + ok->half_width && oz < c->z + k->blast_height
                                        : (oy - c->y) * (oy - c->y) + (oz - cz) * (oz - cz) <
                                              (k->blast_radius + ok->half_width) * (k->blast_radius + ok->half_width);
        if (!reached) continue;
        if (ok->blast_damage > 0) {
            if (o->fuse <= 0.0f) o->fuse = ok->fuse > 0.0f ? ok->fuse : 0.01f;
        } else if (!(ok->flags & (CRATE_BEDROCK | CRATE_MACHINE_ONLY | CRATE_SWITCH | CRATE_PROP)) &&
                   (o->health -= BLAST_CRATE_DAMAGE) <= 0) {
            destroy(s, j);
        }
    }
}

/* Highest support under crate i's footprint between z_top and z_bottom: level floors and other crates' tops. */
static float support(const Crates *s, int i, const CollisionGrid *level_grid, const Level *lv, float z_top,
                     float z_bottom) {
    const Crate *c = &s->c[i];
    const CrateKind *k = &s->kinds[c->kind];
    const float inset = k->half_width - 4.0f;
    float best = COLLIDE_NO_GROUND;
    for (int n = -1; n <= 1; n++)
        best = fmaxf(best, collide_down(level_grid, lv, c->y + inset * (float)n, z_top, z_bottom));
    for (int j = 0; j < s->count; j++) {
        const Crate *o = &s->c[j];
        const CrateKind *ok = &s->kinds[o->kind];
        if (j == i || !o->alive || o->held || o->thrown || fabsf(o->y - c->y) >= k->half_width + ok->half_width - 1.0f) continue;
        const float top = o->z + ok->top;
        if (top <= z_top && top >= z_bottom && top > best) best = top;
    }
    return best;
}

static int accepts_shot(const CrateKind *kind, const Shot *shot) {
    if ((kind->flags & (CRATE_MACHINE_ONLY | CRATE_PROP)) || shot->refracted) return 0;
    return !(kind->flags & CRATE_BEDROCK) ||
           (shot->kind == SHOT_BLAST && (!shot->ray || shot->ray == PLAYER_WEAPON_BATTALION));
}

static int crate_at_depth(const Crate *crate, const CrateKind *kind, float depth) {
    return fabsf(crate->x - depth) <= kind->half_width * crate_scale(crate, kind) + 32.0f;
}

/* Placed in the background: Pyrogen's arena has 36 crates on scenery about 1400 behind the plane. Only the plane has
   collision, so gravity would drop them through it at every stage start and restart. */
static int crate_background(const Crates *s, int i, const Level *lv) {
    const Crate *c = &s->c[i];
    return i < s->placed && !crate_at_depth(c, &s->kinds[c->kind], lv->plane_x);
}

/* EncroachingOn: an ice block forming or moving into Beck shatters instead of trapping him. */
static void ice_encroach(Crates *s, int i, Player *p, const float pb[4]) {
    const Crate *c = &s->c[i];
    const CrateKind *k = &s->kinds[c->kind];
    if (p->dead_time > 0.0f || p->hidden || !crate_at_depth(c, k, p->plane_x) ||
        pb[0] >= c->y + k->half_width || pb[2] <= c->y - k->half_width ||
        pb[1] >= c->z + k->top || pb[3] <= c->z + k->bottom) return;
    if (p->frozen <= 0.0f && player_vulnerable(p)) player_freeze(p, PLAYER_FREEZE_MASH_ONLY);
    destroy(s, i);
}

void crates_spawn_ice_column_tracked(Crates *s, CollisionGrid *g, Player *p, float x, float y, float ground,
                                    int blocks[GM17_ICE_BLOCKS]) {
    for (int k = 0; k < GM17_ICE_BLOCKS; k++) {
        const float at[3] = {x, y, ground + GM17_ICE_SPACING * (k + 0.5f)};
        blocks[k] = spawn_crate(s, 0, at);
        if (blocks[k] >= 0) s->c[blocks[k]].pillar_ice = 1;
    }
    float body[4];
    player_box(p, body);
    for (int k = 0; k < GM17_ICE_BLOCKS; k++) if (blocks[k] >= 0) {
        ice_encroach(s, blocks[k], p, body);
        if (!s->c[blocks[k]].alive) blocks[k] = -1;
    }
    crates_refresh(s, g);
}

void crates_spawn_ice_column(Crates *s, CollisionGrid *g, Player *p, float x, float y, float ground) {
    int blocks[GM17_ICE_BLOCKS];
    crates_spawn_ice_column_tracked(s, g, p, x, y, ground, blocks);
}

void crates_step(Crates *s, Player *p, const Level *lv, float dt) {
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_RESPAWN) crates_reset(s);
    /* Shots stop on the crates' faces (they are in the collision grid): a hit there is a hit on the crate. */
    for (int e = 0; e < p->event_count; e++) {
        const PlayerEvent *ev = &p->events[e];
        if ((ev->type != PEV_SHOT_HIT && ev->type != PEV_SHOT_BOUNCE) || ev->shot < 0 || ev->shot >= PLAYER_MAX_SHOTS) continue;
        const Shot *shot = &p->shots[ev->shot];
        for (int i = 0; i < s->count; i++) {
            Crate *c = &s->c[i];
            const CrateKind *k = &s->kinds[c->kind];
            float box[4];
            crate_collision_box(c, k, box);
            if (!c->alive || (player_shot_is_ray_cryo(shot) && crate_cryo_pass(k)) || !crate_at_depth(c, k, ev->pos[0]) ||
                ev->pos[1] < box[0] - 1.0f || ev->pos[1] > box[2] + 1.0f ||
                ev->pos[2] < box[1] - 1.0f || ev->pos[2] > box[3] + 1.0f) continue;
            if (!accepts_shot(k, shot)) break;
            const int amount = (k->flags & CRATE_ROCK) ? player_shot_damage(shot) : CRATE_SHOT_DAMAGE;
            if (amount <= 0) break;
            damage(s, i, amount, ev->pos[1], ev->pos[2]);
            break;
        }
    }
    for (int shot_index = 0; shot_index < PLAYER_MAX_SHOTS; shot_index++) {
        Shot *shot = &p->shots[shot_index];
        if (player_shot_is_ray_cryo(shot)) {
            if (!shot->cryo_swept || shot->refracted ||
                (shot->previous_y == shot->pos[1] && shot->previous_z == shot->pos[2])) continue;
            /* These actors still take the hit. Use the clipped sweep, not the rebound event, since
               the shot can cross several of them and still hit a real blocker on this tick. */
            for (int index = 0; index < s->count; index++) {
                Crate *crate = &s->c[index];
                const CrateKind *k = &s->kinds[crate->kind];
                const uint64_t bit = UINT64_C(1) << (index & 63);
                if (!crate->alive || crate->held || crate->thrown || !crate_cryo_pass(k) || !accepts_shot(k, shot) ||
                    !crate_at_depth(crate, k, shot->pos[0]) || (shot->crate_hits[index >> 6] & bit)) continue;
                float box[4];
                crate_collision_box(crate, k, box);
                const float t = player_shot_box_entry(shot, box);
                if (t >= 1.0f) continue;
                shot->crate_hits[index >> 6] |= bit;
                damage(s, index, (k->flags & CRATE_ROCK) ? player_shot_damage(shot) : CRATE_SHOT_DAMAGE,
                       shot->previous_y + t * (shot->pos[1] - shot->previous_y),
                       shot->previous_z + t * (shot->pos[2] - shot->previous_z));
            }
            continue;
        }
        if (!shot->powered || !shot->swept ||
            (shot->kind != SHOT_BUSTER && (shot->kind != SHOT_FREEZE || shot->ray))) continue;
        for (int index = 0; index < s->count; index++) {
            Crate *crate = &s->c[index];
            const CrateKind *k = &s->kinds[crate->kind];
            const uint64_t bit = UINT64_C(1) << (index & 63);
            if (!crate->alive || !crate_at_depth(crate, k, shot->pos[0]) ||
                !accepts_shot(k, shot) || (shot->crate_hits[index >> 6] & bit)) continue;
            const float entry = shot->dir > 0 ? crate->y - k->half_width : crate->y + k->half_width;
            const float span = shot->pos[1] - shot->previous_y;
            const float fraction = fabsf(span) > 1e-5f ? (entry - shot->previous_y) / span : 0.0f;
            if (fraction < 0.0f || fraction > 1.0f ||
                fmaxf(shot->previous_y, shot->pos[1]) < crate->y - k->half_width ||
                fminf(shot->previous_y, shot->pos[1]) > crate->y + k->half_width) continue;
            const float height = shot->previous_z + (shot->pos[2] - shot->previous_z) * fraction;
            if (height < crate->z + k->bottom || height > crate->z + k->top) continue;
            shot->crate_hits[index >> 6] |= bit;
            player_shot_impact(p, shot_index, entry, height);
            damage(s, index, player_shot_damage(shot), entry, height);
        }
    }
    float attack_boxes[3][4];
    int attack_dirs[3];
    const int volumes = player_attack_boxes(p, attack_boxes, attack_dirs);
    for (int volume = 0; volume < volumes; volume++) {
        const float *attack_box = attack_boxes[volume];
        for (int index = 0; index < s->count; index++) {
            Crate *crate = &s->c[index];
            const CrateKind *kind = &s->kinds[crate->kind];
            const uint64_t bit = UINT64_C(1) << (index & 63);
            if (!crate->alive || !crate_at_depth(crate, kind, p->plane_x) ||
                (kind->flags & (CRATE_BEDROCK | CRATE_MACHINE_ONLY | CRATE_PROP)) ||
                (p->attack.crate_hits[index >> 6] & bit) ||
                attack_box[0] > crate->y + kind->half_width || attack_box[2] < crate->y - kind->half_width ||
                attack_box[1] > crate->z + kind->top || attack_box[3] < crate->z + kind->bottom) continue;
            p->attack.crate_hits[index >> 6] |= bit;
            damage(s, index, player_attack_damage(p), crate->y, crate->z);
            player_melee_contact_rumble(p);
            /* MN9Shell_Pl03Tackle.HitTouched passes over mines (MN9Gm28Pawn); whatever else stands throws her back. */
            if (crate->alive && !(kind->flags & CRATE_MINE) && !kind->cylinder) player_ray_tackle_bump(p);
        }
    }
    /* Blasts and propellers (bZoneHit areas), once per damage pulse. */
    for (int shot_index = 0; shot_index < PLAYER_MAX_SHOTS; shot_index++) {
        Shot *shot = &p->shots[shot_index];
        float area[4];
        if (!player_shot_area(shot, area)) continue;
        for (int index = 0; index < s->count; index++) {
            Crate *crate = &s->c[index];
            const CrateKind *kind = &s->kinds[crate->kind];
            const uint64_t bit = UINT64_C(1) << (index & 63);
            if (!crate->alive || !accepts_shot(kind, shot) || (shot->crate_hits[index >> 6] & bit)) continue;
            if (player_shot_is_pyro_blast(shot)) {
                float box[4];
                crate_collision_box(crate, kind, box);
                /* Mesh crates have one exported horizontal half-width, also used for their depth. */
                const float half_depth = kind->half_width * crate_scale(crate, kind);
                if (kind->flags & (CRATE_SHUTTER | CRATE_TANK) ? !player_pyro_blast_hits_cylinder(shot, crate->x, box) :
                    !player_pyro_blast_hits_box(shot, crate->x, half_depth, box)) continue;
            } else if (player_shot_is_brandish_bomb(shot)) {
                if (!player_shot_area_reaches(shot, crate->x, crate->y, crate->z)) continue;
            } else if (!crate_at_depth(crate, kind, shot->pos[0]) ||
                       area[0] > crate->y + kind->half_width || area[2] < crate->y - kind->half_width ||
                       area[1] > crate->z + kind->top || area[3] < crate->z + kind->bottom) continue;
            shot->crate_hits[index >> 6] |= bit;
            damage(s, index, player_shot_damage(shot), crate->y, crate->z);
            player_area_contact_rumble(p, shot);
        }
    }
    /* Gravity, lowest crates first so a stack settles in one update. */
    float pb[4];
    player_box(p, pb);
    for (int i = 0; i < s->count; i++) {
        Crate *c = &s->c[i];
        const CrateKind *k = &s->kinds[c->kind];
        if (!c->alive) continue;
        /* MN9Gm28Pawn.Touch: Beck stepping on a mine lights it. */
        if (k->touch && crate_at_depth(c, k, p->plane_x) && c->fuse <= 0.0f &&
            p->dead_time <= 0.0f && pb[0] < c->y + k->half_width &&
            pb[2] > c->y - k->half_width && pb[1] < c->z + k->top + 4.0f && pb[3] > c->z + k->bottom)
            c->fuse = k->fuse > 0.0f ? k->fuse : 0.01f;
        if (c->fuse > 0.0f && (c->fuse -= dt) <= 0.0f) {
            if (!c->blast_started) {
                add_event(s, CEV_EXPLODE, i, c->y, c->z + k->blast_center);
                c->blast_started = 1;
                c->fuse += k->blast_delay;
            }
            if (c->fuse <= 0.0f) explode_damage(s, i, p);
        }
    }
    int order[CRATE_MAX], n = 0;
    for (int i = 0; i < s->count; i++) {
        if (!s->c[i].alive) continue;
        int k = n++;
        for (; k > 0 && s->c[order[k - 1]].z > s->c[i].z; k--) order[k] = order[k - 1];
        order[k] = i;
    }
    CollisionGrid level_grid = p->grid;
    level_grid.box_count = 0;
    float carried[CRATE_MAX] = {0};
    int player_carried = 0;
    for (int k = 0; k < n; k++) {
        const int i = order[k];
        Crate *c = &s->c[i];
        const CrateKind *kind = &s->kinds[c->kind];
        if (c->thrown) {
            level_grid.plane_x = c->x;
            const float ny = c->y + c->vy * dt, side = c->vy < 0.0f ? -kind->half_width : kind->half_width;
            c->vz = fmaxf(c->vz + GRAVITY * dt, -MAX_FALL);
            const float drop = c->vz * dt, bottom = c->z + kind->bottom;
            const int wall = (collide_sweep(&level_grid, lv, bottom + 1.0f, c->z + kind->top - 1.0f, c->y + side * 0.5f, ny + side) -
                              (ny + side)) * (c->vy < 0.0f ? -1.0f : 1.0f) < 0.0f;
            const float ground = c->vz < 0.0f ? support(s, i, &level_grid, lv, bottom, bottom + drop - 0.5f) : COLLIDE_NO_GROUND;
            c->y = ny;
            c->z += drop;
            /* MN9AIPawn.Touch -> HitTouch (bCollisionDamage) -> HitTouched: KilledBy. */
            const int touch = crate_at_depth(c, kind, p->plane_x) && p->dead_time <= 0.0f && !p->hidden &&
                              pb[0] < c->y + kind->half_width && pb[2] > c->y - kind->half_width &&
                              pb[1] < c->z + kind->top && pb[3] > c->z + kind->bottom;
            if (touch && player_vulnerable(p)) player_hurt(p, CRATE_THROW_DAMAGE, c->y);
            if (COLLIDE_HIT_GROUND(ground)) c->z = ground - kind->bottom;
            if (wall || touch || COLLIDE_HIT_GROUND(ground)) destroy(s, i);  /* StateThrow.HitWall / Landed */
            continue;
        }
        if (c->carried) {
            /* EncroachingOn: the carrier drives it into Beck (not standing on top): EncroachDamagePlayer, KilledBy. */
            if (crate_at_depth(c, kind, p->plane_x) && p->dead_time <= 0.0f && !p->hidden && player_vulnerable(p) &&
                pb[0] < c->y + kind->half_width - 1.0f && pb[2] > c->y - kind->half_width + 1.0f &&
                pb[1] + 2.0f < c->z + kind->top && pb[3] > c->z + kind->bottom) {
                player_hurt(p, CRATE_ENCROACH_DAMAGE, c->y);
                destroy(s, i);
            }
            continue;
        }
        if (kind->touch || (kind->flags & CRATE_FIXED) || c->held || crate_background(s, i, lv)) continue;
        level_grid.plane_x = c->x;
        float sideways = 0;
        if (c->grounded) {
            const float bottom = c->z + kind->bottom;
            for (uint32_t floor = 0; floor < lv->move_floor_count; floor++) {
                const LevelMoveFloor *f = &lv->move_floors[floor];
                if (c->y + kind->half_width > f->box[0] - SETTLE &&
                    c->y - kind->half_width < f->box[2] + SETTLE &&
                    bottom >= f->box[1] - SETTLE && bottom <= f->box[3] + SETTLE) {
                    sideways = f->speed * dt;
                    break;
                }
            }
            for (int below = 0; sideways == 0 && below < s->count; below++) {
                const Crate *other = &s->c[below];
                const CrateKind *ok = &s->kinds[other->kind];
                if (carried[below] != 0 && other->alive && fabsf(bottom - (other->z + ok->top)) < 2 &&
                    fabsf(c->y - (other->y - carried[below])) < kind->half_width + ok->half_width - 1)
                    sideways = carried[below];
            }
        }
        if (sideways != 0) {
            const float old_y = c->y, direction = sideways < 0 ? -1.0f : 1.0f;
            const float edge = old_y + direction * kind->half_width;
            float target = old_y + collide_sweep(&level_grid, lv, c->z + kind->bottom + SETTLE,
                                                c->z + kind->top - 1, edge, edge + sideways) - edge;
            for (int other = 0; other < s->count; other++) {
                const Crate *o = &s->c[other];
                const CrateKind *ok = &s->kinds[o->kind];
                if (other == i || !o->alive || o->held || o->thrown ||
                    fabsf(o->x - c->x) > kind->half_width + ok->half_width ||
                    c->z + kind->bottom >= o->z + ok->top - 1 || c->z + kind->top <= o->z + ok->bottom + 1) continue;
                const float stop = o->y - direction * (kind->half_width + ok->half_width);
                if ((o->y - old_y) * direction > 0 && (target - stop) * direction > 0) target = stop;
            }
            c->y = target;
            carried[i] = target - old_y;
            if (!player_carried && p->grounded && p->dead_time <= 0 && crate_at_depth(c, kind, p->plane_x) &&
                fabsf(p->z - (c->z + kind->top)) < 2 && fabsf(p->y - old_y) < kind->half_width + 24) {
                const float edge_y = p->y + direction * 34;
                p->y += collide_sweep(&p->grid, lv, p->z + 36, p->z + (p->crouch ? 60 : 128) - 1,
                                      edge_y, edge_y + carried[i]) - edge_y;
                player_box(p, pb);
                player_carried = 1;
            }
        }
        c->vz = fmaxf(c->vz + GRAVITY * dt, -MAX_FALL);
        const float bottom = c->z + kind->bottom, drop = c->vz * dt;
        const float ground = support(s, i, &level_grid, lv, bottom + SETTLE, bottom + drop - 0.5f);
        if (COLLIDE_HIT_GROUND(ground)) {
            c->z = ground - kind->bottom;
            if (!c->grounded && c->fall_from - c->z > LAND_SOUND_FALL) add_event(s, CEV_LAND, i, c->y, ground);
            c->vz = 0;
            c->grounded = 1;
            c->fall_from = c->z;
        } else {
            if (c->grounded) c->fall_from = c->z;
            c->z += drop;
            c->grounded = 0;
        }
        /* EncroachingOn: a falling wooden crate deals ordinary damage; generated Gm17 ice freezes instead. */
        if (c->pillar_ice) {
            if (sideways != 0.0f || c->z + kind->bottom < bottom) ice_encroach(s, i, p, pb);
        } else if (!c->grounded && crate_at_depth(c, kind, p->plane_x) && p->dead_time <= 0.0f &&
                   !p->hidden && pb[0] < c->y + kind->half_width && pb[2] > c->y - kind->half_width &&
                   pb[1] + 2.0f < c->z + kind->top && pb[3] > c->z + kind->bottom) {
            if (player_vulnerable(p)) player_hurt(p, CRATE_ENCROACH_DAMAGE, c->y);
            destroy(s, i);
        }
        for (uint32_t volume = 0; c->alive && volume < lv->volume_count; volume++) {
            const LevelVolume *v = &lv->volumes[volume];
            /* The Factory fields' decorative collision stops belt cargo just short of their kill brushes. */
            const float right_contact = sideways > 0.0f && v->type == VOLUME_KILL &&
                v->box[0] == 18816.0f && v->box[1] == 704.0f &&
                v->box[2] == 18880.0f && v->box[3] == 960.0f ? 1.0f : 0.0f;
            const float left_contact = sideways < 0.0f && v->type == VOLUME_KILL &&
                v->box[0] == 17408.0f && v->box[1] == 1651.0f &&
                v->box[2] == 17472.0f && v->box[3] == 2163.0f ? 1.0f : 0.0f;
            if ((v->type == VOLUME_KILL || v->type == VOLUME_FALL_OUT) &&
                c->y + kind->half_width + right_contact > v->box[0] &&
                c->y - kind->half_width - left_contact < v->box[2] &&
                c->z + kind->top > v->box[1] && c->z + kind->bottom < v->box[3]) destroy(s, i);
        }
        if (c->alive && c->z + kind->top < fminf(-6000, lv->bottom_z)) destroy(s, i);
    }
    refresh_boxes(s);
    crates_attach(s, &p->grid);
}
