/* The Mine stage's own enemies (Seismic), after MN9Zk19Pawn / MN9Zk20Pawn / MN9Zk21Pawn at the Normal difficulty.
   Included by enemy.c after enemy_ray.h (uses its static helpers and ray_rand).
   - Zk19 drills up (SetType StartUp) or down (StartDown) a shaft (RangeType AutoRange: traced from the rock): fast
     in the open (Move), slowly through the rock (DigOver / DigUnder), resting StayWaitTime at both ends. Its two
     MN9Shell_Zk19Barrier on Shield_U / Shield_D block shots and hurt Beck; a hit drops them for ReCollisionTime.
   - Zk20 lobs bursts of MaxBullets MN9Shell_Zk20Stone at Beck while he is in its SearchBox, reloading in between;
     the FreeTurn ones turn round when he gets behind them.
   - Zk21 jumps out of a broken MN9Zk21Rock (src/crate.c kinds 5..7), hops by its jump table and blows itself up
     once its BombTime runs out. */

#define ZK19_BURY 85.0f             /* DefaultBuryRange */
#define ZK19_BLOCK 96.0f            /* CheckBlock: BodyHeight 80 * 1.2 */
#define ZK19_STAY 1.0f              /* StayWaitTime[0] */
#define ZK19_SEARCH_Y 1500.0f       /* SearchBox (128, 1500, 1400) half extents */
#define ZK19_SEARCH_Z 1400.0f
#define ZK19_SPEED 600.0f           /* MoveSpeedMax[0]; SlowSpeedRate 0.5 once weakened */
#define ZK19_ACCEL 6000.0f          /* MoveAccele[0] */
#define ZK19_DIG_SPEED 120.0f       /* DigMoveSpeedMax[0] */
#define ZK19_BARRIER_RADIUS 30.0f   /* MN9Shell_Zk19Barrier cylinder 30 x 18 */
#define ZK19_BARRIER_HALF 18.0f
#define ZK19_BARRIER_OFF 0.5f       /* ReCollisionTime */
#define ZK19_BARRIER_DAMAGE 2       /* the barrier's MyHitAttack.Damage */
#define ZK20_SEARCH_Y 1100.0f       /* SearchBox (128, 1100, 350); doubled for IsPlayerBack in Stay */
#define ZK20_SEARCH_Z 350.0f
#define ZK20_BULLETS 3              /* MaxBullets[0] */
#define ZK20_BETWEEN 0.08f          /* TimeBetweenBullets[0] */
#define ZK20_RELOAD 1.0f            /* TimeForReload[0] */
#define ZK20_SPAWN 1.0f             /* BulletSpawnTimer[0] (weakened 1.5, frozen 2) */
#define ZK20_SPEED_RATE 1.4f        /* ShootSpeedRate: speed from Beck's distance */
#define ZK20_SPEED_MIN 550.0f
#define ZK20_SPEED_MAX 1188.0f
#define ZK20_GRAVITY 900.0f         /* MN9Shell_Zk20Stone CustomGravityScaling 0.5 of the world's 1800 */
#define ZK20_STONE_RADIUS 32.0f
#define ZK20_STONE_DAMAGE 2
#define ZK21_BOMB_TIME 5.0f         /* BombTime[0] (at least BombTimeMin 2.1) */
#define ZK21_WEAK_BOMB_TIME 15.0f   /* StateWeaken: BombTimeWeaken */
#define ZK21_OMEN_TIME 2.0f         /* OmenTime: the omen starts this long before the blast */
#define ZK21_ENTRANCE_VZ 1000.0f    /* EntranceJumpSpeedZ */
#define ZK21_ENTRANCE_VY 60.0f      /* EntranceMoveSpeed */
#define ZK21_BLAST_DELAY 0.1f       /* StartBomb: Sleep before HurtRadius */
#define ZK21_BLAST_TIME 0.45f       /* BombDamageTime */
#define ZK21_BLAST_RADIUS 300.0f    /* BombDamageRadius */
#define ZK21_BLAST_DAMAGE 2         /* BombDamage */

/* ---- Zk19 ---- */

static int zk19_down(const Enemy *e) { return e->variant & 1; }
static float zk19_top(const Enemy *e) { return zk19_down(e) ? e->base_z : e->base_z + e->area[2]; }
static float zk19_bottom(const Enemy *e) { return zk19_down(e) ? e->base_z - e->area[2] : e->base_z; }

/* InitRange (AutoRange): from its Location pushed BuryRange * 2 into the shaft, traces up to the rock above (DigLocation
   [0]) and down to the rock below ([1]); it may travel their distance plus BuryRange * 2 from BaseLocation. */
static void zk19_settle(Enemy *e, const Level *lv, const CollisionGrid *g) {
    const float start = e->spawn_z + (zk19_down(e) ? -2.0f : 2.0f) * ZK19_BURY;
    const float ceiling = collide_up(g, lv, e->spawn_y, start, start + 4000.0f);
    const float floor = collide_down(g, lv, e->spawn_y, start, start - 4000.0f);
    e->area[0] = COLLIDE_HIT_CEILING(ceiling) ? ceiling : start + 1000.0f;
    e->area[1] = COLLIDE_HIT_GROUND(floor) ? floor : start - 1000.0f;
    e->area[2] = e->param[0] > 0.0f ? e->param[0] : e->area[0] - e->area[1] + 2.0f * ZK19_BURY;
    e->base_y = e->spawn_y;
    e->base_z = e->spawn_z;
    e->settled = 1;
}

/* CheckBlock: the body's top or bottom is in the rock past either DigLocation. */
static int zk19_blocked(const Enemy *e) { return e->z + ZK19_BLOCK > e->area[0] || e->z - ZK19_BLOCK < e->area[1]; }

/* UpdateMove: past the end of its range in the way it moves, it stops there. */
static int zk19_at_end(Enemy *e) {
    if (e->angle > 0 && e->z > zk19_top(e)) e->z = zk19_top(e);
    else if (e->angle < 0 && e->z < zk19_bottom(e)) e->z = zk19_bottom(e);
    else return 0;
    e->vz = 0.0f;
    return 1;
}

static void zk19_goto(Enemies *s, Enemy *e, int state) {
    const int up = e->angle > 0;
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE:
        e->vz = e->speed_max = 0.0f;
        e->wait = ZK19_STAY;
        set_anim(s, e, EA_STAY);
        break;
    case EST_MOVE_START:  /* MoveStartOver / MoveStartUnder */
        restart_anim(s, e, up ? EA_MOVE_START : EA_BACK_START);
        break;
    case EST_MOVE:
        e->speed_max = ZK19_SPEED * (e->weak ? 0.5f : 1.0f);
        e->mount_under = 0;
        e->wait = ray_rand(s) * 0.05f;
        break;
    case EST_MOVE_STOP:
        e->vz = e->speed_max = 0.0f;
        restart_anim(s, e, up ? EA_BACK_STOP : EA_BRAKE);
        break;
    case EST_HERALD:  /* DigOverHerald / DigUnderHerald: SetDigEffect, the dig loop starts */
        e->speed_max = ZK19_DIG_SPEED;
        e->mount_under = 1;
        e->wait = ray_rand(s) * 0.01f;
        add_event(s, EEV_ZK19_DIG, (int)(e - s->e), -1, e->y, up ? e->area[0] : e->area[1]);
        break;
    case EST_WILD:  /* DigOver / DigUnder */
        e->speed_max = ZK19_DIG_SPEED;
        e->mount_under = 1;
        set_anim(s, e, up ? EA_WILD : EA_ATTACK);
        break;
    case EST_DAMAGE:
        e->vz = e->speed_max = 0.0f;
        restart_anim(s, e, EA_DAMAGE);
        break;
    }
}

/* MN9Zk19Pawn.TakeDamage: the barriers lose their collision for a while; StateDamage, then back where it was. */
static void zk19_damage(Enemies *s, Enemy *e) {
    e->cooldown = ZK19_BARRIER_OFF;
    if (enemy_weakened(e) || e->state == EST_DAMAGE) return;
    e->resume = e->state;
    zk19_goto(s, e, EST_DAMAGE);
}

static int zk19_barriers_up(const Enemy *e) {
    return e->type == ENEMY_ZK19 && e->alive && e->barrier && e->cooldown <= 0.0f && !enemy_weakened(e);
}

static void zk19_barrier_box(const Enemy *e, int lower, float out[4]) {
    const float *at = lower ? e->laser_to : e->laser_from;
    out[0] = at[1] - ZK19_BARRIER_RADIUS;
    out[1] = at[2] - ZK19_BARRIER_HALF;
    out[2] = at[1] + ZK19_BARRIER_RADIUS;
    out[3] = at[2] + ZK19_BARRIER_HALF;
}

static void update_zk19(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) {
        zk19_settle(e, lv, g);
        e->angle = zk19_down(e) ? -1.0f : 1.0f;
        e->mount_under = 1;
    }
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    if (e->state == EST_MOVE || e->state == EST_HERALD || e->state == EST_WILD) {
        /* PHYS_Flying: Acceleration along MoveDirection, the speed capped at the current SetMoveSpeed. */
        e->vz = approach(e->vz, e->speed_max * e->angle, ZK19_ACCEL * dt);
        e->z += e->vz * dt;
    }
    switch (e->state) {
    case EST_IDLE:
        if (!e->barrier) {
            /* Stay until SearchMultiPlayerBox finds Beck: active from then on. */
            if (p->dead_time <= 0.0f && fabsf(p->y - e->y) <= ZK19_SEARCH_Y &&
                fabsf(player_center_z(p) - e->z) <= ZK19_SEARCH_Z) {
                e->barrier = 1;
                zk19_goto(s, e, EST_MOVE_START);
            }
        } else if ((e->wait -= dt) <= 0.0f)
            zk19_goto(s, e, e->mount_under ? EST_WILD : EST_MOVE_START);
        break;
    case EST_MOVE_START:
        if (anim_done(s, e)) zk19_goto(s, e, EST_MOVE);
        break;
    case EST_MOVE:
        if (e->wait > 0.0f && (e->wait -= dt) <= 0.0f) set_anim(s, e, EA_MOVE);
        if (zk19_at_end(e)) zk19_goto(s, e, EST_MOVE_STOP);
        else if (zk19_blocked(e)) zk19_goto(s, e, EST_HERALD);
        break;
    case EST_MOVE_STOP:
        if (anim_done(s, e)) {
            e->angle = -e->angle;
            zk19_goto(s, e, EST_IDLE);
        }
        break;
    case EST_HERALD:
        if (zk19_at_end(e)) {
            e->angle = -e->angle;
            zk19_goto(s, e, EST_IDLE);
        } else if (e->phase == 0 && (e->wait -= dt) <= 0.0f) {
            e->phase = 1;
            restart_anim(s, e, e->angle > 0 ? EA_HERALD : EA_OMEN);
        } else if (e->phase == 1 && anim_done(s, e))
            zk19_goto(s, e, EST_WILD);
        break;
    case EST_WILD:
        if (zk19_at_end(e)) {
            e->angle = -e->angle;
            zk19_goto(s, e, EST_IDLE);
        } else if (!zk19_blocked(e)) {
            /* Out of the rock: the ground-out sound, then Move again. */
            add_event(s, EEV_ZK19_OUT, (int)(e - s->e), -1, e->y, e->angle > 0 ? e->area[1] : e->area[0]);
            zk19_goto(s, e, EST_MOVE);
        }
        break;
    case EST_DAMAGE:
        if (anim_done(s, e)) zk19_goto(s, e, e->resume);
        break;
    case EST_WEAK:
        e->vz = 0.0f;
        set_anim(s, e, EA_WEAK);
        break;
    }
    /* The barriers ride on Shield_U / Shield_D. */
    if (!enemy_socket(s, e, "Shield_U", e->laser_from)) {
        e->laser_from[1] = e->y;
        e->laser_from[2] = e->z + 98.0f;
    }
    if (!enemy_socket(s, e, "Shield_D", e->laser_to)) {
        e->laser_to[1] = e->y;
        e->laser_to[2] = e->z - 98.0f;
    }
}

/* ---- Zk20 ---- */

static int zk20_turn_type(const Enemy *e) { return e->variant & 3; }  /* CanTurnType: FreeTurn, Left, Right */

static int zk20_in_box(const Enemy *e, const Player *p, float scale) {
    return p->dead_time <= 0.0f && fabsf(p->y - e->y) <= ZK20_SEARCH_Y * scale &&
           fabsf(player_center_z(p) - e->z) <= ZK20_SEARCH_Z * scale;
}

/* CheckTurn: a FreeTurn one with Beck behind it (in the doubled box) turns round. */
static int zk20_check_turn(const Enemy *e, const Player *p) {
    return zk20_turn_type(e) == 0 && zk20_in_box(e, p, 2.0f) && (p->y - e->y) * (float)e->facing < 0.0f;
}

static void zk20_goto(Enemies *s, Enemy *e, int state) {
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        break;
    case EST_GENERATE:  /* reload pose, BulletCount 0, BulletSpawnTimer */
        e->shots = 0;
        e->wait = ZK20_SPAWN * (e->freeze > 0.0f ? 2.0f : e->weak ? 1.5f : 1.0f);
        set_anim(s, e, EA_RETURN);
        break;
    case EST_OMEN:  /* AttackSign */
        e->check_turn = 1;
        break;
    case EST_ATTACK:
        e->wait = 0.05f;
        restart_anim(s, e, EA_ATTACK);
        break;
    case EST_TURN:
        e->check_turn = 0;
        restart_anim(s, e, EA_TURN);
        break;
    }
}

/* ShootBullet: a stone from 'Fire'; the first of a burst sets the speed from Beck's distance (none if he is behind). */
static void zk20_shoot(Enemies *s, Enemy *e, const Player *p) {
    float at[3];
    if (!enemy_socket(s, e, "Fire", at)) {
        at[1] = e->y + 40.0f * (float)e->facing;
        at[2] = e->z + 150.0f;
    }
    if (++e->shots == 1) {
        const float distance = p->y - at[1];
        e->move_speed = distance * (float)e->facing < 0.0f ? 0.0f :
                        fminf(ZK20_SPEED_MAX, fmaxf(ZK20_SPEED_MIN, fabsf(distance) * ZK20_SPEED_RATE));
    }
    const float v = e->move_speed * 0.70710678f;
    add_event(s, EEV_ZK20_SHOT, (int)(e - s->e), -1, at[1], at[2]);
    const int b = fire_vec(s, e, at[1], at[2], v * (float)e->facing, v, 6.0f, 0.0f, 0.0f);
    if (b < 0) return;
    s->bullets[b].gravity = ZK20_GRAVITY;
    s->bullets[b].radius = ZK20_STONE_RADIUS;
    s->bullets[b].damage = ZK20_STONE_DAMAGE;
    s->bullets[b].fx_kind = BULLET_FX_ZK20;
}

static void update_zk20(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) {
        /* AdjustSet: down onto the floor; SetDirectionPlayer for the FreeTurn ones. */
        const float h = INFO[ENEMY_ZK20].half_height;
        const float floor = floor_under(e, lv, g, e->spawn_z + 128.0f, e->spawn_z - 384.0f);
        if (COLLIDE_HIT_GROUND(floor)) e->z = floor + h;
        if (zk20_turn_type(e) == 0) e->facing = p->y >= e->y ? 1 : -1;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->base_z = e->z;
        e->settled = 1;
        zk20_goto(s, e, EST_IDLE);
    }
    e->z = e->base_z;
    e->vy = e->vz = 0.0f;
    switch (e->state) {
    case EST_IDLE:
        if (zk20_check_turn(e, p)) {
            e->resume = EST_IDLE;
            zk20_goto(s, e, EST_TURN);
        } else if (zk20_in_box(e, p, 1.0f))
            zk20_goto(s, e, EST_GENERATE);
        break;
    case EST_GENERATE:
        if (!zk20_in_box(e, p, 1.0f)) zk20_goto(s, e, EST_IDLE);
        else if (e->check_turn && zk20_check_turn(e, p)) {
            e->resume = EST_GENERATE;
            zk20_goto(s, e, EST_TURN);
        } else if ((e->wait -= dt) <= 0.0f)
            zk20_goto(s, e, EST_OMEN);
        break;
    case EST_OMEN:
        if (e->phase == 0) {
            if (zk20_check_turn(e, p)) {
                e->resume = EST_GENERATE;
                zk20_goto(s, e, EST_TURN);
            } else if (e->shots + 1 > ZK20_BULLETS) {
                /* the burst is spent: reload for TimeForReload, then Generate again */
                e->phase = 2;
                e->wait = ZK20_RELOAD;
                set_anim(s, e, EA_RETURN);
            } else {
                e->phase = 1;
                add_event(s, EEV_ZK20_HERALD, (int)(e - s->e), -1, e->y, e->z);
                restart_anim(s, e, EA_OMEN);
            }
        } else if (e->phase == 1) {
            if (anim_done(s, e)) zk20_goto(s, e, EST_ATTACK);
        } else if ((e->wait -= dt) <= 0.0f)
            zk20_goto(s, e, EST_GENERATE);
        break;
    case EST_ATTACK:
        if ((e->wait -= dt) > 0.0f) break;
        if (e->phase == 0) {
            zk20_shoot(s, e, p);
            e->phase = 1;
            e->wait = ZK20_BETWEEN;
        } else
            zk20_goto(s, e, EST_OMEN);
        break;
    case EST_TURN:
        if (e->phase == 0 && anim_done(s, e)) {
            e->facing = -e->facing;
            e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
            e->phase = 1;
            restart_anim(s, e, EA_TURN_REV);
        } else if (e->phase == 1 && anim_done(s, e))
            zk20_goto(s, e, e->resume);
        break;
    case EST_WEAK:
        if (e->anim != EA_WEAK_START && e->anim != EA_WEAK) restart_anim(s, e, EA_WEAK_START);
        else if (e->anim == EA_WEAK_START && anim_done(s, e)) set_anim(s, e, EA_WEAK);
        break;
    }
}

/* ---- Zk21 ---- */

/* JumpTable: 12 entries walked in turn from a random one. JumpHeight High 1700 / Middle 1200 / Low 800, JumpWidth
   Long 300 / Middle 200 / Short 100; Pattern 1 mirrors the facings. */
static int zk21_height(int n) { return n == 1 || n == 5 || n == 8 ? 0 : n == 4 || n == 10 ? 2 : 1; }
static int zk21_width(int n) { return n == 5 || n == 8 ? 0 : n == 2 || n == 4 || n == 6 || n == 10 ? 2 : 1; }
static int zk21_right(int n, int pattern) {
    const int a = n == 0 || n == 2 || n == 5 || n == 7 || n == 9 || n == 10;
    return pattern ? !a : a;
}

static void zk21_init(Enemies *s, Enemy *e) {
    e->shots = (int)(ray_rand(s) * 12.0f) % 12;  /* CurrentJumpTableNo */
    e->armor = ray_rand(s) < 0.5f ? 0 : 1;       /* JumpPattern */
    e->charge = ZK21_BOMB_TIME;
    e->attack_ready = 0;
    e->state = EST_APPEAR_UP;  /* StateEntranceJumpUp */
    e->vz = ZK21_ENTRANCE_VZ;
    e->vy = ZK21_ENTRANCE_VY * (float)e->facing;
    e->grounded = 0;
    e->phase = 0;
}

/* JumpSetting -> StateJumpUp with the next table entry. */
static void zk21_jump(Enemies *s, Enemy *e) {
    const int n = e->shots;
    static const float VZ[3] = {1700.0f, 1200.0f, 800.0f}, VY[3] = {300.0f, 200.0f, 100.0f};
    const float rate = e->freeze > 0.0f ? 0.5f : 1.0f;
    e->shots = (n + 1) % 12;
    e->facing = zk21_right(n, e->armor) ? 1 : -1;
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    e->head = zk21_height(n);
    e->vz = VZ[e->head] * rate;
    e->vy = VY[zk21_width(n)] * rate * (float)e->facing;
    e->grounded = 0;
    set_state(e, EST_WILD);
    restart_anim(s, e, e->head == 2 ? EA_MOVE : EA_WILD);
    add_event(s, EEV_ZK21_JUMP, (int)(e - s->e), -1, e->y, e->z);
}

static void zk21_bomb(Enemies *s, Enemy *e) {
    set_state(e, EST_ATTACK);
    e->phase = 0;
    e->vy = e->vz = 0.0f;
    restart_anim(s, e, enemy_weakened(e) ? EA_OMEN : EA_ATTACK);
}

static void update_zk21(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    (void)p;
    const int i = (int)(e - s->e);
    if (e->state != EST_ATTACK) {
        e->charge -= dt;
        if (!e->attack_ready && e->charge <= ZK21_OMEN_TIME) {
            e->attack_ready = 1;
            add_event(s, EEV_ZK21_OMEN, i, -1, e->y, e->z);
        }
    }
    const int bomb = e->charge <= 0.0f;
    switch (e->state) {
    case EST_APPEAR_UP:  /* EntranceJumpUp, then Top / Down, EntranceLanding */
    case EST_WILD:       /* JumpUp, then Top / Down, Landing */
    case EST_FALL: {
        const int entrance = e->state == EST_APPEAR_UP, low = !entrance && e->head == 2;
        if (!entrance && bomb) {
            zk21_bomb(s, e);
            break;
        }
        walker_physics(e, lv, g, dt);
        if (e->phase == 0 && e->vz < 1.0f) {
            e->phase = 1;
            restart_anim(s, e, entrance ? EA_DROP_OMEN : low ? EA_TURN : EA_HERALD);
        } else if (e->phase == 1 && anim_done(s, e)) {
            e->phase = 2;
            restart_anim(s, e, entrance ? EA_DROP : low ? EA_TURN_REV : EA_FALL);
        }
        if (e->grounded && e->vz <= 0.0f && e->phase > 0) {
            e->vy = 0.0f;
            e->phase = 0;
            set_state(e, EST_BRAKE);
            e->resume = entrance;
            restart_anim(s, e, entrance ? EA_LAND : low ? EA_RETURN : EA_BACK_STOP);
        }
        break;
    }
    case EST_BRAKE:
        walker_physics(e, lv, g, dt);
        if (!anim_done(s, e)) break;
        if (e->weak && !e->resume) {
            /* StateWeaken: Destabilizing, the bomb timer starts over at BombTimeWeaken */
            set_state(e, EST_WEAK);
            e->charge = ZK21_WEAK_BOMB_TIME;
            e->attack_ready = 0;
            restart_anim(s, e, EA_WEAK_START);
        } else
            zk21_jump(s, e);
        break;
    case EST_WEAK:
        walker_physics(e, lv, g, dt);
        e->vy = 0.0f;
        if (bomb) zk21_bomb(s, e);
        else if (e->anim == EA_WEAK_START && anim_done(s, e)) set_anim(s, e, EA_WEAK);
        break;
    case EST_ATTACK:
        /* StateBomb: still, no collision; the expansion, then StartBomb: blast, HurtRadius for BombDamageTime. */
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            e->wait = ZK21_BLAST_DELAY;
            add_event(s, EEV_ZK21_BOMB, i, -1, e->y, e->z);
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            e->phase = 2;
            e->wait = ZK21_BLAST_TIME;
        } else if (e->phase == 2 && (e->wait -= dt) <= 0.0f)
            e->alive = e->active = 0;
        break;
    }
}

/* MN9Zk21Pawn.StartBomb HurtRadius while the blast lasts. */
static int zk21_blasting(const Enemy *e) { return e->type == ENEMY_ZK21 && e->state == EST_ATTACK && e->phase == 2; }

/* MN9Zk21Rock.CreateEnemy: MaxEnemy Zk21 around the rock's centre, each facing away from it. */
void enemies_zk21_rock(Enemies *s, float y, float z, int count, const Player *p) {
    static const float OFFSETS[3][3][2] = {
        {{0, 0}}, {{-60, -40}, {60, 40}}, {{-80, 80}, {0, -70}, {80, 60}}};
    if (count < 1) return;
    if (count > 3) count = 3;
    for (int k = 0; k < count; k++) {
        const float sy = y + OFFSETS[count - 1][k][0], sz = z + OFFSETS[count - 1][k][1];
        const int i = enemies_spawn_plain(s, ENEMY_ZK21, sy, sz, sy > y ? 1 : -1, p);
        if (i < 0) continue;
        Enemy *e = &s->e[i];
        zk21_init(s, e);
        restart_anim(s, e, EA_MOVE_START);
        e->from = e->to;
    }
}
