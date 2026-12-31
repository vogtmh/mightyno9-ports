/* The Ray stage's own enemies (Vermilion Destroyer), after MN9Zk50Pawn / MN9Zk51Pawn / MN9Zk52Pawn.
   Included by enemy.c (uses its static helpers).
   - Zk50 hangs from the ceiling: StickStay waits for Beck in PlSearchBox (or a touch / hit), then Swings; weakened,
     its head (WeakenMesh Zk50_Body2, ENEMY_ZK50H) breaks off and bounces after Beck until it blows up after
     SelfDestructionTimer 8 s (or once Beck is SelfDestructionRange 1500 away). Background ones (BackGround A/B/C)
     only idle.
   - Zk51 waits until Beck dashes within SearchDistance, bursts out of the background (EnemyType 0) or starts at once,
     homes in on him and clings on touch until shaken off (BreakGachaUnitCount triggers); it never leaves its
     MN9MoveLimitVolume's Y extent.
   - Zk52 hides in the sewage (bubbles) or stands; it jumps out when Beck passes overhead, chases slowly then fast,
     turns towards him and keeps within MaxMoveRange of its spot. */

#define ZK50_SEARCH_Y 220.0f      /* PlSearchBox (100, 220, 400) half extents, offset (0, -/+220, -400) */
#define ZK50_SEARCH_Z 400.0f
#define ZK50_JUMP_SPEED 1100.0f   /* JumpUpSpeed_Max, times RandRange(JumpUpSpeed_MinRate 0.7, 1) */
#define ZK50_JUMP_MIN_RATE 0.7f
#define ZK50_JUMP_MOVE 300.0f     /* JumpMoveSpeed * JumpMoveSpeedRate[0] */
#define ZK50_SELF_DESTRUCT 8.0f   /* SelfDestructionTimer */
#define ZK50_DESTRUCT_RANGE 1500.0f  /* archetype SelfDestructionRange */
#define ZK51_SEARCH 500.0f        /* archetype SearchDistance */
#define ZK51_OUTBREAK_SPEED 1200.0f
#define ZK51_HOMING_SPEED 300.0f  /* HomingSpeed[0] */
#define ZK51_HOMING_DOWN 150.0f   /* archetype HomingDownSpeed[0]: slower once it has been weakened */
#define ZK51_HOMING_SEARCH 1.0f   /* HomingSearchTime[0] */
#define ZK51_WAIT_DAMAGE 1.0f     /* archetype WaitDamageTime[0] */
#define ZK51_GACHA 30             /* BreakGachaUnitCount */
#define ZK51_RETURN_X -5632.0f    /* StateReturn: MoveDirection.X */
#define ZK51_RETURN_TIME 5.0f
#define ZK52_SENSE_Y 1400.0f      /* archetype SensingBoxRangeX (Y half extent) */
#define ZK52_SENSE_Z 400.0f       /* SensingBoxRangeY */
#define ZK52_HIDE_SENSE_Y 100.0f  /* HidingSensingBoxRangeX */
#define ZK52_HIDE_SENSE_Z 250.0f  /* HidingSensingBoxRangeY */
#define ZK52_JUMP_WAIT 1.0f       /* JumpWaitTimeMin + Rand(JumpWaitTimeMax 1) */
#define ZK52_JUMP_TIME 0.4f       /* JumpUpTime / JumpDownTime */
#define ZK52_JUMP_UP_TOP_TIME 0.0001f
#define ZK52_JUMP_DOWN_TOP_TIME 0.1f
/* GroundLeft and SewageRightDelay at Normal, difficulty index 0. */
#define ZK52_SLOW_SPEED 100.0f    /* SlowMoveSpeedMax[0] / SlowMoveAccelRate[0] */
#define ZK52_FAST_SPEED 1000.0f   /* FastMoveSpeedMax[0] / FastMoveAccelRate[0] */
#define ZK52_SLOW_TIME 2.5f       /* ChaseSlowTime[0] */
#define ZK52_TURN_STAY 1.0f       /* TurnStayTime[0] */
#define ZK52_TURN_RATE 1.0f       /* TurnSpeedRate[0] */
#define ZK52_MOVE_RANGE 2000.0f   /* MaxMoveRange: half of it either side of SetPoint */
#define ZK52_FRICTION 4.0f        /* DefaultFriction (StateChaseBrake) */

static float ray_rand(Enemies *s) {
    s->rng = s->rng * 1103515245u + 12345u;
    return (float)((s->rng >> 8) & 0xffffu) / 65536.0f;
}

static float player_center_z(const Player *p) { return p->z + 64.0f; }

/* ---- Zk50 ---- */

static int zk50_stay(const Enemy *e) { return e->variant & 7; }
static int zk50_short(const Enemy *e) { return (e->variant >> 3) & 1; }

/* The hit cylinder rides on the animated 'Center' socket. */
static void zk50_follow_center(const Enemies *s, Enemy *e) {
    float at[3];
    if (enemy_socket(s, e, "Center", at)) {
        e->y = at[1];
        e->z = at[2];
    } else {
        e->y = e->base_y;
        e->z = e->base_z - 200.0f;
    }
}

static void zk50_swing(Enemies *s, Enemy *e) {
    if (e->state == EST_MOVE) return;
    set_state(e, EST_MOVE);
    set_anim(s, e, zk50_short(e) ? EA_OMEN : EA_MOVE_START);
    add_event(s, EEV_ZK50_SWING, (int)(e - s->e), -1, e->y, e->z);
}

static void update_zk50(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    (void)dt;
    if (!e->settled) {
        /* InitSpot: a trace MaxHeight 500 up finds the ceiling it hangs from. */
        const float ceiling = collide_up(g, lv, e->spawn_y, e->spawn_z, e->spawn_z + 500.0f);
        e->base_y = e->spawn_y;
        e->base_z = COLLIDE_HIT_CEILING(ceiling) ? ceiling : e->spawn_z;
        e->facing = zk50_stay(e) == 0 || zk50_stay(e) == 2 ? 1 : -1;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->settled = 1;
        if (zk50_stay(e) >= 2) zk50_swing(s, e);
        else set_anim(s, e, zk50_short(e) ? EA_TURN : EA_STAY);
    }
    if (e->state == EST_IDLE) {
        /* ST_StickStay: IsInSightPlayer_StartSwingRange, or Beck touching it. */
        const float cy = e->base_y + (zk50_stay(e) == 0 ? -ZK50_SEARCH_Y : ZK50_SEARCH_Y);
        const float cz = e->base_z - ZK50_SEARCH_Z;
        float eb[4], pb[4];
        box(e, eb);
        player_box(p, pb);
        if ((fabsf(p->y - cy) <= ZK50_SEARCH_Y && fabsf(player_center_z(p) - cz) <= ZK50_SEARCH_Z) || overlap(eb, pb))
            zk50_swing(s, e);
    } else if (e->state == EST_MOVE) {
        const int start = zk50_short(e) ? EA_OMEN : EA_MOVE_START;
        if (e->anim == start && anim_done(s, e)) set_anim(s, e, zk50_short(e) ? EA_RETURN : EA_MOVE);
    }
    zk50_follow_center(s, e);
}

/* StartWeaken -> InitBreakOff: the root mesh hides, the head (WeakenMesh) drops from M_spine4 and bounces on. */
static void zk50_break_off(Enemies *s, int i) {
    Enemy *e = &s->e[i];
    const float y = e->y, z = e->z;
    const int health = e->health, facing = e->facing;
    add_event(s, EEV_ZK50_BREAK, i, -1, y, z);
    e->alive = e->active = 0;
    const int h = enemies_spawn(s, ENEMY_ZK50H, y, z, facing, 0);
    if (h < 0) return;
    Enemy *head = &s->e[h];
    head->announce = 0;
    head->appear = 0.0f;
    head->health = health;
    head->weak = 1;
    head->weak_time = 0.0f;
    head->grounded = 0;
    head->vy = head->vz = 0.0f;
    head->cooldown = ZK50_SELF_DESTRUCT;
    set_state(head, EST_FALL);
    set_anim(s, head, EA_FALL);
}

static void update_zk50_head(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    /* CheckSelfDestruction: out of range at once, else the timer (held while frozen). */
    const float dy = p->y - e->y, dz = player_center_z(p) - e->z;
    if (dy * dy + dz * dz > ZK50_DESTRUCT_RANGE * ZK50_DESTRUCT_RANGE || (e->cooldown -= dt) <= 0.0f) {
        kill(s, e, EEV_EXPLODE);
        return;
    }
    const int was_grounded = e->grounded;
    walker_physics(e, lv, g, dt);
    if (e->grounded && (!was_grounded || e->state == EST_FALL)) {
        /* Landed -> StateJumpUp: SetRandJumpHeight, Velocity.Y towards Beck, a random JumpUp clip. */
        add_event(s, EEV_ZK50_BOUND, (int)(e - s->e), -1, e->y, e->z);
        e->facing = dy >= 0.0f ? 1 : -1;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->vz = ZK50_JUMP_SPEED * (ZK50_JUMP_MIN_RATE + (1.0f - ZK50_JUMP_MIN_RATE) * ray_rand(s));
        e->vy = ZK50_JUMP_MOVE * (float)e->facing;
        e->grounded = 0;
        set_state(e, EST_WILD);
        static const int up[3] = {EA_WILD, EA_HERALD, EA_ATTACK};
        e->phase = (e->phase + 1 + (int)(ray_rand(s) * 2.0f)) % 3;
        restart_anim(s, e, up[e->phase]);
    } else if (e->state == EST_WILD && e->vz <= 0.0f) {
        set_state(e, EST_FALL);
        static const int down[3] = {EA_FALL, EA_LAND, EA_DROP};
        restart_anim(s, e, down[(int)(ray_rand(s) * 2.99f)]);
    }
}

/* ---- Zk51 ---- */

static int zk51_outbreak(const Enemy *e) { return e->variant & 1; }

/* ChkMoveLimit: outside its MN9MoveLimitVolume's Y extent (none: never). */
static int zk51_out_of_limit(const Enemy *e, float y) {
    return e->param[1] > e->param[0] && (y < e->param[0] || y > e->param[1]);
}

static void zk51_release(Enemies *s, Enemy *e) {
    if (e->state != EST_ATTACK) return;
    if (s->zk51_clinging > 0) s->zk51_clinging--;
    add_event(s, EEV_ZK51_RELEASE, (int)(e - s->e), -1, e->y, e->z);
}

static void zk51_goto(Enemies *s, Enemy *e, int state) {
    zk51_release(s, e);
    set_state(e, state);
    e->phase = 0;
    e->wait = 0.0f;
    switch (state) {
    case EST_IDLE:
        e->vy = e->vz = 0.0f;
        set_anim(s, e, zk51_outbreak(e) ? EA_TURN : EA_WEAK);
        break;
    case EST_APPEAR_MOVE:
        e->speed_max = (float)fabsf(e->x);
        e->spin = (float)((int)(ray_rand(s) * 5.0f) * 5) + 70.0f;  /* OutbreakRand00 + OutbreakDefaultOfsX */
        set_anim(s, e, EA_MOVE_START);
        break;
    case EST_MOVE:
        e->cooldown = 0.0f;  /* HomingSearchTimeCount: aims at once */
        e->wait = 0.0f;
        e->shots = 0;        /* HomingMoveSeed */
        set_anim(s, e, EA_MOVE);
        break;
    case EST_DAMAGE:
        e->vy = e->vz = 0.0f;
        restart_anim(s, e, EA_DAMAGE);
        break;
    case EST_BACK_START: {  /* StateWallHit: knocked 110 back and 20..49 up */
        e->target_y = e->y - 110.0f * (float)e->facing;
        e->attack_z = e->z + 20.0f + (float)(int)(ray_rand(s) * 30.0f);
        e->ay = 10000.0f;  /* AccelRate, -300 per tick */
        restart_anim(s, e, EA_BACK);
        add_event(s, EEV_ZK51_KNOCK, (int)(e - s->e), -1, e->y, e->z);
        break;
    }
    case EST_RETURN:
        e->speed_max = fabsf(ZK51_RETURN_X - e->x);
        set_anim(s, e, EA_RETURN);
        break;
    case EST_BACK:
        set_anim(s, e, EA_MOVE);
        break;
    default:
        break;
    }
}

static void update_zk51(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e);
    float pb[4], eb[4];
    player_box(p, pb);
    const float py = p->y, pz = player_center_z(p);
    switch (e->state) {
    case EST_IDLE:
        /* StateInit: ChkPlMoveLimit, ChkPlDistance(SearchDistance) and Beck dashing or swooping. */
        if (e->anim < 0) set_anim(s, e, zk51_outbreak(e) ? EA_TURN : EA_WEAK);
        if (p->dead_time <= 0.0f && !zk51_out_of_limit(e, py) && fabsf(py - e->y) < ZK51_SEARCH &&
            (p->dashing || p->swoop)) {
            add_event(s, EEV_ZK51_FIND, i, -1, e->y, e->z);
            zk51_goto(s, e, zk51_outbreak(e) ? EST_APPEAR_MOVE : EST_MOVE);
        }
        return;
    case EST_APPEAR_MOVE: {
        /* StateOutbreak: an arc out of the background onto the plane (X 0), wobbling by Sin of its progress. */
        const float dist = fmaxf(e->speed_max, 1.0f);
        float count = 360.0f * (1.0f - fabsf(e->x) / dist) + e->spin;
        if (count > 360.0f) count = 360.0f;
        const float a = count / 180.0f * 3.14159265f, side = (e->variant & 2) ? -1.0f : 1.0f;
        float d[3] = {e->x < 0.0f ? 1.0f : -1.0f, side * sinf(a), sinf(a)};
        const float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        e->x += d[0] / len * ZK51_OUTBREAK_SPEED * dt;
        e->y += d[1] / len * ZK51_OUTBREAK_SPEED * dt;
        e->z += d[2] / len * ZK51_OUTBREAK_SPEED * dt;
        if (e->x >= 0.0f) {
            e->x = 0.0f;
            e->story = 0;
            zk51_goto(s, e, EST_MOVE);
        }
        return;
    }
    case EST_MOVE: {
        /* StateHoming: re-aims every HomingSearchTime, MoveHaba wobbles it up and down. */
        if ((e->cooldown -= dt) <= 0.0f) {
            e->cooldown = ZK51_HOMING_SEARCH;
            const float dy = py - e->y, dz = pz - e->z, len = sqrtf(dy * dy + dz * dz);
            e->ay = len > 1e-3f ? dy / len : 0.0f;
            e->az = len > 1e-3f ? dz / len : 0.0f;
            e->facing = dy < 0.0f ? -1 : 1;
        }
        if ((e->wait += dt) > 0.2f) {
            e->shots += 2;
            e->az += (e->phase ? 1.0f : -1.0f) * (float)e->shots * 0.1f;
            e->phase = !e->phase;
            e->wait = 0.0f;
            if (e->shots >= 6) e->shots = 0;
        }
        const float speed = ZK51_HOMING_SPEED - (e->no_weak_state ? ZK51_HOMING_DOWN : 0.0f);
        const float len = sqrtf(e->ay * e->ay + e->az * e->az);
        e->vy = len > 1e-3f ? e->ay / len * speed : 0.0f;
        e->vz = len > 1e-3f ? e->az / len * speed : 0.0f;
        turn_body(e, 12.0f, dt);
        fly_move(e, lv, g, 0.0f, dt);
        if (zk51_out_of_limit(e, e->y)) {
            zk51_goto(s, e, zk51_outbreak(e) ? EST_RETURN : EST_BACK);
            return;
        }
        if (wall_ahead(e, lv, g, e->z - 20.0f, e->z + 20.0f, 20.0f)) {
            zk51_goto(s, e, EST_BACK_START);
            return;
        }
        /* Touch: clings to Beck (not while he is gone or it is frozen). */
        box(e, eb);
        if (p->dead_time <= 0.0f && !p->hidden && e->freeze <= 0.0f && overlap(eb, pb)) {
            set_state(e, EST_ATTACK);
            e->vy = e->vz = 0.0f;
            e->target_y = (e->y - py) * 0.8f;
            e->attack_z = (e->z - pz) * 0.8f;
            e->shots = 0;  /* PlayerGachaCount */
            set_anim(s, e, (int)(ray_rand(s) * 10.0f) % 2 == 0 ? EA_ATTACK : EA_WILD);
            s->zk51_clinging++;
            add_event(s, EEV_ZK51_CLING, i, -1, e->y, e->z);
        }
        return;
    }
    case EST_ATTACK:
        /* StateStick: rides on Beck until shaken off (CheckPlayerGacha) or he leaves its volume. */
        e->y = py + e->target_y;
        e->z = pz + e->attack_z;
        e->shots += p->gacha;
        if (e->shots >= ZK51_GACHA) {
            zk51_goto(s, e, EST_DAMAGE);
            return;
        }
        if (p->dead_time > 0.0f || zk51_out_of_limit(e, e->y))
            zk51_goto(s, e, zk51_outbreak(e) ? EST_RETURN : EST_BACK);
        return;
    case EST_DAMAGE:
        /* StateDamage / StateWeaken, then StateDamageAfter: Sleep(WaitDamageTime) -> StateStay -> StateHoming. */
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            e->wait = ZK51_WAIT_DAMAGE;
            set_anim(s, e, EA_STAY);
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) zk51_goto(s, e, EST_MOVE);
        return;
    case EST_BACK_START: {
        /* StateWallHit: towards WallHitTargetLocation while AccelRate runs down, then StateWallHitAfter. */
        const float dy = e->target_y - e->y, dz = e->attack_z - e->z, len = sqrtf(dy * dy + dz * dz);
        e->ay -= 300.0f;
        if (e->ay <= 0.0f || len <= 5.0f) {
            set_state(e, EST_BACK_STOP);
            e->phase = 0;
            e->vy = e->vz = 0.0f;
            return;
        }
        const float speed = ZK51_HOMING_SPEED - (e->no_weak_state ? ZK51_HOMING_DOWN : 0.0f);
        e->vy = dy / len * speed;
        e->vz = dz / len * speed;
        fly_move(e, lv, g, 0.0f, dt);
        return;
    }
    case EST_BACK_STOP:
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            e->wait = ZK51_WAIT_DAMAGE;
            set_anim(s, e, EA_STAY);
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) zk51_goto(s, e, EST_MOVE);
        return;
    case EST_RETURN: {
        /* StateReturn: back into the background (X -5632) for at most ReturnEndTime, then StateReturnAfter drops it
           512 down onto OutbreakLocation and it waits again. */
        e->x -= 1000.0f * dt;
        e->z += 20.0f * dt;
        e->story = 3;
        if (e->x <= ZK51_RETURN_X || e->state_time >= ZK51_RETURN_TIME) {
            e->x = e->spawn_x;
            e->y = e->spawn_y;
            e->z = e->spawn_z + 512.0f;
            set_state(e, EST_APPEAR_END);
        }
        return;
    }
    case EST_APPEAR_END:
        e->z = approach(e->z, e->spawn_z, 500.0f * dt);
        if (fabsf(e->z - e->spawn_z) <= 5.0f) zk51_goto(s, e, EST_IDLE);
        return;
    case EST_BACK: {
        /* StateReturnBaseLocation: homing speed back to OutbreakLocation, then StateInit. */
        const float dy = e->spawn_y - e->y, dz = e->spawn_z - e->z, len = sqrtf(dy * dy + dz * dz);
        if (len <= 10.0f) {
            zk51_goto(s, e, EST_IDLE);
            return;
        }
        const float speed = ZK51_HOMING_SPEED - (e->no_weak_state ? ZK51_HOMING_DOWN : 0.0f);
        e->vy = dy / len * speed;
        e->vz = dz / len * speed;
        e->facing = dy < 0.0f ? -1 : 1;
        turn_body(e, 12.0f, dt);
        e->y += e->vy * dt;
        e->z += e->vz * dt;
        return;
    }
    default:
        zk51_goto(s, e, EST_MOVE);
        return;
    }
}

/* ---- Zk52 ---- */

/* SearchMultiPlayerBox around Location (X at SetPoint): Beck's cylinder centre within the half extents. */
static int zk52_detects(const Enemy *e, const Player *p, float half_y, float half_z) {
    return p->dead_time <= 0.0f && !p->hidden && fabsf(p->y - e->y) <= half_y &&
           fabsf(player_center_z(p) - e->z) <= half_z;
}

static int zk52_player_behind(const Enemy *e, const Player *p) { return (p->y - e->y) * (float)e->facing < 0.0f; }

/* CheckMoveRange: past MaxMoveRange / 2 of SetPoint in the facing direction. */
static int zk52_out_of_range(const Enemy *e) {
    const float d = e->y - e->base_y;
    return (e->facing > 0 && d >= ZK52_MOVE_RANGE * 0.5f) || (e->facing < 0 && d <= -ZK52_MOVE_RANGE * 0.5f);
}

static void zk52_goto(Enemies *s, Enemy *e, int state) {
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE: e->wait = 0.0f; set_anim(s, e, EA_STAY); break;
    case EST_MOVE: e->wait = ZK52_SLOW_TIME; set_anim(s, e, EA_MOVE); break;
    case EST_TURN: e->wait = ZK52_TURN_STAY; e->vy = 0.0f; set_anim(s, e, EA_STAY); break;
    case EST_DAMAGE: e->vy = 0.0f; restart_anim(s, e, EA_DAMAGE); break;
    default: break;
    }
}

static void update_zk52(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e);
    switch (e->state) {
    case EST_GENERATE:
        /* StateHiding under the sewage with its bubbles until Beck passes overhead. */
        if (e->phase == 0) {
            add_event(s, EEV_ZK52_BUBBLE, i, -1, e->y, e->base_z);
            e->phase = 1;
        }
        if (!(e->variant & 6)) e->facing = p->y >= e->y ? 1 : -1;  /* ApperaDirectionType Auto */
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        if (zk52_detects(e, p, ZK52_HIDE_SENSE_Y, ZK52_HIDE_SENSE_Z)) {
            set_state(e, EST_HERALD);
            e->wait = ZK52_JUMP_WAIT;
        }
        return;
    case EST_HERALD:  /* StateJumpingWait */
        if ((e->wait -= dt) <= 0.0f) {
            /* StateJumpingStart -> StateJumpingUp: shows itself and leaps JumpHeightOffset out (QuadraticOut). */
            add_event(s, EEV_ZK52_BUBBLE_END, i, -1, e->y, e->base_z);
            add_event(s, EEV_ZK52_OUT, i, -1, e->y, e->z);
            e->app_from[1] = e->y;
            e->app_from[2] = e->z;
            set_state(e, EST_WILD);
            set_anim(s, e, EA_WILD);
        }
        return;
    case EST_WILD: {
        const float t = fminf(e->state_time / ZK52_JUMP_TIME, 1.0f), k = 1.0f - (1.0f - t) * (1.0f - t);
        e->z = e->app_from[2] + e->param[1] * k;
        if (e->state_time >= ZK52_JUMP_UP_TOP_TIME) set_anim(s, e, EA_HERALD);  /* JumpTop */
        if (t >= 1.0f) {
            e->app_from[2] = e->z;
            set_state(e, EST_DROP);
        }
        return;
    }
    case EST_DROP: {  /* StateJumpingDown to SetPoint (QuadraticIn), then landing */
        const float t = fminf(e->state_time / ZK52_JUMP_TIME, 1.0f);
        e->z = e->app_from[2] + (e->base_z - e->app_from[2]) * t * t;
        e->y = e->base_y;
        if (t >= 1.0f) {
            e->z = e->base_z;
            e->grounded = 1;
            add_event(s, EEV_ZK52_LAND, i, -1, e->y, e->z);
            set_state(e, EST_APPEAR_END);
            restart_anim(s, e, EA_LAND);
        } else if (e->state_time >= ZK52_JUMP_DOWN_TOP_TIME) {
            set_anim(s, e, EA_FALL);  /* JumpDown */
        }
        return;
    }
    case EST_APPEAR_END:  /* StateJumpLanded: FinishAnim then StateStay */
        if (anim_done(s, e)) zk52_goto(s, e, EST_IDLE);
        return;
    case EST_FALL:  /* AdjustSet onto the floor */
        walker_physics(e, lv, g, dt);
        if (e->grounded) {
            e->base_y = e->y;
            e->base_z = e->z;
            zk52_goto(s, e, EST_IDLE);
        }
        return;
    default:
        break;
    }
    switch (e->state) {
    case EST_IDLE:
        e->vy = 0.0f;
        if (zk52_detects(e, p, ZK52_SENSE_Y, ZK52_SENSE_Z)) {
            if (zk52_player_behind(e, p)) zk52_goto(s, e, EST_TURN);
            else if (!zk52_out_of_range(e)) zk52_goto(s, e, EST_MOVE);
        }
        break;
    case EST_MOVE: {  /* StateChaseSlow, then StateChaseFast (phase 1) */
        if (zk52_player_behind(e, p) || zk52_out_of_range(e)) {
            set_state(e, EST_BRAKE);
            break;
        }
        const float speed = e->phase ? ZK52_FAST_SPEED : ZK52_SLOW_SPEED;
        if (!e->phase && (e->wait -= dt) <= 0.0f) e->phase = 1;
        e->vy = approach(e->vy, speed * (float)e->facing, speed * dt);
        break;
    }
    case EST_BRAKE:  /* no acceleration; DefaultFriction stops it */
        e->vy *= expf(-ZK52_FRICTION * dt);
        if (fabsf(e->vy) < 5.0f) zk52_goto(s, e, EST_IDLE);
        break;
    case EST_TURN:  /* StateTurnWait, StateTurnStart (ReversalBefore, then SetFaceLR), StateTurnEnd */
        if (e->phase == 0 && (e->wait -= dt) <= 0.0f) {
            e->phase = 1;
            restart_anim(s, e, EA_TURN);
            e->anim_rate = ZK52_TURN_RATE;
        } else if (e->phase == 1 && anim_done(s, e)) {
            e->facing = -e->facing;
            e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
            e->phase = 2;
            restart_anim(s, e, EA_RETURN);
            e->anim_rate = ZK52_TURN_RATE;
            e->from = e->to;
            e->blend = 1.0f;
        } else if (e->phase == 2 && anim_done(s, e)) zk52_goto(s, e, EST_IDLE);
        break;
    case EST_DAMAGE:
        if (anim_done(s, e)) zk52_goto(s, e, EST_IDLE);
        break;
    case EST_WEAK:  /* Down, then DownLoop */
        e->vy = 0.0f;
        if (e->anim == EA_WEAK_START && anim_done(s, e)) set_anim(s, e, EA_WEAK);
        break;
    default:
        break;
    }
    if (e->state == EST_MOVE || e->state == EST_BRAKE) {
        /* SetChaseMotionSpeed: track |speed| / (slow + fast / 2), within 0.2 .. 1.8, even while braking. */
        e->anim_rate = fminf(fmaxf(fabsf(e->vy) / (ZK52_SLOW_SPEED + ZK52_FAST_SPEED * 0.5f), 0.2f), 1.8f);
    }
    walker_physics(e, lv, g, dt);
}

static void zk52_damage(Enemies *s, Enemy *e, int dir) {
    if (e->state == EST_WEAK || e->state == EST_GENERATE || e->state == EST_HERALD || e->state == EST_WILD ||
        e->state == EST_DROP || e->state == EST_APPEAR_END)
        return;
    /* CanGotoStateDamage: only hits from in front stagger it. */
    if ((float)dir * (float)e->facing < 0.0f) zk52_goto(s, e, EST_DAMAGE);
}
