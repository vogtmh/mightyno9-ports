/* The Prison's own enemies (Call's stage), after MN9Zk34Pawn at difficulty index 0 (as the Mine's).
   Included by enemy.c after enemy_mine.h.
   - Zk34 guard: patrols its MaxMoveRange (NotMove types stand), sweeping the 'Search' light with its neck
     (SkelControlWheel NeckRotation); CheckFindPlayer is a fixed 15-degree cone ahead of its eye, MaxSearchRadius
     long, with a clear line of sight. Spotting Call: the light turns red while the neck spins twice (StateFind),
     then it dashes in (out of AttackRange) and fires MaxFireNum MN9Shell_BulletNormal. Its pawn cylinder has no size
     until the body opens to fire (AppearCollision: 45 x 30, 130 up, a little ahead of the barriers) and again once it
     closes. Both MN9Shell_Zk34Barrier (Center 40 x 45, Guard 30 x 18) refract shots (the guard turns on the shooter:
     StateTakeShell) and hurt on touch (2, and a guard still searching has found her). TakeDamage passes 0 damage: a
     hit only stuns it (StateDamage, Repair for RepairTime). The state changes the native code makes at
     an animation's end follow the AnimTree's children (Zk34_AnimTree AnimActionState).
   - Zk36 tomahawk sentry: stands still; its two search lights sweep, and Call inside SearchPlayer's wedge (or a shot
     coming at it, or a hit) starts the attack: herald, SignTime, then it throws its MN9Shell_Zk36Tomahawk (an
     ENEMY_ZK36SAW) along its facing. The spinning blade deflects Call's shots and hurts her within CheckHitRadius,
     brakes, pauses and flies back to be caught. The body only deflects; while the tomahawk is out its
     MN9Shell_Zk36Eye takes hits, and EyeHealthMax damage breaks it: the returning tomahawk then goes into the body,
     which dies.
   - Zk35 bomb biter: jumps out of its MN9Zk35Container when that breaks (enemies_zk35_container), heralds and lunges
     (the bite), is knocked back by a shot on its bomb body (MN9Shell_Zk35Bomb refracts it: the pawn takes no damage),
     and BombTime after the jump the bomb blows (omen 2 s before; HurtRadius after DoHitDamageStayTime for
     EnableExplosionAreaTime); the empty wire rig springs off towards the camera and is gone 2 s after its apex. */

static int bs11_zk34_falling(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt);
static void bs11_zk34_look_back(Enemies *s, Enemy *e, float dt);

#define ZK34_SEARCH_Y 1200.0f       /* SearchBox (128, 1200, 800) half extents: bActive */
#define ZK34_SEARCH_Z 800.0f
#define ZK34_MOVE_SPEED 100.0f      /* MoveSpeedMax */
#define ZK34_DASH_SPEED 600.0f      /* DashSpeedMax */
#define ZK34_RADIUS 650.0f          /* MaxSearchRadius */
#define ZK34_ANGLE 0.26794919f      /* Tan(SearchAngle 15) */
#define ZK34_EYE_Z 140.0f           /* CheckFindPlayer: Location + (0, +-35, 140) */
#define ZK34_EYE_Y 35.0f
#define ZK34_ATTACK_RANGE 300.0f    /* AttackRange: closer than this it fires without dashing */
#define ZK34_SHOTS 5                /* MaxFireNum[0] */
#define ZK34_SPAN 0.1f              /* AttackSpanTime */
#define ZK34_AFTER_ATTACK 1.2f      /* AfterAttackWaitTime[0] */
#define ZK34_REPAIR 2.5f            /* RepairTime[0] */
#define ZK34_NECK_SPEED 70.0f       /* NeckRotSpeed (deg/s) */
#define ZK34_NECK_LOOK_SPEED 120.0f /* NeckLookOutOverRotSpeed */
#define ZK34_NECK_SPIN 1440.0f      /* NeckRotHiSpeed: StateFind */
#define ZK34_NECK_STAY_SHORT 0.8f   /* RotNeckStayTimeShort */
#define ZK34_NECK_STAY 1.5f         /* RotNeckStayTime */
#define ZK34_ARM_SPEED 135.0f       /* ArmRotSpeed */
#define ZK34_ARM_DASH 270.0f        /* ArmRotHiSpeed */
#define ZK34_OPEN_DELAY 0.3f        /* StateAttackHerald: Sleep before the body opens */
#define ZK34_BODY_Z 130.0f          /* CollisionCylinder Translation */
#define ZK34_BARRIER_OFF 0.2f       /* MN9Shell_Zk34Barrier ReCollisionTime */
#define ZK34_BARRIER_DAMAGE 2       /* MN9Shell_Zk34Barrier Damage */

static int zk34_moves(const Enemy *e) { return (e->variant & 7) < 2; }
static int zk34_passive(const Enemy *e) {
    /* StateStay / SearchStart / Search / LookOutOver / CheckPlayer / Turn1 / Turn2 (Barrier.HitTouch) */
    return e->state == EST_IDLE || e->state == EST_MOVE_START || e->state == EST_MOVE || e->state == EST_BACK ||
           e->state == EST_BACK_STOP || e->state == EST_TURN;
}

/* SetStartLocation: 5 above the floor traced from 200 above to 300 below; SetFaceLR by SetType. */
static void zk34_settle(Enemy *e, const Level *lv, const CollisionGrid *g) {
    const float floor = collide_down(g, lv, e->spawn_y, e->spawn_z + 200.0f, e->spawn_z - 300.0f);
    if (COLLIDE_HIT_GROUND(floor)) e->z = floor + 5.0f;
    e->base_y = e->y;
    e->base_z = e->z;
    e->facing = (e->variant & 1) ? -1 : 1;
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    e->attack_collision = 0;
    e->settled = 1;
}

/* CheckFindPlayer: in the cone ahead of the eye within MaxSearchRadius, or (head height) within 0.6 of it. */
static int zk34_sees(const Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g) {
    if (p->dead_time > 0.0f || p->hidden) return 0;
    const float ey = e->y + (e->facing > 0 ? ZK34_EYE_Y : -ZK34_EYE_Y), ez = e->z + ZK34_EYE_Z;
    float py = p->y, pz = player_center_z(p);
    float dy = py - ey, dz = pz - ez;
    if (dy * dy + dz * dz > ZK34_RADIUS * ZK34_RADIUS || dy * (float)e->facing <= 0.0f) return 0;
    const float reach = fabsf(dy) * ZK34_ANGLE;
    if (dz > -reach && dz < reach && !(g && collide_line(g, lv, ey, ez, py, pz))) return 1;
    pz += 64.0f;  /* + CylinderComponent.CollisionHeight */
    dz = pz - ez;
    if (dy * dy + dz * dz >= ZK34_RADIUS * 0.6f * ZK34_RADIUS * 0.6f) return 0;
    return dz > -reach && dz < reach && !(g && collide_line(g, lv, ey, ez, py, pz));
}

/* CheckDash: Call ahead and farther than AttackRange. */
static int zk34_dash_wanted(const Enemy *e, const Player *p) {
    const float dy = p->y - e->y, dz = player_center_z(p) - e->z;
    return dy * (float)e->facing > 0.0f && dy * dy + dz * dz > ZK34_ATTACK_RANGE * ZK34_ATTACK_RANGE;
}

/* CheckMoveRange / CheckBlock (150 ahead at 80 up) / CheckCliff (no floor 140 / 150 ahead within 110 below 80 up). */
static int zk34_stopped(const Enemy *e, const Level *lv, const CollisionGrid *g) {
    const float f = (float)e->facing, range = e->param[0] > 0.0f ? e->param[0] : 800.0f;
    if ((e->variant & 7) == 0 && ((f > 0 && e->y > e->base_y + range) || (f < 0 && e->y < e->base_y))) return 1;
    if ((e->variant & 7) == 1 && ((f > 0 && e->y > e->base_y) || (f < 0 && e->y < e->base_y - range))) return 1;
    if (!g) return 0;
    const float ahead = e->y + f * 150.0f;
    if (fabsf(collide_side(g, lv, e->z + 80.0f, e->y, ahead) - ahead) > 0.01f) return 1;
    for (int k = 0; k < 2; k++)
        if (COLLIDE_HIT_GROUND(collide_down(g, lv, e->y + f * (140.0f + 10.0f * (float)k), e->z + 80.0f, e->z - 30.0f)))
            return 0;
    return 1;
}

static void zk34_light(Enemy *e, int light) { e->shell_state = light; }

static void zk34_goto(Enemies *s, Enemy *e, int state) {
    const int moving = zk34_moves(e);
    const int previous = e->state;
    if ((previous == EST_HERALD || previous == EST_WILD) && state != previous)
        zk34_light(e, ZK34_LIGHT_OFF);  /* their EndState */
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE:
        e->vy = 0.0f;
        set_anim(s, e, EA_STAY);
        break;
    case EST_MOVE_START:  /* StateSearchStart (bGoToLookOutOver kept in attack_ready) */
        e->vy = 0.0f;
        restart_anim(s, e, moving ? EA_BACK_START : EA_MOVE_START);
        break;
    case EST_MOVE:  /* StateSearch */
        e->vy = moving ? ZK34_MOVE_SPEED * (float)e->facing : 0.0f;
        if ((e->variant & 7) == ZK34_BOSS_BATTLE) e->charge = 3.0f;  /* LookBackTime */
        e->roll_speed = e->facing > 0 ? 1.0f : -1.0f;
        e->sound_time = 0.0f;
        zk34_light(e, ZK34_LIGHT_SEARCH);
        set_anim(s, e, moving ? EA_BACK : EA_MOVE);
        break;
    case EST_BACK:  /* StateLookOutOver */
        e->vy = 0.0f;
        e->check_turn = previous == EST_MOVE;
        e->propeller = 0;
        e->roll_speed = e->facing > 0 ? 1.0f : -1.0f;
        e->aim = 0.0f;
        e->sound_time = ZK34_NECK_STAY;
        zk34_light(e, ZK34_LIGHT_SEARCH);
        set_anim(s, e, moving ? EA_BACK : EA_MOVE);
        break;
    case EST_TURN:  /* StateTurn1 / Turn2 */
        e->vy = 0.0f;
        e->resume = previous;
        e->aim = 0.0f;
        restart_anim(s, e, EA_TURN);
        break;
    case EST_HERALD:  /* StateFind */
        e->vy = 0.0f;
        e->propeller = 0;
        e->attack_ready = 0;
        e->aim = 0.0f;
        zk34_light(e, ZK34_LIGHT_FOUND);
        add_event(s, EEV_ZK34_SIGHT, (int)(e - s->e), -1, e->y, e->z + ZK34_EYE_Z);
        restart_anim(s, e, EA_HERALD);
        break;
    case EST_WILD:  /* StateTakeShell */
        e->vy = 0.0f;
        zk34_light(e, ZK34_LIGHT_FOUND);
        add_event(s, EEV_ZK34_SIGHT, (int)(e - s->e), -1, e->y, e->z + ZK34_EYE_Z);
        restart_anim(s, e, EA_DEFENSE);
        break;
    case EST_BACK_START:  /* StateDashStart */
        e->vy = 0.0f;
        restart_anim(s, e, EA_DROP_OMEN);
        break;
    case EST_DROP:  /* StateDash */
        e->vy = ZK34_DASH_SPEED * (float)e->facing;
        add_event(s, EEV_ZK34_DASH, (int)(e - s->e), -1, e->y, e->z);
        set_anim(s, e, EA_DROP);
        break;
    case EST_OMEN:  /* StateAttackHerald */
        e->vy = 0.0f;
        break;
    case EST_ATTACK:
        e->vy = 0.0f;
        e->shots = ZK34_SHOTS;
        e->wait = ZK34_SPAN;
        break;
    case EST_RETURN:  /* StateAttackReturn */
        e->wait = ZK34_AFTER_ATTACK;  /* AfterAttackWaitTime, still open */
        break;
    case EST_BACK_STOP:  /* StateCheckPlayer */
        set_anim(s, e, EA_STAY);
        break;
    case EST_DAMAGE:  /* StateDamage: DeleteCollision; Repair; RepairReturn */
        e->vy = 0.0f;
        e->attack_collision = 0;
        restart_anim(s, e, EA_DAMAGE);
        break;
    }
}

/* StateCheckFireDirection: turn round first if Call is behind. */
static void zk34_fire_direction(Enemies *s, Enemy *e, const Player *p) {
    set_anim(s, e, EA_STAY);
    if ((p->y - e->y) * (float)e->facing < 0.0f) zk34_goto(s, e, EST_TURN);
    else zk34_goto(s, e, EST_OMEN);
}

/* MN9Shell_Zk34Barrier.HitShieldRefract -> CanGoToFind: a guard not already on her turns to the shooter. */
static void zk34_alert(Enemies *s, Enemy *e, const Player *p) {
    if (!zk34_passive(e) && e->state != EST_RETURN) return;
    if ((p->y - e->y) * (float)e->facing < 0.0f) {
        e->facing = -e->facing;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    }
    e->aim = 0.0f;
    e->attack_ready = 0;
    zk34_goto(s, e, EST_WILD);
}

/* MN9Zk34Pawn.TakeDamage: no health lost; both barriers drop their collision for ReCollisionTime, StateDamage. */
static void zk34_damage(Enemies *s, Enemy *e) {
    e->cooldown = ZK34_BARRIER_OFF;
    e->flash = HIT_FLASH;
    add_event(s, EEV_HIT, (int)(e - s->e), -1, e->y, e->z + ZK34_BODY_Z);
    if (e->state != EST_DAMAGE) zk34_goto(s, e, EST_DAMAGE);
}

static int zk34_barriers_up(const Enemy *e) {
    return e->type == ENEMY_ZK34 && e->alive && e->settled && e->cooldown <= 0.0f && e->state != EST_DAMAGE;
}

/* Barrier[1] on 'Center' (40 x 45) and Barrier[0] on 'Guard' (30 x 18), as one box. */
static void zk34_barrier_box(const Enemy *e, float out[4]) {
    out[0] = fminf(e->shield_y - 40.0f, e->laser_from[1] - 30.0f);
    out[1] = fminf(e->shield_z - 45.0f, e->laser_from[2] - 18.0f);
    out[2] = fmaxf(e->shield_y + 40.0f, e->laser_from[1] + 30.0f);
    out[3] = fmaxf(e->shield_z + 45.0f, e->laser_from[2] + 18.0f);
}

/* UpdateRotNeck: Search / LookOutOver sweep between -45 and 20 (mirrored facing -Y), resting at the ends and as the
   sweep comes back through 0; StateFind spins it twice (then bFinFind: attack_ready 2). */
static void zk34_neck(Enemy *e, float dt) {
    if (e->state == EST_HERALD) {
        e->aim += ZK34_NECK_SPIN * dt;
        if (e->aim > 360.0f) {
            if (++e->propeller < 2) e->aim -= 360.0f;
            else e->aim = 0.0f, e->attack_ready = 2;  /* bFinFind */
        }
        return;
    }
    if (e->state != EST_MOVE && e->state != EST_BACK) return;
    if (e->sound_time > 0.0f) {
        e->sound_time -= dt;
        return;
    }
    const int look = e->state == EST_BACK;
    const float previous = e->aim, dir = e->roll_speed;
    const float low = e->facing > 0 ? -45.0f : -20.0f, high = e->facing > 0 ? 20.0f : 45.0f;
    e->aim += dir * (look ? ZK34_NECK_LOOK_SPEED : ZK34_NECK_SPEED) * dt;
    if (dir < 0.0f && e->aim < low) {
        e->aim = low;
        e->roll_speed = 1.0f;
        e->sound_time = ZK34_NECK_STAY_SHORT;
        e->propeller += look;
    } else if (dir > 0.0f && e->aim > high) {
        e->aim = high;
        e->roll_speed = -1.0f;
        e->sound_time = ZK34_NECK_STAY_SHORT;
        e->propeller += look;
    } else if (look && e->propeller == 2 && e->aim * previous < 0.0f) {
        e->aim = 0.0f;
        e->propeller++;
    } else if (!look && e->aim * previous < 0.0f && (e->facing > 0 ? dir < 0.0f : dir > 0.0f)) {
        e->sound_time = ZK34_NECK_STAY;
    }
}

static void update_zk34(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (bs11_zk34_falling(s, e, p, lv, g, dt)) return;
    if (!e->settled) zk34_settle(e, lv, g);
    bs11_zk34_look_back(s, e, dt);
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    const int moving = zk34_moves(e);
    zk34_neck(e, dt);
    /* UpdateRotArm: the moving guards spin their arm while searching, faster while dashing. */
    if (moving && (e->state == EST_MOVE || e->state == EST_DROP)) {
        e->roll += (float)e->facing * (e->state == EST_DROP ? ZK34_ARM_DASH : ZK34_ARM_SPEED) * dt;
        e->roll = fmodf(e->roll, 360.0f);
    }
    switch (e->state) {
    case EST_IDLE:  /* StateStay: SearchPlayer (bActive) */
        if (fabsf(p->y - e->y) <= ZK34_SEARCH_Y && fabsf(player_center_z(p) - e->z) <= ZK34_SEARCH_Z) {
            e->attack_ready = 0;
            zk34_goto(s, e, EST_MOVE_START);
        }
        break;
    case EST_MOVE_START:
        if (anim_done(s, e)) zk34_goto(s, e, e->attack_ready == 1 ? EST_BACK : EST_MOVE);
        break;
    case EST_MOVE:
        if (moving && zk34_stopped(e, lv, g)) zk34_goto(s, e, EST_BACK);
        else if (zk34_sees(e, p, lv, g)) zk34_goto(s, e, EST_HERALD);
        break;
    case EST_BACK:
        if (e->propeller > 2) zk34_goto(s, e, e->check_turn ? EST_TURN : EST_MOVE);
        else if (zk34_sees(e, p, lv, g)) zk34_goto(s, e, EST_HERALD);
        break;
    case EST_TURN:
        if ((e->resume == EST_MOVE || e->resume == EST_BACK) && zk34_sees(e, p, lv, g)) {
            zk34_goto(s, e, EST_HERALD);
            break;
        }
        if (!anim_done(s, e)) break;
        if (e->phase == 0) {  /* Turn1 done: face the other way, Turn2 */
            e->facing = -e->facing;
            e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
            e->phase = 1;
            restart_anim(s, e, EA_TURN_REV);
            break;
        }
        if (e->resume == EST_ATTACK || e->resume == EST_OMEN || e->resume == EST_HERALD || e->resume == EST_DROP)
            zk34_goto(s, e, EST_OMEN);  /* from StateCheckFireDirection */
        else zk34_goto(s, e, EST_MOVE);
        break;
    case EST_HERALD:  /* StateFind: once the neck has spun (bFinFind) */
        if (e->attack_ready != 2) break;
        e->attack_ready = 0;
        if (!moving) zk34_goto(s, e, EST_OMEN);
        else if (zk34_dash_wanted(e, p)) zk34_goto(s, e, EST_BACK_START);
        else zk34_fire_direction(s, e, p);
        break;
    case EST_WILD:  /* StateTakeShell: HitShell, then at the shooter */
        if (anim_done(s, e)) zk34_goto(s, e, moving && zk34_dash_wanted(e, p) ? EST_BACK_START : EST_OMEN);
        break;
    case EST_BACK_START:
        if (anim_done(s, e)) zk34_goto(s, e, EST_DROP);
        break;
    case EST_DROP:
        if (zk34_stopped(e, lv, g) || !zk34_dash_wanted(e, p)) {
            e->vy = 0.0f;
            zk34_fire_direction(s, e, p);
        }
        break;
    case EST_OMEN:
        if (e->phase == 0) {
            if (e->state_time < ZK34_OPEN_DELAY) break;
            e->phase = 1;
            e->attack_collision = 1;
            add_event(s, EEV_ZK34_OPEN, (int)(e - s->e), -1, e->y, e->z);
            restart_anim(s, e, EA_OMEN);
        } else if (anim_done(s, e)) zk34_goto(s, e, EST_ATTACK);
        break;
    case EST_ATTACK:  /* AttackSpanTimer -> FireBullet along FaceLR from 'Fire' */
        if ((e->wait -= dt) > 0.0f) break;
        restart_anim(s, e, EA_ATTACK);
        {
            float at[3];
            if (!enemy_socket(s, e, "Fire", at)) at[1] = e->y + 60.0f * (float)e->facing, at[2] = e->z + 100.0f;
            fire(s, e, at, 0.0f);
        }
        if (--e->shots < 1) zk34_goto(s, e, EST_RETURN);
        else e->wait = ZK34_SPAN;
        break;
    case EST_RETURN:
        if (e->phase == 0) {
            if ((e->wait -= dt) > 0.0f) break;
            e->phase = 1;
            e->attack_collision = 0;
            add_event(s, EEV_ZK34_CLOSE, (int)(e - s->e), -1, e->y, e->z);
            restart_anim(s, e, EA_RETURN);
        } else if (anim_done(s, e)) zk34_goto(s, e, EST_BACK_STOP);
        break;
    case EST_BACK_STOP:  /* StateCheckPlayer */
        if (zk34_sees(e, p, lv, g)) zk34_goto(s, e, EST_OMEN);
        else {
            e->attack_ready = 1;
            zk34_goto(s, e, EST_MOVE_START);
        }
        break;
    case EST_DAMAGE:
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            e->wait = ZK34_REPAIR;
            set_anim(s, e, EA_WEAK);
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            e->phase = 2;
            restart_anim(s, e, EA_BACK_STOP);
        } else if (e->phase == 2 && anim_done(s, e)) {
            e->attack_ready = 1;  /* back from StateRepairReturn: bGoToLookOutOver */
            zk34_goto(s, e, EST_MOVE_START);
        }
        break;
    }
    e->y += e->vy * dt;
    if (enemy_socket(s, e, "Center", e->laser_to)) {
        e->shield_y = e->laser_to[1];
        e->shield_z = e->laser_to[2];
    } else {
        e->shield_y = e->y;
        e->shield_z = e->z + 70.0f;
    }
    if (!enemy_socket(s, e, "Guard", e->laser_from)) {
        e->laser_from[1] = e->y + 40.0f * (float)e->facing;
        e->laser_from[2] = e->z + 120.0f;
    }
}

/* ---- Zk36 ---- */

#define ZK36_DIFFICULTY 0            /* GetDifficultyLevel: Normal */
#define ZK36_SEARCH_RADIUS 1000.0f   /* SearchRadius */
#define ZK36_SEARCH_STAY 0.5f        /* SearchStayTime */
#define ZK36_DETECT_WAIT 0.4f        /* StateAttack: Sleep(0.4) after Sensor_Detect */
#define ZK36_EYE_DELAY 0.1f          /* Sleep(0.1) after ThrowTomahawk, then the eye takes hits */
#define ZK36_CATCH_STAY 0.2f         /* StateCatchTomahawk: Sleep(0.2) after Zk36_Catch */
#define ZK36_EYE_HEALTH 40           /* EyeHealthMax */
#define ZK36_EYE_RADIUS 60.0f        /* MN9Shell_Zk36Eye cylinder 60 x 90, Translation (0, -240, 55) on 'Root' */
#define ZK36_EYE_HALF 90.0f
#define ZK36_EYE_UP 240.0f
#define ZK36_EYE_AHEAD 55.0f
#define ZK36_DAMAGE 4                /* body, eye and tomahawk HitAttack Damage */
#define ZK36_SHELL_Y 200.0f          /* SearchShellBox (128, 200, 200) */
#define ZK36_SHELL_Z 200.0f
static const float ZK36_SIGN_TIME[3] = {0.5f, 0.1f, 1.0f};
static const float ZK36_THROW_DISTANCE[3] = {960.0f, 720.0f, 1200.0f};
static const float ZK36_ACCEL_MOVE[3] = {1650.0f, 2250.0f, 1350.0f};
static const float ZK36_ACCEL_ANGLE[3] = {600.0f, 1200.0f, 500.0f};
/* MN9Shell_Zk36Tomahawk */
#define ZK36SAW_INIT_SPEED 1800.0f   /* InitVelocity */
#define ZK36SAW_SPEED 1300.0f        /* MoveSpeed: StateReturn's MaxSpeed */
#define ZK36SAW_ACCEL 5700.0f        /* AccelRateDefault: StateStop / StateReturn */
#define ZK36SAW_RADIUS 190.0f        /* CheckHitRadius: wall traces, Call and her shots */
#define ZK36SAW_SPIN_MAX 2700.0f     /* MaxMoveSpeedAngle / MinMoveSpeedAngle (degrees/s of roll) */
#define ZK36SAW_SPIN_MIN 1200.0f
#define ZK36SAW_RETURN_WAIT 0.2f     /* ReturnStayTime */
#define ZK36SAW_STOP_SPEED 50.0f     /* StateStop ends below this */
#define ZK36SAW_SPARK_SPAN 0.05f     /* StateHitWall: SetTimer(0.05, CreateSpark) */

/* AdjustSet: Location.Z = the floor traced from 170 above to 510 below + CollisionHeight. */
static void zk36_settle(Enemy *e, const Level *lv, const CollisionGrid *g) {
    const float floor = g ? collide_down(g, lv, e->spawn_y, e->spawn_z + 170.0f, e->spawn_z - 510.0f) : COLLIDE_NO_GROUND;
    if (COLLIDE_HIT_GROUND(floor)) e->z = floor + INFO[ENEMY_ZK36].half_height;
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    e->armor = 1;  /* CreateEye */
    e->settled = 1;
}

/* The eye shell's centre: Translation (0, -240, 55) in the 'Root' socket frame (Global_SRT: local -Y up, +Z the mesh's
   forward), i.e. 240 over its feet and 55 towards its facing. */
static void zk36_eye_centre(const Enemies *s, const Enemy *e, float out[3]) {
    float pos[3], rows[9];
    if (s->models[e->type] && enemy_socket_frame(s, e, "Root", 0, pos, rows)) {
        for (int k = 0; k < 3; k++) out[k] = pos[k] - rows[3 + k] * ZK36_EYE_UP + rows[6 + k] * ZK36_EYE_AHEAD;
        return;
    }
    out[0] = s->plane_x + e->x;
    out[1] = e->y + ZK36_EYE_AHEAD * (float)e->facing;
    out[2] = e->z - INFO[ENEMY_ZK36].half_height + ZK36_EYE_UP;
}

static void zk36_eye_box(const Enemy *e, float out[4]) {
    out[0] = e->laser_from[1] - ZK36_EYE_RADIUS;
    out[1] = e->laser_from[2] - ZK36_EYE_HALF;
    out[2] = e->laser_from[1] + ZK36_EYE_RADIUS;
    out[3] = e->laser_from[2] + ZK36_EYE_HALF;
}

/* SearchPlayer: within SearchRadius, and the direction to Call (X ignored) between 60 and 150 degrees from straight up
   on its facing side (210..300 facing -Y): 30 above the horizontal to 60 below. */
static int zk36_sees(const Enemy *e, const Player *p) {
    if (p->dead_time > 0.0f || p->hidden) return 0;
    const float dy = p->y - e->y, dz = player_center_z(p) - e->z, d2 = dy * dy + dz * dz;
    if (d2 > ZK36_SEARCH_RADIUS * ZK36_SEARCH_RADIUS || d2 < 1e-6f) return 0;
    float angle = acosf(fmaxf(-1.0f, fminf(1.0f, dz / sqrtf(d2)))) * 57.29578f;
    if (dy < 0.0f) angle = 360.0f - angle;
    return e->facing > 0 ? angle >= 60.0f && angle <= 150.0f : angle >= 210.0f && angle <= 300.0f;
}

/* SearchPlayerShellBox: one of Call's shots inside Location +- SearchShellBox, coming at it. */
static int zk36_shot_coming(const Enemy *e, const Player *p) {
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        const Shot *shot = &p->shots[k];
        if (!shot->active || player_shot_inert(shot)) continue;
        const float dy = shot->pos[1] - e->y;
        if (fabsf(dy) <= ZK36_SHELL_Y && fabsf(shot->pos[2] - e->z) <= ZK36_SHELL_Z && dy * (float)shot->dir < 0.0f)
            return 1;
    }
    return 0;
}

static Enemy *zk36_saw(Enemies *s, const Enemy *e) {
    const int k = e->satellites[0];
    return k >= 0 && k < s->count && s->e[k].alive && s->e[k].type == ENEMY_ZK36SAW && s->e[k].carry == (int)(e - s->e)
               ? &s->e[k] : NULL;
}

/* StaySeqState: Normal, AttackAfter (the tomahawk is out), EyeBreakAfter. */
static void zk36_stay_anim(Enemies *s, Enemy *e) {
    set_anim(s, e, e->propeller == 2 ? EA_WEAK : e->propeller == 1 ? EA_BACK : EA_STAY);
}

static void zk36_goto(Enemies *s, Enemy *e, int state) {
    const int i = (int)(e - s->e);
    const int previous = e->state;
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE:  /* StateStay: lights on (orange) and the sensor loop while it has its eye */
        e->attack_ready = e->shield_hit = 0;
        e->wait = ZK36_SEARCH_STAY;
        e->shell_state = e->armor ? ZK34_LIGHT_SEARCH : ZK34_LIGHT_OFF;
        zk36_stay_anim(s, e);
        break;
    case EST_ATTACK:  /* StateStay.EndState: red; StateAttack: Sensor_Detect */
        e->shell_state = previous == EST_IDLE && e->armor ? ZK34_LIGHT_FOUND : ZK34_LIGHT_OFF;
        e->wait = ZK36_DETECT_WAIT;
        add_event(s, EEV_ZK36_DETECT, i, -1, e->y, e->z);
        break;
    case EST_DAMAGE:  /* StateDamage: SoundCueTbl[5], Zk36_Sight_Damage, then EyeBreakAfter */
        e->shell_state = ZK34_LIGHT_OFF;
        add_event(s, EEV_ZK36_BREAK, i, -1, e->laser_from[1], e->laser_from[2]);
        restart_anim(s, e, EA_DAMAGE);
        break;
    case EST_BACK:  /* StateCatchTomahawk with its eye: CatchTomahawk (Axe_back), Zk36_Catch */
        e->barrier = 0;
        add_event(s, EEV_ZK36_CATCH, i, -1, e->y, e->z);
        restart_anim(s, e, EA_RETURN);
        break;
    case EST_BACK_STOP:  /* StateCatchTomahawk without it: HitTomahawk, StartDeathEffect, the death clip */
        e->barrier = 0;
        e->shell_state = ZK34_LIGHT_OFF;
        add_event(s, EEV_ZK36_HIT, i, -1, e->y, e->z);
        restart_anim(s, e, (e->variant & ZK36_FORCE_BATTLE) ? EA_LAND : EA_FALL);
        break;
    }
}

/* ThrowTomahawk -> StartMove((0, FaceLR, 0), TomahawkThrowDistance, TomahawkAccelRateMove, TomahawkAccelRateAngle). */
static void zk36_throw(Enemies *s, Enemy *e, Enemy *t) {
    if (!t) return;
    const float v0 = ZK36SAW_INIT_SPEED, a = ZK36_ACCEL_MOVE[ZK36_DIFFICULTY], d = ZK36_THROW_DISTANCE[ZK36_DIFFICULTY];
    t->facing = e->facing;
    t->base_y = t->y;
    t->base_z = t->z;
    t->target_y = t->y + d * (float)e->facing;
    /* MoveTime = (-v0 + sqrt(v0^2 - 2 a D)) / -a; the root is clamped when it brakes to a stop first. */
    const float root = v0 * v0 - 2.0f * a * d;
    t->move_speed = (v0 - sqrtf(fmaxf(0.0f, root))) / a;
    t->speed_max = v0;
    t->vy = v0 * (float)e->facing;
    t->ay = a;
    t->az = ZK36_ACCEL_ANGLE[ZK36_DIFFICULTY];
    t->roll_speed = ZK36SAW_SPIN_MAX;
    t->roll = 0.0f;
    t->charge = 0.0f;
    t->attack_ready = 0;
    t->sound_time = 0.0f;
    t->phase = ZK36SAW_MOVE;
    t->state_time = 0.0f;
    add_event(s, EEV_ZK36_THROW, (int)(e - s->e), -1, t->y, t->z);
}

/* MN9Zk36Pawn.TakeDamage (via its eye): ignored while it catches; EyeHealthMax taken with the eye still there breaks it
   (the tomahawk is told: it comes back into the body). */
static void zk36_damage(Enemies *s, Enemy *e, int damage) {
    if (e->state == EST_BACK || e->state == EST_BACK_STOP || damage <= 0) return;
    const int i = (int)(e - s->e);
    e->flash = HIT_FLASH;
    e->health -= damage;
    e->shield_hit = 1;
    add_event(s, EEV_HIT, i, -1, e->laser_from[1], e->laser_from[2]);
    if (e->health <= 0) {
        kill(s, e, EEV_EXPLODE);
        return;
    }
    if (e->armor && INFO[ENEMY_ZK36].health - e->health >= ZK36_EYE_HEALTH) {
        Enemy *t = zk36_saw(s, e);
        if (t) t->attack_ready = 1;  /* NotifyBreakEye */
        e->armor = 0;                 /* DeleteEye */
        e->barrier = 0;
        zk36_goto(s, e, EST_DAMAGE);
    }
}

/* NotifyCatch (the tomahawk's StateEnd) -> StateCatchTomahawk. */
static void zk36_catch(Enemies *s, Enemy *e) {
    if (!e->alive || (e->state != EST_ATTACK && e->state != EST_DAMAGE)) return;
    zk36_goto(s, e, e->armor ? EST_BACK : EST_BACK_STOP);
}

static void zk36_create_saw(Enemies *s, Enemy *e) {
    if (e->satellites[0] >= 0 || !s->models[ENEMY_ZK36SAW]) return;
    const int slot = enemies_spawn(s, ENEMY_ZK36SAW, e->y, e->z, e->facing, 0);
    if (slot < 0) return;
    Enemy *t = &s->e[slot];
    e->satellites[0] = slot;
    t->carry = (int)(e - s->e);
    t->appear = 0.0f;
    t->announce = 0;
    t->phase = ZK36SAW_STAY;
    t->x = e->x;
}

static void update_zk36(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) {
        zk36_settle(e, lv, g);
        zk36_goto(s, e, EST_IDLE);
    }
    zk36_create_saw(s, e);
    Enemy *t = zk36_saw(s, e);
    zk36_eye_centre(s, e, e->laser_from);
    switch (e->state) {
    case EST_IDLE:
        if (e->phase == 0 && (e->wait -= dt) <= 0.0f) {
            e->phase = 1;
            e->attack_ready = 1;  /* bIsAllowSearch */
        }
        if (!e->shield_hit && zk36_shot_coming(e, p)) e->shield_hit = 1;
        if (e->attack_ready && t && t->phase == ZK36SAW_STAY && (!e->armor || zk36_sees(e, p) || e->shield_hit))
            zk36_goto(s, e, EST_ATTACK);
        break;
    case EST_ATTACK:
        if (e->phase == 0) {  /* Sleep(0.4); lights off; Herald (Axe_Ready) */
            if ((e->wait -= dt) > 0.0f) break;
            e->shell_state = ZK34_LIGHT_OFF;
            restart_anim(s, e, EA_OMEN);
            add_event(s, EEV_ZK36_READY, (int)(e - s->e), -1, e->y, e->z);
            e->phase = 1;
        } else if (e->phase == 1) {  /* FinishAnim(Herald01); Axe_Rolling; Sleep(SignTime) over Herald02 */
            if (!anim_done(s, e)) break;
            set_anim(s, e, EA_HERALD);
            add_event(s, EEV_ZK36_ROLLING, (int)(e - s->e), -1, e->y, e->z);
            e->wait = ZK36_SIGN_TIME[ZK36_DIFFICULTY];  /* SignType 0 on Normal */
            e->phase = 2;
        } else if (e->phase == 2) {  /* Zk36_Attack, ThrowTomahawk */
            if ((e->wait -= dt) > 0.0f) break;
            restart_anim(s, e, EA_ATTACK);
            zk36_throw(s, e, t);
            e->wait = ZK36_EYE_DELAY;
            e->phase = 3;
        } else if (e->phase == 3) {  /* Sleep(0.1): the eye's collision on; FinishAnim(Attack); AttackAfter */
            if (e->wait > 0.0f && (e->wait -= dt) <= 0.0f && e->armor) e->barrier = 1;
            if (e->wait > 0.0f || !anim_done(s, e)) break;
            e->propeller = 1;
            zk36_stay_anim(s, e);
            e->phase = 4;  /* waits for NotifyCatch */
        }
        break;
    case EST_DAMAGE:
        if (e->phase == 0 && anim_done(s, e)) {
            e->propeller = 2;
            zk36_stay_anim(s, e);
            e->phase = 1;
        }
        break;
    case EST_BACK:
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            e->wait = ZK36_CATCH_STAY;
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            e->propeller = 0;
            zk36_goto(s, e, EST_IDLE);
        }
        break;
    case EST_BACK_STOP:  /* FinishAnim(Death); Died */
        if (anim_done(s, e)) {
            add_event(s, EEV_ZK36_DEAD, (int)(e - s->e), -1, e->y, e->z);
            kill(s, e, EEV_EXPLODE);
        }
        break;
    }
    /* MN9Shell_Zk36Eye.HitAttack (Damage 4, bZoneHit) while its collision is on. */
    if (e->alive && e->barrier && p->dead_time <= 0.0f && !p->hidden) {
        float eye[4], pb[4];
        zk36_eye_box(e, eye);
        player_box(p, pb);
        if (overlap(eye, pb)) player_hurt_combat(p, ZK36_DAMAGE, e->y);
    }
}

/* The 'Saw' socket frame with its RelativeRotation (roll -16384): the attached tomahawk's mesh axes. */
static int zk36_saw_socket(const Enemies *s, const Enemy *owner, float pos[3], float rows[9]) {
    float frame[9];
    if (!s->models[owner->type] || !enemy_socket_frame(s, owner, "Saw", 0, pos, frame)) return 0;
    for (int k = 0; k < 3; k++) {
        rows[k] = frame[k];
        rows[3 + k] = frame[6 + k];   /* roll -90: Y' = Z */
        rows[6 + k] = -frame[3 + k];  /*          Z' = -Y */
    }
    return 1;
}

/* MN9Shell_Zk36Tomahawk's mesh: on the socket while attached, else Rotation (0, yaw 0 / 32768 by its direction,
   roll) about its Location. Kept right-handed (a mirrored owner frame would turn it inside out). */
static int zk36_saw_model(const Enemies *s, const Enemy *t, float out[12]) {
    float rows[9];
    if (t->phase == ZK36SAW_STAY && t->carry >= 0 && t->carry < s->count && s->e[t->carry].alive) {
        float pos[3];
        if (!zk36_saw_socket(s, &s->e[t->carry], pos, rows)) return 0;
        const float det = rows[0] * (rows[4] * rows[8] - rows[5] * rows[7]) - rows[1] * (rows[3] * rows[8] - rows[5] * rows[6]) +
                          rows[2] * (rows[3] * rows[7] - rows[4] * rows[6]);
        if (det < 0.0f)
            for (int k = 0; k < 3; k++) rows[k] = -rows[k];
        for (int k = 0; k < 9; k++) out[k] = rows[k];
        for (int k = 0; k < 3; k++) out[9 + k] = pos[k];
        return 1;
    }
    const float r = t->roll * 0.017453293f, cr = cosf(r), sr = sinf(r), cy = t->facing > 0 ? 1.0f : -1.0f;
    const float m[12] = {cy, 0, 0, 0, cr * cy, -sr, 0, sr * cy, cr, s->plane_x + t->x, t->y, t->z};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* GetStickLocation: StickSaw facing -Y, StickSawR otherwise (live). */
static void zk36_stick(const Enemies *s, const Enemy *owner, float out[3]) {
    if (!s->models[owner->type] || !enemy_socket(s, owner, owner->facing < 0 ? "StickSaw" : "StickSawR", out)) {
        out[1] = owner->y;
        out[2] = owner->z;
    }
}

/* Distance along (dy, dz) to the first wall within reach of (y, z), or -1 (bisected collide_line). */
static float zk36_saw_trace(const Level *lv, const CollisionGrid *g, float y, float z, float dy, float dz, float reach) {
    if (!g || !collide_line(g, lv, y, z, y + dy * reach, z + dz * reach)) return -1.0f;
    float lo = 0.0f, hi = reach;
    for (int k = 0; k < 6; k++) {
        const float mid = 0.5f * (lo + hi);
        if (collide_line(g, lv, y, z, y + dy * mid, z + dz * mid)) hi = mid;
        else lo = mid;
    }
    return hi;
}

/* CheckHitWall: CheckHitRadius traces along MoveDirection and it rolled by +-45 / +-90 (the YZ plane), sub-stepped every
   1/60 s from Location + Velocity * t. Returns 1 on a hit; *at is the substep's start, spark the hit point + normal*10. */
static int zk36_saw_wall(const Enemy *t, const Level *lv, const CollisionGrid *g, float dt, float *at, float spark[2]) {
    static const float DIRS[5][2] = {{1, 0}, {0.70710678f, 0.70710678f}, {0.70710678f, -0.70710678f}, {0, 1}, {0, -1}};
    const float f = (float)t->facing;
    for (float step = 0.0f; step <= dt; step += 1.0f / 60.0f) {
        const float y = t->y + t->vy * step;
        for (int k = 0; k < 5; k++) {
            const float dy = DIRS[k][0] * f, dz = DIRS[k][1];
            const float d = zk36_saw_trace(lv, g, y, t->z, dy, dz, ZK36SAW_RADIUS);
            if (d < 0.0f) continue;
            *at = y;
            spark[0] = y + dy * (d - 10.0f);
            spark[1] = t->z + dz * (d - 10.0f);
            return 1;
        }
        if (dt <= 0.0f) break;
    }
    return 0;
}

static void update_zk36_saw(Enemies *s, Enemy *t, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (t->carry < 0 || t->carry >= s->count || !s->e[t->carry].alive || s->e[t->carry].type != ENEMY_ZK36) {
        t->alive = t->active = 0;
        return;
    }
    Enemy *o = &s->e[t->carry];
    const int owner = t->carry;
    if (t->phase == ZK36SAW_STAY) {  /* SetBase on 'Saw' */
        float pos[3];
        if (s->models[o->type] && enemy_socket(s, o, "Saw", pos)) {
            t->y = pos[1];
            t->z = pos[2];
        } else {
            t->y = o->y;
            t->z = o->z + 80.0f;
        }
        t->x = o->x;
        t->vy = 0.0f;
        return;
    }
    if (t->phase == ZK36SAW_STUCK) {  /* HitTomahawk: SetBase on 'Saw' where it hit */
        float pos[3];
        if (s->models[o->type] && enemy_socket(s, o, "Saw", pos)) {
            t->y = pos[1] + t->app_from[1];
            t->z = pos[2] + t->app_from[2];
        }
        return;
    }
    /* UpdateAngle */
    t->roll_speed = fmaxf(ZK36SAW_SPIN_MIN, t->roll_speed - t->az * dt);
    t->roll = fmodf(t->roll + t->roll_speed * dt * (float)t->facing, 360.0f);
    float at = t->y, spark[2];
    const int wall = t->phase != ZK36SAW_HIT_WALL && zk36_saw_wall(t, lv, g, dt, &at, spark);
    int end = 0;
    switch (t->phase) {
    case ZK36SAW_MOVE:
        t->charge += dt;  /* ProgressTime */
        if (wall) {  /* SetLocation(the substep's start) -> StateHitWall */
            t->y = at;
            t->vy = 0.0f;
            t->phase = ZK36SAW_HIT_WALL;
            t->wait = fmaxf(0.0f, t->move_speed - t->charge);
            t->sound_time = 0.0f;
            add_event(s, EEV_ZK36_SPARK, owner, -1, spark[0], spark[1]);
            break;
        }
        t->speed_max -= t->ay * dt;
        t->y += (float)t->facing * fmaxf(0.0f, t->speed_max) * dt;
        if (t->speed_max < 0.0f || (t->y - t->target_y) * (float)t->facing >= 0.0f) {
            if ((t->y - t->target_y) * (float)t->facing >= 0.0f) t->y = t->target_y;
            t->vy = (float)t->facing * fmaxf(0.0f, t->speed_max);
            t->phase = ZK36SAW_STOP;
        } else
            t->vy = (float)t->facing * t->speed_max;
        break;
    case ZK36SAW_STOP: {  /* AccelRate 5700 against its motion until under 50 */
        const float speed = fmaxf(0.0f, fabsf(t->vy) - ZK36SAW_ACCEL * dt);
        t->vy = (float)t->facing * speed;
        t->y += t->vy * dt;
        if (speed < ZK36SAW_STOP_SPEED) {
            t->vy = 0.0f;
            t->phase = ZK36SAW_RETURN_STAY;
            t->wait = ZK36SAW_RETURN_WAIT;
        }
        break;
    }
    case ZK36SAW_RETURN_STAY:
    case ZK36SAW_HIT_WALL:
        if (t->phase == ZK36SAW_HIT_WALL && (t->sound_time -= dt) <= 0.0f) {  /* CreateSpark */
            t->sound_time += ZK36SAW_SPARK_SPAN;
            float hit[2];
            float dummy = t->y;
            if (zk36_saw_wall(t, lv, g, 0.0f, &dummy, hit)) add_event(s, EEV_ZK36_SPARK, owner, -1, hit[0], hit[1]);
        }
        if ((t->wait -= dt) <= 0.0f) {  /* StateReturn: MoveDirection.Y *= -1 */
            t->facing = -t->facing;
            t->speed_max = 0.0f;
            t->phase = ZK36SAW_RETURN;
        }
        break;
    case ZK36SAW_RETURN: {
        t->speed_max = fminf(ZK36SAW_SPEED, t->speed_max + ZK36SAW_ACCEL * dt);
        t->vy = (float)t->facing * t->speed_max;
        t->y += t->vy * dt;
        float stick[3] = {0.0f, t->base_y, t->base_z};
        if (t->attack_ready) zk36_stick(s, o, stick);  /* bIsParentBreakEye: into the body */
        if ((t->y - stick[1]) * (float)t->facing >= 0.0f) {
            t->y = stick[1];
            end = 1;
        }
        break;
    }
    }
    if (wall && t->phase != ZK36SAW_MOVE && t->phase != ZK36SAW_HIT_WALL && (t->sound_time -= dt) <= 0.0f) {
        t->sound_time = ZK36SAW_SPARK_SPAN;  /* wall contact out of StateMove only sparks */
        add_event(s, EEV_ZK36_SPARK, owner, -1, spark[0], spark[1]);
    }
    if (end) {  /* StateEnd: NoticeCatch, back to StateStay (or stuck in a body without its eye) */
        t->vy = 0.0f;
        if (t->attack_ready) {
            float pos[3];
            t->phase = ZK36SAW_STUCK;
            if (s->models[o->type] && enemy_socket(s, o, "Saw", pos)) {
                t->app_from[1] = t->y - pos[1];
                t->app_from[2] = t->z - pos[2];
            }
        } else
            t->phase = ZK36SAW_STAY;
        zk36_catch(s, o);
        return;
    }
    /* CheckHitPlayerSphere: any of eight points of Call's cylinder within CheckHitRadius, in sight. */
    if (p->dead_time <= 0.0f && !p->hidden) {
        float pb[4];
        player_box(p, pb);
        const float cy = 0.5f * (pb[0] + pb[2]), cz = 0.5f * (pb[1] + pb[3]);
        const float pts[8][2] = {{pb[0], pb[1]}, {pb[0], cz}, {pb[0], pb[3]}, {pb[2], pb[1]},
                                 {pb[2], cz},    {pb[2], pb[3]}, {cy, pb[1]}, {cy, pb[3]}};
        for (int k = 0; k < 8; k++) {
            const float dy = pts[k][0] - t->y, dz = pts[k][1] - t->z;
            if (dy * dy + dz * dz > ZK36SAW_RADIUS * ZK36SAW_RADIUS) continue;
            if (g && collide_line(g, lv, t->y, t->z, pts[k][0], pts[k][1])) continue;
            player_hurt_combat(p, ZK36_DAMAGE, t->y);
            break;
        }
    }
}

/* ---- Zk35 ---- */

#define ZK35_DIFFICULTY 0
#define ZK35_ENTRANCE_VZ 1000.0f      /* EntranceJumpSpeedZ */
#define ZK35_ENTRANCE_VY 60.0f        /* EntranceJumpSpeedY */
#define ZK35_ENTRANCE_SPEED 1000.0f   /* EntranceMoveSpeed (MaxSpeed) */
#define ZK35_ENTRANCE_ACCEL 1000.0f   /* EntranceDefaultAccel */
static const float ZK35_STAY_TIME[3] = {0.5f, 0.2f, 0.2f};
static const float ZK35_AFTER_SET[3] = {0.4f, 0.2f, 0.2f};
static const float ZK35_APPROACH_SPEED[3] = {2000.0f, 3000.0f, 3000.0f};
#define ZK35_PRE_APPROACH 0.06f       /* PreApproachWaitTime */
#define ZK35_APPROACH_TIME 0.2f       /* ApproachTime */
#define ZK35_APPROACH_ACCEL 1000.0f   /* ApproachDefaultAccel */
#define ZK35_KNOCK_SPEED 4000.0f      /* KnockBackSpeed (AccelRate and MaxSpeed) */
#define ZK35_FRICTION 18.0f           /* CustomFriction: braking 2 * Friction * Velocity per second (Accel 0) */
#define ZK35_BOMB_TIME 10.0f          /* BombTime (at least 2.1) */
#define ZK35_OMEN_TIME 8.0f           /* BombOmenTimer: BombTime - 2 */
#define ZK35_BLAST_DELAY 0.1f         /* DoHitDamageStayTime */
#define ZK35_BLAST_TIME 0.45f         /* EnableExplosionAreaTime */
#define ZK35_BLAST_RADIUS 300.0f      /* ExplosionSize */
#define ZK35_BLAST_DAMAGE 2           /* ExplosionDamage */
#define ZK35_TOUCH_DAMAGE 2           /* pawn, bomb and hand HitAttack Damage */
#define ZK35_SHELL_RADIUS 20.0f       /* bomb / hand cylinders 20 x 20 */
#define ZK35_WIRE_SPEED 1000.0f       /* AfterBombJumpSpeedX / Z, AfterBombMoveSpeed, AfterBombDefaultAccel */
#define ZK35_WIRE_VY 600.0f           /* AfterBombJumpSpeedY */
#define ZK35_WIRE_STAY 2.0f           /* StateWireDown: Sleep(2), ForceDied */

/* Its AnimActionState and the Bomb_AnimTree's clip with it. */
static void zk35_anim(Enemies *s, Enemy *e, int anim, int restart) {
    if (restart) restart_anim(s, e, anim);
    else set_anim(s, e, anim);
    const int clip = s->zk35_bomb[anim];
    if (clip >= 0 && (restart || e->overlay.clip != clip)) e->overlay = (AnimLayer){clip, 0.0f, anim == EA_BACK};
}

/* Bomb ('Bomb') and hand ('Hold') positions this frame. */
static void zk35_parts(const Enemies *s, Enemy *e) {
    const float feet = e->z - INFO[ENEMY_ZK35].half_height;
    if (!s->models[e->type] || !enemy_socket(s, e, "Bomb", e->laser_to)) {
        e->laser_to[1] = e->y;
        e->laser_to[2] = feet + 36.0f;
    }
    if (!s->models[e->type] || !enemy_socket(s, e, "Hold", e->laser_from)) {
        e->laser_from[1] = e->y + 30.0f * (float)e->facing;
        e->laser_from[2] = feet + 180.0f;
    }
}

static void zk35_physics(Enemy *e, const Level *lv, const CollisionGrid *g, float dt) {
    const float h = INFO[ENEMY_ZK35].half_height, feet = e->z - h;
    if (e->vy != 0.0f && g && move_side(e, lv, g, feet + 8.0f, e->z + h, e->vy * dt, 0.0f)) e->vy = 0.0f;
    e->vz = fmaxf(e->vz + GRAVITY * dt, -MAX_FALL);
    const float drop = e->vz * dt;
    if (!g) {
        e->z += drop;
        return;
    }
    if (drop > 0.0f) {
        const float ceiling = ceiling_over(e, lv, g, e->z + h, e->z + h + drop);
        if (COLLIDE_HIT_CEILING(ceiling)) {
            e->z = fminf(e->z, ceiling - h);
            e->vz = 0.0f;
        } else
            e->z += drop;
        e->grounded = 0;
        return;
    }
    const float ground = collide_down(g, lv, e->y, feet + 16.0f, feet + drop - (e->grounded ? 16.0f : 0.0f) - 0.5f);
    if (COLLIDE_HIT_GROUND(ground)) {
        e->z = ground + h;
        e->vz = 0.0f;
        e->grounded = 1;
    } else {
        e->z += drop;
        e->grounded = 0;
    }
}

/* Walking with Acceleration 0: CustomFriction brakes it. */
static void zk35_brake(Enemy *e, float dt) {
    e->vy *= fmaxf(0.0f, 1.0f - 2.0f * ZK35_FRICTION * dt);
    if (fabsf(e->vy) < 1.0f) e->vy = 0.0f;
}

/* Velocity += Acceleration * dt within MaxSpeed (along Y). */
static void zk35_accelerate(Enemy *e, float accel, float max_speed, float dt) {
    e->vy = fmaxf(-max_speed, fminf(max_speed, e->vy + accel * dt));
}

static void zk35_face(Enemy *e, int facing) {
    e->facing = facing;
    e->yaw = facing > 0 ? 0.0f : 3.14159265f;
}

static void zk35_goto(Enemies *s, Enemy *e, int state) {
    const int previous = e->state;
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE:  /* StateStay: MaxSpeed 0 */
        e->wait = ZK35_STAY_TIME[ZK35_DIFFICULTY];
        zk35_anim(s, e, EA_STAY, 0);
        break;
    case EST_APPEAR_END:  /* StateEntranceLanding: smoke at its feet */
        e->vy = 0.0f;
        add_event(s, EEV_ZK35_SMOKE, (int)(e - s->e), -1, e->y, e->z - INFO[ENEMY_ZK35].half_height);
        zk35_anim(s, e, EA_LAND, 1);
        break;
    case EST_HERALD:  /* StateApproachHerald */
        e->check_turn = 1;
        zk35_anim(s, e, EA_OMEN, 1);
        break;
    case EST_ATTACK:  /* StateApproachMove: the hand becomes bProjTarget; bite */
        add_event(s, EEV_ZK35_BITE, (int)(e - s->e), -1, e->laser_from[1], e->laser_from[2]);
        e->wait = ZK35_PRE_APPROACH;
        zk35_anim(s, e, EA_ATTACK, 1);
        break;
    case EST_RETURN:  /* The hand stays targetable through recovery only if the lunge started. */
        e->check_turn = previous == EST_ATTACK;
        zk35_anim(s, e, EA_RETURN, 1);
        break;
    case EST_DAMAGE:  /* StateKnockBack: Velocity 0, AccelRate / MaxSpeed KnockBackSpeed */
        e->vy = 0.0f;
        zk35_anim(s, e, EA_DAMAGE, 1);
        break;
    case EST_WILD:  /* StateWireUp: the hand goes; off towards the camera */
        e->ay = -ZK35_WIRE_SPEED;
        e->vy = ZK35_WIRE_VY * (float)e->facing;
        e->vz = ZK35_WIRE_SPEED;
        e->grounded = 0;
        /* SetBodyRotation: rotator of (1000, -600 FaceLR, 0), Yaw +-16384; less the mesh's RotOrigin. */
        e->yaw = atan2f(-ZK35_WIRE_VY * (float)e->facing, ZK35_WIRE_SPEED) + (e->facing > 0 ? 1.5707963f : -1.5707963f) -
                 1.5707963f;
        if (e->yaw < 0.0f && e->facing < 0) e->yaw += 6.2831853f;
        zk35_anim(s, e, EA_WILD, 1);
        break;
    case EST_FALL:  /* StateWireDown: WireTop then WireDown, Sleep(2) */
        e->wait = ZK35_WIRE_STAY;
        zk35_anim(s, e, EA_FALL, 1);
        break;
    }
}

/* MN9Shell_Zk35Bomb.HitShieldRefract -> CheckDamageDirection(shot velocity) -> StatePreKnockBack / StateKnockBack. */
static void zk35_knock_back(Enemies *s, Enemy *e, int shot_dir) {
    if (!e->alive || !e->head || e->state == EST_WILD || e->state == EST_FALL) return;
    zk35_face(e, shot_dir > 0 ? -1 : 1);
    e->damage_dir = shot_dir > 0 ? 1 : -1;
    zk35_goto(s, e, EST_DAMAGE);
}

/* StartBomb: the bomb is gone (ExplosionLocation, zk35_Explosion, MN9_SE_bomb_Cue), HurtRadius after the delay. */
static void zk35_bomb(Enemies *s, Enemy *e) {
    memcpy(e->barrier_from, e->laser_to, sizeof(e->barrier_from));
    e->head = 0;
    e->shell_state = 0;
    e->cool = ZK35_BLAST_DELAY;
    e->shell_time = 0.0f;
    add_event(s, EEV_ZK35_BOMB, (int)(e - s->e), -1, e->barrier_from[1], e->barrier_from[2]);
    zk35_goto(s, e, EST_WILD);
}

/* PostBeginPlay (SetBomb, SetHand) and StateEntranceJumpUp (auto): face Call, jump; the bomb timers start. */
static void zk35_init(Enemies *s, Enemy *e, const Player *p) {
    e->settled = 1;
    e->head = 1;
    e->charge = 0.0f;
    e->shell_state = 0;
    e->cool = e->shell_time = 0.0f;
    e->ay = 0.0f;
    zk35_face(e, p->y > e->y ? 1 : -1);
    if (e->variant & ZK35_NO_CONTAINER) {  /* no container to jump out of */
        e->grounded = 0;
        zk35_goto(s, e, EST_IDLE);
        return;
    }
    set_state(e, EST_APPEAR_UP);
    e->phase = 0;
    e->vy = ZK35_ENTRANCE_VY * (float)e->facing;
    e->vz = ZK35_ENTRANCE_VZ;
    e->grounded = 0;
    zk35_anim(s, e, EA_MOVE_START, 1);
    e->from = e->to;
}

static int zk35_shields_up(const Enemy *e) {
    return e->type == ENEMY_ZK35 && e->alive && e->settled && e->head && e->state != EST_WILD && e->state != EST_FALL;
}

static int zk35_blasting(const Enemy *e) { return e->type == ENEMY_ZK35 && e->alive && e->shell_time > 0.0f; }

static void update_zk35(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e);
    if (!e->settled) zk35_init(s, e, p);
    /* BombOmenTimer / BombTimer, from the entrance jump */
    if (e->head) {
        e->charge += dt;
        if (!e->shell_state && e->charge >= ZK35_OMEN_TIME) e->shell_state = 1;
        if (e->charge >= ZK35_BOMB_TIME) zk35_bomb(s, e);
    }
    /* DoHitDamageStayTimer -> bEnableExplosionArea for EnableExplosionAreaTime */
    if (e->cool > 0.0f && (e->cool -= dt) <= 0.0f) e->shell_time = ZK35_BLAST_TIME;
    else if (e->shell_time > 0.0f) e->shell_time = fmaxf(0.0f, e->shell_time - dt);
    zk35_parts(s, e);
    const float f = (float)e->facing;
    switch (e->state) {
    case EST_APPEAR_UP:  /* EntranceJumpUp, then (Velocity.Z < 1) EntranceJumpDown until Landed */
        zk35_accelerate(e, ZK35_ENTRANCE_ACCEL * f, ZK35_ENTRANCE_SPEED, dt);
        zk35_physics(e, lv, g, dt);
        if (e->phase == 0 && e->vz < 1.0f) {
            e->phase = 1;
            zk35_anim(s, e, EA_TURN, 1);
        } else if (e->phase == 1 && anim_done(s, e)) {
            e->phase = 2;
            zk35_anim(s, e, EA_TURN_REV, 1);
        }
        if (e->phase > 0 && e->grounded) zk35_goto(s, e, EST_APPEAR_END);
        break;
    case EST_APPEAR_END:
        zk35_physics(e, lv, g, dt);
        if (anim_done(s, e)) zk35_goto(s, e, EST_IDLE);
        break;
    case EST_IDLE:
        e->vy = 0.0f;
        zk35_physics(e, lv, g, dt);
        if ((e->wait -= dt) <= 0.0f && e->grounded) zk35_goto(s, e, EST_HERALD);
        break;
    case EST_HERALD:
        zk35_brake(e, dt);
        zk35_physics(e, lv, g, dt);
        if (e->check_turn) {  /* once: turn round if Call is behind */
            e->check_turn = 0;
            if ((p->y - e->y) * f < 0.0f) zk35_face(e, -e->facing);
        }
        if (e->phase == 0 && anim_done(s, e)) {  /* bite_ready, ApproachSetLoop for AfterSetWaitTime */
            add_event(s, EEV_ZK35_READY, i, -1, e->y, e->z);
            zk35_anim(s, e, EA_BACK, 1);
            e->wait = ZK35_AFTER_SET[ZK35_DIFFICULTY];
            e->phase = 1;
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            zk35_anim(s, e, EA_HERALD, 1);
            e->phase = 2;
        } else if (e->phase == 2 && anim_done(s, e)) {
            zk35_goto(s, e, EST_ATTACK);
            break;
        }
        goto block_check;
    case EST_ATTACK:
        if (e->phase == 0) {  /* PreApproachWaitTime, then Setmoveinfo */
            zk35_brake(e, dt);
            if ((e->wait -= dt) <= 0.0f) {
                e->vy = ZK35_APPROACH_SPEED[ZK35_DIFFICULTY] * f;
                e->wait = ZK35_APPROACH_TIME;
                e->phase = 1;
            }
        } else {
            /* CheckUnderFeet: 50 down from Location +-20 */
            const int footing = !g || COLLIDE_HIT_GROUND(collide_down(g, lv, e->y - 20.0f, e->z, e->z - 50.0f)) ||
                                COLLIDE_HIT_GROUND(collide_down(g, lv, e->y + 20.0f, e->z, e->z - 50.0f));
            if (!footing) {
                zk35_goto(s, e, EST_RETURN);
                break;
            }
            zk35_accelerate(e, ZK35_APPROACH_ACCEL * f, ZK35_APPROACH_SPEED[ZK35_DIFFICULTY], dt);
            if ((e->wait -= dt) <= 0.0f) {
                zk35_physics(e, lv, g, dt);
                zk35_goto(s, e, EST_RETURN);
                break;
            }
        }
        zk35_physics(e, lv, g, dt);
    block_check:
        /* MN9Shell_Zk35Barrier.CheckBlock: 60 ahead and 60 at 45 degrees down-ahead of the hand */
        if (g && (collide_line(g, lv, e->laser_from[1], e->laser_from[2], e->laser_from[1] + 60.0f * f, e->laser_from[2]) ||
                  collide_line(g, lv, e->laser_from[1], e->laser_from[2], e->laser_from[1] + 42.426f * f,
                               e->laser_from[2] - 42.426f)))
            zk35_goto(s, e, EST_RETURN);
        break;
    case EST_RETURN:  /* falling: Velocity.Y *= 0.9 per tick; else braking */
        if (e->grounded) zk35_brake(e, dt);
        else e->vy *= powf(0.9f, dt * 60.0f);
        zk35_physics(e, lv, g, dt);
        if (anim_done(s, e)) zk35_goto(s, e, EST_IDLE);
        break;
    case EST_DAMAGE:  /* phase 0 KnockBack: Accel.Y = KnockBackSpeed * DamageDirection; then KnockBackReturn */
        if (e->phase == 0) zk35_accelerate(e, ZK35_KNOCK_SPEED * (float)e->damage_dir, ZK35_KNOCK_SPEED, dt);
        else zk35_brake(e, dt);
        {
            const int was_grounded = e->grounded;
            zk35_physics(e, lv, g, dt);
            if (!was_grounded && e->grounded)  /* Landed: smoke */
                add_event(s, EEV_ZK35_SMOKE, i, -1, e->y, e->z - INFO[ENEMY_ZK35].half_height);
        }
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            zk35_anim(s, e, EA_BACK_STOP, 1);
        } else if (e->phase == 1 && anim_done(s, e))
            zk35_goto(s, e, EST_IDLE);
        break;
    case EST_WILD:  /* Accel (-1000, 1000 FaceLR, 0); Velocity.Z < 1: StateWireDown */
    case EST_FALL:
        e->ay = fmaxf(-ZK35_WIRE_SPEED * 3.0f, e->ay - ZK35_WIRE_SPEED * dt);
        e->vy += ZK35_WIRE_SPEED * f * dt;
        e->vz = fmaxf(e->vz + GRAVITY * dt, -MAX_FALL);
        e->x += e->ay * dt;
        e->y += e->vy * dt;
        e->z += e->vz * dt;
        if (e->state == EST_WILD && e->vz < 1.0f) zk35_goto(s, e, EST_FALL);
        else if (e->state == EST_FALL) {
            if (e->phase == 0 && anim_done(s, e)) {
                e->phase = 1;
                zk35_anim(s, e, EA_DROP, 1);
            }
            if ((e->wait -= dt) <= 0.0f) {  /* ForceDied: no killer, no score */
                add_event(s, EEV_ZK35_GONE, i, -1, e->y, e->z);
                e->alive = e->active = 0;
                return;
            }
        }
        break;
    }
    /* HitAttack Damage 2 (bZoneHit) of the pawn, its bomb and its hand */
    if (e->head && e->state != EST_WILD && e->state != EST_FALL && p->dead_time <= 0.0f && !p->hidden) {
        float pb[4];
        player_box(p, pb);
        const float r = ZK35_SHELL_RADIUS;
        const float boxes[3][4] = {{e->y - r, e->z - r, e->y + r, e->z + r},
                                   {e->laser_to[1] - r, e->laser_to[2] - r, e->laser_to[1] + r, e->laser_to[2] + r},
                                   {e->laser_from[1] - r, e->laser_from[2] - r, e->laser_from[1] + r, e->laser_from[2] + r}};
        for (int k = 0; k < 3; k++)
            if (overlap(boxes[k], pb)) {
                player_hurt_combat(p, ZK35_TOUCH_DAMAGE, e->y);
                break;
            }
    }
    /* HurtRadius(ExplosionDamage, ExplosionSize) every tick while the area is on */
    if (zk35_blasting(e) && p->dead_time <= 0.0f && !p->hidden) {
        const float dy = p->y - e->barrier_from[1], dz = player_center_z(p) - e->barrier_from[2];
        if (dy * dy + dz * dz <= ZK35_BLAST_RADIUS * ZK35_BLAST_RADIUS) player_hurt_combat(p, ZK35_BLAST_DAMAGE, e->barrier_from[1]);
    }
}

int enemies_zk35_container(Enemies *s, float y, float z, const Player *p) {
    const int i = enemies_spawn_plain(s, ENEMY_ZK35, y, z, p->y > y ? 1 : -1, p);
    if (i < 0) return -1;
    zk35_init(s, &s->e[i], p);
    return i;
}

/* ---- Prison shields: the Zk36 body, its flying tomahawk, the Zk35's bomb and (lunging) hand ---- */

static int zk36_shields_up(const Enemy *e) {
    return (e->type == ENEMY_ZK36 && e->alive && e->settled && e->state != EST_BACK_STOP) || enemy_zk36_saw_out(e);
}

enum { PRISON_SHIELD_NONE, PRISON_SHIELD_BODY, PRISON_SHIELD_HAND };

/* The tomahawk checks shot centres within its radius. For Zk35, retain the first shield hit so only a bomb hit pushes it. */
static int zk36_shield_box(const Enemy *e, const Shot *shot, float b[4]) {
    if (e->type == ENEMY_ZK36) {
        box(e, b);
        return PRISON_SHIELD_BODY;
    }
    if (e->type == ENEMY_ZK36SAW) {
        const float dz = shot->pos[2] - e->z, h2 = ZK36SAW_RADIUS * ZK36SAW_RADIUS - dz * dz;
        if (h2 <= 0.0f) return PRISON_SHIELD_NONE;
        const float extent = enemy_shot_extent(shot);
        const float half = sqrtf(h2) - extent;
        if (half <= 0.0f) return PRISON_SHIELD_NONE;
        b[0] = e->y - half;
        b[2] = e->y + half;
        b[1] = e->z - ZK36SAW_RADIUS + extent;
        b[3] = e->z + ZK36SAW_RADIUS - extent;
        return PRISON_SHIELD_BODY;
    }
    const float r = ZK35_SHELL_RADIUS;
    const float bomb[4] = {e->laser_to[1] - r, e->laser_to[2] - r, e->laser_to[1] + r, e->laser_to[2] + r};
    memcpy(b, bomb, sizeof(bomb));
    if (e->state == EST_ATTACK || (e->state == EST_RETURN && e->check_turn)) {
        const float hand[4] = {e->laser_from[1] - r, e->laser_from[2] - r, e->laser_from[1] + r, e->laser_from[2] + r};
        const float to_bomb = sweep_distance(shot, bomb), to_hand = sweep_distance(shot, hand);
        if (to_hand >= 0.0f && (to_bomb < 0.0f || to_hand < to_bomb)) {
            memcpy(b, hand, sizeof(hand));
            return PRISON_SHIELD_HAND;
        }
    }
    return PRISON_SHIELD_BODY;
}

/* MN9HitInfo_Shield (bRefractablel): the shot glances off; on the Zk35's bomb it knocks the Zk35 back. */
static void prison_shield_hit(Enemies *s, Player *p, Enemy *e, int k, float hit_y, int part) {
    Shot *shot = &p->shots[k];
    const int dir = shot->dir;
    const float span = shot->pos[1] - shot->previous_y;
    if (fabsf(span) > 1e-3f) shot->pos[2] = shot->previous_z + (shot->pos[2] - shot->previous_z) * (hit_y - shot->previous_y) / span;
    shot->pos[1] = hit_y;
    const float hit_z = shot->pos[2];
    const float centre = e->type == ENEMY_ZK34 ? e->shield_y : e->type != ENEMY_ZK35 ? e->y :
                         part == PRISON_SHIELD_HAND ? e->laser_from[1] : e->laser_to[1];
    if (!player_shot_shield(p, k, centre)) block_shot(p, k, hit_y);
    add_event(s, EEV_SHIELD, (int)(e - s->e), -1, hit_y, hit_z);
    if (e->type == ENEMY_ZK34) zk34_alert(s, e, p);
    if (e->type == ENEMY_ZK35 && part == PRISON_SHIELD_BODY) zk35_knock_back(s, e, dir);
}

/* ---- K9's calls: MN9Bs11CallZk06PawnBase carriers and their Zk34 / Zk35 freight ---- */

#define BS11_CALL_DROP_HEIGHT 700.0f  /* DropHeight: it descends this far below where it was created */
#define BS11_CALL_IN_PLAYER 2.0f      /* MaxInPlayerTime */
#define BS11_CALL_SPEED 600.0f        /* MoveSpeedMax */
#define BS11_CALL_MOVE_TIME 4.8f      /* MaxMoveTime = CallEnemyTime * .8 */
#define BS11_CALL_BOX_Y 150.0f        /* CheckPlayerSizeContainer (100, 150, 300) under it */
#define BS11_CALL_BOX_Z 300.0f
#define BS11_CALL_WALL 150.0f         /* CheckMoveWall: radius + 150 ahead */

static int zk06_bs11(const Enemy *e) { return e->type == ENEMY_ZK06 && (e->variant & ZK06_BS11_CARRIER); }

/* The wooden container uses the carrier's 'Box' socket as its origin. */
static void bs11_freight_follow(Enemies *s, Enemy *c) {
    if (c->carry < 0 || c->carry >= s->count) return;
    Enemy *f = &s->e[c->carry];
    if (!f->alive || f->carry != (int)(c - s->e)) {
        c->carry = -1;
        return;
    }
    float at[3];
    if (!enemy_socket(s, c, "Box", at)) at[1] = c->y, at[2] = c->z - INFO[ENEMY_ZK06].half_height;
    f->x = c->x;
    f->y = at[1];
    f->z = at[2] + INFO[ENEMY_BOX].half_height;
    f->facing = c->facing;
    f->yaw = f->facing > 0 ? 0.0f : 3.14159265f;
}

/* StateFallingForBossBattle: once its 135-unit floor probe hits, Zk34 lands and stands facing Call. */
static int bs11_zk34_falling(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (e->state != EST_CARRIED) return 0;
    e->vz = fmaxf(e->vz + GRAVITY * dt, -MAX_FALL);
    const float drop = e->vz * dt;
    const float ground = g ? collide_down(g, lv, e->y, e->z + .01f, e->z + fminf(drop, -135.0f)) : COLLIDE_NO_GROUND;
    if (!COLLIDE_HIT_GROUND(ground)) {
        e->z += drop;
        return 1;
    }
    e->vz = 0.0f;
    e->z = ground + 5.0f;
    e->base_y = e->y;
    e->base_z = e->z;
    e->facing = p->y >= e->y ? 1 : -1;
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    e->settled = 1;
    zk34_goto(s, e, EST_IDLE);
    return 0;
}

/* Zk34_BossBattle's LookBackTimer: while searching it turns round now and then. */
static void bs11_zk34_look_back(Enemies *s, Enemy *e, float dt) {
    if ((e->variant & 7) != ZK34_BOSS_BATTLE || e->state != EST_MOVE) return;
    if ((e->charge -= dt) > 0.0f) return;
    s->rng = s->rng * 1103515245u + 12345u;
    if ((s->rng >> 16 & 1u) == 0) zk34_goto(s, e, EST_TURN);
    else e->charge += 3.0f;
}

int enemies_bs11_call(Enemies *s, int zk35, float y, float z, const Player *p) {
    const int type = zk35 ? ENEMY_ZK35 : ENEMY_ZK34;
    if (!s->models[ENEMY_ZK06] || !s->models[ENEMY_BOX] || !s->models[type]) return -1;
    const int facing = p->y >= y ? 1 : -1;
    const int c = enemies_spawn(s, ENEMY_ZK06, y, z, facing, 0);
    if (c < 0) return -1;
    const int f = enemies_spawn(s, ENEMY_BOX, y, z, facing, 0);
    Enemy *e = &s->e[c];
    e->announce = 0;
    e->appear = 0.0f;
    if (f < 0) {
        e->alive = 0;
        return -1;
    }
    Enemy *freight = &s->e[f];
    freight->announce = 0;
    freight->appear = 0.0f;
    freight->variant = zk35 ? BS11_CRATE_ZK35 : BS11_CRATE_ZK34;
    freight->state = EST_CARRIED;
    freight->carry = c;
    freight->settled = 0;
    e->variant = ZK06_BS11_CARRIER;
    e->carry = f;
    e->base_y = y;
    e->base_z = z;
    e->no_weak_state = 1;
    e->cooldown = e->charge = 0.0f;
    set_state(e, EST_IDLE);
    e->anim = -1;
    set_anim(s, e, EA_STAY);
    e->from = e->to;
    bs11_freight_follow(s, e);
    return c;
}

static void bs11_open_crate(Enemies *s, const Enemy *b) {
    const int zk35 = b->variant == BS11_CRATE_ZK35;
    const float z = b->z - INFO[ENEMY_BOX].half_height + (zk35 ? 90.0f : 0.0f);
    const int i = enemies_spawn(s, zk35 ? ENEMY_ZK35 : ENEMY_ZK34, b->y, z, b->facing, 0);
    if (i < 0) return;
    Enemy *e = &s->e[i];
    e->variant = zk35 ? ZK35_BOSS_BATTLE : ZK34_BOSS_BATTLE;
    e->announce = 0;
    e->appear = 0;
    e->settled = 0;
    if (!zk35) {
        set_state(e, EST_CARRIED);  /* FallingForBossBattle, not yet available to K9 or regular enemy contact. */
        set_anim(s, e, EA_STAY);
    }
}

static void bs11_carrier_start_drop(Enemies *s, Enemy *e) {
    set_state(e, EST_DROP);
    e->vy = e->vz = e->ay = e->az = 0.0f;
    e->phase = 0;
    restart_anim(s, e, EA_DROP_OMEN);
    e->anim_rate = ZK06_ACTION_RATE;
}

/* StateStay -> StateMove (down DropHeight, along its facing at MoveSpeedMax, turning at walls and once past Call)
   -> StateDrop (Call under it MaxInPlayerTime, or MaxMoveTime up) -> StateLeave (up and away). */
static void update_bs11_carrier(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const EnemyInfo *info = &INFO[ENEMY_ZK06];
    const int done = anim_done(s, e), i = (int)(e - s->e);
    const float f = (float)e->facing;
    if ((e->sound_time -= dt) <= 0.0f) {
        add_event(s, EEV_PROPELLER, i, -1, e->y, e->z);
        e->sound_time += ZK06_PROPELLER_SOUND;
    }
    switch (e->state) {
    case EST_IDLE:
        e->vy = e->vz = e->ay = e->az = 0.0f;
        set_state(e, EST_MOVE);
        set_anim(s, e, EA_MOVE);
        e->speed_max = BS11_CALL_SPEED;
        break;
    case EST_MOVE:
    case EST_TURN: {
        e->cooldown += dt;
        e->az = e->z > e->base_z - BS11_CALL_DROP_HEIGHT ? -ZK06_ACCEL : 0.0f;
        if (e->az == 0.0f) e->vz = 0.0f;
        const float pz = player_center_z(p);
        if (p->dead_time <= 0.0f && fabsf(p->y - e->y) < BS11_CALL_BOX_Y && pz < e->z && pz > e->z - 2.0f * BS11_CALL_BOX_Z)
            e->charge += dt;
        if (e->charge >= BS11_CALL_IN_PLAYER || e->cooldown >= BS11_CALL_MOVE_TIME || (e->carry < 0 && e->az == 0)) {
            if (e->carry >= 0) bs11_carrier_start_drop(s, e);
            else {
                set_state(e, EST_RETURN);
                set_anim(s, e, EA_STAY);
            }
            break;
        }
        if (e->state == EST_MOVE) {
            e->ay = ZK06_ACCEL * f;
            const int wall = g && wall_ahead(e, lv, g, e->z - info->half_height, e->z + info->half_height, BS11_CALL_WALL);
            if (wall || (p->dead_time <= 0.0f && (p->y - e->y) * f < -ZK06_TURN_MARGIN)) {  /* CheckMoveWall, IsOverPlayer */
                set_state(e, EST_TURN);
                e->ay = 0;
                e->vy = -e->vy;  /* StateTurn reverses before the turn animation flips the mesh. */
                restart_anim(s, e, EA_TURN);
                e->anim_rate = ZK06_ACTION_RATE;
            }
        } else if (e->anim == EA_TURN && done) {
            e->facing = -e->facing;
            restart_anim(s, e, EA_TURN_REV);
            e->anim_rate = ZK06_ACTION_RATE;
        } else if (e->anim == EA_TURN_REV && done) {
            e->state = EST_MOVE;
            set_anim(s, e, EA_MOVE);
        }
        break;
    }
    case EST_DROP:  /* DropOmen, arm open, Drop() releases the freight, WaitDropEndTime */
        if (e->phase == 0 && done) {
            e->phase = 1;
            add_event(s, EEV_ARM_OPEN, i, -1, e->y, e->z);
            restart_anim(s, e, EA_DROP);
            e->anim_rate = ZK06_ACTION_RATE;
            zk06_drop(s, e);
        } else if (e->phase == 1 && done) {
            e->phase = 2;
            e->wait = ZK06_DROP_END;
        } else if (e->phase == 2 && (e->wait -= dt) <= 0.0f) {
            set_state(e, EST_RETURN);
            set_anim(s, e, EA_STAY);
            e->speed_max = BS11_CALL_SPEED;
        }
        break;
    case EST_RETURN:  /* StateLeave: gone once off the screen above */
        e->ay = 0.0f;
        e->vy *= fmaxf(0.0f, 1.0f - 4.0f * dt);
        e->az = ZK06_ACCEL;
        if (e->z > e->base_z + 300.0f) {
            enemy_remove(s, i);
            return;
        }
        break;
    default:
        set_state(e, EST_MOVE);
        break;
    }
    e->spin = e->facing > 0 ? 90.0f : 270.0f;
    e->yaw = (e->spin - 90.0f) * 3.14159265f / 180.0f;
    zk06_fly(e, lv, g, dt);
    bs11_freight_follow(s, e);
}

int enemies_bs11_target(const Enemies *s, const CollisionGrid *grid, const Level *level,
                        const float head[3], const float reach[3], float *distance_sq) {
    int best = -1;
    for (int i = 0; i < s->count; i++) {
        const Enemy *e = &s->e[i];
        if (!e->alive || (e->type != ENEMY_ZK34 && e->type != ENEMY_ZK35) || e->state == EST_CARRIED) continue;
        const float dx = e->x - head[0], dy = e->y - head[1], dz = e->z - head[2];
        if (fabsf(dx) > reach[0] || fabsf(dy) > reach[1] || fabsf(dz) > reach[2]) continue;
        const float d = dx * dx + dy * dy + dz * dz;
        if ((best >= 0 && d >= *distance_sq) ||
            (level && collide_line(grid, level, head[1], head[2], e->y, e->z))) continue;
        best = i;
        *distance_sq = d;
    }
    return best;
}

void enemies_bs11_eat(Enemies *s, int i) {
    if (i < 0 || i >= s->count || !s->e[i].alive) return;
    enemy_remove(s, i);
}

/* Deliberately clear K9's summons for the outro, including carriers that haven't dropped their freight. */
void enemies_bs11_despawn(Enemies *s) {
    for (int i = 0; i < s->count; i++) {
        const Enemy *e = &s->e[i];
        if (e->alive && (zk06_bs11(e) ||
            (e->type == ENEMY_BOX && (e->variant == BS11_CRATE_ZK34 || e->variant == BS11_CRATE_ZK35)) ||
            (e->type == ENEMY_ZK34 && (e->variant & 7) == ZK34_BOSS_BATTLE) ||
            (e->type == ENEMY_ZK35 && (e->variant & ZK35_BOSS_BATTLE))))
            enemy_remove(s, i);
    }
}

void enemies_bs11_shields(Enemies *s, const float (*shields)[4], int count, int prey_shield) {
    for (int i = 0; i < s->count; i++) {
        Enemy *e = &s->e[i];
        if (!e->alive || e->state == EST_CARRIED) continue;
        float b[4];
        if (zk06_bs11(e)) {
            box(e, b);
            for (int k = 0; k < count; k++)
                if (overlap(b, shields[k])) {
                    kill(s, e, EEV_EXPLODE);  /* MN9Bs11CallZk06PawnBase.Touch: Died */
                    break;
                }
        } else if (e->type == ENEMY_ZK35 && e->head && e->settled && e->state != EST_WILD && e->state != EST_FALL) {
            box(e, b);
            for (int k = 0; k < count; k++)
                if (k != prey_shield && overlap(b, shields[k])) {
                    zk35_bomb(s, e);  /* HitTouch by a non-bPrey MN9Shell_Bs11Shield: ForceDied */
                    break;
                }
        }
    }
}
