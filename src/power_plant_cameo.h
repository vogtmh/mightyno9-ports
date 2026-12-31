#ifndef MN9_POWER_PLANT_CAMEO_H
#define MN9_POWER_PLANT_CAMEO_H
/* The Power Plant's foreground Zk16 swarm and Brandish's cameo (Map06_EGP_Persistent00).
   - MN9Gm22Pawn_0 (Gm22_Archetype.Gm22Pawn): 48 MN9Gm22Child (Zk16_Body1 in its reference pose, no damage) crawl in
     front of the tunnel at X -560. CreateBox makes six boxes at the pawn, 1700 x 460 each; once Beck passes
     LimitLeftY + StartRange they shrink over ChangeBoxTime to their after-sizes and follow Beck's Y / Z
     (GimmickMove: accelerate towards him, damp when within 10, the Z step divided by box index + 1, clamped by the
     slanted FieldRect). Each child picks a 12 x 4 block of its box (an 8-neighbour or 1 in 6 a random one), moves at
     100 + Rand(200) until within MoveEndRadius and rolls its face towards the target at 600 deg/s (GapCurrentYaw 20).
     bStartPutOut (Brandish's slash) drops them all; they are destroyed after falling FinFallRange.
   - Only with the Highway cleared (Named bool HighwayCleared; otherwise both MN9SkeletalMeshActorMAT_Bs07 go):
     Trigger_0 opens MS0001 and SeqAct_Interp_4 (Bs07_1 runs along the background and jumps off); Trigger_1 opens
     MS0003 and after SeqAct_Delay (0.6 s) SeqAct_Interp_17 (Bs07_0 drops in and rolls through the swarm: Event0 at
     0.748 puts it out and spawns bs07_HelpSlash at InterpActor_105 / _52), then SeqAct_Interp_1 (he turns and jumps
     away) and MS0004 once MS0003 has closed. Event0 also starts SeqAct_CameraShake_0 and a 0.3 s fade to black
     (SeqAct_NotifyStartFade_20, the default FadeColor); when it has finished the shake stops, SubSeq_WatariGlassBreak_Set
     breaks the corridor's glass (power_plant_glass) and NotifyStartFade_18 fades back in 0.3 s.
   Matinee moves are IMF_RelativeToInitial (offsets from the first key, in the actor's frame); the AnimTree's SlotA /
   SlotB are blended by their weight tracks. */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "audio.h"
#include "player.h"

/* ---- MN9Gm22Pawn ---- */
#define GM22_SEPARATE_Y 12
#define GM22_SEPARATE_Z 4
#define GM22_CHILDREN (GM22_SEPARATE_Y * GM22_SEPARATE_Z)  /* PartsChildNum 1 */
#define GM22_BOXES 6                  /* MaxBox */
#define GM22_X -560.0f                /* DefaultLocationX */
#define GM22_START_Y 51650.0f         /* InitLocation */
#define GM22_START_Z 1100.0f
#define GM22_LEFT_Y 49890.0f          /* LimitLeftY */
#define GM22_LEFT_Y2 50400.0f         /* LimitLeftY2 */
#define GM22_RIGHT_Y 56600.0f         /* LimitRightY */
#define GM22_RIGHT_Y2 56140.0f        /* LimitRightY2 */
#define GM22_UP_Z 1330.0f             /* LimitUpZ */
#define GM22_DOWN_Z 870.0f            /* LimitDownZ */
#define GM22_START_RANGE 600.0f       /* StartRange */
#define GM22_SEARCH_Y 1200.0f         /* SearchBox (1000, 1200, 1000) */
#define GM22_SEARCH_XZ 1000.0f
#define GM22_CHECK_WIDTH 10.0f        /* PlayerCheckWidth */
#define GM22_BOX_Y 1700.0f            /* MaxBoxSizeY / default box size */
#define GM22_BOX_Z 460.0f
#define GM22_CHANGE_TIME 1.0f         /* ChangeBoxTime */
#define GM22_SET_RANGE 5.0f           /* SetChildRange */
#define GM22_FALL_RANGE 700.0f        /* FinFallRange */
#define GM22_END_RADIUS 50.0f         /* MoveEndRadius */
#define GM22_ROLL_SPEED 600.0f        /* degrees / s */
#define GM22_GAP 20.0f                /* GapCurrentYaw, degrees */
#define GM22_RADIUS 20.0f             /* CollisionCylinder radius and half height */
#define GM22_CHECK 50.0f              /* MobMove: the CheckCollision trace length */
#define GM22_GRAVITY 1800.0f          /* PHYS_Falling: WorldInfo.DefaultGravityZ -1800 */
/* The children's DynamicLightEnvironment sits outside the tunnel lights: the reference video shows them dim and warm. */
#define GM22_TINT 0.85f, 0.6f, 0.42f

typedef struct {
    float y, z, vy, vz;
    int dir_y, dir_z;
    float size_y, size_z, after_y, after_z, accel_y, accel_z;
} Gm22Box;

typedef struct {
    float y, z, base_y, base_z, target_y, target_z;
    float vy, vz, speed, roll;  /* roll: degrees, the face direction in the Y-Z plane (0 = +Y, 90 = +Z) */
    float parent_y, parent_z;   /* VolocityForParent: this frame's box move */
    int box, block, falling, gone;
    int stay;                   /* StateStay for one tick: no move, then the next target */
    float fall_v;
} Gm22Child;

typedef struct {
    int state;               /* 0 stay, 1 move, 2 put out */
    int resized;             /* bFinChangeBox */
    Gm22Box box[GM22_BOXES];
    Gm22Child c[GM22_CHILDREN];
    uint32_t rng;
    float put_out_wait;
    int put_out_next;
    int alive;               /* children not yet destroyed */
} Gm22Swarm;

static inline float gm22_rand(Gm22Swarm *s, float range) {  /* Rand(range) as a float in [0, range) */
    s->rng = s->rng * 1664525u + 1013904223u;
    return range > 0.0f ? (float)(s->rng >> 8) / 16777216.0f * range : 0.0f;
}

static inline int gm22_randi(Gm22Swarm *s, int n) {
    const int r = (int)gm22_rand(s, (float)n);
    return r < n ? r : n - 1;
}

/* SetTargetLocation: the block's centre plus up to half a block of jitter. */
static inline void gm22_target(Gm22Swarm *s, Gm22Child *c) {
    const Gm22Box *b = &s->box[c->box];
    const float by = b->size_y / GM22_SEPARATE_Y, bz = b->size_z / GM22_SEPARATE_Z;
    const int col = c->block % GM22_SEPARATE_Y, row = c->block / GM22_SEPARATE_Y;
    c->target_y = c->base_y - b->size_y * 0.5f + by * 0.5f + by * (float)col + gm22_rand(s, by) - by * 0.5f;
    c->target_z = c->base_z + b->size_z * 0.5f - bz * 0.5f - bz * (float)row + gm22_rand(s, bz) - bz * 0.5f;
}

/* StateStay.SelectTargetBlock: 1 in 6 any other block, else a random 8-neighbour inside the grid. */
static inline int gm22_next_block(Gm22Swarm *s, int now) {
    if (gm22_randi(s, 6) == 0) {
        int t = gm22_randi(s, GM22_CHILDREN);
        if (t == now) t = now + 1 < GM22_CHILDREN ? now + 1 : 0;
        return t;
    }
    int table[8], n = 0;
    const int col = now % GM22_SEPARATE_Y, row = now / GM22_SEPARATE_Y;
    for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++) {
            if ((!dy && !dz) || col + dy < 0 || col + dy >= GM22_SEPARATE_Y || row + dz < 0 ||
                row + dz >= GM22_SEPARATE_Z)
                continue;
            table[n++] = now + dz * GM22_SEPARATE_Y + dy;
        }
    return table[gm22_randi(s, n)];
}

static inline void gm22_retarget(Gm22Swarm *s, Gm22Child *c) {
    c->block = gm22_next_block(s, c->block);
    gm22_target(s, c);
    /* StateMove.SetMoveParam: MaxSpeed along the direction to the target. */
    const float dy = c->target_y - c->y, dz = c->target_z - c->z, len = sqrtf(dy * dy + dz * dz);
    c->vy = len > 1e-3f ? dy / len * c->speed : 0.0f;
    c->vz = len > 1e-3f ? dz / len * c->speed : 0.0f;
}

/* PostBeginPlay: InitLocation, CreateBox, SetChild. */
static inline void gm22_reset(Gm22Swarm *s) {
    memset(s, 0, sizeof(*s));
    s->rng = 0x9e3779b9u;
    float after_y = 300.0f, after_z = 220.0f, accel_y = 2000.0f, accel_z = 1500.0f;  /* BaseMoveAccel (0, 2000, 1500) */
    for (int k = 0; k < GM22_BOXES; k++) {
        Gm22Box *b = &s->box[k];
        b->y = GM22_START_Y, b->z = GM22_START_Z;
        b->size_y = GM22_BOX_Y, b->size_z = GM22_BOX_Z;
        const int last = k == GM22_BOXES - 1;
        b->after_y = last ? GM22_BOX_Y : after_y;
        b->after_z = last ? GM22_BOX_Z : after_z;
        b->accel_y = accel_y, b->accel_z = accel_z;
        if (k % 2 == 0) after_y *= 2.5f, after_z *= 0.7f;
        else after_y *= 0.75f, after_z *= 1.7f;
        accel_y *= 0.9f, accel_z *= 0.9f;
    }
    int no = 0;
    for (int row = 0; row < GM22_SEPARATE_Z; row++)
        for (int col = 0; col < GM22_SEPARATE_Y; col++) {
            Gm22Child *c = &s->c[row * GM22_SEPARATE_Y + col];
            const Gm22Box *b = &s->box[no];
            const float by = b->size_y / GM22_SEPARATE_Y, bz = b->size_z / GM22_SEPARATE_Z;
            c->box = no;
            c->base_y = GM22_START_Y, c->base_z = GM22_START_Z;
            c->y = GM22_START_Y - b->size_y * 0.5f + by * 0.5f + by * (float)col +
                   gm22_rand(s, by - GM22_SET_RANGE * 2.0f) - by * 0.5f + GM22_SET_RANGE;
            c->z = GM22_START_Z + b->size_z * 0.5f - bz * 0.5f - bz * (float)row +
                   gm22_rand(s, bz - GM22_SET_RANGE * 2.0f) - bz * 0.5f + GM22_SET_RANGE;
            c->roll = gm22_rand(s, 360.0f);
            c->block = row * GM22_SEPARATE_Y + col;
            c->speed = 100.0f + gm22_rand(s, 200.0f);
            no = no + 1 < GM22_BOXES ? no + 1 : 0;
        }
    for (int i = 0; i < GM22_CHILDREN; i++) gm22_retarget(s, &s->c[i]);
    s->alive = GM22_CHILDREN;
}

/* bStartPutOut (Brandish's Event0). */
static inline void gm22_put_out(Gm22Swarm *s) {
    if (s->state == 2) return;
    s->state = 2;
    s->put_out_wait = 0.0f;
    s->put_out_next = 0;
}

/* IsWall: the box's lower-left / upper-right corner against the slanted left / right edge of the field. */
static inline float gm22_wall(const Gm22Box *b, float dy) {
    const float left = (GM22_DOWN_Z - GM22_UP_Z) / (GM22_LEFT_Y2 - GM22_LEFT_Y);
    float corner_z = b->z - b->size_z * 0.5f, corner_y = b->y - b->size_y * 0.5f;
    float limit = GM22_LEFT_Y + (corner_z - GM22_UP_Z) / left;
    if (corner_y + dy < limit) dy = limit - corner_y;
    const float right = (GM22_DOWN_Z - GM22_UP_Z) / (GM22_RIGHT_Y - GM22_RIGHT_Y2);
    corner_z = b->z + b->size_z * 0.5f, corner_y = b->y + b->size_y * 0.5f;
    limit = GM22_RIGHT_Y2 + (corner_z - GM22_UP_Z) / right;
    if (limit < corner_y + dy) dy = limit - corner_y;
    return dy;
}

/* StateMove.CheckCollision: a trace 50 ahead along the move hits another child's cylinder (all share X, so it is a
   square in the Y-Z plane; a start inside counts). The child then stops and picks a new target. */
static inline int gm22_blocked(const Gm22Swarm *s, int self) {
    const Gm22Child *c = &s->c[self];
    const float len = sqrtf(c->vy * c->vy + c->vz * c->vz);
    if (len < 1e-3f) return 0;
    const float dy = c->vy / len * GM22_CHECK, dz = c->vz / len * GM22_CHECK;
    for (int i = 0; i < GM22_CHILDREN; i++) {
        const Gm22Child *o = &s->c[i];
        if (i == self || o->gone || o->falling) continue;
        /* Slab test of the segment c -> c + d against the square around o. */
        float t0 = 0.0f, t1 = 1.0f;
        const float start[2] = {c->y - o->y, c->z - o->z}, d[2] = {dy, dz};
        int hit = 1;
        for (int k = 0; k < 2 && hit; k++) {
            if (fabsf(d[k]) < 1e-6f) {
                hit = fabsf(start[k]) <= GM22_RADIUS;
                continue;
            }
            float a = (-GM22_RADIUS - start[k]) / d[k], b = (GM22_RADIUS - start[k]) / d[k];
            if (a > b) { const float x = a; a = b; b = x; }
            t0 = fmaxf(t0, a), t1 = fminf(t1, b);
            hit = t0 <= t1;
        }
        if (hit) return 1;
    }
    return 0;
}

static inline void gm22_update(Gm22Swarm *s, const Player *p, float plane_x, float dt) {
    if (s->alive <= 0 || dt <= 0.0f) return;
    /* SearchPlayer: Beck's location inside SearchBox around the pawn (box 0), else the origin. */
    float py = 0.0f, pz = 0.0f;
    if (!p->hidden && fabsf(p->y - s->box[0].y) <= GM22_SEARCH_Y && fabsf(p->z - s->box[0].z) <= GM22_SEARCH_XZ &&
        fabsf(plane_x - GM22_X) <= GM22_SEARCH_XZ)
        py = p->y, pz = p->z;
    if (s->state == 0 && py > GM22_LEFT_Y + GM22_START_RANGE) s->state = 1;
    if (s->state == 1) {
        /* ChangeBoxSize */
        int done = 0;
        for (int k = 0; k < GM22_BOXES && !s->resized; k++) {
            Gm22Box *b = &s->box[k];
            b->size_y = fmaxf(b->size_y - (GM22_BOX_Y - b->after_y) / GM22_CHANGE_TIME * dt, b->after_y);
            b->size_z = fmaxf(b->size_z - (GM22_BOX_Z - b->after_z) / GM22_CHANGE_TIME * dt, b->after_z);
            done += b->size_y <= b->after_y && b->size_z <= b->after_z;
        }
        if (!s->resized && done >= GM22_BOXES - 1) s->resized = 1;
        /* GimmickMove */
        for (int k = 0; k < GM22_BOXES; k++) {
            Gm22Box *b = &s->box[k];
            const int prev_y = b->dir_y, prev_z = b->dir_z;
            if (b->y + GM22_CHECK_WIDTH < py) b->dir_y = 1, b->vy += b->accel_y * dt;
            else if (py < b->y - GM22_CHECK_WIDTH) b->dir_y = -1, b->vy -= b->accel_y * dt;
            else b->vy *= 0.7f;
            if (prev_y * b->dir_y < 0) b->vy = 0.0f;
            float dy = b->vy * dt + 0.5f * b->accel_y * dt * dt;
            if (b->z + 10.0f < pz) b->dir_z = 1, b->vz += b->accel_z * dt;
            else if (pz < b->z - 10.0f) b->dir_z = -1, b->vz -= b->accel_z * dt;
            else b->vz *= 0.5f;
            if (prev_z * b->dir_z < 0) b->vz = 0.0f;
            float dz = (b->vz * dt + 0.5f * b->accel_z * dt * dt) / (float)(k + 1);
            const float top = GM22_UP_Z - b->size_z * 0.5f, bottom = GM22_DOWN_Z + b->size_z * 0.5f;
            if (b->z + dz > top) dz = top - b->z, b->vz = 0.0f;
            else if (b->z + dz < bottom) dz = bottom - b->z, b->vz = 0.0f;
            dy = gm22_wall(b, dy);
            b->y += dy, b->z += dz;
            for (int i = 0; i < GM22_CHILDREN; i++) {
                Gm22Child *c = &s->c[i];
                if (c->box != k) continue;
                c->base_y += dy, c->base_z += dz;
                c->y += dy, c->z += dz;
                c->target_y += dy, c->target_z += dz;
                c->parent_y = dy, c->parent_z = dz;
            }
        }
        if (!s->resized)  /* the block sizes follow the shrinking boxes */
            for (int i = 0; i < GM22_CHILDREN; i++) gm22_target(s, &s->c[i]);
    }
    if (s->state == 2) {
        /* StatePutOut: batches of 5..14 switch to falling every frame. */
        s->put_out_wait -= dt;
        while (s->put_out_next < GM22_CHILDREN && s->put_out_wait <= 0.0f) {
            const int batch = 5 + gm22_randi(s, 10);
            for (int k = 0; k < batch && s->put_out_next < GM22_CHILDREN; k++) {
                Gm22Child *c = &s->c[s->put_out_next++];
                c->falling = 1;
                c->fall_v = 0.0f;
                c->base_z = c->z;
            }
            s->put_out_wait += 1.0f / 60.0f;
        }
    }
    const float left = s->resized ? GM22_LEFT_Y : GM22_LEFT_Y2, right = s->resized ? GM22_RIGHT_Y : GM22_RIGHT_Y2;
    s->alive = 0;
    for (int i = 0; i < GM22_CHILDREN; i++) {
        Gm22Child *c = &s->c[i];
        if (c->gone) continue;
        if (c->falling) {
            c->fall_v += GM22_GRAVITY * dt;
            c->z -= c->fall_v * dt;
            if (c->base_z - c->z > GM22_FALL_RANGE) c->gone = 1;
            else s->alive++;
            continue;
        }
        s->alive++;
        if (c->stay) {  /* StateStay.Tick: SetTarget, then StateMove (SetMoveParam) moves from the next tick */
            c->stay = 0;
            c->y = fminf(fmaxf(c->y, left), right);  /* the box may have carried it past the field */
            c->z = fminf(fmaxf(c->z, GM22_DOWN_Z), GM22_UP_Z);
            gm22_retarget(s, c);
            c->parent_y = c->parent_z = 0.0f;
            continue;
        }
        /* StateMove.SetFace / Rotation: roll towards the target (plus the parent's move), 20 degrees short. */
        const float ty = c->target_y - c->y + c->parent_y * 10.0f, tz = c->target_z - c->z + c->parent_z * 10.0f;
        c->parent_y = c->parent_z = 0.0f;
        if (ty * ty + tz * tz > 1e-6f) {
            const float want = atan2f(tz, ty) * 57.29578f + GM22_GAP;
            float d = fmodf(want - c->roll + 540.0f, 360.0f) - 180.0f;
            const float step = GM22_ROLL_SPEED * dt;
            c->roll += fabsf(d) <= step ? d : d > 0.0f ? step : -step;
            c->roll = fmodf(c->roll + 360.0f, 360.0f);
        }
        /* MobMove: retarget once within MoveEndRadius or at the field limits. */
        c->y += c->vy * dt;
        c->z += c->vz * dt;
        int arrived = (c->y - c->target_y) * (c->y - c->target_y) + (c->z - c->target_z) * (c->z - c->target_z) <
                      GM22_END_RADIUS * GM22_END_RADIUS;
        if (c->y < left) c->y = left, arrived = 1;
        else if (c->y > right) c->y = right, arrived = 1;
        if (c->z < GM22_DOWN_Z) c->z = GM22_DOWN_Z, arrived = 1;
        else if (c->z > GM22_UP_Z) c->z = GM22_UP_Z, arrived = 1;
        if (!arrived) arrived = gm22_blocked(s, i);
        if (arrived) c->stay = 1;
    }
}

/* Child i's model matrix (0 = destroyed). Zk16_Body1's RotOrigin (yaw -90), the component's Pitch 16384 and the
   actor's Roll: mesh +Y (its face) points along the roll in the Y-Z plane, mesh +Z (its back) at the camera. */
static inline int gm22_child_model(const Gm22Swarm *s, int i, float model[12]) {
    const Gm22Child *c = &s->c[i];
    if (c->gone || s->alive <= 0) return 0;
    const float a = c->roll * 0.017453293f, cs = cosf(a), sn = sinf(a);
    const float m[12] = {0, -sn, cs, 0, cs, sn, -1, 0, 0, GM22_X, c->y, c->z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* ---- Brandish (MN9SkeletalMeshActorMAT_Bs07 _1 / _0) ---- */
enum { PPB_LINEAR, PPB_CURVE, PPB_CONSTANT };

typedef struct {
    float t, pos[3];
    int mode;  /* the segment to the next key */
} BrandKey;

typedef struct {
    float start;
    const char *clip;
    int loop;
} BrandAnim;

typedef struct {
    float t, w;
    int constant;
} BrandWeight;

typedef struct {
    const BrandKey *keys;
    int key_count;
    const BrandAnim *a, *b;  /* SlotA / SlotB */
    int a_count, b_count;
    const BrandWeight *wa, *wb;
    int wa_count, wb_count;
    float length;
} BrandScene;

/* SeqAct_Interp_4 (InterpData_4) on Bs07_1. */
static const BrandKey brand_run_keys[8] = {
    {0.0f, {-0.01f, 0.0f, 0.0f}, PPB_LINEAR},          {0.5f, {863.97f, 0.0f, -1584.0f}, PPB_LINEAR},
    {0.9f, {864.13f, 6.36f, -1584.23f}, PPB_CURVE},     {1.42f, {1364.27f, 264.65f, -1567.13f}, PPB_CURVE},
    {1.92f, {1935.97f, 720.0f, -2032.0f}, PPB_CURVE},   {3.551f, {1938.43f, 720.01f, -2032.01f}, PPB_CURVE},
    {5.331f, {5455.97f, 720.0f, -2032.0f}, PPB_CURVE},  {5.5f, {5455.96f, 720.01f, 2784.0f}, PPB_CURVE}};
static const BrandAnim brand_run_a[6] = {{0.5f, "Bs07_DemoJampLanding", 0}, {1.17f, "Bs07_DemoJampUp", 0},
                                         {1.92f, "Bs07_DemoJampLanding", 0}, {3.5f, "Bs07_DemoRun", 1},
                                         {5.33f, "Bs07_DemoJampStart", 0}, {5.58f, "Bs07_DemoJampUp", 0}};
static const BrandAnim brand_run_b[4] = {{0.0f, "Bs07_DemoJampDown", 0}, {0.9f, "Bs07_DemoJampStart", 0},
                                         {1.32f, "Bs07_DemoJampTop", 0}, {2.1f, "Bs07_DemoStay_R", 1}};
static const BrandWeight brand_run_wa[9] = {{0.5f, 1, 1},  {0.9f, 0, 1},   {1.2f, 1, 0},   {1.5f, 0, 0}, {1.92f, 1, 0},
                                            {2.1f, 1, 0},  {2.17f, 0, 0},  {3.502f, 0, 0}, {3.842f, 1, 1}};
static const BrandWeight brand_run_wb[10] = {{0.0f, 0, 0},   {0.5f, 0, 1},  {0.9f, 1, 1},   {1.2f, 0, 0},
                                             {1.5f, 1, 0},   {1.92f, 0, 0}, {2.1f, 0, 0},   {2.17f, 1, 0},
                                             {3.502f, 1, 0}, {3.842f, 0, 1}};
static const BrandScene brand_run = {brand_run_keys, 8, brand_run_a, brand_run_b, 6, 4,
                                     brand_run_wa, brand_run_wb, 9, 10, 5.5975f};

/* SeqAct_Interp_17 (InterpData_0) on Bs07_0; EulerTrack: yaw +90 from 1.43. */
static const BrandKey brand_slash_keys[8] = {
    {0.0f, {-0.01f, 0.0f, -896.0f}, PPB_CURVE},           {0.5f, {495.93f, 336.0f, -1392.0f}, PPB_CURVE},
    {0.649f, {495.97f, 336.0f, -1392.0f}, PPB_LINEAR},    {0.703f, {880.99f, 449.25f, -1200.01f}, PPB_CURVE},
    {0.87f, {1183.16f, 491.38f, -1156.65f}, PPB_CURVE},   {1.07f, {1527.31f, 684.73f, -1278.28f}, PPB_CURVE},
    {1.429f, {2319.86f, 992.0f, -2208.01f}, PPB_CURVE},   {1.43f, {2319.84f, 992.0f, -2208.01f}, PPB_CURVE}};
static const BrandAnim brand_slash_a[4] = {{0.649f, "Bs07_JampStart", 0}, {0.883f, "Bs07_JampDown", 0},
                                           {0.901f, "Bs07_AirRollCutLoop", 1}, {1.327f, "Bs07_AirRollCutReturn", 0}};
static const BrandAnim brand_slash_b[3] = {{0.0f, "Bs07_JampDown", 1}, {0.5f, "Bs07_Stay", 1},
                                           {1.43f, "Bs07_CutLanding", 0}};
static const BrandWeight brand_slash_wa[4] = {{0.642f, 0, 0}, {0.65f, 1, 1}, {1.429f, 1, 0}, {1.43f, 0, 1}};
static const BrandWeight brand_slash_wb[5] = {{0.0f, 1, 1}, {0.644f, 1, 0}, {0.649f, 0, 1}, {1.429f, 0, 0},
                                              {1.43f, 1, 1}};
static const BrandScene brand_slash = {brand_slash_keys, 8, brand_slash_a, brand_slash_b, 4, 3,
                                       brand_slash_wa, brand_slash_wb, 4, 5, 1.94f};

/* SeqAct_Interp_1 (InterpData_1) on Bs07_0, relative to where Interp_17 left him; EulerTrack yaw below. */
static const BrandKey brand_leave_keys[3] = {{0.0f, {0, 0, 0}, PPB_CONSTANT}, {2.566f, {0, 0, 0}, PPB_CURVE},
                                             {3.0f, {1903.57f, -494.09f, 1568.0f}, PPB_CURVE}};
static const BrandAnim brand_leave_b[4] = {{0.5f, "Bs07_CutReturn", 0}, {2.199f, "Bs07_DemoJumpHerald", 0},
                                           {2.566f, "Bs07_DemoJampStart", 0}, {2.785f, "Bs07_DemoJampUp", 1}};
static const BrandWeight brand_leave_w[1] = {{0.0f, 1, 1}};
static const BrandScene brand_leave = {brand_leave_keys, 3, brand_leave_b, brand_leave_b, 4, 4,
                                       brand_leave_w, brand_leave_w, 1, 1, 3.17f};

static const float brand_actor_pos[2][3] = {{2960.0f, 37264.0f, 3055.0f}, {0.0f, 51232.0f, 2167.0f}};  /* _1, _0 */
/* Trigger_0 / Trigger_1 cylinders (y, z, radius, half height). */
static const float brand_trigger[2][4] = {{37905.047f, 1089.673f, 200.0f, 250.0f},
                                          {51464.363f, 1084.903f, 100.0f, 310.9375f}};
static const float brand_help_slash[2][3] = {{-544.0f, 52736.0f, 1088.0f}, {-688.0f, 50688.0f, 1232.0f}};  /* _105, _52 */
#define BRAND_SLASH_DELAY 0.6f   /* SeqAct_Delay before Interp_17 */
#define BRAND_EVENT0 0.748f      /* InterpData_0 EventTrack: Event0 */
#define BRAND_FADE 0.3f          /* NotifyStartFade_20 (to black) and _18 (back) FadeTime */
/* SeqAct_CameraShake_0: Default__SeqAct_CameraShake.Shake0 (OscillationDuration 1, blend in 0.1 / out 0.2), stopped
   by the fade's Finished; RotOscillation amplitudes (rotator units) and frequencies. */
#define BRAND_SHAKE_IN 0.1f
#define BRAND_SHAKE_OUT 0.2f
static const float brand_shake_amp[3] = {150.0f, 75.0f, 150.0f}, brand_shake_freq[3] = {40.0f, 30.0f, 60.0f};

enum {
    PPB_EV_MS1 = 1, PPB_EV_MS3 = 2, PPB_EV_MS4 = 4, PPB_EV_LAND = 8, PPB_EV_JUMP = 16, PPB_EV_SLASH_LOOP = 32,
    PPB_EV_SLASH_END = 64, PPB_EV_SLASH_STOP = 128, PPB_EV_PUT_OUT = 256
};

typedef struct {
    int ready, enabled;    /* enabled: Highway cleared */
    int run, slash;        /* run: 0 waiting, 1 playing, 2 gone; slash: 0 waiting, 1 delay, 2 Interp_17, 3 Interp_1,
                              4 gone */
    float run_t, slash_t;
    float break_t;         /* since Event0, < 0 before */
    float shake_phase[3];
    float beck_y;          /* at the last update (the help slash nearest him is spawned) */
    int want_ms4;
    unsigned events;
    Gm22Swarm swarm;
    int herd_playing;      /* Gm22_LoopSEMove */
    float herd_volume;
    int cues_ready, cue[5];
} PowerPlantCameo;

static inline void power_plant_cameo_reset(PowerPlantCameo *c, int highway_cleared) {
    memset(c, 0, sizeof(*c));
    c->ready = 1;
    c->enabled = highway_cleared;
    c->break_t = -1.0f;
    gm22_reset(&c->swarm);
}

static inline int brand_touching(const float g[4], const Player *p) {
    return fabsf(p->y - g[0]) < g[2] + 34.0f && fabsf(p->z + 64.0f - g[1]) < g[3] + 64.0f;
}

static inline int brand_crossed(float before, float now, float t) { return before < t && now >= t; }

/* ms3_busy: MS0003 is still waiting or on screen (MS0004 follows it). */
static inline void power_plant_cameo_update(PowerPlantCameo *c, const Player *p, float plane_x, int ms3_busy,
                                            float dt) {
    c->events = 0;
    c->beck_y = p->y;
    gm22_update(&c->swarm, p, plane_x, dt);
    if (!c->enabled) return;
    if (c->break_t >= 0.0f) c->break_t += dt;
    if (p->dead_time <= 0.0f && !p->hidden) {
        if (c->run == 0 && brand_touching(brand_trigger[0], p)) {
            c->run = 1, c->run_t = 0.0f;
            c->events |= PPB_EV_MS1;
        }
        if (c->slash == 0 && brand_touching(brand_trigger[1], p)) {
            c->slash = 1, c->slash_t = 0.0f;
            c->events |= PPB_EV_MS3;
        }
    }
    if (c->run == 1 && (c->run_t += dt) >= brand_run.length) c->run = 2;
    if (c->slash == 1 && (c->slash_t += dt) >= BRAND_SLASH_DELAY) c->slash = 2, c->slash_t = 0.0f;
    else if (c->slash == 2) {
        const float a = c->slash_t, b = c->slash_t += dt;
        if (brand_crossed(a, b, 0.45f)) c->events |= PPB_EV_LAND;
        if (brand_crossed(a, b, 0.65f)) c->events |= PPB_EV_JUMP;
        if (brand_crossed(a, b, 0.9f)) c->events |= PPB_EV_SLASH_LOOP;
        if (brand_crossed(a, b, 1.43f)) c->events |= PPB_EV_SLASH_END;
        if (brand_crossed(a, b, 1.45f)) c->events |= PPB_EV_SLASH_STOP;
        if (brand_crossed(a, b, BRAND_EVENT0)) {
            c->events |= PPB_EV_PUT_OUT;
            gm22_put_out(&c->swarm);
            c->break_t = b - BRAND_EVENT0;
            for (int k = 0; k < 3; k++) c->shake_phase[k] = gm22_rand(&c->swarm, 6.2831853f);  /* EOO_OffsetRandom */
        }
        if (b >= brand_slash.length) c->slash = 3, c->slash_t = 0.0f, c->want_ms4 = 1;
    } else if (c->slash == 3) {
        const float a = c->slash_t, b = c->slash_t += dt;
        if (brand_crossed(a, b, 2.57f)) c->events |= PPB_EV_JUMP;
        if (b >= brand_leave.length) c->slash = 4;
    }
    if (c->want_ms4 && !ms3_busy) {
        c->want_ms4 = 0;
        c->events |= PPB_EV_MS4;
    }
}

/* The black fade's alpha (0..1). */
static inline float power_plant_cameo_fade(const PowerPlantCameo *c) {
    const float t = c->break_t;
    if (t < 0.0f) return 0.0f;
    return t < BRAND_FADE ? t / BRAND_FADE : fmaxf(1.0f - (t - BRAND_FADE) / BRAND_FADE, 0.0f);
}

/* Time since the glass broke (the fade's Finished), < 0 before. */
static inline float power_plant_cameo_glass_time(const PowerPlantCameo *c) {
    return c->break_t < 0.0f ? -1.0f : c->break_t - BRAND_FADE;
}

/* Camera shake rotation (radians) for this frame: pitch, yaw, roll. Stopping leaves BlendOutTime to run. */
static inline void power_plant_cameo_shake(const PowerPlantCameo *c, float out[3]) {
    out[0] = out[1] = out[2] = 0.0f;
    const float t = c->break_t, left = BRAND_FADE + BRAND_SHAKE_OUT - t;
    if (t < 0.0f || left <= 0.0f) return;
    const float w = fminf(t / BRAND_SHAKE_IN, 1.0f) * fminf(left / BRAND_SHAKE_OUT, 1.0f);
    for (int k = 0; k < 3; k++)
        out[k] = w * brand_shake_amp[k] * sinf(c->shake_phase[k] + brand_shake_freq[k] * t) * (6.2831853f / 65536.0f);
}

#define GM22_HERD_RANGE 2500.0f  /* the herd loop fades out over this distance from the swarm */

/* The stage bank's swarm loop (following the swarm) and Brandish's Matinee sounds. */
static inline void power_plant_cameo_sounds(PowerPlantCameo *c, AudioMixer *mixer, const AudioBank *bank,
                                            const Player *p) {
    if (!mixer || !bank) return;
    enum { HERD, LAND, JUMP, LOOP, END };
    if (!c->cues_ready) {
        static const char *const names[5] = {"gm22_herd", "bs07_land", "bs07_jump", "bs07_slash_loop",
                                             "bs07_slash_end"};
        for (int k = 0; k < 5; k++) c->cue[k] = audio_find_cue(bank, names[k]);
        c->cues_ready = 1;
    }
    const Gm22Swarm *s = &c->swarm;
    const float d = fabsf(p->y - s->box[0].y);
    const int herd = c->cue[HERD] >= 0 && s->alive > 0 && s->state != 2 && d < GM22_HERD_RANGE;
    const float v = 1.0f - d / GM22_HERD_RANGE;
    if (herd && !c->herd_playing) audio_play_bank_cue(mixer, c->cue[HERD], v), c->herd_volume = v;
    else if (!herd && c->herd_playing) audio_stop_cue(mixer, AUDIO_BANK_CUE + c->cue[HERD]);
    else if (herd && fabsf(v - c->herd_volume) > 0.01f) {
        audio_cue_volume(mixer, AUDIO_BANK_CUE + c->cue[HERD], v);
        c->herd_volume = v;
    }
    c->herd_playing = herd;
    if ((c->events & PPB_EV_LAND) && c->cue[LAND] >= 0) audio_play_bank_cue(mixer, c->cue[LAND], 1.0f);
    if ((c->events & PPB_EV_JUMP) && c->cue[JUMP] >= 0) audio_play_bank_cue(mixer, c->cue[JUMP], 1.0f);
    if ((c->events & PPB_EV_SLASH_LOOP) && c->cue[LOOP] >= 0) audio_play_bank_cue(mixer, c->cue[LOOP], 1.0f);
    if ((c->events & PPB_EV_SLASH_STOP) && c->cue[LOOP] >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + c->cue[LOOP]);
    if ((c->events & PPB_EV_SLASH_END) && c->cue[END] >= 0) audio_play_bank_cue(mixer, c->cue[END], 1.0f);
}

/* CIM_CurveAutoClamped at inner key i: flat at a local extremum, else the central difference limited so the curve
   cannot overshoot its neighbours (a monotone cubic; the CurveUser keys' own tangents are not kept). */
static inline float brand_tangent(const BrandKey *k, int i, int c) {
    const float d0 = (k[i].pos[c] - k[i - 1].pos[c]) / (k[i].t - k[i - 1].t);
    const float d1 = (k[i + 1].pos[c] - k[i].pos[c]) / (k[i + 1].t - k[i].t);
    if (d0 * d1 <= 0.0f) return 0.0f;
    const float m = (k[i + 1].pos[c] - k[i - 1].pos[c]) / (k[i + 1].t - k[i - 1].t);
    const float limit = 3.0f * fminf(fabsf(d0), fabsf(d1));
    return fabsf(m) > limit ? copysignf(limit, m) : m;
}

/* Hermite with auto tangents (flat at the ends); linear / constant where the key says so. */
static inline void brand_curve(const BrandKey *k, int n, float t, float out[3]) {
    if (t <= k[0].t || n == 1) {
        memcpy(out, k[0].pos, sizeof(float) * 3);
        return;
    }
    if (t >= k[n - 1].t) {
        memcpy(out, k[n - 1].pos, sizeof(float) * 3);
        return;
    }
    int i = 0;
    while (i + 1 < n - 1 && t >= k[i + 1].t) i++;
    const BrandKey *k0 = &k[i], *k1 = &k[i + 1];
    const float dt = k1->t - k0->t, u = (t - k0->t) / dt;
    for (int c = 0; c < 3; c++) {
        const float p0 = k0->pos[c], p1 = k1->pos[c];
        if (k0->mode == PPB_CONSTANT) {
            out[c] = p0;
            continue;
        }
        if (k0->mode == PPB_LINEAR) {
            out[c] = p0 + (p1 - p0) * u;
            continue;
        }
        float m0 = 0.0f, m1 = 0.0f;
        if (i > 0) m0 = brand_tangent(k, i, c);
        if (i + 2 < n) m1 = brand_tangent(k, i + 1, c);
        const float h00 = 2 * u * u * u - 3 * u * u + 1, h10 = u * u * u - 2 * u * u + u;
        const float h01 = -2 * u * u * u + 3 * u * u, h11 = u * u * u - u * u;
        out[c] = h00 * p0 + h10 * dt * m0 + h01 * p1 + h11 * dt * m1;
    }
}

static inline float brand_weight(const BrandWeight *w, int n, float t) {
    if (t <= w[0].t) return w[0].w;
    for (int i = 0; i + 1 < n; i++) {
        if (t >= w[i + 1].t) continue;
        if (w[i].constant) return w[i].w;
        const float u = (t - w[i].t) / (w[i + 1].t - w[i].t);
        return w[i].w + (w[i + 1].w - w[i].w) * u * u * (3 - 2 * u);
    }
    return w[n - 1].w;
}

static inline const BrandAnim *brand_slot(const BrandAnim *a, int n, float t, float *time) {
    int i = 0;
    while (i + 1 < n && t >= a[i + 1].start) i++;
    *time = fmaxf(t - a[i].start, 0.0f);
    return &a[i];
}

/* Interp_1's EulerTrack yaw (degrees) relative to the end of Interp_17. */
static inline float brand_leave_yaw(float t) {
    if (t <= 2.2f) return -50.63f * fminf(fmaxf(t / 2.2f, 0.0f), 1.0f);
    return -50.63f + (-56.25f + 50.63f) * fminf((t - 2.2f) / (2.566f - 2.2f), 1.0f);
}

/* The Brandish to draw (the one nearest the camera): pose clips (from = SlotA, to = SlotB, blend = SlotB's share) and
   the model matrix (RotOrigin yaw -16384: model yaw = actor yaw - 90). Returns 0 when none is near. */
static inline int power_plant_cameo_brand(const PowerPlantCameo *c, float camera_y, const char **from, float *from_t,
                                          int *from_loop, const char **to, float *to_t, int *to_loop, float *blend,
                                          float model[12]) {
    if (!c->enabled) return 0;
    for (int k = 0; k < 2; k++) {
        if (k == 0 ? c->run >= 2 : c->slash >= 4) continue;
        if (fabsf(brand_actor_pos[k][1] - camera_y) > 4000.0f) continue;
        const BrandScene *scene = k == 0 ? &brand_run : c->slash == 3 ? &brand_leave : &brand_slash;
        const float t = k == 0 ? (c->run ? c->run_t : 0.0f) : c->slash == 2 || c->slash == 3 ? c->slash_t : 0.0f;
        float first[3], off[3], frame = 90.0f;  /* frame: the actor yaw the Matinee started from */
        brand_curve(scene->keys, scene->key_count, 0.0f, first);
        brand_curve(scene->keys, scene->key_count, t, off);
        for (int i = 0; i < 3; i++) off[i] -= first[i];
        float base[3] = {brand_actor_pos[k][0], brand_actor_pos[k][1], brand_actor_pos[k][2]};
        if (k == 1 && c->slash == 3) {
            /* Interp_17's end: offset (local x -> world +Y, local y -> world -X), yaw 90 + 90. */
            float end[3], start[3];
            brand_curve(brand_slash.keys, brand_slash.key_count, 0.0f, start);
            brand_curve(brand_slash.keys, brand_slash.key_count, brand_slash.length, end);
            base[0] -= end[1] - start[1];
            base[1] += end[0] - start[0];
            base[2] += end[2] - start[2];
            frame = 180.0f;
        }
        const float r0 = frame * 0.017453293f, c0 = cosf(r0), s0 = sinf(r0);
        const float pos[3] = {base[0] + c0 * off[0] - s0 * off[1], base[1] + s0 * off[0] + c0 * off[1],
                              base[2] + off[2]};
        float yaw = frame;
        if (k == 1 && c->slash == 3) yaw += brand_leave_yaw(t);
        else if (k == 1 && c->slash == 2 && t >= 1.43f) yaw += 90.0f;
        const BrandAnim *a = brand_slot(scene->a, scene->a_count, t, from_t);
        const BrandAnim *b = brand_slot(scene->b, scene->b_count, t, to_t);
        const float wa = brand_weight(scene->wa, scene->wa_count, t), wb = brand_weight(scene->wb, scene->wb_count, t);
        *from = a->clip, *from_loop = a->loop, *to = b->clip, *to_loop = b->loop;
        *blend = wa + wb > 1e-4f ? wb / (wa + wb) : 1.0f;
        const float r = (yaw - 90.0f) * 0.017453293f, cs = cosf(r), sn = sinf(r);
        const float m[12] = {cs, sn, 0, -sn, cs, 0, 0, 0, 1, pos[0], pos[1], pos[2]};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    return 0;
}

#endif
