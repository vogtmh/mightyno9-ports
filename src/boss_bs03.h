#ifndef MN9_BOSS_BS03_H
#define MN9_BOSS_BS03_H
/* Dynatron (MN9Bs03Pawn), the Power Plant boss, in Map06_EGP13 (MN9HostPlayerTrigger_1 starts it). A reduced port of
   the class script and Bs03_Archetype.Bs03_Battle:
   - moves (GetMoveTypeTable: [wave, around, wave, around, wave], at 65% Health [around, around, mobius, wave, around,
     mobius, wave] in a CreateLinearTable order) start from GotoReadyMove's point at one wall (StateMoveForTargetPoint
     eases there over 1 + |dy| / room width); wave: 1200 / 6 per second across, cos(3 turns per 6 s) * 155 up and down,
     two rounds; mobius: 40 deg/s on a figure eight (cos a * width, sin 2a * 100) to 680 / 860 deg; around: 750 along
     the room's walls, 90 deg turns at 720 deg/s when one is within 200, seven turns;
   - bits (MN9Bs03BitPawn, health 8): SetSpreadBitParams' interval per attack, ReadyCreateBits 0.5 s before it (6 bits,
     4 while weakened, orbiting at DistForBits 180), then the boss slows to a stop, StateShootBitHerald gathers them,
     ReplaceBits by the spread type (diffuse at 25 deg, focus from behind it, parallel at 70, gatling), the formation
     turning with Beck until StateShootBit lets them fly (AccelRate 2048 up to 2000). The gatling ring turns one place
     per shot. Shots do nothing to them until they stop at a wall; they stick to Beck (at most 3, BreakGachaUnitCount
     30 presses shake one off);
   - with bits left after a move: StateCharge (2.5 s), StateDischarge: the room's lights go out (MN9MapLightsOff_Last)
     and spark beams (damage 5) run from its head to every bit (to Beck for stuck ones) while it sinks at 500 to
     180 above the floor; StateDischargeEnd destroys the bits and the lights come back;
   - damage as the other arena bosses (buster rate .5 into WeakenThreshold 80, a dash absorbs). There is no
     StateWeaken: weakened it flies and fights on until HealWeakenValue 16 a second (after 3 s) has used that up. An
     absorb destroys the bits still following it, and StateReturn takes it back to the interrupted move;
   - the barrier move: the first absorb that leaves it at 65% Health or less (StateResorption, bGotoBarrierOpen) sends
     it to the foreground (StateBarrierMoveReady, ExModeFlag: Map06_EGP13 opens MS0010), round the room in depth
     (StateBarrierMove: 180 deg/s on a 1200 x 700 ellipse that shrinks to the centre once past the front) with six
     MN9Bs03BarrierBitPawns trailing it (OldLocations every 3 frames); StateOpenBarrierBit spreads them round the
     MN9Shell_Bs03Barrier (135 out, turning 120 deg/s). The barrier (cylinder 90, 15 above the boss) stops shots and
     hurts Beck (4); the boss takes no damage until it breaks: every bit absorbed takes a vertex off (hex, pen, qua,
     tri), the fourth destroys it. Broken within BarrierSpeedBreakTimeLimit (5 s) Dynatron complains;
   - from 65% Health a bit that stops at a wall opens with PossibleThunderBall (30%); the discharge's beam makes it
     burst into two MN9Shell_Bs03ThunderBalls (damage 4) crawling round the room's walls in opposite directions at
     1000 for 2.5 s (0.5 s after appearing, shrinking 0.2 s at the end);
   - Beck's rolling slash (Brandish's weapon, CheckBitBreak) breaks the bits stuck to him. */
#include "boss_bs05.h"
#include "map_lights.h"

#define BS03_HEALTH 320
#define BS03_WEAKEN 80              /* WeakenThreshold */
#define BS03_HEAL_WEAKEN 16.0f      /* HealWeakenValue */
#define BS03_RADIUS 30.0f           /* CollisionCylinder 30 x 70 */
#define BS03_HALF 70.0f
#define BS03_MESH_Z -110.0f         /* MOP_Bottom (-70) + mesh Translation z -40 */
#define BS03_FIRE_Z 40.0f           /* socket Fire: M_Head + 150 */
#define BS03_TRIGGER_Y 86965.0625f  /* MN9HostPlayerTrigger_1 */
#define BS03_TRIGGER_R 138.4375f
#define BS03_DOOR_Y 86976.0f        /* MN9Gm38Pawn_0, the boss room door */
#define BS03_NOTE_Y 87296.09375f    /* Note_1: AIMoveToActor's destination */
#define BS03_WALK_DELAY 1.0f        /* SeqAct_Delay_6 (the class default) */
#define BS03_HEIGHT_SCALE 1.0f
#define BS03_SPAWN_Y 87798.0f       /* BossIdling */
#define BS03_SPAWN_Z 6108.0f
#define BS03_START_Y 88391.3515625f  /* Note_3 (its BaseLocation): GotoStartPoint returns there */
#define BS03_START_Z 6096.07666015625f
#define BS03_RETURN_Z 5935.0f         /* Persistent00 Note_0: BossKilledReturnTeleportBoss (actor center) */
#define BS03_DEFEAT_REPAIR_TIME 1.1f  /* BossSpecialResorption: Sleep(.1), effect and sound, Sleep(1) */
#define BS03_COLLAPSE_TIME (39.0f / 60.0f)  /* Bs03_CollapseStart, then AnimBlendByFlow_7 plays CollapseStay */
#define BS03_CONTACT_DAMAGE 4
#define BS03_BEAM_DAMAGE 5          /* SparkBeam */
#define BS03_BIT_DIST 180.0f        /* DistForBits */
#define BS03_BIT_SPEED 2000.0f
#define BS03_BIT_ACCEL 2048.0f
#define BS03_BIT_RISE 15.0f         /* OffsetZ */
#define BS03_BIT_GATHER_TIME (BS03_BIT_DIST / 500.0f)  /* UpdateDistFromParent */
#define BS03_BIT_HERALD 0.25f       /* Bs03_BitHerald ends in CreateBits */
#define BS03_BIT_CREATED 0.8167f    /* and Bs03_Bit in bCreateBit false */
#define BS03_GATLING_SPAN 0.2f
#define BS03_HEAL_DELAY 3.0f        /* HealWeakenDamageFirstTime */
#define BS03_WEAKEN_EXTENT 1.5f
#define BS03_DAMAGE_TIME 0.5167f    /* WaitDamagingTime .4 + Bs03_DamageFrontReturn */
#define BS03_RETURN_TIME 0.2f
#define BS03_STICK_MAX 3
#define BS03_GACHA 30               /* BreakGachaUnitCount */
#define BS03_ADVANCE (BS03_HEALTH * 65 / 100)  /* AdvanceThreshold, IsHealthHalf */
#define BS03_BARRIER_DIST 135.0f      /* MN9Bs03BarrierBitPawn DistFromParent */
#define BS03_BARRIER_RADIUS 90.0f     /* MN9Shell_Bs03Barrier CollisionCylinder 90 x 90 */
#define BS03_BARRIER_Z 15.0f          /* CreateBarrier: Location.Z + 15 */
#define BS03_BARRIER_DAMAGE 4         /* MN9Shell_Bs03Barrier MyHitAttack */
#define BS03_BARRIER_TURN 120.0f      /* RotateAngleDegreeSpeed */
#define BS03_SPEED_BREAK 5.0f         /* BarrierSpeedBreakTimeLimit */
#define BS03_THUNDER_CHANCE 30        /* MN9Bs03BitPawn PossibleThunderBall */
#define BS03_THUNDER_SPEED 1000.0f    /* MN9Shell_Bs03ThunderBall Speed */
#define BS03_THUNDER_LIFE 1.5f        /* SetThunderBallDestroyTime at GetDifficultyLevel 0 */
#define BS03_THUNDER_DAMAGE 4
#define BS03_THUNDER_SIZE 20.0f       /* CollisionCylinder 20 x 20 */

enum { BS03_STAY = 200, BS03_MOVE_TARGET, BS03_MOVE_READY, BS03_MOVE, BS03_TURN, BS03_SHOOT_HERALD, BS03_SHOOT,
       BS03_CHARGE, BS03_DISCHARGE, BS03_DISCHARGE_END, BS03_DAMAGE, BS03_BARRIER_READY, BS03_BARRIER_HERALD,
       BS03_BARRIER_MOVE, BS03_BARRIER_OPEN, BS03_RETURN };
enum { BS03_BIT_NONE, BS03_BIT_APPEAR, BS03_BIT_FOLLOW, BS03_BIT_GATHER, BS03_BIT_REPLACE, BS03_BIT_FLY, BS03_BIT_STOP, BS03_BIT_STICK };
enum { BS03_SOUND_CREATE = 1, BS03_SOUND_OPEN = 2, BS03_SOUND_ERASE = 4, BS03_SOUND_ABSORB = 8, BS03_SOUND_REFLECT = 16,
       BS03_SOUND_VOICE_BARRIER = 32, BS03_SOUND_VOICE_BREAK = 64, BS03_SOUND_CENTER = 128 };

static const int bs03_base_moves[5] = {0, 2, 0, 2, 0};
static const int bs03_advanced_moves[7] = {2, 2, 1, 0, 2, 1, 0};
/* SpreadBitTypeTable per move (BaseSpreadBitTypeTblA..E / AdvanceSpreadBitTypeTblA..G), -1 ends a shorter one. */
static const int bs03_base_spread[5][3] = {{2, 3, -1}, {1, 0, -1}, {2, 3, -1}, {0, 1, -1}, {2, 3, -1}};
static const int bs03_advanced_spread[7][3] = {{0, 1, 0}, {0, 1, 0}, {0, 0, 0}, {2, 0, 3}, {2, 0, 0}, {0, 0, 0},
                                               {2, 0, 3}};

static inline int bs03_can_enter(const Player *p) { return p->y >= BS03_TRIGGER_Y - BS03_TRIGGER_R && p->z > 5600.0f; }

/* BossBattleStartScene: PlayerDemo through the intro; after Delay_6 AIMoveToActor walks Beck through the boss door to
   Note_1, whose end closes the door. */
static inline int bs03_scene(const BossBs05 *b) { return b->state == BS05_INTRO; }

static inline int bs03_walking(const BossBs05 *b, const Player *p) {
    return b->state == BS05_INTRO && b->walk_in && b->state_t >= BS03_WALK_DELAY && p->y < BS03_NOTE_Y;
}

/* The door closed behind Beck: bs05_start's left arena wall. */
static inline void bs03_close_arena(BossBs05 *b) {
    b->walk_in = 0;
    if (!b->crates) return;
    const float walls[2][4] = {{b->arena[0] - 64.0f, b->arena[1] - 400.0f, b->arena[0], b->arena[3] + 800.0f},
                               {b->arena[2], b->arena[1] - 400.0f, b->arena[2] + 64.0f, b->arena[3] + 800.0f}};
    crates_set_walls(b->crates, b->grid, walls, 2);
}

/* The room: floor and ceiling above and below the spawn, the door behind Beck, the right wall along its height. */
static inline void bs03_init_stage(BossBs05 *b, const CollisionGrid *g, const Level *lv, const AudioBank *bank) {
    float floor = collide_down(g, lv, BS03_SPAWN_Y, BS03_SPAWN_Z, BS03_SPAWN_Z - 1000.0f);
    if (!COLLIDE_HIT_GROUND(floor)) floor = 5824.0f;
    float ceiling = collide_up(g, lv, BS03_SPAWN_Y, BS03_SPAWN_Z, BS03_SPAWN_Z + 1500.0f);
    if (!COLLIDE_HIT_CEILING(ceiling)) ceiling = 6528.0f;
    const float left = BS03_DOOR_Y + 16.0f;
    const float right = collide_side(g, lv, floor + 200.0f, BS03_SPAWN_Y, BS03_SPAWN_Y + 2500.0f);
    const float arena[4] = {left, floor, right, ceiling};
    bs05_init(b, lv->plane_x, arena, BS03_SPAWN_Y, bank);
    b->z = BS03_SPAWN_Z;
    b->d3.x = 663.0f;
    b->walk_in = 1;
    b->d3.wall_l = left;
    b->d3.wall_r = right;
    b->d3.floor = floor;
    b->d3.ceil = floor + (ceiling - floor) * BS03_HEIGHT_SCALE;  /* HeightCeil */
    b->d3.roof = ceiling;
    b->d3.charge_fx2 = b->d3.intro_fx = b->d3.barrier_fx = -1;
    for (int i = 0; i < BS03_BITS; i++) b->d3.bit[i] = b->d3.beam_fx[i] = -1;
    for (int i = 0; i < BS03_BARRIER_BITS; i++) b->d3.barrier_bit[i] = -1;
    for (int i = 0; i < BS03_THUNDER_MAX; i++) b->d3.thunder_fx[i] = -1;
    b->card_t = 4.0f;  /* MS0008 ends at BattlePose (Appearance2): the card camera at once */
}

static inline void bs03_box(const BossBs05 *b, float box[4]) {
    box[0] = b->y - BS03_RADIUS;
    box[1] = b->z - BS03_HALF;
    box[2] = b->y + BS03_RADIUS;
    box[3] = b->z + BS03_HALF;
}

static inline Enemy *bs03_bit(const BossBs05 *b, Enemies *s, int i) {
    const int index = b->d3.bit[i];
    if (index < 0 || index >= s->count) return NULL;
    Enemy *e = &s->e[index];
    return e->alive && e->type == ENEMY_BS03BIT ? e : NULL;
}

static inline int bs03_bits_alive(const BossBs05 *b, Enemies *s, int state) {
    int count = 0;
    for (int i = 0; i < BS03_BITS; i++)
        if (b->d3.bit_state[i] != BS03_BIT_NONE && bs03_bit(b, s, i) && (state < 0 || b->d3.bit_state[i] == state))
            count++;
    return count;
}

static inline void bs03_break_at(Bs03Data *d, float x, float y, float z) {
    if (d->break_count >= BS03_BREAKS) return;
    float *v = d->breaks[d->break_count++];
    v[0] = x, v[1] = y, v[2] = z;
}

static inline void bs03_clear_bits(BossBs05 *b, Enemies *s) {
    for (int i = 0; i < BS03_BITS; i++) {
        Enemy *e = b->d3.bit_state[i] != BS03_BIT_NONE ? bs03_bit(b, s, i) : NULL;
        if (e) {
            bs03_break_at(&b->d3, 0.0f, e->y, e->z);
            enemy_remove(s, b->d3.bit[i]);
            b->d3.sound_state |= BS03_SOUND_ERASE;
        }
        b->d3.bit_state[i] = BS03_BIT_NONE;
        b->d3.bit[i] = -1;
        b->d3.bit_opened[i] = 0;
    }
}

/* DestroyFollowBits: those not launched yet. Returns whether there were any. */
static inline int bs03_clear_following(BossBs05 *b, Enemies *s) {
    Bs03Data *d = &b->d3;
    int cleared = 0;
    for (int i = 0; i < BS03_BITS; i++) {
        if (d->bit_state[i] < BS03_BIT_APPEAR || d->bit_state[i] > BS03_BIT_REPLACE) continue;
        Enemy *e = bs03_bit(b, s, i);
        if (e) {
            bs03_break_at(d, 0.0f, e->y, e->z);
            enemy_remove(s, d->bit[i]);
            d->sound_state |= BS03_SOUND_ERASE;
        }
        d->bit_state[i] = BS03_BIT_NONE;
        d->bit[i] = -1;
        cleared = 1;
    }
    return cleared;
}

static inline int bs03_following(const BossBs05 *b) {
    int count = 0;
    for (int i = 0; i < BS03_BITS; i++)
        count += b->d3.bit_state[i] >= BS03_BIT_APPEAR && b->d3.bit_state[i] <= BS03_BIT_REPLACE;
    return count;
}

static inline Enemy *bs03_barrier_bit(const BossBs05 *b, Enemies *s, int i) {
    const int index = b->d3.barrier_bit[i];
    if (index < 0 || index >= s->count) return NULL;
    Enemy *e = &s->e[index];
    return e->alive && e->type == ENEMY_BS03BARRIER ? e : NULL;
}

/* SetFinePlayFlag: a discharge absorbed away (1), the barrier broken fast (2); once each. */
static inline void bs03_fine_play(BossBs05 *b, int flag) {
    if (b->d3.fine_done & flag) return;
    b->d3.fine_done |= flag;
    b->bat.fine_play++;
}

/* MN9Shell_Bs03Barrier.Destroyed: its bits go with it and the boss takes damage again (DestroyedBarrier); within
   BarrierSpeedBreakTimeLimit of opening Dynatron complains (PlayVoice 8). effects 0: removed without a trace. */
static inline void bs03_barrier_destroy(BossBs05 *b, Enemies *s, int effects) {
    Bs03Data *d = &b->d3;
    for (int i = 0; i < BS03_BARRIER_BITS; i++) {
        Enemy *e = bs03_barrier_bit(b, s, i);
        if (e) {
            if (effects) bs03_break_at(d, e->x, e->y, e->z);
            enemy_remove(s, d->barrier_bit[i]);
        }
        d->barrier_bit[i] = -1;
    }
    if (d->barrier && effects) {
        d->barrier_break = 1;
        d->barrier_from[0] = d->x, d->barrier_from[1] = b->y, d->barrier_from[2] = b->z + BS03_BARRIER_Z;
        if (d->speed_break > 0.0f) {
            d->sound_state |= BS03_SOUND_VOICE_BREAK;
            bs03_fine_play(b, 2);
        }
    }
    d->barrier = d->shielded = 0;
    d->speed_break = 0.0f;
}

/* SetSpreadBitParams: the next attack's interval by move type and attack number. */
static inline float bs03_interval(int move_type, int number) {
    static const float wave[3] = {5.5f, 6.0f, 6.0f}, mobius[3] = {5.2f, 5.8f, 6.5f}, around[3] = {4.0f, 3.2f, 4.0f};
    number = number < 0 ? 0 : number > 2 ? 2 : number;
    return move_type == 0 ? wave[number] : move_type == 1 ? mobius[number] : around[number];
}

static inline void bs03_new_table(BossBs05 *b, int health) {
    Bs03Data *d = &b->d3;
    d->table_len = health <= BS03_HEALTH * 65 / 100 ? 7 : 5;
    const unsigned first = bs05_rand(b) % (unsigned)d->table_len;
    for (int i = 0; i < d->table_len; i++) d->table[i] = (int)((first + (unsigned)i) % (unsigned)d->table_len);
    d->table_no = 0;
}

static inline void bs03_face(BossBs05 *b, const Player *p) { b->facing = p->y >= b->y ? 1 : -1; }

/* GotoReadyMove: the next move's start point at a random wall (or the discharge point), eased there. */
static inline void bs03_goto_ready(BossBs05 *b, const Player *p, int health) {
    Bs03Data *d = &b->d3;
    const int right = (int)(bs05_rand(b) & 1u);
    float offset;
    if (d->next == BS03_CHARGE) {
        offset = d->barrier ? 200.0f : 80.0f;  /* DischargeWallOffset, wider while the barrier is up */
        d->target[1] = d->ceil - 300.0f * BS03_HEIGHT_SCALE;
    } else {
        if (d->table_len == 0 || d->table_no >= d->table_len) bs03_new_table(b, health);
        const int entry = d->table[d->table_no];
        const int advanced = d->table_len == 7;
        d->move_type = advanced ? bs03_advanced_moves[entry] : bs03_base_moves[entry];
        const int *spread = advanced ? bs03_advanced_spread[entry] : bs03_base_spread[entry];
        d->spread_len = 0;
        for (int k = 0; k < 3 && spread[k] >= 0; k++) d->spread[d->spread_len++] = spread[k];
        for (int k = d->spread_len - 1; k > 0; k--) {  /* CreateSpreadBitTable: in a random order */
            const int other = (int)(bs05_rand(b) % (unsigned)(k + 1)), swap = d->spread[k];
            d->spread[k] = d->spread[other];
            d->spread[other] = swap;
        }
        d->spread_no = 0;
        offset = d->move_type == 0 ? 250.0f : 150.0f;
        d->target[1] = d->ceil - (d->move_type == 0 ? 350.0f : 250.0f) * BS03_HEIGHT_SCALE;
        if (d->move_type == 0) {
            d->lr = right ? -1 : 1;
            d->angle = 90.0f;
        } else if (d->move_type == 1) {
            d->angle = right ? 0.0f : 180.0f;
            d->center[0] = (d->wall_l + d->wall_r) * 0.5f;
            d->center[1] = d->target[1];
            d->shake_w = (d->wall_r - d->wall_l) * 0.5f - offset;
        } else {
            d->clockwise = !right;
            d->angle = -90.0f;
            d->dir[0] = 0.0f;
            d->dir[1] = -1.0f;
            d->check_dir = 2;
        }
    }
    d->target[0] = right ? d->wall_r - offset : d->wall_l + offset;
    d->start[0] = b->y;
    d->start[1] = b->z;
    d->ready_time = 1.0f + fabsf(d->target[0] - b->y) / fmaxf(1.0f, d->wall_r - d->wall_l - 2.0f * offset);
    bs03_face(b, p);
    bs05_state(b, BS03_MOVE_TARGET);
}

/* CreateBits: GetBitNum of them drop out of the boss and swing up to their places at DistForBits. */
static inline void bs03_create_bits(BossBs05 *b, Enemies *s, const Player *p) {
    Bs03Data *d = &b->d3;
    bs03_clear_following(b, s);
    d->sound_state &= ~BS03_SOUND_ERASE;
    const int count = d->weak ? 4 : 6;
    for (int n = 0; n < count; n++) {
        int i = 0;
        while (i < BS03_BITS && d->bit_state[i] != BS03_BIT_NONE) i++;
        if (i == BS03_BITS) break;
        d->bit[i] = enemies_spawn_plain(s, ENEMY_BS03BIT, b->y, b->z, b->facing, p);
        if (d->bit[i] < 0) break;
        d->bit_state[i] = BS03_BIT_APPEAR;
        d->bit_opened[i] = 0;
        d->bit_angle[i] = 180.0f / (float)count + 360.0f / (float)count * (float)n;
        d->bit_age[i] = 0.0f;
        d->bit_drop[i] = fminf(0.3f, (float)(bs05_rand(b) % 1000u) * 0.001f);
        d->bit_rise[i] = fmaxf(0.4f, fminf(0.7f, (float)(bs05_rand(b) % 1000u) * 0.001f));
    }
    d->sound_state |= BS03_SOUND_CREATE;
}

/* StateAppearReady (down and out in a straight line), then StateAppear: eased to the ring on a slight arc. */
static inline void bs03_appear_offset(const Bs03Data *d, int i, float out[2]) {
    const float a = d->bit_angle[i] * 0.017453293f, c = cosf(a), sn = sinf(a);
    const float low[2] = {50.0f * c, -80.0f};
    const float drop = d->bit_drop[i] > 0.0f ? fminf(1.0f, d->bit_age[i] / d->bit_drop[i]) : 1.0f;
    out[0] = low[0] * drop, out[1] = low[1] * drop;
    if (d->bit_age[i] < d->bit_drop[i]) return;
    const float t = fminf(1.0f, (d->bit_age[i] - d->bit_drop[i]) / d->bit_rise[i]);
    const float eased = t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
    const float way[2] = {BS03_BIT_DIST * c - low[0], BS03_BIT_DIST * sn + BS03_BIT_RISE - low[1]};
    const float length = fmaxf(1.0f, sqrtf(way[0] * way[0] + way[1] * way[1]));
    const float arc = 50.0f * sinf(t < 0.5f ? 2.0f * t : 2.0f - 2.0f * t);
    out[0] += way[0] * eased - way[1] / length * arc;
    out[1] += way[1] * eased + way[0] / length * arc;
}

/* ReplaceBits (InitDiffuse / InitFocus / InitParallel / InitGatling): each bit's place, in a frame whose second axis
   points at Beck. The gatling ring does not turn with him: bit 0 stands in front of the boss, the others follow round
   it (PORT CHOICE: on StateGatlingRot's circle from the start; the original hops onto it at the first shot). */
static inline void bs03_replace_bits(BossBs05 *b, int type) {
    Bs03Data *d = &b->d3;
    const int n = bs03_following(b);
    int k = 0;
    for (int i = 0; i < BS03_BITS; i++) {
        if (d->bit_state[i] < BS03_BIT_APPEAR || d->bit_state[i] > BS03_BIT_REPLACE) continue;
        const float deg = -25.0f * (float)n * 0.5f + 12.5f + 25.0f * (float)k, a = deg * 0.017453293f;
        const float side = type == 1 ? -1.0f : 1.0f;
        d->bit_type[i] = type;
        d->bit_speed[i] = 0.0f;
        d->bit_angle[i] = type < 2 ? deg : 0.0f;
        d->bit_to[i][0] = side * sinf(a) * BS03_BIT_DIST;
        d->bit_to[i][1] = side * cosf(a) * BS03_BIT_DIST + BS03_BIT_RISE;
        if (type == 2) {
            d->bit_to[i][0] = 70.0f * (float)(k - n / 2);
            d->bit_to[i][1] = BS03_BIT_DIST + BS03_BIT_RISE;
        }
        d->bit_place[i] = k++;
        d->bit_state[i] = BS03_BIT_REPLACE;
    }
    d->ring_count = n;
    d->ring_turn = 0.0f;
    d->gatling_next = 0;
    d->sound_state |= BS03_SOUND_OPEN;
}

/* StateReplace.UpdateLocation, StateGatlingRot.UpdateLocation. */
static inline void bs03_replace_offset(const BossBs05 *b, const Player *p, int i, float out[2]) {
    const Bs03Data *d = &b->d3;
    if (d->bit_type[i] == 3) {
        const float step = 6.2831853f / (float)(d->ring_count > 0 ? d->ring_count : 1);
        const float a = step * ((float)d->bit_place[i] - d->ring_turn);
        out[0] = cosf(a) * BS03_BIT_DIST * (float)b->facing;
        out[1] = sinf(a) * BS03_BIT_DIST + BS03_BIT_RISE;
        return;
    }
    const float theta = atan2f(p->y - b->y, p->z + 64.0f - b->z), c = cosf(theta), sn = sinf(theta);
    out[0] = d->bit_to[i][0] * c + d->bit_to[i][1] * sn;
    out[1] = -d->bit_to[i][0] * sn + d->bit_to[i][1] * c;
}

/* Where bit i at (y, z) flies (InitFlightDirection): degrees from +Z towards +Y. */
static inline float bs03_flight_angle(const BossBs05 *b, const Player *p, int i, float y, float z) {
    const Bs03Data *d = &b->d3;
    const float dy = p->y - b->y, dz = p->z + 64.0f - b->z;
    if (d->bit_type[i] == 3) return atan2f(p->y - y, p->z + 64.0f - z) * 57.29578f;
    if (d->bit_type[i] == 1) return atan2f(b->y + dy * 0.5f - y, b->z + dz * 0.5f - z) * 57.29578f;
    return atan2f(dy, dz) * 57.29578f + d->bit_angle[i];
}

static inline void bs03_launch_bit(BossBs05 *b, Enemies *s, const Player *p, int i) {
    Bs03Data *d = &b->d3;
    const Enemy *e = bs03_bit(b, s, i);
    if (!e) return;
    d->bit_angle[i] = bs03_flight_angle(b, p, i, e->y, e->z);
    d->bit_v[i][0] = sinf(d->bit_angle[i] * 0.017453293f);
    d->bit_v[i][1] = cosf(d->bit_angle[i] * 0.017453293f);
    d->bit_state[i] = BS03_BIT_FLY;
    d->bit_speed[i] = 0.0f;
}

/* Bits every frame, whatever the boss does: appearing, following, gathering, spreading, flying, stuck. */
static inline void bs03_update_bits(BossBs05 *b, Enemies *s, Player *p, int health, float dt) {
    Bs03Data *d = &b->d3;
    int stuck = bs03_bits_alive(b, s, BS03_BIT_STICK);
    float pb[4];
    player_box(p, pb);
    const float low[2] = {d->wall_l + 20.0f, d->floor + 20.0f}, high[2] = {d->wall_r - 20.0f, d->roof - 20.0f};
    for (int i = 0; i < BS03_BITS; i++) {
        if (d->bit_state[i] == BS03_BIT_NONE) continue;
        Enemy *e = bs03_bit(b, s, i);
        if (!e) {
            d->bit_state[i] = BS03_BIT_NONE;
            d->bit[i] = -1;
            continue;
        }
        float y = e->y, z = e->z, angle = 0.0f;
        int anim = 0;  /* AnimActionState: 0 Stay, 1 Open, 2 Rotate; 3 Open on Beck, where nothing hits it */
        switch (d->bit_state[i]) {
        case BS03_BIT_APPEAR: {
            float offset[2];
            d->bit_age[i] += dt;
            bs03_appear_offset(d, i, offset);
            y = b->y + offset[0];
            z = b->z + offset[1];
            if (d->bit_age[i] >= 1.0f) d->bit_state[i] = BS03_BIT_FOLLOW;
            anim = 2;
            break;
        }
        case BS03_BIT_FOLLOW:
        case BS03_BIT_GATHER: {
            const int gather = d->bit_state[i] == BS03_BIT_GATHER;
            const float dist = gather ? BS03_BIT_DIST * fmaxf(0.0f, 1.0f - d->bit_t / BS03_BIT_GATHER_TIME) : BS03_BIT_DIST;
            d->bit_angle[i] -= 90.0f * dt;
            y = b->y + cosf(d->bit_angle[i] * 0.017453293f) * dist;
            z = b->z + sinf(d->bit_angle[i] * 0.017453293f) * dist + (dist > 0.0f ? BS03_BIT_RISE : 0.0f);
            anim = 2;
            break;
        }
        case BS03_BIT_REPLACE: {  /* 0.3 s out from the boss (EaseOut), then held on Beck */
            const float t = fminf(1.0f, d->bit_t / 0.3f), eased = 1.0f - (1.0f - t) * (1.0f - t);
            float offset[2];
            bs03_replace_offset(b, p, i, offset);
            y = fmaxf(low[0], fminf(high[0], b->y + offset[0] * eased));
            z = fmaxf(low[1], fminf(high[1], b->z + offset[1] * eased));
            angle = d->bit_type[i] == 3 ? atan2f(offset[0], offset[1]) * 57.29578f : bs03_flight_angle(b, p, i, y, z);
            break;
        }
        case BS03_BIT_FLY:
            d->bit_speed[i] = fminf(BS03_BIT_SPEED, d->bit_speed[i] + BS03_BIT_ACCEL * dt);
            y += d->bit_v[i][0] * d->bit_speed[i] * dt;
            z += d->bit_v[i][1] * d->bit_speed[i] * dt;
            angle = d->bit_angle[i];
            if (y < low[0] || y > high[0] || z < low[1] || z > high[1]) {
                /* HitWall / Landed: FloorNormal. */
                d->bit_normal[i][0] = y < low[0] ? 1.0f : y > high[0] ? -1.0f : 0.0f;
                d->bit_normal[i][1] = d->bit_normal[i][0] != 0.0f ? 0.0f : z < low[1] ? 1.0f : -1.0f;
                y = fmaxf(low[0], fminf(high[0], y));
                z = fmaxf(low[1], fminf(high[1], z));
                d->bit_state[i] = BS03_BIT_STOP;
                /* StateStop: past IsHealthHalf, Rand(100) <= PossibleThunderBall opens it (AnimActionState Open). */
                d->bit_opened[i] = health <= BS03_ADVANCE && (int)(bs05_rand(b) % 100u) <= BS03_THUNDER_CHANCE;
            }
            break;
        case BS03_BIT_STICK:
            y = p->y + d->bit_stick[i][0];
            z = p->z + 64.0f + d->bit_stick[i][1];
            angle = d->bit_angle[i];
            anim = 3;  /* StateStick: AnimActionState Open */
            break;
        case BS03_BIT_STOP:
            angle = d->bit_angle[i];
            anim = d->bit_opened[i];
            break;
        default: break;
        }
        /* Touch, from SetStateStay's bCanStick until it stops */
        if (d->bit_state[i] >= BS03_BIT_FOLLOW && d->bit_state[i] <= BS03_BIT_FLY && stuck < BS03_STICK_MAX &&
            p->dead_time <= 0.0f && y + 20.0f > pb[0] && y - 20.0f < pb[2] && z + 20.0f > pb[1] && z - 20.0f < pb[3]) {
            d->bit_stick[i][0] = (y - p->y) * 0.7f;
            d->bit_stick[i][1] = (z - p->z - 64.0f) * 0.7f;
            d->bit_angle[i] = angle;
            d->bit_state[i] = BS03_BIT_STICK;
            anim = 3;
            if (!stuck++) player_add_event(p, PEV_BITS, p->y, p->z, p->plane_x);
        }
        e->y = y;
        e->z = z;
        e->vy = e->vz = 0.0f;
        e->facing = b->facing;
        e->angle = angle;
        e->phase = anim;
        e->armor = d->bit_state[i] != BS03_BIT_STOP;  /* MyHitShield until SetReadyMode */
    }
    /* CheckRollingSlash: Beck's spin slash (CheckBitBreak) breaks every bit stuck to him. */
    if (stuck > 0 && p->attack.state == ATTACK_SPIN) {
        for (int i = 0; i < BS03_BITS; i++) {
            Enemy *e = d->bit_state[i] == BS03_BIT_STICK ? bs03_bit(b, s, i) : NULL;
            if (!e) continue;
            bs03_break_at(d, 0.0f, e->y, e->z);
            enemy_remove(s, d->bit[i]);
            d->bit_state[i] = BS03_BIT_NONE;
            d->bit[i] = -1;
        }
        d->sound_state |= BS03_SOUND_ERASE;
        stuck = 0;
    }
    if (stuck > 0) {
        d->gacha += p->gacha;
        if (d->gacha >= BS03_GACHA) {
            d->gacha -= BS03_GACHA;
            for (int i = 0; i < BS03_BITS; i++) {
                Enemy *e = d->bit_state[i] == BS03_BIT_STICK ? bs03_bit(b, s, i) : NULL;
                if (!e) continue;
                bs03_break_at(d, 0.0f, e->y, e->z);
                enemy_remove(s, d->bit[i]);
                d->bit_state[i] = BS03_BIT_NONE;
                d->bit[i] = -1;
                d->sound_state |= BS03_SOUND_ERASE;
                break;
            }
        }
    } else d->gacha = 0;
}

/* One movement step (StateMove's UpdateLocation*), returns nothing; sets end_break when the move is through. */
static inline void bs03_move_step(BossBs05 *b, float dt) {
    Bs03Data *d = &b->d3;
    d->accel = d->accel_state ? fmaxf(0.0f, d->accel - dt) : fminf(1.0f, d->accel + dt);
    const float rate = d->accel;
    d->move_t += dt * rate;
    if (d->move_type == 0) {
        const float unit = 6.0f;
        b->y += 1200.0f / unit * dt * (float)d->lr * rate;
        d->angle += 360.0f / unit * 3.0f * dt * rate;
        b->z = d->base[1] + cosf(d->angle * 0.017453293f) * 155.0f * BS03_HEIGHT_SCALE;
        if (d->move_t >= unit) {
            d->move_t = 0.0f;
            if (++d->round < 2) d->lr = -d->lr;
        }
        if (d->round >= 2 || (d->round >= 1 && d->move_t >= unit * 0.98f)) {
            d->end_break = 1;
            d->accel_state = 1;
        }
    } else if (d->move_type == 1) {
        d->angle += 40.0f * dt * rate;
        const float a = d->angle * 0.017453293f;
        b->y = d->center[0] + cosf(a) * d->shake_w;
        b->z = d->center[1] + sinf(2.0f * a) * 100.0f * BS03_HEIGHT_SCALE;
        d->lr = sinf(a) > 0.0f ? -1 : 1;
        if (d->angle >= (d->target[0] > d->center[0] ? 680.0f : 860.0f)) {
            d->end_break = 1;
            d->accel_state = 1;
        }
    } else {
        b->y += d->dir[0] * 750.0f * dt * rate;
        b->z += d->dir[1] * 750.0f * dt * rate;
        if (d->update_dir) {
            const float step = fminf(90.0f - d->added_angle, 720.0f * dt * rate);
            d->added_angle += step;
            d->angle += d->clockwise ? step : -step;
            if (d->added_angle >= 90.0f) {
                d->update_dir = 0;
                d->angle = roundf(d->angle / 90.0f) * 90.0f;
            }
            d->dir[0] = cosf(d->angle * 0.017453293f);
            d->dir[1] = sinf(d->angle * 0.017453293f);
        } else {
            const float reach = d->curves >= 7 ? 260.0f : 200.0f, up = reach * BS03_HEIGHT_SCALE;
            const int wall = d->check_dir == 0 ? b->z + up >= d->ceil : d->check_dir == 1 ? b->y + reach >= d->wall_r
                             : d->check_dir == 2 ? b->z - up <= d->floor : b->y - reach <= d->wall_l;
            if (wall) {
                if (d->curves >= 7) {
                    d->end_break = 1;
                    d->accel_state = 1;
                } else {
                    d->check_dir = (d->check_dir + (d->clockwise ? 3 : 1)) & 3;
                    d->update_dir = 1;
                    d->added_angle = 0.0f;
                    d->curves++;
                }
            }
        }
    }
    b->y = fmaxf(d->wall_l + 100.0f, fminf(d->wall_r - 100.0f, b->y));
    b->z = fmaxf(d->floor + 100.0f, fminf(d->ceil - 60.0f, b->z));
}

/* InitBit: the next attack's timer, or none when this move's spread table is through. */
static inline void bs03_next_attack(BossBs05 *b) {
    Bs03Data *d = &b->d3;
    d->attack_t = d->spread_no < d->spread_len ? bs03_interval(d->move_type, d->spread_no) : 1e9f;
}

static inline void bs03_begin_move(BossBs05 *b, int from_turn) {
    Bs03Data *d = &b->d3;
    if (!from_turn) {
        d->accel = 0.0f;
        d->accel_state = 0;
        d->ready_attack = 0;
    }
    bs05_state(b, BS03_MOVE);
}

/* StateReturn -> StateMove: the running timers go on; bMoveCanceled (bits were lost) sets the next attack, later by
   what was left of the lost one and 0.4 s. */
static inline void bs03_resume_move(BossBs05 *b) {
    Bs03Data *d = &b->d3;
    if (d->canceled || d->ready_attack) {
        const float left = d->attack_t > 0.0f && d->attack_t < 1e8f ? d->attack_t : 0.0f;
        bs03_next_attack(b);
        if (d->canceled) d->attack_t += left + 0.4f;
    }
    d->canceled = 0;
    bs03_begin_move(b, 0);
}

static inline void bs03_shots(BossBs05 *b, Player *p) {
    Bs03Data *d = &b->d3;
    float box[4];
    bs03_box(b, box);
    /* Off the plane (the barrier move rounds the room in depth) nothing on it reaches the boss. */
    const int on_plane = fabsf(d->x) < BS03_RADIUS + 34.0f;
    /* MN9Shell_Bs03Barrier's HitShield: shots end on the cylinder. */
    const float wall[4] = {b->y - BS03_BARRIER_RADIUS, b->z + BS03_BARRIER_Z - BS03_BARRIER_RADIUS,
                           b->y + BS03_BARRIER_RADIUS, b->z + BS03_BARRIER_Z + BS03_BARRIER_RADIUS};
    const int exposed = b->state != BS05_DYING && b->state != BS05_INTRO && !d->shielded && on_plane;
    const int open = exposed && !d->weak && d->extent_t <= 0.0f;
    if (exposed && d->barrier != 3) player_add_ray_boss_target(p, PLAYER_TARGET_BOSS, box);
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        Shot *s = &p->shots[k];
        if (!player_shot_can_contact(s)) {
            b->shot_hits &= ~(UINT64_C(1) << k);
            continue;
        }
        if (d->barrier == 3 && on_plane && s->swept && player_shot_before_wall(s, wall) &&
            fmaxf(s->previous_y, s->pos[1]) >= wall[0] - 20 &&
            fminf(s->previous_y, s->pos[1]) <= wall[2] + 20 && s->pos[2] >= wall[1] - 20 && s->pos[2] <= wall[3] + 20) {
            s->pos[1] = s->dir > 0 ? wall[0] : wall[2];
            player_shot_hit(p, k);
            d->sound_state |= BS03_SOUND_REFLECT;
            continue;
        }
        if (!on_plane) continue;
        if (s->kind != SHOT_BUSTER) {
            const int damage = player_shot_boss_part(p, k, box, 20.0f, PLAYER_TARGET_BOSS, !d->shielded);
            if (damage && open) b->weaken += boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS03, p, s)), b->flash = 0.08f;
            continue;
        }
        if (!s->swept || (b->shot_hits >> k & 1u) || !player_shot_before_wall(s, box)) continue;
        if (fmaxf(s->previous_y, s->pos[1]) < box[0] - 20 || fminf(s->previous_y, s->pos[1]) > box[2] + 20 ||
            s->pos[2] < box[1] - 20 || s->pos[2] > box[3] + 20)
            continue;
        const float entry = s->dir > 0 ? box[0] : box[2];
        const int damage = player_shot_damage(s);
        if (s->powered && !d->shielded) {
            b->shot_hits |= UINT64_C(1) << k;
            player_shot_impact(p, k, entry, s->pos[2]);
        } else {
            s->pos[1] = entry;
            player_shot_hit(p, k);
        }
        if (open) b->weaken += boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS03, p, s)), b->flash = 0.08f;
    }
    float attack[4];
    if (on_plane && !p->attack.boss_hit && player_attack_box(p, attack) && attack[0] <= box[2] && attack[2] >= box[0] &&
        attack[1] <= box[3] && attack[3] >= box[1]) {
        p->attack.boss_hit = 1;
        if (open) {
            b->weaken += boss_scaled_damage(player_attack_damage(p), boss_attack_rate(&BOSS_RATES_BS03, p));
            b->flash = 0.08f;
            player_boss_attack_struck(p, PLAYER_TARGET_BOSS, box);
            if (b->weaken < BS03_WEAKEN) player_ray_tackle_bump(p);
        } else if (d->shielded) player_ray_tackle_bump(p);
    }
    if (d->barrier == 3 && on_plane && player_attack_tackle(p) && player_attack_box(p, attack) && attack[0] <= wall[2] &&
        attack[2] >= wall[0] && attack[1] <= wall[3] && attack[3] >= wall[1]) player_ray_tackle_bump(p);
}

/* StateBarrierMoveReady: ExModeFlag, HitShield, the bits gone; one second (ease out) to the room's centre in the
   foreground (TargetPoint.X -1200). */
static inline void bs03_barrier_ready(BossBs05 *b, Enemies *s) {
    Bs03Data *d = &b->d3;
    d->goto_barrier = 0;
    if (!b->ex_mode) {
        b->ex_mode = 1;
        d->sound_state |= BS03_SOUND_CENTER;
    }
    d->shielded = 1;
    d->table_len = 0;  /* CreateMoveTypeTable */
    d->creating = 0;
    bs03_clear_bits(b, s);
    d->barrier_from[0] = d->x, d->barrier_from[1] = b->y, d->barrier_from[2] = b->z;
    d->barrier_to[0] = -1200.0f;
    d->barrier_to[1] = (d->wall_l + d->wall_r) * 0.5f;
    d->barrier_to[2] = (d->floor + d->ceil) * 0.5f;
    bs05_state(b, BS03_BARRIER_READY);
}

/* StateBarrierMove.BeginState: CreateBarrier, six CreateBarrierBitSingle at the boss, OldLocations filled. */
static inline void bs03_barrier_create(BossBs05 *b, Enemies *s, const Player *p) {
    Bs03Data *d = &b->d3;
    d->angle = 180.0f;
    d->depth = 1200.0f;
    d->width = 700.0f;
    d->yaw = b->facing > 0 ? 0.0f : 3.14159265f;
    d->move_end_t = -1.0f;
    for (int k = 0; k < BS03_TRAIL; k++) {
        d->trail[k][0] = d->x, d->trail[k][1] = b->y, d->trail[k][2] = b->z, d->trail[k][3] = d->yaw;
    }
    for (int i = 0; i < BS03_BARRIER_BITS; i++) {
        d->barrier_bit[i] = enemies_spawn_plain(s, ENEMY_BS03BARRIER, b->y, b->z, b->facing, p);
        Enemy *e = bs03_barrier_bit(b, s, i);
        if (e) e->x = d->x, e->phase = 0;
    }
    d->barrier = 1;
    d->shape = 3;  /* CurrentShapeNo: hex */
    d->speed_break = 99.0f;
}

/* The barrier and its bits every frame: trailing (StateFollow), spreading out 0.3 s (StateOpen, ease out), turning
   round the barrier (StateRotate). A bit gone (absorbed) takes a vertex off (BrokenBarrierBit, DecreaseVertex). */
static inline void bs03_barrier_update(BossBs05 *b, Enemies *s, float dt) {
    Bs03Data *d = &b->d3;
    if (!d->barrier) return;
    d->barrier_t += dt;
    if (d->speed_break > 0.0f) d->speed_break = fmaxf(0.0f, d->speed_break - dt);
    int count = 0;
    for (int i = 0; i < BS03_BARRIER_BITS; i++) {
        if (d->barrier_bit[i] < 0) continue;
        if (bs03_barrier_bit(b, s, i)) {
            count++;
            continue;
        }
        d->barrier_bit[i] = -1;
        d->sound_state |= BS03_SOUND_ERASE;
        if (--d->shape < 0) {
            bs03_barrier_destroy(b, s, 1);
            return;
        }
    }
    if (!count) {  /* no bits at all (their model missing): never an unbreakable shield */
        bs03_barrier_destroy(b, s, 0);
        return;
    }
    if (d->barrier == 2 && d->barrier_t >= 0.5f) d->barrier = 3;  /* StateOpen: Sleep 0.5, SetHit, StateRotate */
    if (d->barrier == 3) d->barrier_rot -= BS03_BARRIER_TURN * dt;
    const float cy = b->y, cz = b->z + BS03_BARRIER_Z;
    for (int i = 0; i < BS03_BARRIER_BITS; i++) {
        Enemy *e = bs03_barrier_bit(b, s, i);
        if (!e) continue;
        if (d->barrier == 1) {
            const float *t = d->trail[(i + 1) * 3 < BS03_TRAIL ? (i + 1) * 3 : BS03_TRAIL - 1];
            e->x = t[0], e->y = t[1], e->z = t[2];
            e->yaw = t[3] + 1.5707963f;
        } else {
            float a, r = BS03_BARRIER_DIST, lift = 0.0f;
            if (d->barrier == 2) a = (60.0f * (float)i + 30.0f) * 0.017453293f, lift = BS03_BARRIER_Z;
            else a = (360.0f - d->barrier_rot + (float)(i * (360 / (count > 0 ? count : 1)))) * 0.017453293f;
            float to[3] = {d->x, cy + cosf(a) * r, cz + sinf(a) * r + lift};
            if (d->barrier == 2) {
                const float t = fminf(1.0f, d->barrier_t / 0.3f), eased = t * (2.0f - t);
                for (int k = 0; k < 3; k++) to[k] = d->bit_open_from[i][k] + (to[k] - d->bit_open_from[i][k]) * eased;
                if (t >= 1.0f && e->phase == 0) e->phase = 1, e->state_time = 0.0f;  /* StateRotateReady */
            } else if (e->phase == 0) e->phase = 1, e->state_time = 0.0f;
            e->x = to[0], e->y = to[1], e->z = to[2];
            e->yaw = -1.5707963f;  /* StateOpen: SetRotation(0, 0, 0) */
        }
        e->vy = e->vz = 0.0f;
    }
}

/* MN9Bs03BitPawn.CreateThunderBall: Initialize(ClockwiseType, FloorNormal) - along the surface it stopped on. */
static inline void bs03_thunder_spawn(Bs03Data *d, float y, float z, const float n[2], int clockwise) {
    for (int i = 0; i < BS03_THUNDER_MAX; i++) {
        if (d->thunder_on[i]) continue;
        float dir[2];
        if (fabsf(n[1]) <= 0.5f) dir[0] = 0.0f, dir[1] = n[0] > 0.0f ? -1.0f : 1.0f;
        else dir[0] = n[1] > 0.0f ? 1.0f : -1.0f, dir[1] = 0.0f;
        if (clockwise == 0) dir[0] = -dir[0], dir[1] = -dir[1];
        /* MoveDirection: 0 up, 1 +Y, 2 down, 3 -Y. */
        d->thunder_dir[i] = dir[1] == 0.0f ? (dir[0] > 0.0f ? 1 : 3) : (dir[1] > 0.0f ? 0 : 2);
        d->thunder_cw[i] = clockwise;
        d->thunder[i][0] = y, d->thunder[i][1] = z;
        d->thunder_t[i] = 0.0f;
        d->thunder_scale[i] = 1.0f;
        d->thunder_on[i] = 1;
        return;
    }
}

/* StartSparkBeam: NotifyThunder on every bit the beams reach; the opened ones burst into two thunderballs. */
static inline void bs03_thunder_burst(BossBs05 *b, Enemies *s) {
    Bs03Data *d = &b->d3;
    for (int i = 0; i < BS03_BITS; i++) {
        const Enemy *e = d->bit_state[i] == BS03_BIT_STOP && d->bit_opened[i] ? bs03_bit(b, s, i) : NULL;
        if (!e) continue;
        bs03_thunder_spawn(d, e->y, e->z, d->bit_normal[i], 1);
        bs03_thunder_spawn(d, e->y, e->z, d->bit_normal[i], 0);
    }
}

/* StateStay 0.5 s, then StateMove: CheckHitWall on the way it goes, RotateMoveDirection at the room's walls; after
   DestroyTime it shrinks (1 / 0.2 per second) and goes at 0.1. */
static inline void bs03_thunder_update(BossBs05 *b, Player *p, float dt) {
    Bs03Data *d = &b->d3;
    float pb[4];
    player_box(p, pb);
    for (int i = 0; i < BS03_THUNDER_MAX; i++) {
        if (!d->thunder_on[i]) continue;
        d->thunder_t[i] += dt;
        if (d->thunder_t[i] >= 0.5f) {
            static const float step[4][2] = {{0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {-1.0f, 0.0f}};
            float *at = d->thunder[i];
            const int dir = d->thunder_dir[i];
            at[0] += step[dir][0] * BS03_THUNDER_SPEED * dt;
            at[1] += step[dir][1] * BS03_THUNDER_SPEED * dt;
            const float lo[2] = {d->wall_l + BS03_THUNDER_SIZE, d->floor + BS03_THUNDER_SIZE};
            const float hi[2] = {d->wall_r - BS03_THUNDER_SIZE, d->roof - BS03_THUNDER_SIZE};
            const int axis = dir & 1 ? 0 : 1;
            if ((dir == 0 || dir == 1) ? at[axis] >= hi[axis] : at[axis] <= lo[axis]) {
                at[axis] = (dir == 0 || dir == 1) ? hi[axis] : lo[axis];
                d->thunder_dir[i] = d->thunder_cw[i] == 0 ? (dir + 1) & 3 : (dir + 3) & 3;
            }
            if (d->thunder_t[i] >= 0.5f + BS03_THUNDER_LIFE) {
                d->thunder_scale[i] -= dt / 0.2f;
                if (d->thunder_scale[i] <= 0.1f) {
                    d->thunder_on[i] = 0;
                    continue;
                }
            }
        }
        const float r = BS03_THUNDER_SIZE * d->thunder_scale[i];
        if (p->dead_time <= 0.0f && player_vulnerable(p) && pb[0] < d->thunder[i][0] + r && pb[2] > d->thunder[i][0] - r &&
            pb[1] < d->thunder[i][1] + r && pb[3] > d->thunder[i][1] - r)
            player_hurt_combat(p, BS03_THUNDER_DAMAGE, d->thunder[i][0]);
    }
}

static inline void bs03_fire_position(const BossBs05 *b, float fire[3]) {
    fire[0] = b->plane_x + b->d3.x + (b->d3.fire_valid ? b->d3.fire_offset[0] : 0.0f);
    fire[1] = b->y + (b->d3.fire_valid ? b->d3.fire_offset[1] : 0.0f);
    fire[2] = b->z + (b->d3.fire_valid ? b->d3.fire_offset[2] : BS03_FIRE_Z);
}

/* CheckHitPlayer: a box of half size r traced from a to c touches Beck. */
static inline int bs03_beam_hits(const Player *p, const float a[2], const float c[2], float r) {
    float pb[4], enter = 0.0f, leave = 1.0f;
    player_box(p, pb);
    for (int k = 0; k < 2; k++) {
        const float way = c[k] - a[k], lo = pb[k] - r - a[k], hi = pb[k + 2] + r - a[k];
        if (fabsf(way) < 1e-3f) {
            if (lo > 0.0f || hi < 0.0f) return 0;
            continue;
        }
        enter = fmaxf(enter, fminf(lo / way, hi / way));
        leave = fminf(leave, fmaxf(lo / way, hi / way));
    }
    return enter <= leave;
}

/* The beam's far end for bit i (Beck for a stuck one). */
static inline void bs03_beam_end(const BossBs05 *b, Enemies *s, const Player *p, int i, float out[2]) {
    const Enemy *e = bs03_bit(b, s, i);
    if (b->d3.bit_state[i] == BS03_BIT_STICK) out[0] = p->y, out[1] = p->z + 64.0f;
    else if (e) out[0] = e->y, out[1] = e->z;
    else out[0] = b->y, out[1] = b->z;
}

static inline int bs03_beams(const BossBs05 *b) {
    return b->state == BS03_DISCHARGE && b->state_t >= 0.22f;
}

static inline int bs03_update(BossBs05 *b, Player *p, Enemies *enemies, AudioMixer *mixer, int *health, float dt) {
    (void)mixer;
    Bs03Data *d = &b->d3;
    b->absorb_level = -1;
    b->slow_t = fmaxf(0, b->slow_t - dt);
    if (b->slow_delay > 0 && (b->slow_delay -= dt) <= 0) b->slow_t = .01f;
    if (b->xel_life > 0) {
        b->xel_life = fmaxf(0, b->xel_life - dt);
        b->xel_speed += 4000 * dt;
        const float dy = p->y - b->xel_pos[1], dz = p->z + 64 - b->xel_pos[2];
        const float distance = sqrtf(dy * dy + dz * dz);
        const float fraction = distance > 0 ? fminf(1, b->xel_speed * dt / distance) : 1;
        b->xel_pos[1] += dy * fraction;
        b->xel_pos[2] += dz * fraction;
        if (fraction == 1) b->xel_life = 0, b->slow_delay = .01f;
    }
    if (!bs05_active(b)) {
        d->dark = 0;
        /* A respawn: the spawned bits are gone with the stage reset; the barrier and the thunderballs go too. */
        d->barrier = d->shielded = 0;
        for (int i = 0; i < BS03_BARRIER_BITS; i++) d->barrier_bit[i] = -1;
        memset(d->thunder_on, 0, sizeof(d->thunder_on));
        return 0;
    }
    if (b->walk_in && (b->state != BS05_INTRO || p->y >= BS03_NOTE_Y - 1.0f)) bs03_close_arena(b);
    b->t += dt;
    b->state_t += dt;
    d->bit_t += dt;
    b->flash = fmaxf(0, b->flash - dt);
    b->invincible = fmaxf(0, b->invincible - dt);
    if (b->state != BS05_INTRO && b->state != BS05_DYING) b->fight_t += dt;
    bs03_shots(b, p);
    if (d->shielded) b->weaken = 0.0f, d->weak = 0;  /* HitShield: no damage while the barrier is up */
    d->extent_t = fmaxf(0.0f, d->extent_t - dt);
    if (b->state == BS05_DYING || b->state == BS05_INTRO) d->weak = 0;
    else if (!d->weak && b->weaken >= fminf(BS03_WEAKEN, (float)*health)) {
        b->weaken = fminf(BS03_WEAKEN, (float)*health);
        b->weak_t = 0.0f;
        d->weak = 1;
        d->heal_t = BS03_HEAL_DELAY;
    } else if (d->weak) {
        b->weak_t += dt;
        if ((d->heal_t -= dt) <= 0.0f) {  /* HealWeakenDamage */
            d->heal_t += 1.0f;
            b->weaken -= BS03_HEAL_WEAKEN;
            if (b->weaken <= 0.0f) b->weaken = 0.0f, d->weak = 0;
        }
    }
    switch (b->state) {
    case BS05_INTRO: {
        /* BossIdling: from behind (x 663) to (0, 87610, 6000) in a second, the talk, back to its start point. */
        if (!b->hold) {
            if (b->intro_t < 0) b->intro_t = 0;
            b->intro_t += dt;
        }
        const float t = fmaxf(0.0f, b->intro_t);
        const float in = fminf(1.0f, t), back = fmaxf(0.0f, fminf(1.0f, t - 3.0f));
        const float ease_in = in * in * (3 - 2 * in), ease_back = back * back * (3 - 2 * back);
        d->x = 663.0f * (1.0f - ease_in);
        b->y = BS03_SPAWN_Y + (87610.0f - BS03_SPAWN_Y) * ease_in + (BS03_START_Y - 87610.0f) * ease_back;
        b->z = BS03_SPAWN_Z + (6000.0f - BS03_SPAWN_Z) * ease_in + (BS03_START_Z - 6000.0f) * ease_back;
        b->facing = -1;
        if (b->intro_t >= bs05_card_end(b)) {
            d->x = 0.0f;
            d->next = BS03_MOVE_READY;
            bs05_state(b, BS03_STAY);
        }
        break;
    }
    case BS05_WAIT:  /* --boss-fight; --boss-hp at 65% or less starts with the barrier move */
        d->x = 0.0f;
        d->next = BS03_MOVE_READY;
        if (*health <= BS03_ADVANCE && !d->barrier_done) d->barrier_done = d->goto_barrier = 1;
        bs05_state(b, BS03_STAY);
        break;
    case BS03_STAY:
        /* StateStay: Sleep(WaitStayTime), then the barrier move (after 0.2 s more) or GotoReadyMove. */
        if (d->goto_barrier ? b->state_t >= 0.5f : b->state_t >= 0.3f) {
            if (d->goto_barrier) bs03_barrier_ready(b, enemies);
            else bs03_goto_ready(b, p, *health);
        }
        break;
    case BS03_BARRIER_READY: {
        const float t = fminf(1.0f, b->state_t), eased = t * (2.0f - t);
        d->x = d->barrier_from[0] + (d->barrier_to[0] - d->barrier_from[0]) * eased;
        b->y = d->barrier_from[1] + (d->barrier_to[1] - d->barrier_from[1]) * eased;
        b->z = d->barrier_from[2] + (d->barrier_to[2] - d->barrier_from[2]) * eased;
        if (t >= 1.0f) bs05_state(b, BS03_BARRIER_HERALD);
        break;
    }
    case BS03_BARRIER_HERALD:  /* SeTurnLp, FinishAnim(BarrierMoveHerald 0.733 s), Sleep 0.5 */
        if (b->state_t >= 0.7333f + 0.5f) {
            bs03_barrier_create(b, enemies, p);
            bs05_state(b, BS03_BARRIER_MOVE);
        }
        break;
    case BS03_BARRIER_MOVE: {
        /* UpdateLocation: round the room's centre, the ellipse shrinking (600 / 350 per second) once past the front;
           UpdateRotation: facing along the way. Through MoveBarrierTargetAngle the Move clip finishes its loop. */
        const int right = b->facing > 0;
        d->angle += (right ? -180.0f : 180.0f) * dt;
        if (right ? d->angle <= 0.0f : d->angle >= 360.0f) {
            d->depth = fmaxf(0.0f, d->depth - 600.0f * dt);
            d->width = fmaxf(0.0f, d->width - 350.0f * dt);
        }
        const float a = d->angle * 0.017453293f;
        d->x = d->depth * cosf(a);
        b->y = d->barrier_to[1] + d->width * sinf(a);
        b->z = d->barrier_to[2];
        d->yaw = (d->angle + (right ? 180.0f : 0.0f)) * 0.017453293f;
        memmove(d->trail[1], d->trail[0], sizeof(d->trail[0]) * (BS03_TRAIL - 1));
        d->trail[0][0] = d->x, d->trail[0][1] = b->y, d->trail[0][2] = b->z, d->trail[0][3] = d->yaw;
        if (d->move_end_t < 0.0f && (right ? d->angle <= -450.0f : d->angle >= 810.0f))
            d->move_end_t = ceilf(b->state_t / 0.3167f) * 0.3167f;
        if (d->move_end_t >= 0.0f && b->state_t >= d->move_end_t) {
            d->yaw = -1.5707963f;  /* StateOpenBarrierBit: SetRotation(vect(0, +-1, 0)), a yaw of about 0 */
            bs05_state(b, BS03_BARRIER_OPEN);
        }
        break;
    }
    case BS03_BARRIER_OPEN:
        /* StateOpenBarrierBit: BarrierHerald, 0.4 s, PlayVoice(7), Barrier.SetStateOpen, Sleep 1, BarrierEnd,
           Sleep 0.4, the speed break timer, StateStay. */
        if (d->barrier == 1) {  /* the bits keep following OldLocations into the boss */
            memmove(d->trail[1], d->trail[0], sizeof(d->trail[0]) * (BS03_TRAIL - 1));
            d->trail[0][0] = d->x, d->trail[0][1] = b->y, d->trail[0][2] = b->z, d->trail[0][3] = d->yaw;
        }
        if (b->state_t >= 0.4f && d->barrier == 1) {
            d->barrier = 2;
            d->barrier_t = 0.0f;
            d->barrier_rot = -30.0f;
            for (int i = 0; i < BS03_BARRIER_BITS; i++) {
                const Enemy *e = bs03_barrier_bit(b, enemies, i);
                if (!e) continue;
                d->bit_open_from[i][0] = e->x, d->bit_open_from[i][1] = e->y, d->bit_open_from[i][2] = e->z + 10.0f;
            }
            d->sound_state |= BS03_SOUND_VOICE_BARRIER | BS03_SOUND_OPEN;
        }
        if (b->state_t >= 1.8f) {
            if (d->barrier) d->speed_break = BS03_SPEED_BREAK;
            d->next = BS03_MOVE_READY;
            bs05_state(b, BS03_STAY);
        }
        break;
    case BS03_MOVE_TARGET: {
        const float t = fminf(1.0f, b->state_t / d->ready_time);
        const float eased = t < 0.5f ? 2 * t * t : 1 - 2 * (1 - t) * (1 - t);
        b->y = d->start[0] + (d->target[0] - d->start[0]) * eased;
        b->z = d->start[1] + (d->target[1] - d->start[1]) * eased;
        if (t >= 1.0f) {
            bs03_face(b, p);
            if (d->next == BS03_CHARGE) bs05_state(b, BS03_CHARGE);
            else bs05_state(b, BS03_MOVE_READY);
        }
        break;
    }
    case BS03_MOVE_READY:
        if (b->state_t >= 0.2f) {
            d->base[0] = b->y;
            d->base[1] = b->z;
            d->move_t = 0.0f;
            d->round = d->curves = d->update_dir = d->end_break = d->canceled = 0;
            bs03_next_attack(b);
            bs03_begin_move(b, 0);
        }
        break;
    case BS03_MOVE:
    case BS03_TURN:
        bs03_move_step(b, dt);
        if (!d->ready_attack) {
            d->attack_t -= dt;
            if (!d->creating && d->attack_t <= 0.5f && !bs03_following(b)) {
                d->creating = 1;  /* ReadyCreateBits: BitHerald, then Bit */
                d->create_t = 0.0f;
                d->spread_no++;
            }
            if (d->attack_t <= 0.0f) {
                d->ready_attack = 1;  /* ReadyAttack: slow to a stop, then shoot */
                d->accel_state = 1;
            }
        }
        if (d->creating && (d->create_t += dt) >= BS03_BIT_HERALD && d->creating == 1) {
            bs03_create_bits(b, enemies, p);
            d->creating = 2;
        }
        if (d->creating == 2 && d->create_t >= BS03_BIT_CREATED) d->creating = 0;
        if (b->state == BS03_TURN) {
            if (!d->turn_flipped && b->state_t >= 0.17f) {
                b->facing = -b->facing;
                d->turn_flipped = 1;
            }
            if (b->state_t >= 0.47f) bs05_state(b, BS03_MOVE);
        } else if (d->ready_attack && d->accel <= 0.0f) {
            d->bit_t = 0.0f;
            for (int i = 0; i < BS03_BITS; i++)
                if (d->bit_state[i] == BS03_BIT_FOLLOW || d->bit_state[i] == BS03_BIT_APPEAR) d->bit_state[i] = BS03_BIT_GATHER;
            bs03_face(b, p);
            bs05_state(b, BS03_SHOOT_HERALD);
        } else if (d->end_break && d->accel <= 0.0f) {
            /* SelectNextAction: a discharge while bits are left, else the next move. */
            d->table_no++;
            d->next = bs03_bits_alive(b, enemies, -1) > 0 ? BS03_CHARGE : BS03_MOVE_READY;
            bs05_state(b, BS03_STAY);
        } else if (!d->creating && (p->y - b->y) * (float)b->facing < -50.0f) {
            d->turn_flipped = 0;
            bs05_state(b, BS03_TURN);  /* IsOverPlayer */
        }
        break;
    case BS03_SHOOT_HERALD:
        if (b->state_t >= 0.7f && b->shots == 0) {
            b->shots = 1;
            d->bit_t = 0.0f;
            bs03_replace_bits(b, d->spread[(d->spread_no > 0 ? d->spread_no - 1 : 0) %
                                           (d->spread_len > 0 ? d->spread_len : 1)]);
        }
        if (b->state_t >= 1.3f) {
            for (int i = 0; i < BS03_BITS; i++)
                if (d->bit_state[i] == BS03_BIT_REPLACE && d->bit_type[i] != 3) bs03_launch_bit(b, enemies, p, i);
            bs05_state(b, BS03_SHOOT);
        }
        break;
    case BS03_SHOOT: {
        /* StateGatling: the front bit every 0.2 s while the ring turns the next one into its place (0.1 s);
           StateShootBit: all are gone, 1 s */
        const int ring = bs03_bits_alive(b, enemies, BS03_BIT_REPLACE);
        if (ring > 0) {
            if (d->gatling_next > 0) {
                const float since = b->state_t - BS03_GATLING_SPAN * (float)(d->gatling_next - 1);
                d->ring_turn = (float)(d->gatling_next - 1) + fminf(1.0f, since / 0.1f);
            }
            if (b->state_t >= BS03_GATLING_SPAN * (float)d->gatling_next) {
                for (int i = 0; i < BS03_BITS; i++)
                    if (d->bit_state[i] == BS03_BIT_REPLACE && d->bit_place[i] == d->gatling_next)
                        bs03_launch_bit(b, enemies, p, i);
                d->gatling_next++;
            }
        }
        if (d->gatling_next ? ring == 0 && b->state_t >= BS03_GATLING_SPAN * (float)d->gatling_next + 0.25f
                            : b->state_t >= 1.0f) {
            bs03_next_attack(b);
            bs03_begin_move(b, 0);
        }
        break;
    }
    case BS03_CHARGE:
        if (b->state_t >= 2.5f) {
            d->dark = 1;  /* MN9MapLightsOff_Last */
            bs05_state(b, BS03_DISCHARGE);
        }
        break;
    case BS03_DISCHARGE: {
        if (bs03_beams(b) && b->state_t - dt < 0.22f) bs03_thunder_burst(b, enemies);
        if (b->state_t >= 1.22f) b->z = fmaxf(d->floor + 180.0f, b->z - 500.0f * dt);
        if (bs03_beams(b) && p->dead_time <= 0.0f && player_vulnerable(p)) {
            float fire[3];
            bs03_fire_position(b, fire);
            const float head[2] = {fire[1], fire[2]};
            for (int i = 0; i < BS03_BITS; i++) {
                if (d->bit_state[i] == BS03_BIT_NONE || !bs03_bit(b, enemies, i)) continue;
                float end[2];
                bs03_beam_end(b, enemies, p, i, end);
                if (d->bit_state[i] == BS03_BIT_STICK || bs03_beam_hits(p, head, end, 20.0f)) {
                    player_hurt_combat(p, BS03_BEAM_DAMAGE, b->y);
                    break;
                }
            }
        }
        if (b->state_t >= 1.77f || b->z <= d->floor + 180.0f || bs03_bits_alive(b, enemies, -1) == 0)
            bs05_state(b, BS03_DISCHARGE_END);
        break;
    }
    case BS03_DISCHARGE_END:
        if (b->state_t >= 0.5f && d->dark) {
            d->dark = 0;
            bs03_clear_bits(b, enemies);
        }
        if (b->state_t >= 0.5f + 1.37f) {
            d->next = BS03_MOVE_READY;
            bs05_state(b, BS03_STAY);
        }
        break;
    case BS03_DAMAGE:  /* Resorption: knocked away (750 up, 1000 back), then the next move */
        b->vz -= 1800.0f * dt;
        b->vy *= fmaxf(0.0f, 1.0f - 4.0f * dt);
        b->y = fmaxf(d->wall_l + 100.0f, fminf(d->wall_r - 100.0f, b->y + b->vy * dt));
        b->z = fmaxf(d->floor + 100.0f, fminf(d->ceil - 100.0f, b->z + b->vz * dt));
        if (b->state_t >= BS03_DAMAGE_TIME) {
            b->vy = b->vz = 0;
            /* StateResorption: the first absorb at 65% Health or less opens the barrier move. */
            if (*health <= BS03_ADVANCE && !d->barrier_done) d->barrier_done = d->goto_barrier = 1;
            if (d->goto_barrier || !d->moving) {
                if (d->goto_barrier) d->next = BS03_MOVE_READY;
                bs05_state(b, BS03_STAY);
            } else {
                d->start[0] = b->y;
                d->start[1] = b->z;
                bs05_state(b, BS03_RETURN);
            }
        }
        break;
    case BS03_RETURN: {
        const float t = fminf(1.0f, b->state_t / BS03_RETURN_TIME), eased = t * (2.0f - t);
        b->y = d->start[0] + (d->damaged[0] - d->start[0]) * eased;
        b->z = d->start[1] + (d->damaged[1] - d->start[1]) * eased;
        if (t >= 1.0f) bs03_resume_move(b);
        break;
    }
    case BS05_DYING:
        b->z = fmaxf(d->floor + BS03_HALF, b->z - 300.0f * dt);
        if (b->state_t >= BS05_DYING_TIME) bs05_state(b, BS05_DEAD);
        break;
    default: break;
    }
    bs03_update_bits(b, enemies, p, *health, dt);
    bs03_barrier_update(b, enemies, dt);
    bs03_thunder_update(b, p, dt);
    if (b->state == BS05_DEAD || b->state == BS05_DYING) {
        bs03_clear_bits(b, enemies);
        bs03_barrier_destroy(b, enemies, 0);
        memset(d->thunder_on, 0, sizeof(d->thunder_on));
    }
    float box[4], pb[4];
    bs03_box(b, box);
    player_box(p, pb);
    const int on_plane = fabsf(d->x) < BS03_RADIUS + 34.0f;
    const int vertical = pb[1] < box[3] && pb[3] > box[1];
    if (d->weak && on_plane && p->dead_time <= 0 && (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) &&
        pb[1] < box[3] + 200 && pb[3] > box[1] - 200 && pb[0] < box[2] + 200 && pb[2] > box[0] - 200) {
        *health = (int)fmaxf(0, *health - b->weaken);
        b->absorb_level = enemy_resorption_level(b->weak_t);
        b->absorb_pos[0] = b->plane_x;
        b->absorb_pos[1] = b->y;
        b->absorb_pos[2] = b->z;
        memcpy(b->xel_pos, b->absorb_pos, sizeof(b->xel_pos));
        b->xel_life = *health > 0 ? 3 : 0;
        b->xel_speed = 0;
        b->slow_delay = .01f;
        b->weaken = 0;
        d->weak = 0;
        d->extent_t = BS03_WEAKEN_EXTENT;
        d->sound_state |= BS03_SOUND_ABSORB;
        if (b->state != BS03_DAMAGE && b->state != BS03_RETURN) {
            d->moving = b->state == BS03_MOVE || b->state == BS03_TURN || b->state == BS03_SHOOT_HERALD ||
                        b->state == BS03_SHOOT;
            d->damaged[0] = b->y, d->damaged[1] = b->z;  /* DamagedLocation */
        }
        d->canceled |= d->creating == 1;
        d->creating = 0;
        d->canceled |= bs03_clear_following(b, enemies);
        if (b->state == BS03_CHARGE || b->state == BS03_DISCHARGE || b->state == BS03_DISCHARGE_END) {
            if (b->state == BS03_DISCHARGE) bs03_fine_play(b, 1);
            d->next = BS03_MOVE_READY;
            bs03_clear_bits(b, enemies);
        }
        d->dark = 0;
        if (*health > 0) {
            b->vy = (b->y >= p->y ? 1.0f : -1.0f) * 1000.0f;
            b->vz = 750.0f;
            bs05_state(b, BS03_DAMAGE);
        } else bs05_state(b, BS05_DYING);
        return 1;
    }
    if (!d->weak && d->extent_t <= 0.0f && b->state != BS05_DYING && b->state != BS05_DEAD && b->state != BS05_INTRO &&
        p->dead_time <= 0 && player_vulnerable(p) && on_plane && vertical && pb[0] < box[2] && pb[2] > box[0])
        player_hurt_combat(p, BS03_CONTACT_DAMAGE, b->y);
    /* The open barrier's MyHitAttack. */
    const float cz = b->z + BS03_BARRIER_Z;
    if (d->barrier == 3 && on_plane && p->dead_time <= 0 && player_vulnerable(p) &&
        pb[0] < b->y + BS03_BARRIER_RADIUS && pb[2] > b->y - BS03_BARRIER_RADIUS && pb[1] < cz + BS03_BARRIER_RADIUS &&
        pb[3] > cz - BS03_BARRIER_RADIUS)
        player_hurt_combat(p, BS03_BARRIER_DAMAGE, b->y);
    return 0;
}

/* MN9MapLightsOff_Last while it discharges: the room's light area goes out, and back on afterwards. */
static inline void bs03_lights(BossBs05 *b, MapLights *lights) {
    Bs03Data *d = &b->d3;
    if (d->dark == d->dark_applied) return;
    map_lights_force(lights, MAP_LIGHTS_AREA_LAST, !d->dark);
    d->dark_applied = d->dark;
}

static inline int bs03_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]) {
    if (b->state == BS05_IDLE) return 0;
    const Bs03Data *d = &b->d3;
    *time = b->state_t;
    *loop = 0;
    switch (b->state) {
    case BS05_INTRO:
        *clip = b->intro_t < 4.0f ? "Bs03_DemoStay" : "Bs03_Appearance2";
        *time = fmaxf(0.0f, b->intro_t - (b->intro_t < 4.0f ? 0.0f : 4.0f));
        *loop = b->intro_t < 4.0f;
        break;
    case BS03_MOVE:
    case BS03_MOVE_TARGET:
        if (d->creating) {
            *clip = d->create_t < BS03_BIT_HERALD ? "Bs03_BitHerald" : "Bs03_Bit";
            *time = d->create_t < BS03_BIT_HERALD ? d->create_t : d->create_t - BS03_BIT_HERALD;
        } else {
            const float vy = b->state == BS03_MOVE_TARGET ? d->target[0] - d->start[0]
                             : d->move_type == 2 ? d->dir[0] : (float)d->lr;
            *clip = vy * (float)b->facing >= 0.0f ? "Bs03_Move" : "Bs03_MoveBack";
            *loop = 1;
        }
        break;
    case BS03_TURN:
        *clip = b->state_t < 0.17f ? "Bs03_ReversionFirst" : "Bs03_ReversionSecond";
        *time = b->state_t < 0.17f ? b->state_t : b->state_t - 0.17f;
        break;
    case BS03_SHOOT_HERALD:
        *clip = b->state_t < 0.6f ? "Bs03_Stay" : "Bs03_BitAttackHerald";
        *time = b->state_t < 0.6f ? b->state_t : b->state_t - 0.6f;
        *loop = b->state_t < 0.6f;
        break;
    case BS03_SHOOT: *clip = "Bs03_BitAttackStart"; break;
    case BS03_CHARGE:
        *clip = b->state_t < 0.3f ? "Bs03_SuctionStart" : "Bs03_Suction";
        *time = b->state_t < 0.3f ? b->state_t : b->state_t - 0.3f;
        *loop = b->state_t >= 0.3f;
        break;
    case BS03_DISCHARGE:
        *clip = b->state_t < 0.15f ? "Bs03_DischargeHerald" : b->state_t < 0.22f ? "Bs03_DischargeStart"
                : b->state_t < 1.42f ? "Bs03_Discharge" : "Bs03_DischargeDownLoop";
        *time = b->state_t < 0.15f ? b->state_t : b->state_t < 0.22f ? b->state_t - 0.15f
                : b->state_t < 1.42f ? b->state_t - 0.22f : b->state_t - 1.42f;
        *loop = b->state_t >= 0.22f;
        break;
    case BS03_DISCHARGE_END:
        *clip = b->state_t < 0.5f ? "Bs03_DischargeDownLoop" : "Bs03_DischargeEnd";
        *time = b->state_t < 0.5f ? b->state_t : b->state_t - 0.5f;
        *loop = b->state_t < 0.5f;
        break;
    case BS03_DAMAGE:
        *clip = b->state_t < 0.4f ? "Bs03_DamageFront" : "Bs03_DamageFrontReturn";
        *time = b->state_t < 0.4f ? b->state_t : b->state_t - 0.4f;
        break;
    case BS05_DEAD:
        if (b->bat.end_scene && !b->ray_player) {
            if (b->state_t < 0.0f) {  /* NotifyStartFade_2 has not finished yet. */
                *clip = "Bs03_Stay";
                *time = 0.0f;
            } else if (b->state_t < BS03_DEFEAT_REPAIR_TIME) {
                /* BossSpecialResorption: DamageSeq 0 / DamageDir 1, held until BossCollapse. */
                *clip = "Bs03_DamageBack";
            } else if (b->state_t < BS03_DEFEAT_REPAIR_TIME + BS03_COLLAPSE_TIME) {
                *clip = "Bs03_CollapseStart";
                *time -= BS03_DEFEAT_REPAIR_TIME;
            } else {
                *clip = "Bs03_CollapseStay";
                *time -= BS03_DEFEAT_REPAIR_TIME + BS03_COLLAPSE_TIME;
                *loop = 1;
            }
            break;
        }
        /* Ray's kill room puts the boss in BossCollapse before returning. */
        *clip = "Bs03_CollapseStay";
        *loop = 1;
        break;
    case BS05_DYING: *clip = "Bs03_CollapseStart"; break;
    /* AnimActionState Barrier: BarrierSeq 0 MoveToCenter .. 5 End. */
    case BS03_BARRIER_READY: *clip = "Bs03_BarrierCenterMove"; *loop = 1; break;
    case BS03_BARRIER_HERALD: *clip = "Bs03_BarrierMoveHerald"; break;
    case BS03_BARRIER_MOVE: *clip = "Bs03_BarrierMove"; *loop = 1; break;
    case BS03_BARRIER_OPEN:
        *clip = b->state_t < 0.4f ? "Bs03_BarrierHerald" : b->state_t < 1.4f ? "Bs03_Barrier" : "Bs03_BarrierEnd";
        *time = b->state_t < 0.4f ? b->state_t : b->state_t < 1.4f ? b->state_t - 0.4f : b->state_t - 1.4f;
        break;
    default: *clip = "Bs03_Stay"; *loop = 1; break;
    }
    const int turned = b->state == BS03_BARRIER_MOVE || b->state == BS03_BARRIER_OPEN;
    const float yaw = turned ? d->yaw : b->facing > 0 ? 0.0f : 3.14159265f;
    const float c = cosf(yaw), s = sinf(yaw);
    const float transform[12] = {c, s, 0, -s, c, 0, 0, 0, 1, b->plane_x + d->x, b->y, b->z + BS03_MESH_Z};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

/* Bs03_BattleAnimTree's AnimNodeMirror (CurrentYawLR): the clips play mirrored while the boss faces left. */
static inline int bs03_mirrored(const BossBs05 *b) {
    if (b->state == BS05_IDLE) return 0;
    if (b->state == BS03_BARRIER_MOVE || b->state == BS03_BARRIER_OPEN) return cosf(b->d3.yaw) < 0;
    return b->facing < 0;
}

static inline void bs03_play(AudioMixer *mixer, const char *cue) {
    if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, cue), 1.0f);
}

static inline void bs03_store_sockets(BossBs05 *b, const Character *character, const float (*skin)[12],
                                     const float model[12]) {
    float fire[3];
    b->d3.fire_valid = character_socket(character, "Fire", skin, model, fire);
    if (b->d3.fire_valid) {
        b->d3.fire_offset[0] = fire[0] - model[9];
        b->d3.fire_offset[1] = fire[1] - model[10];
        b->d3.fire_offset[2] = fire[2] - b->z;
    }
}

static inline void bs03_effects(BossBs05 *b, EffectWorld *world, AudioMixer *mixer, Enemies *enemies,
                                const Player *p) {
    Bs03Data *d = &b->d3;
    if (b->effects_state != b->state) {
        if (mixer && (b->effects_state == BS03_DISCHARGE || b->effects_state == BS03_DISCHARGE_END) &&
            b->state != BS03_DISCHARGE_END) {
            const int cue = audio_find_cue(mixer->cue_bank, "bs03_discharge");
            if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        }
        if (b->state == BS03_CHARGE) {
            bs03_play(mixer, "bs03_charge");
            bs03_play(mixer, "bs03_voice_alert");
        } else if (b->state == BS03_DISCHARGE) {
            bs03_play(mixer, "bs03_discharge");
            bs03_play(mixer, "bs03_voice_discharge");
        } else if (b->state == BS03_SHOOT) bs03_play(mixer, "bs03_voice_shoot");
        else if (b->state == BS03_MOVE_TARGET) bs03_play(mixer, "bs03_center_move");
    }
    /* SeTurnLp from StateBarrierMoveHerald until StateBarrierMove ends; the barrier's SeBarrierLp while it is up. */
    const int turning = b->state == BS03_BARRIER_HERALD || b->state == BS03_BARRIER_MOVE;
    const int humming = d->barrier == 3;
    if (mixer && (turning != d->turn_loop || humming != d->barrier_loop)) {
        const char *const names[2] = {"bs03_turn", "bs03_barrier_loop"};
        const int want[2] = {turning, humming}, had[2] = {d->turn_loop, d->barrier_loop};
        for (int k = 0; k < 2; k++) {
            if (want[k] == had[k]) continue;
            const int cue = audio_find_cue(mixer->cue_bank, names[k]);
            if (cue < 0) continue;
            if (want[k]) audio_play_bank_cue(mixer, cue, 1.0f);
            else audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        }
    }
    d->turn_loop = turning;
    d->barrier_loop = humming;
    if (d->sound_state & BS03_SOUND_CREATE) bs03_play(mixer, "bs03_bit_set");
    if (d->sound_state & BS03_SOUND_OPEN) bs03_play(mixer, "bs03_bit_open");
    if (d->sound_state & BS03_SOUND_ERASE) bs03_play(mixer, "bs03_bit_erase");
    if (d->sound_state & BS03_SOUND_ABSORB) bs03_play(mixer, "bs03_voice_absorb");
    if (d->sound_state & BS03_SOUND_REFLECT) bs03_play(mixer, "bs03_barrier_hit");
    if (d->sound_state & BS03_SOUND_CENTER) bs03_play(mixer, "bs03_center_move");
    if (d->sound_state & BS03_SOUND_VOICE_BARRIER) bs03_play(mixer, "bs03_voice_barrier");
    if (d->sound_state & BS03_SOUND_VOICE_BREAK) bs03_play(mixer, "bs03_voice_break");
    d->sound_state = 0;
    const float center[3] = {b->plane_x + d->x, b->y, b->z};
    if (b->effects_state != b->state || (b->state != BS03_CHARGE && !bs03_beams(b))) {
        fx_kill(world, d->charge_fx2);
        d->charge_fx2 = -1;
    }
    if (b->state == BS03_CHARGE) {
        if (!fx_alive(world, d->charge_fx2))
            d->charge_fx2 = fx_spawn(world, effects_find(world->lib, "bs03_charging"), center);
        fx_move(world, d->charge_fx2, center);
    }
    float head[3];
    bs03_fire_position(b, head);
    if (b->state == BS05_INTRO && b->intro_t < 0.5f) {
        if (!fx_alive(world, d->intro_fx)) d->intro_fx = fx_spawn(world, effects_find(world->lib, "bs03_intro"), center);
        fx_move(world, d->intro_fx, center);
    } else {
        fx_kill(world, d->intro_fx);
        d->intro_fx = -1;
    }
    for (int i = 0; i < BS03_BITS; i++) {
        const int on = bs03_beams(b) && d->bit_state[i] != BS03_BIT_NONE && bs03_bit(b, enemies, i);
        if (!on) {
            fx_kill(world, d->beam_fx[i]);
            d->beam_fx[i] = -1;
            continue;
        }
        float end2[2];
        bs03_beam_end(b, enemies, p, i, end2);
        const float end[3] = {b->plane_x, end2[0], end2[1]};
        /* MN9Shell_Bs03SparkBeam.CalcDirection: Scaling3D.Z = distance / 800, pitch - 90 degrees. */
        if (!fx_alive(world, d->beam_fx[i]))
            d->beam_fx[i] = fx_spawn_projectile(world, effects_find(world->lib, "bs03_rays"), head);
        fx_move(world, d->beam_fx[i], head);
        fx_set_beam_z(world, d->beam_fx[i], head, end, 800.0f);
    }
    if (bs03_beams(b)) {
        if (!fx_alive(world, d->charge_fx2))
            d->charge_fx2 = fx_spawn_projectile(world, effects_find(world->lib, "bs03_rays_origin"), head);
        fx_move(world, d->charge_fx2, head);
    }
    /* BarrierParticles[CurrentShapeNo], turned with RotateAngleDegree (Roll); BreakParticle where it broke. */
    static const char *const shapes[4] = {"bs03_barrier_tri", "bs03_barrier_qua", "bs03_barrier_pen",
                                          "bs03_barrier_hex"};
    const float barrier[3] = {b->plane_x + d->x, b->y, b->z + BS03_BARRIER_Z};
    if (d->barrier != 3 || d->barrier_fx_shape != d->shape) {
        fx_kill(world, d->barrier_fx);
        d->barrier_fx = -1;
    }
    if (d->barrier == 3 && d->shape >= 0 && d->shape < 4) {
        if (!fx_alive(world, d->barrier_fx)) {
            d->barrier_fx = fx_spawn(world, effects_find(world->lib, shapes[d->shape]), barrier);
            d->barrier_fx_shape = d->shape;
        }
        fx_move(world, d->barrier_fx, barrier);
        fx_set_roll(world, d->barrier_fx, d->barrier_rot * 0.017453293f);
    }
    if (d->barrier_break) {
        const float at[3] = {b->plane_x + d->barrier_from[0], d->barrier_from[1], d->barrier_from[2]};
        fx_spawn(world, effects_find(world->lib, "bs03_barrier_break"), at);
        d->barrier_break = 0;
    }
    for (int k = 0; k < d->break_count; k++) {
        const float at[3] = {b->plane_x + d->breaks[k][0], d->breaks[k][1], d->breaks[k][2]};
        fx_spawn_impact(world, effects_find(world->lib, "bs03_bit_break"), at);
    }
    d->break_count = 0;
    /* ProjFlightTemplate bs03_ElectricRipple on every thunderball, scaled with it. */
    for (int i = 0; i < BS03_THUNDER_MAX; i++) {
        if (!d->thunder_on[i]) {
            fx_kill(world, d->thunder_fx[i]);
            d->thunder_fx[i] = -1;
            continue;
        }
        const float at[3] = {b->plane_x, d->thunder[i][0], d->thunder[i][1]};
        if (!fx_alive(world, d->thunder_fx[i]))
            d->thunder_fx[i] = fx_spawn_projectile(world, effects_find(world->lib, "bs03_thunder"), at);
        fx_move(world, d->thunder_fx[i], at);
        fx_set_scale(world, d->thunder_fx[i], d->thunder_scale[i]);
    }
    /* bs05_effects places its weak / absorb effects 120 above the feet: Dynatron's origin is its centre. */
    const float z = b->z;
    b->z -= 120.0f;
    bs05_effects(b, world, mixer);
    b->z = z;
    b->effects_state = b->state;
}

#endif
