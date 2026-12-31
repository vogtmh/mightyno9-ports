/* The Colosseum's own pawns. Included by enemy.c after enemy_prison.h.
   - Gm46 virus cluster (MN9Gm46Pawn): it stands in for a block of the stage. Its touch hurts (bCollisionDamage);
     shots wear it down and at DisableCollisionDamageHealth it turns into a harmless block Beck can stand on
     (ChangeBlockMesh), which breaks at 0 (PlayDying). Broken, it waits in StateIdling and comes back whole
     (StartRecovery) once Beck is farther than AllowRespawnDistance. Its block mesh and collision are a level mover
     (src/colosseum.h hides it while the cluster shows and removes it while broken); states: EST_GENERATE broken /
     waiting, EST_IDLE the cluster (EST_DAMAGE its Gm46_Hit), EST_BACK the block. */

#define GM46_BLOCK_HEALTH 32      /* DisableCollisionDamageHealth */
#define GM46_RESPAWN_DISTANCE 600.0f  /* AllowRespawnDistance */

static void gm46_damage(Enemies *s, Enemy *e, int damage) {
    if (e->state == EST_GENERATE) return;
    e->health -= damage;
    e->flash = HIT_FLASH;
    add_event(s, EEV_HIT, (int)(e - s->e), -1, e->y, e->z);
    if (e->health <= 0) {  /* PlayDying: Gm46_Break, hidden, no collision, StateIdling */
        set_state(e, EST_GENERATE);
        add_event(s, EEV_GM46_BREAK, (int)(e - s->e), -1, e->y, e->z);
    } else if (e->state != EST_BACK && e->health <= GM46_BLOCK_HEALTH) {
        set_state(e, EST_BACK);
        add_event(s, EEV_GM46_BLOCK, (int)(e - s->e), -1, e->y, e->z);
    } else if (e->state != EST_BACK) {
        set_state(e, EST_DAMAGE);
        restart_anim(s, e, EA_DAMAGE);
    }
}

static void update_gm46(Enemies *s, Enemy *e, const Player *p, float dt) {
    (void)dt;
    switch (e->state) {
    case EST_GENERATE: {  /* StateIdling: StartRecovery once Beck is away */
        const float dy = p->y - e->y, dz = player_center_z(p) - e->z;
        if (dy * dy + dz * dz > GM46_RESPAWN_DISTANCE * GM46_RESPAWN_DISTANCE) {
            e->health = INFO[ENEMY_GM46].health;
            set_state(e, EST_IDLE);
            set_anim(s, e, EA_STAY);
            add_event(s, EEV_GM46_REVIVE, (int)(e - s->e), -1, e->y, e->z);
        }
        break;
    }
    case EST_DAMAGE:
        if (anim_done(s, e)) {
            set_state(e, EST_IDLE);
            set_anim(s, e, EA_STAY);
        }
        break;
    default:
        break;
    }
}

/* Its touch hurts only as the cluster. */
static int gm46_harmless(const Enemy *e) {
    return e->type == ENEMY_GM46 && e->state != EST_IDLE && e->state != EST_DAMAGE;
}

/* ---- Zk40 virus (MN9Zk40Pawn, sizes S / M / L as three types) ----
   The eight types (EZk40MoveType HeightEight_* / WidthEight_*) wake at once and trace a figure eight around their
   BaseLocation (EightMove: Sin((MoveTime + Eight_FirstPos) * frequency) * size * Eight_Scale); the Homing type
   waits until Beck is within VSize(SearchBox) for StayTimeMax, then steps towards him every HomingChecktime and
   stops (StateStay) when it touches him; farther than GoHomeDistance from home it gives up and floats away
   (StateGoHome). A hit of 5 or more (not weakened) breaks off one MN9Shell_Zk40Piece per ShellPawnDamage of the
   damage still needed to weaken it (CreateShell, StateAttack: the Damage clip): each flies off away from the shot
   in a SetShellRandPattern direction for ShootiongTime, stops for ShootWaitTime, then accelerates at Beck
   (StateHoming). States: EST_IDLE Stay, EST_HERALD Wake, EST_MOVE, EST_TURN, EST_DAMAGE Attack, EST_RETURN GoHome. */

#define ZK40_SEARCH 1114.45f      /* VSize(SearchBox (128, 960, 550)) */
#define ZK40_STAY_TIME 1.0f       /* StayTimeMax */
#define ZK40_WAKE_TIME 1.0f       /* WakeWaitTime[0] */
#define ZK40_SPEED 1.0f           /* MoveSpeedRate[0]: PostBeginPlay replaces the archetypes' MoveSpeed_Def */
#define ZK40_HOMING_STEP 360.0f   /* HomingMove: MoveSpeed_Now * 6 every tick (60 a second) */
#define ZK40_HOMING_CHECK 0.3f    /* HomingChecktime */
#define ZK40_GO_HOME 4000.0f      /* GoHomeDistance */
#define ZK40_GONE_TIME 3.0f       /* port: StateGoHome floats up for good; removed once well off screen */
#define ZK40_TURN_MARGIN 100.0f   /* TurnMergin */
#define ZK40_BASE_MARGIN 300.0f   /* IsNeedTurn_Eight: the height eights keep facing within 300 of home */
#define ZK40_SPLIT_DAMAGE 5       /* TakeDamage: Damage >= 5 */
#define ZK40_PIECE_DAMAGE 8       /* ShellPawnDamage */
#define ZK40_PIECE_SPEED 1000.0f  /* MN9Shell_Zk40Piece Speed / MaxSpeed */
#define ZK40_SHOOT_TIME 0.23f     /* ShootiongTime */
#define ZK40_WAIT_TIME 1.2f       /* ShootWaitTime[0] */
#define ZK40_PIECE_ACCEL 4000.0f  /* StateHoming: AccelRate limit */
#define ZK40_PIECE_LIFE 5.0f      /* LifeSpan */
#define ZK40_PIECE_HURT 2         /* Damage */
#define ZK40_PIECE_RADIUS 20.0f

static int zk40_homing(const Enemy *e) { return (e->variant & 7) == 4; }
/* The level for CreateShell's traces (damage_enemy has none): set by enemies_update. */
static const Level *zk40_level;
static const CollisionGrid *zk40_grid;

/* SetTypeAssort + EightMove. */
static void zk40_eight(Enemy *e) {
    static const float first[4] = {1.57f, 4.71f, 0.785f, 2.355f};
    static const float width_f[4] = {2.0f, 2.0f, 1.0f, 1.0f}, height_f[4] = {1.0f, 1.0f, 2.0f, 2.0f};
    const int k = e->variant & 3;
    const float t = e->angle + first[k], scale = e->param[0] > 0.0f ? e->param[0] : 200.0f;
    e->y = e->base_y + sinf(t * width_f[k]) * (float)((e->variant >> 3) & 7) * scale;
    e->z = e->base_z + sinf(t * height_f[k]) * (float)((e->variant >> 6) & 7) * scale;
}

static void zk40_goto(Enemies *s, Enemy *e, int state) {
    set_state(e, state);
    switch (state) {
    case EST_IDLE:
        e->wait = 0.0f;
        set_anim(s, e, EA_STAY);
        break;
    case EST_HERALD:
        e->wait = ZK40_WAKE_TIME;
        restart_anim(s, e, zk40_homing(e) ? EA_MOVE_START : EA_HERALD);
        break;
    case EST_MOVE:
        set_anim(s, e, zk40_homing(e) ? EA_BACK : EA_MOVE);
        break;
    case EST_TURN:
        restart_anim(s, e, EA_TURN);
        break;
    case EST_DAMAGE:
        restart_anim(s, e, EA_DAMAGE);
        break;
    case EST_RETURN:
        e->wait = 0.0f;
        e->angle = 0.0f;
        set_anim(s, e, EA_STAY);
        break;
    default:
        break;
    }
}

/* IsNeedTurn_Eight / IsNeedTurn_Homing: the signed (by side) distances to Beck from it and from its home. */
static int zk40_need_turn(const Enemy *e, const Player *p) {
    const float f = (float)e->facing, pz = player_center_z(p);
    const float dy = p->y - e->y, dz = pz - e->z, by = p->y - e->base_y, bz = pz - e->base_z;
    const float direction = copysignf(sqrtf(dy * dy + dz * dz), dy);
    const float base = copysignf(sqrtf(by * by + bz * bz), by);
    if (fabsf(direction) < ZK40_TURN_MARGIN) return 0;
    if (!zk40_homing(e)) {
        if ((e->variant & 7) < 2) {
            if (fabsf(base) < ZK40_BASE_MARGIN) return 0;
        } else if (f * base > 0.0f) {
            return 0;
        }
    }
    return f * direction < 0.0f;
}

/* MoveLocation. */
static void zk40_move(Enemies *s, Enemy *e, const Player *p, float dt) {
    if (!zk40_homing(e)) {
        zk40_eight(e);
        e->angle += dt * ZK40_SPEED;
        if (e->angle >= 6.2831853f) e->angle = 0.0f;
        return;
    }
    const float hy = e->y - e->base_y, hz = e->z - e->base_z;
    if (hy * hy + hz * hz > ZK40_GO_HOME * ZK40_GO_HOME) {
        zk40_goto(s, e, EST_RETURN);
        return;
    }
    if (e->cooldown >= ZK40_HOMING_CHECK) {  /* HomingMove: a new step towards Beck every HomingChecktime */
        const float a = atan2f(p->y - e->y, player_center_z(p) - e->z);
        e->ay = sinf(a) * ZK40_SPEED * ZK40_HOMING_STEP;
        e->az = cosf(a) * ZK40_SPEED * ZK40_HOMING_STEP;
        e->cooldown -= ZK40_HOMING_CHECK;
    }
    e->y += e->ay * dt;
    e->z += e->az * dt;
    e->cooldown += dt;
    if (p->dead_time > 0.0f) zk40_goto(s, e, EST_IDLE);
}

static void update_zk40(Enemies *s, Enemy *e, const Player *p, float dt) {
    if (!e->settled) {  /* PostBeginPlay: BaseLocation, SetFirstPos */
        e->settled = 1;
        e->grounded = 0;
        e->base_y = e->spawn_y;
        e->base_z = e->spawn_z;
        e->angle = 0.0f;
        if (!zk40_homing(e)) zk40_eight(e);
    }
    if (e->state == EST_WEAK) {  /* StateWeaken: MoveSpeed_Now 0 */
        set_anim(s, e, EA_WEAK);
        return;
    }
    switch (e->state) {
    case EST_IDLE:
        if (p->dead_time > 0.0f) break;
        if (!zk40_homing(e)) {
            zk40_goto(s, e, EST_HERALD);
        } else {
            const float dy = p->y - e->y, dz = player_center_z(p) - e->z;
            e->wait += dt;
            if (dy * dy + dz * dz < ZK40_SEARCH * ZK40_SEARCH && e->wait > ZK40_STAY_TIME)
                zk40_goto(s, e, EST_HERALD);
        }
        break;
    case EST_HERALD:
        if ((e->wait -= dt) <= 0.0f) zk40_goto(s, e, EST_MOVE);
        break;
    case EST_MOVE: {
        zk40_move(s, e, p, dt);
        if (e->state != EST_MOVE) break;
        float eb[4], pb[4];
        box(e, eb);
        player_box(p, pb);
        if (zk40_homing(e) && p->dead_time <= 0.0f && overlap(eb, pb)) zk40_goto(s, e, EST_IDLE);  /* Touch */
        else if (zk40_need_turn(e, p)) zk40_goto(s, e, EST_TURN);
        break;
    }
    case EST_TURN:
        zk40_move(s, e, p, dt);
        if (e->state != EST_TURN) break;
        if (e->anim == EA_TURN && anim_done(s, e)) {
            e->facing = -e->facing;
            e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
            restart_anim(s, e, EA_TURN_REV);
        } else if (e->anim == EA_TURN_REV && anim_done(s, e)) {
            zk40_goto(s, e, EST_MOVE);
        }
        break;
    case EST_DAMAGE:  /* StateAttack: still while the Damage clip plays */
        if (anim_done(s, e)) zk40_goto(s, e, EST_MOVE);
        break;
    case EST_RETURN:  /* HomingGoHome: no collision, a sway while it rises 10 a tick */
        e->y += sinf(e->angle * 2.0f) * 600.0f * dt;
        e->z += 600.0f * dt;
        e->angle += dt * 2.0f;
        if ((e->wait += dt) >= ZK40_GONE_TIME) {
            e->alive = 0;
            e->active = 0;
        }
        break;
    default:
        zk40_goto(s, e, EST_IDLE);
        break;
    }
}

/* CreateShell: ShellNumByDamage pieces, each in the next SetShotDirection pattern (75, 45, 15, -15, -45 degrees up
   from the shot's horizontal direction; ShellRandPattern advances by 2 or 4 of 5). A pattern whose first
   2 * CollisionHeight is blocked gives way to the next ones, then straight up / down (the trace starts just above
   the centre: some rest on the floor). */
static void zk40_split(Enemies *s, Enemy *e, int damage, int dir, const Level *lv, const CollisionGrid *g) {
    static const float rounds[5] = {75.0f, 45.0f, 15.0f, -15.0f, -45.0f};
    const int to_weaken = INFO[e->type].weaken - (INFO[e->type].health - e->health);
    const float reach = 2.0f * INFO[e->type].half_height;
    int count = (damage > to_weaken ? to_weaken : damage) / ZK40_PIECE_DAMAGE;
    if (count < 1) count = 1;
    for (int k = 0; k < count; k++) {
        s->rng = s->rng * 1103515245u + 12345u;
        e->shots = (e->shots + 2 + (int)((s->rng >> 16) & 1u) * 2) % 5;
        float a = 0.0f;
        for (int t = 0; t < 7; t++) {
            a = (t < 5 ? rounds[(e->shots + t) % 5] : t == 5 ? 90.0f : -90.0f) * 0.017453293f;
            if (!lv || !g ||
                !collide_line(g, lv, e->y, e->z + 1.0f, e->y + (float)dir * cosf(a) * reach, e->z + sinf(a) * reach)) {
                e->shots = (e->shots + (t < 5 ? t : 0)) % 5;
                break;
            }
        }
        /* port: born a piece's width out along its way (the level tests here are lines, not swept cylinders) */
        const float vy = (float)dir * cosf(a), vz = sinf(a);
        const int b = fire_vec(s, e, e->y + vy * ZK40_PIECE_RADIUS, e->z + vz * ZK40_PIECE_RADIUS,
                               vy * ZK40_PIECE_SPEED, vz * ZK40_PIECE_SPEED, ZK40_PIECE_LIFE, 0.0f, 0.0f);
        if (b < 0) break;
        EnemyBullet *piece = &s->bullets[b];
        piece->piece = ZK40_PIECE_SHOOT;
        piece->piece_parent = (int)(e - s->e);
        piece->damage = ZK40_PIECE_HURT;
        piece->radius = ZK40_PIECE_RADIUS;
        piece->fx_kind = BULLET_FX_ZK40;
    }
}

/* MN9Zk40Pawn.TakeDamage: CreateShell and StateAttack before the hit counts (Damage >= 5, not weakened). */
static void zk40_damage(Enemies *s, Enemy *e, int damage, int dir) {
    if (e->state == EST_RETURN) return;
    const int i = (int)(e - s->e);
    if (!enemy_weakened(e) && damage >= ZK40_SPLIT_DAMAGE) {
        zk40_split(s, e, damage, dir, zk40_level, zk40_grid);
        zk40_goto(s, e, EST_DAMAGE);
    }
    e->flash = HIT_FLASH;
    e->health -= damage;
    e->damage_dir = dir;
    add_event(s, EEV_HIT, i, -1, e->y, e->z);
    if (e->health <= 0) kill(s, e, EEV_EXPLODE);
    else if (!enemy_weakened(e) && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
}

/* MN9Shell_Zk40Piece states before the bullet moves: StateShootStart (HitWall: MoveStop) -> StateStopping (MoveStop)
   -> StateHoming (towards Beck's location when it starts, AccelRate += (DeltaTime * 150)^4 up to 4000, MaxSpeed). */
static void zk40_piece_update(Enemies *s, int index, const Player *p, const Level *lv, const CollisionGrid *g,
                              float dt) {
    EnemyBullet *b = &s->bullets[index];
    b->piece_time += dt;
    if (b->piece == ZK40_PIECE_SHOOT) {  /* HitWall: from just ahead of it (it may start on a floor) */
        const float speed = sqrtf(b->vy * b->vy + b->vz * b->vz), ny = speed > 0.0f ? b->vy / speed : 0.0f,
                    nz = speed > 0.0f ? b->vz / speed : 0.0f;
        if (b->piece_time >= ZK40_SHOOT_TIME ||
            collide_line(g, lv, b->pos[1] + ny, b->pos[2] + nz, b->pos[1] + b->vy * dt, b->pos[2] + b->vz * dt)) {
            b->piece = ZK40_PIECE_STOP;
            b->piece_time = 0.0f;
            b->vy = b->vz = 0.0f;
        }
    } else if (b->piece == ZK40_PIECE_STOP && b->piece_time >= ZK40_WAIT_TIME) {
        b->piece = ZK40_PIECE_HOMING;
        b->piece_time = 0.0f;
        b->piece_accel = 0.0f;
        const float dy = p->y - b->pos[1], dz = player_center_z(p) - b->pos[2], d = sqrtf(dy * dy + dz * dz);
        b->normal[0] = d > 1.0f ? dy / d : 1.0f;  /* ShootingVector */
        b->normal[1] = d > 1.0f ? dz / d : 0.0f;
        add_event(s, EEV_ZK40_HOMING, -1, index, b->pos[1], b->pos[2]);
    }
    if (b->piece == ZK40_PIECE_HOMING) {
        const float step = dt * 150.0f;
        b->piece_accel = fminf(b->piece_accel + step * step * step * step, ZK40_PIECE_ACCEL);
        b->vy += b->normal[0] * b->piece_accel * dt;
        b->vz += b->normal[1] * b->piece_accel * dt;
        const float speed = sqrtf(b->vy * b->vy + b->vz * b->vz);
        if (speed > ZK40_PIECE_SPEED) {
            b->vy *= ZK40_PIECE_SPEED / speed;
            b->vz *= ZK40_PIECE_SPEED / speed;
        }
        if (b->vy != 0.0f) b->dir = b->vy < 0.0f ? -1 : 1;
    }
}
