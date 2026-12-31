#ifndef MN9_CRATE_H
#define MN9_CRATE_H
/* Breakable wooden crates (MN9Gm26Pawn, archetype Gm26_TypeWood), after the class script:
   - world geometry (bWorldGeometry, bCanBeBaseForPawns): Beck, enemies and shots collide with them;
   - TakeDamage: buster hits take Health; once Health <= BreakTexHealth the material's Change_Tex shows the broken
     texture; at 0 PlayDying -> BootExplosionEffect 100 above the pawn;
   - PHYS_Walking: a crate whose support breaks falls and plays LandedSound; landing on Beck is EncroachingOn
     (EncroachDamagePlayer, then KilledBy: the crate breaks). */
#include "character.h"
#include "player.h"

#define CRATE_MAX 128  /* Shot.crate_hits: two 64-bit masks; Military Base: 41 crates, 21 barrels, 44 mines */
#define CRATE_KINDS 9            /* stage package crates0..8: two crate archetypes, barrels (Gm27), mines (Gm28), Mine's Gm24_Bs04 and its three Zk21 rocks, the Mine's Zk23 container */
#define CRATE_WALLS 4            /* DynamicBlockingVolumes Kismet has moved onto the plane; boss-room doors / Bs10 */
#define CRATE_SHOT_DAMAGE 8
#define CRATE_ENCROACH_DAMAGE 2  /* MN9Gm26Pawn.EncroachDamagePlayer */
#define CRATE_EFFECT_HEIGHT 100.0f  /* BootExplosionEffect: Location + (0, 0, 100) */
#define GM17_ICE_BLOCKS 6
#define GM17_ICE_SPACING 96.0f      /* MN9Gm17WaterPillarPawn.HeightIceBlock */

enum { CEV_HIT, CEV_BREAK, CEV_LAND, CEV_EXPLODE, CEV_CRACK, CEV_SWITCH };
/* CRATE_SHUTTER / CRATE_TANK: the Ray stage's MN9Gm60Pawn shutters and MN9Gm61Pawn tanks (fixed, CollisionCylinder
   boxes; TakeDamage cracks them at BreakHp[1] = broken_health and BreakHp[0] = CRATE_CRACK_HEALTH, BootBreakEffect at
   the Location). */
/* CRATE_ENEMY: an enemy comes out when it breaks (the Prison's MN9Zk35Container: prison.h). */
/* CRATE_SWITCH: the Robot Factory's MN9Gm42Pawn: a hit switches it on (health broken_health, the dash texture),
   never breaks; factory.h switches it off again. CRATE_PROP: only drawn (no box, no hits). */
/* CRATE_CARRIED: an MN9Zk23Pawn's Gm26_TypeZk23, spawned and steered by zk23_container.h. */
enum { CRATE_FIXED = 1, CRATE_BEDROCK = 2, CRATE_MACHINE_ONLY = 4, CRATE_ROCK = 8, CRATE_BARREL = 16, CRATE_SHUTTER = 32,
       CRATE_TANK = 64, CRATE_ENEMY = 128, CRATE_SWITCH = 256, CRATE_PROP = 512, CRATE_MINE = 1024, CRATE_CARRIED = 2048, CRATE_SLIPPERY = 4096 };
#define CRATE_CRACK_HEALTH 8
#define CRATE_THROW_DAMAGE 1  /* MN9Gm26Pawn HitAttack (MN9HitInfo_Attack default) while thrown */

typedef struct {
    int alive, grounded, health, kind;
    float x, y, z;           /* pawn location (collision centre) */
    float vz, fall_from;
    float spawn[3];
    float fuse;              /* seconds until the next explosion phase, 0 = not lit */
    int blast_started;       /* mine flame is out, damage is still pending */
    int held;                /* moved by a script (Seismic's thrown block): no gravity, no collision box */
    float roll;              /* actor roll about the depth axis (MN9G v3), radians */
    /* Based on a pawn (SetBase): no gravity, still solid; it breaks on running into Beck (EncroachingOn). */
    int carried;
    /* MN9Gm26Pawn.StateThrow: flying (vy, vz) with no box, breaks on landing, on a wall or on touching Beck. */
    int thrown;
    float vy;
    int pillar_ice;          /* generated Gm17 ice, not a placed crate */
} Crate;

typedef struct {
    float half_width, bottom, top, mesh_z;
    int health, broken_health;
    /* Explosives (crates_set_blast): MN9Gm27Pawn ExplosionDamageRadius / TimeBeforeExplode around CenterHeightOffset;
       MN9Gm28Pawn HurtCylinder (radius, height above) and Touch. */
    float blast_radius, blast_height, blast_center, fuse, blast_delay;
    int blast_damage, touch, cylinder;
    int cryo_stage_explosive; /* stage file slots identify Gm27/Gm28 even in legacy banks without flags */
    uint32_t flags;
} CrateKind;

static inline int crate_mine_gate_rock(const Crate *c, const CrateKind *kind) {
    return (kind->flags & CRATE_MACHINE_ONLY) && c->spawn[0] == 0.0f &&
           (c->spawn[1] == 38502.5f || c->spawn[1] == 38711.0f) &&
           (c->spawn[2] == 650.0f || c->spawn[2] == 838.0f);
}

/* These four placed Gm24 actors have DrawScale3D (.8, .8, .8), absent from the crate bank. */
static inline float crate_scale(const Crate *c, const CrateKind *kind) {
    return crate_mine_gate_rock(c, kind) ? 0.8f : 1.0f;
}

static inline void crate_collision_box(const Crate *c, const CrateKind *kind, float box[4]) {
    const float s = crate_scale(c, kind);
    box[0] = c->y - s * kind->half_width;
    box[1] = c->z + s * kind->bottom;
    box[2] = c->y + s * kind->half_width;
    box[3] = c->z + s * kind->top;
}

typedef struct {
    int type, crate;
    float pos[3];
} CrateEvent;

typedef struct {
    Crate c[CRATE_MAX];
    int count;
    int placed;                     /* the stage's own crates; the rest are spawned (crates_spawn) */
    float plane_x;                  /* the gameplay plane: crates further off it than half_width publish no box */
    float half_width, bottom, top;  /* collision box around the location: y +-half_width, z bottom..top */
    float mesh_z;                   /* mesh origin relative to the location (component Translation) */
    int health, broken_health;      /* HealthMax, BreakTexHealth */
    CrateKind kinds[CRATE_KINDS];   /* kinds[0] repeats the fields above */
    int kind_count;
    float boxes[CRATE_MAX + CRATE_WALLS][4];  /* live crates' boxes and the walls, published to the collision grid */
    uint8_t box_slippery[CRATE_MAX + CRATE_WALLS];
    uint8_t box_cryo_pass[CRATE_MAX + CRATE_WALLS];
    int box_count, pillar_ice_count;
    int carried_boxes;                        /* the carried crates' boxes, last in boxes */
    float walls[CRATE_WALLS][4];
    int wall_count, cryo_wall_plus_one; /* the Factory guardian wall's slot, or 0 if absent */
    CrateEvent events[16];
    int event_count;
} Crates;

/* Placements and defaults from crates.bin (the model's MN9G section). Returns 0 on success. */
int crates_init(Crates *s, const Character *model);
/* Appends another archetype's placements (its crates.bin model) as the next kind. Returns the kind or -1. */
int crates_add_kind(Crates *s, const Character *model);
static inline int crate_factory_pyro_switch(float y, float z) {
    return (y == 42176.0f || y == 42428.0f) && (z == 2746.0f || z == 3147.0f);
}
/* Makes a kind explode instead of breaking: a lit fuse (shot to Health 0, or touched when touch) ends in a blast that
   hurts Beck inside it and lights / damages the other crates it reaches. cylinder: radius around y, height above the
   pawn (mines); else a sphere of radius around the pawn + center (barrels). */
void crates_set_blast(Crates *s, int kind, float radius, float height, float center, int damage, float fuse, int touch,
                      int cylinder);
void crates_setup(Crates *s, float half_width, float bottom, float top, float mesh_z, int health, int broken_health,
                  const float (*pos)[3], int count);
/* Stage package crates<file>.bin: 2 = MN9Gm27Pawn barrels (ExplosionDamageRadius 280 around CenterHeightOffset 96,
   ExplosionDamagePlayer 6, TimeBeforeExplode 0.2), 3 = MN9Gm28Pawn land mines (Touch, HurtCylinder 107 x 384,
   ExplosionDamage 2, TimeBeforeExplode 0.22). */
static inline void crates_stage_blast(Crates *s, int kind, int file) {
    CrateKind *k = &s->kinds[kind];
    if (k->flags & (CRATE_ROCK | CRATE_SHUTTER | CRATE_TANK | CRATE_ENEMY | CRATE_SWITCH | CRATE_PROP)) return;
    /* Campaign banks without class flags use these slots and collision sizes. In packed challenge banks the slot
       alone is not a class indicator, so don't use it to make an unrelated container transparent to W02. */
    if (file == 2 || (k->flags & CRATE_BARREL)) {
        k->cryo_stage_explosive = !k->flags && k->health == 4 && k->half_width == 64.0f && k->top == 192.0f;
        crates_set_blast(s, kind, 280.0f, 0.0f, 96.0f, 6, 0.2f, 0, 0);
    } else if (file == 3 || (k->flags & CRATE_MINE)) {
        k->cryo_stage_explosive = !k->flags && k->health == 4 && k->half_width > 78.4f && k->half_width < 78.5f &&
                                 k->top > 8.1f && k->top < 8.2f;
        crates_set_blast(s, kind, 107.0f, 384.0f, 0.0f, 2, 0.22f, 1, 1);
        k->blast_delay = 0.08f; /* MN9Gm28Pawn.TimeBeforeDamage after StartExplosionEffects */
    }
}
/* Everything back in place, intact (Beck restarted at a checkpoint); spawned crates are gone. */
void crates_reset(Crates *s);
/* A crate of a kind at pos, standing (MN9Bs02Pawn.CreateIceBlocks); returns its index or -1. */
int crates_spawn(Crates *s, CollisionGrid *g, int kind, const float pos[3]);
/* Water Works' crates0: raise a Gm17 column, handling encroachment before publishing its boxes. */
void crates_spawn_ice_column(Crates *s, CollisionGrid *g, Player *p, float x, float y, float ground);
void crates_spawn_ice_column_tracked(Crates *s, CollisionGrid *g, Player *p, float x, float y, float ground,
                                    int blocks[GM17_ICE_BLOCKS]);
/* Breaks crate i as a hit would (CrushBlock). */
void crates_break(Crates *s, CollisionGrid *g, int i);
/* Points the collision grid at the live crates' boxes. */
void crates_attach(Crates *s, CollisionGrid *g);
void crates_refresh(Crates *crates, CollisionGrid *grid);
/* Leaves the carried crates out of the grid (their carriers walk through them) until the next attach / refresh. */
void crates_hide_carried(const Crates *s, CollisionGrid *g);
/* The kind flagged CRATE_CARRIED, or -1. */
int crates_carried_kind(const Crates *s);
/* Solid walls (y0, z0, y1, z1) published with the crates; n = 0 removes them. */
void crates_set_walls(Crates *s, CollisionGrid *g, const float (*walls)[4], int n);
/* After player_update and enemies_update: shot hits, falling and landing. Appends to the frame's events,
   including any breaks by stage machinery before this step. */
void crates_step(Crates *s, Player *p, const Level *lv, float dt);
static inline void crates_update(Crates *s, Player *p, const Level *lv, float dt) {
    s->event_count = 0;
    crates_step(s, p, lv, dt);
}
/* Change_Tex: the broken texture (the model's dash slot) once damaged. */
static inline int crate_broken(const Crates *s, const Crate *c) {
    const CrateKind *k = &s->kinds[c->kind];
    return c->health <= k->broken_health && c->health < k->health;
}
/* World translation of the crate mesh. */
static inline void crate_origin(const Crates *s, const Crate *c, float out[3]) {
    out[0] = c->x;
    out[1] = c->y;
    out[2] = c->z + s->kinds[c->kind].mesh_z * crate_scale(c, &s->kinds[c->kind]);
}
/* Row-vector view matrix with the mesh translated to t: translate, then view. */
static inline void crate_matrix(const float view[16], const float t[3], float out[16]) {
    for (int i = 0; i < 12; i++) out[i] = view[i];
    for (int j = 0; j < 4; j++) out[12 + j] = t[0] * view[j] + t[1] * view[4 + j] + t[2] * view[8 + j] + view[12 + j];
}
/* As crate_matrix for crate c, with its roll (FRotationMatrix: Y axis (0, cos, -sin), Z axis (0, sin, cos)) turning
   the mesh about the location, mesh_z applied in the rolled frame. */
static inline void crate_model_matrix(const Crates *s, const Crate *c, const float view[16], float out[16]) {
    const CrateKind *kind = &s->kinds[c->kind];
    const float scale = crate_scale(c, kind), mz = kind->mesh_z * scale;
    if (c->roll == 0.0f) {
        const float t[3] = {c->x, c->y, c->z + mz};
        crate_matrix(view, t, out);
        if (scale != 1.0f)
            for (int i = 0; i < 12; i++) out[i] *= scale;
        return;
    }
    const float cs = cosf(c->roll), sn = sinf(c->roll);
    const float model[4][3] = {{1, 0, 0}, {0, cs, -sn}, {0, sn, cs}, {c->x, c->y + mz * sn, c->z + mz * cs}};
    for (int r = 0; r < 4; r++)
        for (int j = 0; j < 4; j++)
            out[r * 4 + j] = (model[r][0] * view[j] + model[r][1] * view[4 + j] + model[r][2] * view[8 + j]) *
                             (r == 3 ? 1.0f : scale) + (r == 3 ? view[12 + j] : 0.0f);
}

#endif
