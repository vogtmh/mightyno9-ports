#ifndef MN9_BOSS_BS11_H
#define MN9_BOSS_BS11_H
/* K9 (MN9Bs11Pawn, Bs11_Archetype.Bs11_BossBattle), the Prison's boss in the elevator shaft of Map08_CallStage06b,
   after the class script at difficulty index 0:
   - it never weakens: only its MN9Bs11Eye (40 HP, 0.1 s invulnerability per hit) takes Call's shots, forwarding each
     hit's damage, and eating a Zk35 bomb biter costs PreyDamageNum 120; at 400 accumulated it dies (BossBeforeDying).
     Its nine MN9Shell_Bs11Shield cylinders on the Hit_* sockets refract shots and hurt on touch (2);
   - NormalActionTable [Jump, ShootDownhill, Jump, ShootHorizon]; blind (eye destroyed) BreakEyeActionTable [Jump,
     ShootDownhill, Bite after CallEnemy]. Jumps chain forward until it nears the wall (blind: into it,
     StateCollisionWall); ShootHorizon fires 20 MN9Shell_BulletNormal along its facing, ShootDownhill aims the neck
     (Neck_Rotation) at Call three times (blind: a fixed sweep), sometimes followed by a bite;
   - Bite: the head lunges at Call or its own called enemies; a Zk35 explodes in its mouth (StatePreyDamage), a Zk34
     restores the eye (StatePreyRecovery);
   - CallEnemy: howling, a Zk06 carrier (MN9Bs11CallZk06PawnBase) brings a Zk34 or Zk35 (enemy_prison.h).
   Start scene (SubSeq_BossBattleStartScene): Call walks onto the elevator, black fade, the elevator is teleported
   down the shaft (the walls scroll up from now on), K9 drops in, the card. End scene (SubSeq_BossBattleEndScene):
   explosions, CameraActor_3, a white fade, Call back at Note_0, EffectClear and the result. */
#include "boss_bs05.h"

#define BS11_HEALTH 400
#define BS11_RADIUS 380.0f         /* DefaultCollisionRadius: the front reach the wall clamp uses */
#define BS11_BLIND_RADIUS 80.0f    /* HitWallCollisionRadius */
#define BS11_HALF 72.0f            /* CollisionHeight: MOP_Bottom */
#define BS11_EYE_HEALTH 40
#define BS11_EYE_RADIUS 75.0f      /* MN9Bs11Eye cylinder 75 x 60 */
#define BS11_EYE_HALF 60.0f
#define BS11_EYE_INVINCIBLE 0.1f   /* DamageInvincibleTime */
#define BS11_PREY_DAMAGE_NUM 120   /* PreyDamageNum */
#define BS11_SHIELD_DAMAGE 2
#define BS11_BULLET_DAMAGE 2
#define BS11_BULLET_SPEED 1600.0f  /* BulletMaxSpeed (AccelRate 60000: at once) */
#define BS11_BULLET_LIFE 2.0f
#define BS11_SHOOT_SPAN 0.1f
#define BS11_STAY_TIME 1.5f        /* StayTime[0] */
#define BS11_JUMP_VY 800.0f        /* BaseJumpSpeedY[0] */
#define BS11_JUMP_VZ 7000.0f       /* BaseJumpSpeedZ[0] */
#define BS11_TERMINAL 1300.0f      /* AMN9Pawn::physFalling clamps |Velocity.Z| to TerminalVelocity */
#define BS11_GRAVITY 1800.0f
#define BS11_LANDING_SPEED 2000.0f /* DefaultLandingMoveSpeed */
#define BS11_WALL_SPEED 950.0f     /* BaseCollisionWallSpeedY2 */
#define BS11_BITE_SPEED 300.0f     /* DefaultBiteMoveSpeed[0] */
#define BS11_BITE_LUNGE 3000.0f    /* DefaultBiteSpeed */
#define BS11_BITE_RANGE 90.0f      /* BiteMoveRange */
#define BS11_BITE_BOX_X 256.0f
#define BS11_BITE_BOX_Y 180.0f     /* BiteSearchBox (256, 180, 250) */
#define BS11_BITE_BOX_Z 250.0f
#define BS11_HIT_BACK 750.0f       /* DamageHitBackSpeed */
#define BS11_CALL_HEIGHT 1200.0f   /* CallFriendHeight */
#define BS11_MAX_NECK 40.0f
#define BS11_MIN_NECK -20.0f
#define BS11_NECK_SPEED 40.0f      /* NeckRotSpeed */
#define BS11_SAW_SPEED 400.0f      /* SawRotSpeeed (deg/s) */
/* Map08_CallStage06b: the shaft walls (the elevator's InterpActor_0 at Note_2 between them), Note_3 / Note_6. */
#define BS11_LEFT 34424.0f
#define BS11_RIGHT 36424.0f
#define BS11_FLOOR -4070.0f
#define BS11_TOP_FLOOR 640.0f
#define BS11_SPAWN_Y 35753.0f      /* Note_3 (fight) and Note_6 (the drop, z -251) */
#define BS11_DROP_Z -323.0f
#define BS11_TRIGGER_Y 34231.0f    /* MN9HostPlayerTrigger_2: y 34366.76 - its radius 135.3 */
#define BS11_WALK_Y 34802.9f       /* Note_4 */
#define BS11_CALL_Y 34771.9f       /* Note_0 */
#define BS11_CALL_Z -3939.8f       /* Note_0 centre minus Call's cylinder half height */
#define BS11_ELEVATOR_DROP (BS11_FLOOR - BS11_TOP_FLOOR)
#define BS11_SCROLL_SPEED 1200.0f  /* MN9ScrollMoveMesh MoveValue */
#define BS11_SCROLL_SIZE 1792.0f   /* MeshSize */
#define BS11_CAMERA_Z -3729.117f   /* CameraActor_4's cinematic height */
#define BS11_FINE_PLAY 3000

enum { BS11_STAY = 500, BS11_TURN1, BS11_TURN2, BS11_JUMP_HERALD, BS11_JUMP_UP, BS11_JUMP_DOWN, BS11_LANDING,
       BS11_WALL1, BS11_WALL2, BS11_WALL_LANDING, BS11_FLAT_HERALD, BS11_FLAT, BS11_FLAT_RETURN, BS11_DOWN_HERALD,
       BS11_DOWN_NECK, BS11_DOWN, BS11_DOWN_SPAN, BS11_DOWN_BLIND, BS11_DOWN_RETURN, BS11_BITE_PREPARE, BS11_BITE_MOVE,
       BS11_BITE_HERALD, BS11_BITE, BS11_BITE_RETURN, BS11_PREY_HERALD, BS11_PREY, BS11_PREY_DAMAGE,
       BS11_PREY_RECOVERY, BS11_CALL_HERALD, BS11_CALL, BS11_CALL_RETURN, BS11_BREAK_EYE, BS11_BREAK_EYE_LANDING,
       BS11_STATE_END };
/* EBs11Action */
enum { BS11_ACT_JUMP, BS11_ACT_FLAT, BS11_ACT_DOWN, BS11_ACT_BITE };
enum { BS11_PREY_NONE, BS11_PREY_ZK34, BS11_PREY_ZK35 };
/* Start scene steps (intro_t < 0) and the end scene. */
enum { BS11_SCENE_WAIT, BS11_SCENE_WALK, BS11_SCENE_BLACK, BS11_SCENE_SHAFT, BS11_SCENE_DROP, BS11_SCENE_LANDED,
       BS11_SCENE_END };
enum { BS11_FX_DEATH = 1, BS11_FX_CREATE = 2, BS11_FX_PREY = 4, BS11_FX_DAMAGE = 8, BS11_FX_REFLECT = 16 };
/* The start scene's skip opens with the fade-in after the teleport (MN9SeqEventKismetSkip_1). */
#define BS11_SKIP_FROM 2.5f
/* InterpData_8 (1.45 s, CameraActor_4) from BossNotifyState 1, then CamInterp_0 cuts to CameraActor_1. */
#define BS11_DROP_CAMERA 1.45f
/* After ResultBasic's GetWeapon: black 1 s, the elevator Matinee (InterpData_10, 6 s) from 1, fade in .5 later,
   Elevator_Stop at its end, Delay 1, black 1 s with the audio, SeqAct_GoBack. */
#define BS11_EPILOGUE_SWAP 1.0f
#define BS11_EPILOGUE_STOP 7.0f
#define BS11_EPILOGUE_TIME 9.0f
enum { BS11_SOCKET_EYE, BS11_SOCKET_FIRE, BS11_SOCKET_CENTER, BS11_SOCKET_GAUGE, BS11_SOCKET_SHIELD };
static const char *const bs11_socket_names[BS11_SOCKETS] = {
    "Eye", "Fire", "Center", "Gauge", "Hit_Center", "Hit_Head", "Hit_Hip", "Hit_L_Arm3", "Hit_L_Leg", "Hit_R_Arm3",
    "Hit_R_Leg", "Hit_Neck2", "Hit_Tail"};
/* SetShield: radius x half height of the nine shells, in socket order; Hit_Head (bPrey) is the mouth. */
static const float bs11_shields[9][2] = {{100, 170}, {70, 50}, {90, 90}, {60, 50}, {60, 50},
                                         {60, 50}, {60, 50}, {60, 50}, {30, 30}};
#define BS11_HEAD_SHIELD 1
/* The sockets of Bs11_Stay's first frame (mesh y ahead, z up) until the posed model reports them. */
static const float bs11_default_sockets[BS11_SOCKETS][2] = {
    {214, 189}, {202, 131}, {-39, 183}, {0, 350}, {-39, 183}, {205, 131}, {-172, 225},
    {144, 27}, {-133, 42}, {5, 27}, {-198, 42}, {75, 148}, {-252, 382}};
/* NormalActionTable / BreakEyeActionTable (bCallEnemy on the blind bite). */
static const int bs11_normal_table[4] = {BS11_ACT_JUMP, BS11_ACT_DOWN, BS11_ACT_JUMP, BS11_ACT_FLAT};
static const int bs11_blind_table[3] = {BS11_ACT_JUMP, BS11_ACT_DOWN, BS11_ACT_BITE};

static inline int bs11_can_enter(const Player *p) { return p->y >= BS11_TRIGGER_Y && p->z > 0.0f; }

static inline void bs11_se(Bs11Data *d, const char *name) {
    if (d->se_count < BS11_EVENTS) d->se[d->se_count++] = name;
}

static inline void bs11_anim(Bs11Data *d, const char *clip, int loop, float rate) {
    d->anim = clip;
    d->anim_t = 0;
    d->anim_loop = loop;
    d->anim_rate = rate;
}

static inline float bs11_radius(const BossBs05 *b) { return b->d11.blind ? BS11_BLIND_RADIUS : BS11_RADIUS; }

/* SetEye: a new eye on 'Eye' (bAcceptDamage only once StatePreyRecovery ends, but at once for the first). */
static inline void bs11_set_eye(Bs11Data *d, int accept) {
    d->eye = 1;
    d->eye_accept = accept;
    d->eye_health = BS11_EYE_HEALTH;
    d->eye_invincible = 0;
    d->blink = 0;
    d->blind = 0;
}

static inline void bs11_init_stage(BossBs05 *b, const CollisionGrid *grid, const Level *level, const AudioBank *bank) {
    const float arena[4] = {BS11_LEFT, BS11_FLOOR, BS11_RIGHT, BS11_FLOOR + 2000.0f};
    bs05_init(b, level ? level->plane_x : 0.0f, arena, BS11_SPAWN_Y, bank);
    b->k9 = 1;
    b->level = level;
    b->facing = -1;  /* SetFaceLR(false) */
    b->z = BS11_DROP_Z;
    Bs11Data *d = &b->d11;
    /* SetWallInfo: traces -Y / +Y 3000 from the spawn hit the shaft walls */
    d->limits[0] = BS11_LEFT;
    d->limits[1] = BS11_RIGHT;
    if (grid && level) {
        const float z = BS11_FLOOR + 200.0f;
        const float left = collide_side(grid, level, z, BS11_SPAWN_Y, BS11_SPAWN_Y - 3000.0f);
        const float right = collide_side(grid, level, z, BS11_SPAWN_Y, BS11_SPAWN_Y + 3000.0f);
        if (left > BS11_SPAWN_Y - 2990.0f && left < BS11_SPAWN_Y - 500.0f) d->limits[0] = left;
        if (right < BS11_SPAWN_Y + 2990.0f && right > BS11_SPAWN_Y + 500.0f) d->limits[1] = right;
    }
    d->after_limits[0] = d->limits[0] + BS11_RADIUS + 50.0f;
    d->after_limits[1] = d->limits[1] - BS11_RADIUS - 50.0f;
    b->arena[0] = d->limits[0];
    b->arena[2] = d->limits[1];
    bs11_set_eye(d, 1);
    d->select = 1;
    d->rapid_t = -1;
    d->howl_fx = d->eye_fx = -1;
    d->prey_target = -1;
    d->call_count = 0;
    d->scene = BS11_SCENE_WAIT;
    bs11_anim(d, "Bs11_Entry01_Air", 0, 1);
    b->card_t = 0.02f;  /* BossNotifyState 4 -> 5, Kismet polls every .01 */
    d->call_anim = BS11_CALL_NONE;
    d->drop_t = d->epilogue_t = -1;
    d->demo_events = BS11_DEMO_DOOR_OPEN;  /* BossBattleStartScene: ModifyProperty_33 bOpen 1 */
}

static inline void bs11_call_anim(Bs11Data *d, int kind) {
    d->call_anim = kind;
    d->demo_events |= BS11_DEMO_CALL;
}

/* The start / end scenes take Call's input (the walk to Note_4 drives her). */
static inline int bs11_scene(const BossBs05 *b) {
    return b->k9 && b->state != BS05_IDLE &&
           (b->state == BS05_INTRO || b->state == BS05_DYING || b->d11.scene == BS11_SCENE_END);
}

static inline int bs11_walking(const BossBs05 *b) {
    return b->k9 && b->state == BS05_INTRO && b->d11.scene == BS11_SCENE_WALK;
}

static inline void bs11_state(BossBs05 *b, int state) {
    b->d11.prev_state = b->state;
    bs05_state(b, state);
}

static inline float bs11_socket(const BossBs05 *b, int k, int axis) {
    const Bs11Data *d = &b->d11;
    if (d->sockets_valid) return d->sockets[k][axis];
    if (axis == 0) return b->plane_x;
    return axis == 1 ? b->y + b->facing * bs11_default_sockets[k][0] : b->z + bs11_default_sockets[k][1];
}

/* CheckNeedTurn: Call behind (never while blind). */
static inline int bs11_need_turn(const BossBs05 *b, const Player *p) {
    return !b->d11.blind && ((b->facing > 0 && p->y < b->y) || (b->facing < 0 && p->y > b->y));
}

/* The facing wall's limit for a front reach. */
static inline int bs11_past_wall(const BossBs05 *b, float front) {
    return b->facing > 0 ? front > b->d11.limits[1] : front < b->d11.limits[0];
}

static inline int bs11_can_jump(const BossBs05 *b) {
    return !bs11_past_wall(b, b->y + (bs11_radius(b) + 50.0f) * b->facing);
}

/* CheckCollisionWall: both ends of Eye +/- JumpRangeSpan must straddle the facing wall. */
static inline int bs11_jump_hits_wall(const BossBs05 *b) {
    const float eye = bs11_socket(b, BS11_SOCKET_EYE, 1);
    const float wall = b->d11.limits[b->facing > 0];
    return b->d11.blind && fabsf(eye - wall) < 100.0f;
}

/* Tick: the front (Radius ahead) stays inside the walls. */
static inline void bs11_clamp(BossBs05 *b) {
    const Bs11Data *d = &b->d11;
    const float r = bs11_radius(b), front = b->y + r * b->facing;
    if (front < d->limits[0]) b->y = d->limits[0] - r * b->facing, b->vy = fmaxf(b->vy, 0);
    if (front > d->limits[1]) b->y = d->limits[1] - r * b->facing, b->vy = fminf(b->vy, 0);
}

/* PHYS_Falling: WorldInfo gravity, |Velocity.Z| clamped to the terminal velocity; 1 on landing. */
static inline int bs11_fall(BossBs05 *b, float gravity, float terminal, float dt) {
    b->vz = fmaxf(-terminal, fminf(terminal, b->vz - gravity * dt));
    b->y += b->vy * dt;
    b->z += b->vz * dt;
    if (b->z <= b->arena[1] && b->vz <= 0) {
        b->z = b->arena[1];
        b->vz = 0;
        return 1;
    }
    return 0;
}

/* SelectNextAction. */
static inline void bs11_select(BossBs05 *b) {
    Bs11Data *d = &b->d11;
    if (d->blind) {
        b->action = bs11_blind_table[d->blind_index];
        d->call_enemy = d->blind_index == 2;
        d->blind_index = (d->blind_index + 1) % 3;
    } else {
        b->action = bs11_normal_table[d->normal_index];
        d->call_enemy = 0;
        d->normal_index = (d->normal_index + 1) % 4;
    }
    d->jump_type = 0;
}

/* An action's Setting state: a turn first if Call is behind, then its herald. */
static inline void bs11_setting(BossBs05 *b, const Player *p, int herald) {
    Bs11Data *d = &b->d11;
    if (herald == BS11_DOWN_HERALD) {  /* StateShootDownhillSetting: InitFinePlay1, LastSetShootDownhill */
        d->shoot_sets = 3;
        d->fine_ground = p->grounded;
    }
    if (bs11_need_turn(b, p)) {
        d->turn_next = herald;
        bs11_anim(d, "Bs11_Turn01", 0, 1);
        bs11_state(b, BS11_TURN1);
        return;
    }
    bs11_state(b, herald);
}

static inline void bs11_begin(BossBs05 *b, const Player *p, int state);

/* The state an action starts with (StateStay's switch). */
static inline void bs11_action(BossBs05 *b, const Player *p) {
    Bs11Data *d = &b->d11;
    if (d->call_enemy) {
        bs11_setting(b, p, BS11_CALL_HERALD);
        return;
    }
    switch (b->action) {
    case BS11_ACT_JUMP:
        if (!d->blind && !bs11_can_jump(b)) {  /* StateJumpSetting: no room ahead */
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        } else bs11_begin(b, p, BS11_JUMP_HERALD);
        break;
    case BS11_ACT_FLAT: bs11_setting(b, p, BS11_FLAT_HERALD); break;
    case BS11_ACT_DOWN: bs11_setting(b, p, BS11_DOWN_HERALD); break;
    default: bs11_setting(b, p, BS11_BITE_PREPARE); break;
    }
}

/* BeginState work of the states entered here. */
static inline void bs11_begin(BossBs05 *b, const Player *p, int state) {
    Bs11Data *d = &b->d11;
    const float f = (float)b->facing;
    bs11_state(b, state);
    switch (state) {
    case BS11_STAY:
        b->vy = 0;
        bs11_anim(d, "Bs11_Stay", 1, 1);
        if (d->select) {
            d->select = 0;
            bs11_select(b);
        } else if (d->prev_state == BS11_LANDING) {
            bs11_begin(b, p, BS11_JUMP_UP);  /* chained hop: no herald, no stay */
        } else if (d->prev_state == BS11_DOWN_RETURN) {
            bs11_setting(b, p, BS11_BITE_PREPARE);
        }
        break;
    case BS11_JUMP_HERALD: bs11_anim(d, "Bs11_Jump_Herald", 0, 1); break;
    case BS11_JUMP_UP:
        bs11_se(d, "bs11_jump");
        b->vy = BS11_JUMP_VY * f;
        b->vz = BS11_JUMP_VZ;
        d->reversal = 0;
        bs11_anim(d, "Bs11_Jump_Start", 0, 1);
        break;
    case BS11_JUMP_DOWN: bs11_anim(d, "Bs11_Jump_Top", 0, 1); break;
    case BS11_LANDING:
        bs11_se(d, "bs11_land");
        d->shake = .5f;
        d->shake_kind = 2;
        b->vy = 0;
        d->landing_step = 0;
        if (d->reversal) {
            d->landing_type = 2;
            bs11_anim(d, "Bs11_Landing_Turn01", 0, 1);
        } else {
            d->landing_type = 0;
            b->vy = BS11_LANDING_SPEED * f;
            bs11_anim(d, "Bs11_Jump_Landing01", 0, 2);  /* LandingMotionRate */
        }
        break;
    case BS11_WALL1:
        d->shake = .5f;
        d->shake_kind = 1;
        bs11_se(d, "bs11_stick_wall");
        b->vy = b->vz = 0;
        bs11_anim(d, "Bs11_Bump01", 0, 1);
        break;
    case BS11_WALL2:
        b->vy = BS11_WALL_SPEED * f;
        b->vz = 0;
        bs11_anim(d, "Bs11_Bump02", 0, 1);
        break;
    case BS11_WALL_LANDING:
        bs11_se(d, "bs11_stumble");
        b->vy = 0;
        bs11_anim(d, "Bs11_Bump03_Landing", 0, 1);
        break;
    case BS11_FLAT_HERALD: bs11_anim(d, "Bs11_AttackFlat_Herald", 0, 1); break;
    case BS11_FLAT:
        d->rapid_t = 2.0f;  /* ShootHorizonTime */
        d->fire_t = 0;
        d->fine_ground = p->grounded;
        break;
    case BS11_FLAT_RETURN: bs11_anim(d, "Bs11_AttackFlat_Return", 0, 1); break;
    case BS11_DOWN_HERALD:
        d->neck = 0;
        bs11_anim(d, "Bs11_AttackAbove_Herald01", 0, 1);
        break;
    case BS11_DOWN_NECK: {  /* StateShootDownhillRotNeck: the target angle, eased over RotNeckTimeNormal */
        float target = BS11_MIN_NECK;
        if (!d->blind) {
            const float fy = bs11_socket(b, BS11_SOCKET_FIRE, 1), fz = bs11_socket(b, BS11_SOCKET_FIRE, 2);
            const float dy = p->y - fy, dz = p->z + 64.0f - fz, len = sqrtf(dy * dy + dz * dz);
            target = 0;
            if (dz < 0 && len > 1e-3f) {
                const float c = fmaxf(-1.0f, fminf(1.0f, dy * f / len));
                target = fminf(BS11_MAX_NECK, acosf(c) * 57.29578f);
            }
        }
        d->neck_from = d->neck;
        d->neck_to = target;
        d->neck_t = 0;
        d->neck_time = .2f;
        bs11_anim(d, "Bs11_AttackAbove_Capture", 1, 1);
        break;
    }
    case BS11_DOWN:
        d->rapid_t = 1.0f;  /* ShootDownhillTime */
        d->fire_t = 0;
        break;
    case BS11_DOWN_SPAN: break;
    case BS11_DOWN_BLIND:
        d->neck_dir = 1;
        d->neck_phase = 1;
        d->neck_pause = 0;
        d->fire_t = 0;
        break;
    case BS11_DOWN_RETURN:
        d->neck_from = d->neck;
        d->bite = d->prev_state == BS11_DOWN && (bs05_rand(b) & 1u) == 0;
        break;
    case BS11_BITE_PREPARE:
        bs11_se(d, "bs11_mouth_open");
        bs11_anim(d, "Bs11_Bite_Preparation", 0, 1);
        break;
    case BS11_BITE_MOVE:
        bs11_se(d, "bs11_foot");
        d->prey = BS11_PREY_NONE;
        bs11_anim(d, d->blind ? "Bs11_Bite_Move02" : "Bs11_Bite_Move", 1, 1);
        break;
    case BS11_BITE_HERALD:
        b->vy = 0;
        bs11_anim(d, "Bs11_Bite_Herald", 0, 1);
        break;
    case BS11_BITE:
        bs11_se(d, "bs11_bite");
        d->bite_start_y = b->y;
        bs11_anim(d, "Bs11_Bite", 0, 1);
        break;
    case BS11_BITE_RETURN:
        b->vy = 0;
        bs11_anim(d, "Bs11_Bite_Return", 0, 1);
        break;
    case BS11_PREY_HERALD:
        b->vy = 0;
        bs11_anim(d, "Bs11_Prey_Start", 0, 1);
        break;
    case BS11_PREY:
        bs11_se(d, "bs11_eat");
        bs11_anim(d, "Bs11_Prey", 1, 1);
        break;
    case BS11_PREY_DAMAGE:
        bs11_se(d, "bs11_bomb");
        d->fx_events |= BS11_FX_DAMAGE;
        bs11_anim(d, "Bs11_Damage", 0, 1);
        break;
    case BS11_PREY_RECOVERY:  /* SetEye(false): a new eye (bs11_renaturation), not yet damageable */
        if (!(d->help & 4)) d->help |= 2 | 4;
        bs11_se(d, "bs11_eye_repair");
        bs11_set_eye(d, 0);
        d->fx_events |= BS11_FX_CREATE;
        bs11_anim(d, "Bs11_Recovery", 0, 1);
        break;
    case BS11_CALL_HERALD: bs11_anim(d, "Bs11_Howling_Herald", 0, 1); break;
    case BS11_CALL: bs11_anim(d, "Bs11_Howling", 1, 1); break;
    case BS11_CALL_RETURN: bs11_anim(d, "Bs11_Howling_Return", 0, 1); break;
    case BS11_BREAK_EYE:  /* StartHitBack: up 750, accelerating back */
        if (!(d->help & 16)) d->help |= 8 | 16;
        bs11_se(d, "bs11_eye_break");
        b->vy = 0;
        b->vz = BS11_HIT_BACK;
        b->z += 1.0f;
        d->neck = 0;
        d->rapid_t = -1;
        bs11_anim(d, "Bs11_Sight_DM", 0, 1);
        break;
    case BS11_BREAK_EYE_LANDING:
        b->vy = 0;
        bs11_anim(d, "Bs11_Sight_DM_Landing", 0, 1);
        break;
    default: break;
    }
}

/* SetFire: one MN9Shell_BulletNormal from 'Fire', along FaceLR or the neck's angle. */
static inline void bs11_fire(BossBs05 *b, Enemies *enemies, int downhill) {
    if (!enemies) return;
    const Bs11Data *d = &b->d11;
    const float a = downhill ? d->neck * .017453293f : 0.0f;
    const int posed = downhill && d->sockets_valid && (d->fire_dir[0] != 0 || d->fire_dir[1] != 0);
    const float dy = posed ? d->fire_dir[0] : cosf(a) * b->facing;
    const float dz = posed ? d->fire_dir[1] : -sinf(a);
    enemies_fire(enemies, bs11_socket(b, BS11_SOCKET_FIRE, 1), bs11_socket(b, BS11_SOCKET_FIRE, 2),
                 BS11_BULLET_SPEED * dy, BS11_BULLET_SPEED * dz, BS11_BULLET_LIFE, 0, 0, BS11_BULLET_DAMAGE);
}

/* TakeDamage: the accumulation; at 400 BossBeforeDying. */
static inline void bs11_damage(BossBs05 *b, Enemies *enemies, int damage, int *health) {
    if (b->state == BS05_DYING || b->state == BS05_DEAD || b->state == BS05_INTRO) return;
    b->weaken = fminf((float)*health, b->weaken + (float)damage);
    if (b->weaken >= (float)*health) {
        Bs11Data *d = &b->d11;
        const int prey_damage = b->state == BS11_PREY_DAMAGE;
        d->death_t = 0;
        d->explode_t = 0;
        d->rapid_t = -1;
        if (d->eye) d->fx_events |= BS11_FX_DEATH;  /* the eye explodes */
        d->eye = 0;
        d->scene = BS11_SCENE_END;
        d->landing_step = prey_damage;
        bs05_state(b, BS05_DYING);
        if (enemies) enemies_bs11_despawn(enemies);
        if (!prey_damage) bs11_anim(d, "Bs11_Sight_DM", 0, 1);
    }
}

/* MN9Bs11Eye.StartDying_Individual. */
static inline void bs11_break_eye(BossBs05 *b, const Player *p) {
    Bs11Data *d = &b->d11;
    d->eye = 0;
    d->blind = 1;
    d->blind_index = 0;  /* ResetTableInfo */
    d->fx_events |= BS11_FX_DEATH;
    bs11_begin(b, p, BS11_BREAK_EYE);
}

/* Sweep entry of a buster shot into a box (y0, z0, y1, z1) along its flight this update; -1 if it misses. */
static inline float bs11_sweep(const Shot *s, const float box[4]) {
    if (s->pos[2] < box[1] || s->pos[2] > box[3] || !player_shot_before_wall(s, box)) return -1;
    const float from = s->previous_y, to = s->pos[1];
    const float lo = fminf(from, to), hi = fmaxf(from, to);
    if (hi < box[0] || lo > box[2]) return -1;
    if (from >= box[0] && from <= box[2]) return 0;
    return to > from ? box[0] - from : from - box[2];
}

static inline void bs11_shield_box(const BossBs05 *b, int k, float out[4]) {
    const float y = bs11_socket(b, BS11_SOCKET_SHIELD + k, 1), z = bs11_socket(b, BS11_SOCKET_SHIELD + k, 2);
    out[0] = y - bs11_shields[k][0];
    out[1] = z - bs11_shields[k][1];
    out[2] = y + bs11_shields[k][0];
    out[3] = z + bs11_shields[k][1];
}

static inline void bs11_eye_box(const BossBs05 *b, float out[4]) {
    const float y = bs11_socket(b, BS11_SOCKET_EYE, 1), z = bs11_socket(b, BS11_SOCKET_EYE, 2);
    out[0] = y - BS11_EYE_RADIUS;
    out[1] = z - BS11_EYE_HALF;
    out[2] = y + BS11_EYE_RADIUS;
    out[3] = z + BS11_EYE_HALF;
}

static inline int bs11_hittable(const BossBs05 *b) {
    return b->state != BS05_IDLE && b->state != BS05_INTRO && b->state != BS05_DYING && b->state != BS05_DEAD;
}

/* Call's shots: the eye (MyHitDefend: damage, forwarded to the boss) before the nearer shields (HitShield: refracted). */
static inline void bs11_shots(BossBs05 *b, Player *p, Enemies *enemies, int *health) {
    Bs11Data *d = &b->d11;
    if (!bs11_hittable(b)) return;
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *s = &p->shots[index];
        if (!player_shot_can_contact(s)) { b->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (s->refracted || player_shot_inert(s) || (b->shot_hits >> index & 1u)) continue;
        float box[4], nearest = 1e30f;
        int target = -2;  /* -1 the eye, 0..8 a shield */
        if (d->eye) {
            bs11_eye_box(b, box);
            const float at = bs11_sweep(s, box);
            if (at >= 0) nearest = at, target = -1;
        }
        for (int k = 0; k < 9; k++) {
            bs11_shield_box(b, k, box);
            const float at = bs11_sweep(s, box);
            if (at >= 0 && at < nearest) nearest = at, target = k;
        }
        if (target == -2) continue;
        const float hit_y = s->previous_y + (s->pos[1] > s->previous_y ? nearest : -nearest);
        if (target >= 0) {
            s->pos[1] = hit_y;
            if (player_shot_shield(p, index, bs11_socket(b, BS11_SOCKET_SHIELD + target, 1)) && d->reflect_count < 4) {
                d->reflect_pos[d->reflect_count][0] = hit_y;
                d->reflect_pos[d->reflect_count++][1] = s->pos[2];
            }
            continue;
        }
        const int damage = player_shot_damage(s);
        if (s->powered) {
            b->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(p, index, hit_y, s->pos[2]);
        } else {
            s->pos[1] = hit_y;
            player_shot_hit(p, index);
        }
        if (!d->eye_accept || d->eye_invincible > 0) continue;
        d->eye_invincible = BS11_EYE_INVINCIBLE;
        d->blink = 3;  /* MaxBlinkNum */
        d->eye_flash = 0;
        d->eye_health -= damage;
        bs11_damage(b, enemies, damage, health);
        if (d->eye_health <= 0 && b->state != BS05_DYING) bs11_break_eye(b, p);
    }
    /* Melee shells (Ray's claws, Beck's tackle / slashes) on the eye: the same MyHitDefend, once per swing. */
    float attack[4], box[4];
    if (bs11_hittable(b) && player_attack_tackle(p) && player_attack_box(p, attack))
        for (int k = 0; k < 9 && !p->tackle_bump; k++) {  /* MN9Shell_Bs11Shield refracts Ray's */
            bs11_shield_box(b, k, box);
            if (attack[0] <= box[2] && attack[2] >= box[0] && attack[1] <= box[3] && attack[3] >= box[1])
                player_ray_tackle_bump(p);
        }
    if (!d->eye || p->attack.boss_hit || !player_attack_box(p, attack)) return;
    bs11_eye_box(b, box);
    if (attack[0] > box[2] || attack[2] < box[0] || attack[1] > box[3] || attack[3] < box[1]) return;
    p->attack.boss_hit = 1;
    player_attack_struck(p, (box[0] + box[2]) * 0.5f, (box[1] + box[3]) * 0.5f);
    if (!d->eye_accept || d->eye_invincible > 0 || b->state == BS05_DYING) return;
    const int damage = player_attack_damage(p);
    if (d->eye_health > damage) player_ray_tackle_bump(p);
    d->eye_invincible = BS11_EYE_INVINCIBLE;
    d->blink = 3;
    d->eye_flash = 0;
    d->eye_health -= damage;
    bs11_damage(b, enemies, damage, health);
    if (d->eye_health <= 0 && b->state != BS05_DYING) bs11_break_eye(b, p);
}

static inline int bs11_player_in(const Player *p, const float box[4]) {
    float pb[4];
    player_box(p, pb);
    return p->dead_time <= 0 && pb[0] < box[2] && pb[2] > box[0] && pb[1] < box[3] && pb[3] > box[1];
}

static const float bs11_bite_reach[3] = {BS11_BITE_BOX_X, BS11_BITE_BOX_Y, BS11_BITE_BOX_Z};

static inline void bs11_head(const BossBs05 *b, float head[3]) {
    for (int axis = 0; axis < 3; axis++)
        head[axis] = bs11_socket(b, BS11_SOCKET_SHIELD + BS11_HEAD_SHIELD, axis);
}

/* SearchTargetForBite: visible freight if blind, otherwise the player search box. */
static inline int bs11_bite_target(const BossBs05 *b, const Player *p, const Enemies *enemies) {
    float head[3], distance_sq;
    bs11_head(b, head);
    if (b->d11.blind && enemies &&
        enemies_bs11_target(enemies, &p->grid, b->level, head, bs11_bite_reach, &distance_sq) >= 0)
        return 1;
    const float box[4] = {head[1] - BS11_BITE_BOX_Y, head[2] - BS11_BITE_BOX_Z,
                          head[1] + BS11_BITE_BOX_Y, head[2] + BS11_BITE_BOX_Z};
    return bs11_player_in(p, box);
}

/* CheckFinMove / CheckWallForBite: the probe must straddle the facing wall. */
static inline int bs11_bite_wall(const BossBs05 *b, float padding) {
    const float start = b->d11.blind ? bs11_socket(b, BS11_SOCKET_FIRE, 1) : b->y;
    const float reach = b->d11.blind ? BS11_BITE_RANGE : BS11_RADIUS + padding;
    const float wall = b->d11.limits[b->facing > 0];
    const float distance = (wall - start) * b->facing;
    return distance > 0 && distance < reach;
}

/* CheckBiteToPlayerOrEnemy: Call competes by distance even when outside the search box. */
static inline int bs11_prey_choice(BossBs05 *b, const Player *p, Enemies *enemies) {
    Bs11Data *d = &b->d11;
    float head[3], distance_sq;
    bs11_head(b, head);
    const int target = enemies ?
        enemies_bs11_target(enemies, &p->grid, b->level, head, bs11_bite_reach, &distance_sq) : -1;
    d->prey_target = -1;
    if (target < 0) return BS11_PREY_NONE;
    const float dx = p->plane_x - head[0], dy = p->y - head[1], dz = p->z + 64.0f - head[2];
    if (p->dead_time <= 0 && dx * dx + dy * dy + dz * dz < distance_sq) return BS11_PREY_NONE;
    d->prey_target = target;
    return enemies->e[target].type == ENEMY_ZK35 ? BS11_PREY_ZK35 : BS11_PREY_ZK34;
}

/* CreateFriend: a carrier 1200 above Call (Y inside the walls), its freight drawn from CallEnemyTable. */
static inline void bs11_call_friend(BossBs05 *b, const Player *p, Enemies *enemies) {
    Bs11Data *d = &b->d11;
    if (d->call_count <= 0) {
        static const int table[4] = {0, 0, 1, 1};  /* [Zk34, Zk34, Zk35, Zk35] */
        memcpy(d->call_table, table, sizeof(table));
        d->call_count = 4;
    }
    const int pick = (int)(bs05_rand(b) % (unsigned)d->call_count);
    const int zk35 = d->call_table[pick];
    d->call_table[pick] = d->call_table[--d->call_count];
    const float y = fmaxf(d->limits[0] + 198.0f, fminf(d->limits[1] - 198.0f, p->y));
    if (enemies) d->called = enemies_bs11_call(enemies, zk35, y, p->z + 64.0f + BS11_CALL_HEIGHT, p);
}

/* BossBeforeDying's Explode (every .2 s): Center + (Rand(50) - 25, Rand(500) - 250, Rand(300)); Rand(10) 3..4
   eff_Explosion_large, 5..9 eff_Explosion (each with the bomb SE). */
static inline void bs11_explode(BossBs05 *b) {
    Bs11Data *d = &b->d11;
    const unsigned r = bs05_rand(b) % 10u;
    if (r < 3 || d->explosion_count >= 4) return;
    float *e = d->explosions[d->explosion_count++];
    e[0] = bs11_socket(b, BS11_SOCKET_CENTER, 0) + (float)(bs05_rand(b) % 50u) - 25.0f;
    e[1] = bs11_socket(b, BS11_SOCKET_CENTER, 1) + (float)(bs05_rand(b) % 500u) - 250.0f;
    e[2] = bs11_socket(b, BS11_SOCKET_CENTER, 2) + (float)(bs05_rand(b) % 300u);
    e[3] = r < 5;
}

/* SubSeq_BossBattleEndScene times from bDieStart: CamInterp_3 at 1, the white fade 5..7, the boss destroyed at 7,
   Call at Note_0 and Sanda's ForcedBattle_Win at 7.5, the fade back 8..10, her FingerSnap at 11, EffectClear at
   12.5. */
#define BS11_END_CAMERA 1.0f
#define BS11_END_WHITE 5.0f
#define BS11_END_GONE 7.0f
#define BS11_END_WARP 7.5f
#define BS11_END_BACK 8.0f
#define BS11_END_SNAP 11.0f
#define BS11_END_CLEAR 12.5f

static inline void bs11_warp(Player *p, float y, float z, int facing) {
    p->y = p->previous_y = y;
    p->z = p->previous_z = z;
    p->vy = p->vz = 0;
    p->dashing = p->swoop = p->hang = p->hover = 0;
    p->ladder = -1;
    p->facing = facing;
    player_add_event(p, PEV_WARP, y, z, p->plane_x);
}

/* The start scene up to BossNotifyState 4 (intro_t then runs the card). */
static inline void bs11_intro(BossBs05 *b, Player *p, float dt) {
    Bs11Data *d = &b->d11;
    const float t = d->scene_t += dt, before = t - dt;
#define BS11_AT(x) (before < (x) && t >= (x))
    switch (d->scene) {
    case BS11_SCENE_WAIT:  /* door open, DemoObstructDestroy, Delay 1 */
        if (t >= 1.0f) d->scene = BS11_SCENE_WALK, d->scene_t = 0;
        break;
    case BS11_SCENE_WALK:  /* AIMoveToActor Note_4 */
        if (p->y >= BS11_WALK_Y || t > 3.0f) {
            p->y = fminf(p->y, BS11_WALK_Y);
            p->vy = 0;
            bs11_call_anim(d, BS11_CALL_DEMO_STAY);  /* PlayerDemoAnim_10 */
            d->scene = BS11_SCENE_BLACK;
            d->scene_t = 0;
        }
        break;
    case BS11_SCENE_BLACK:  /* NotifyStartFade 1.5 to black, door closed, .5 destroyed, .01: the teleports */
        if (BS11_AT(1.5f)) d->demo_events |= BS11_DEMO_DOOR_CLOSE;
        if (BS11_AT(2.0f)) d->demo_events |= BS11_DEMO_DOOR_GONE;
        if (t >= 2.01f) {
            bs11_warp(p, BS11_CALL_Y, BS11_CALL_Z, 1);
            d->warped = 1;
            b->y = BS11_SPAWN_Y;
            b->z = BS11_DROP_Z;
            b->facing = -1;
            d->demo_events |= BS11_DEMO_SANDA_NEXT;  /* ModifyProperty_32, Teleport_12 to Note_1 */
            d->scene = BS11_SCENE_SHAFT;
            d->scene_t = 0;
        }
        break;
    case BS11_SCENE_SHAFT:  /* Delay 1, fade in 1.5, Delay_1 .2: Sanda's flag and GunSetup, Delay 1: BossNotifyState 1 */
        if (BS11_AT(2.7f)) {
            d->demo_events |= BS11_DEMO_SANDA_NEXT;  /* ModifyProperty_30 */
            bs11_call_anim(d, BS11_CALL_GUN);        /* PlayerDemoAnim_0 */
        }
        if (t >= 3.7f) {
            d->scene = BS11_SCENE_DROP;
            d->scene_t = 0;
            d->drop_t = 0;
            b->vz = 0;
            bs11_anim(d, "Bs11_Entry01_Air", 0, 1);
        }
        break;
    case BS11_SCENE_DROP:  /* BossAppearing: CustomGravityScaling 10, TerminalVelocity 2500 */
        if (bs11_fall(b, BS11_GRAVITY * 10.0f, 2500.0f, dt)) {
            bs11_se(d, "bs11_land");
            d->shake = .5f;
            d->shake_kind = 2;
            d->scene = BS11_SCENE_LANDED;
            d->scene_t = 0;
            bs11_anim(d, "Bs11_Entry02_Landing", 0, 1);
        }
        break;
    case BS11_SCENE_LANDED:  /* FinishAnim(Entry02_Landing): BossNotifyState 2 -> 4: the card */
        if (t >= 1.3333f) {
            b->intro_t = 0;
            bs11_anim(d, "Bs11_Entry03_Pose", 0, 1);
        }
        break;
    default: break;
    }
#undef BS11_AT
}

/* MN9SeqEventKismetSkip_1 (from the fade-in after the teleport until the card's Delay 5 ends): Skip, CANCELMATINEE
   and the white NotifyStartFade_13 at once; the Skip checks drop what had not happened yet (Sanda's flag, GunSetup,
   BossNotifyState 1, the card), SetBossReady at the white peak puts K9 on Note_3. Returns 1 when it skipped. */
static inline int bs11_skip(BossBs05 *b) {
    Bs11Data *d = &b->d11;
    if (!b->k9 || b->state != BS05_INTRO || d->skipped || !d->warped) return 0;
    if (b->intro_t < 0 && d->scene == BS11_SCENE_SHAFT && d->scene_t < BS11_SKIP_FROM) return 0;
    const float white_start = bs05_card_white(b) - bs05_card_fade(b);
    if (b->intro_t >= white_start) return 0;
    d->skipped = 1;
    if (b->intro_t < b->card_t) {  /* before CamInterp_1: no card camera, movie or zoom cue */
        b->d7.card_skipped = 1;
        b->card_frame = -3;
        if (d->scene < BS11_SCENE_DROP) d->drop_t = -1;
    }
    b->intro_t = white_start;
    return 1;
}

static inline int bs11_update(BossBs05 *b, Player *p, Enemies *enemies, AudioMixer *mixer, int *health, float dt) {
    (void)mixer;
    Bs11Data *d = &b->d11;
    d->shake = fmaxf(0, d->shake - dt);
    if (b->state == BS05_IDLE) return 0;
    b->t += dt;
    b->state_t += dt;
    b->flash = fmaxf(0, b->flash - dt);
    d->anim_t += dt * d->anim_rate;
    d->eye_invincible = fmaxf(0, d->eye_invincible - dt);
    if (d->blink > 0 && (d->eye_flash += dt) >= .1f) d->eye_flash = 0, d->blink--;
    if (b->state == BS05_DEAD) return 0;
    if (b->state != BS05_INTRO && b->state != BS05_DYING) b->fight_t += dt;
    bs11_shots(b, p, enemies, health);
    const float t = b->state_t, f = (float)b->facing;
    switch (b->state) {
    case BS05_INTRO:
        if (d->drop_t >= 0) d->drop_t += dt;
        if (b->intro_t < 0) bs11_intro(b, p, dt);
        else {
            const float before = b->intro_t, white = bs05_card_white(b);
            b->intro_t += dt;
            /* skipped mid-drop: BossAppearing goes on under the white */
            if (d->skipped && d->scene == BS11_SCENE_DROP && b->z > b->arena[1])
                bs11_fall(b, BS11_GRAVITY * 10.0f, 2500.0f, dt);
            /* SetBossReady at the white peak: Note_3, BossReadyBattle; Call's EPDA_Pl02_Stay, Sanda's last flag */
            if (b->intro_t >= white && b->z != BS11_FLOOR) b->y = BS11_SPAWN_Y, b->z = BS11_FLOOR;
            if (b->intro_t >= white) bs11_anim(d, "Bs11_Stay", 1, 1);
            if (before < white && b->intro_t >= white) {
                d->scene = BS11_SCENE_LANDED;
                bs11_call_anim(d, BS11_CALL_STAY);
                d->demo_events |= BS11_DEMO_SANDA_LAST;
            }
            if (b->intro_t >= bs05_card_end(b)) {  /* BossNotifyState 7: StateInit -> StateStay, MS0015 */
                b->y = BS11_SPAWN_Y;
                b->z = BS11_FLOOR;
                d->talk = 1;
                d->select = 1;
                bs11_call_anim(d, BS11_CALL_NONE);  /* PlayerWaiting */
                bs11_begin(b, p, BS11_STAY);
            }
        }
        break;
    case BS11_STAY:
        if (t >= BS11_STAY_TIME) bs11_action(b, p);
        break;
    case BS11_TURN1:
        if (t >= .45f) {
            b->facing = -b->facing;
            bs11_anim(d, "Bs11_Turn02", 0, 1);
            bs11_state(b, BS11_TURN2);
        }
        break;
    case BS11_TURN2:
        if (t >= .70f) {
            if (d->turn_next) bs11_begin(b, p, d->turn_next);
            else {
                d->select = 1;
                bs11_begin(b, p, BS11_STAY);
            }
            d->turn_next = 0;
        }
        break;
    case BS11_JUMP_HERALD:
        if (t >= .6333f) bs11_begin(b, p, BS11_JUMP_UP);
        break;
    case BS11_JUMP_UP:
    case BS11_JUMP_DOWN: {
        const int landed = bs11_fall(b, BS11_GRAVITY, BS11_TERMINAL, dt);
        if (b->state == BS11_JUMP_UP && t >= .45f && strcmp(d->anim, "Bs11_Jump_Start") == 0)
            bs11_anim(d, "Bs11_Jump_Gain", 1, 1);
        if (b->state == BS11_JUMP_DOWN && t >= .4333f && strcmp(d->anim, "Bs11_Jump_Top") == 0)
            bs11_anim(d, "Bs11_Jump_Down", 1, 1);
        if (bs11_jump_hits_wall(b)) {
            bs11_begin(b, p, BS11_WALL1);
            break;
        }
        if (landed) {
            d->reversal = bs11_need_turn(b, p);
            bs11_begin(b, p, BS11_LANDING);
        } else if (b->state == BS11_JUMP_UP && b->vz < 1.0f) bs11_begin(b, p, BS11_JUMP_DOWN);
        break;
    }
    case BS11_LANDING:
        if (d->landing_type == 2) {  /* LandingReversal */
            if (d->landing_step == 0 && t >= .0667f) {
                b->facing = -b->facing;
                d->landing_step = 1;
                bs11_anim(d, "Bs11_Landing_Turn02", 0, 1);
            } else if (d->landing_step == 1 && t >= .0667f + .70f) d->landing_step = 3;
        } else if (d->landing_type == 0) {
            b->y += b->vy * dt;
            if (d->landing_step == 0 && t >= .0833f) {
                b->vy = 0;
                d->landing_step = 1;
                bs11_anim(d, "Bs11_Jump_Landing02", 0, 2);
            } else if (d->landing_step == 1 && t >= .0833f + .1083f) {
                if (!d->blind && !bs11_can_jump(b)) {
                    d->landing_type = 1;
                    d->landing_step = 2;
                    bs11_anim(d, "Bs11_Jump_Landing_ToStay", 0, 2);
                    b->state_t = 0;
                } else {
                    d->select = 0;  /* still room (or blind): the next hop at once */
                    bs11_begin(b, p, BS11_STAY);
                }
            }
        } else if (t >= .5f) d->landing_step = 3;
        if (d->landing_step == 3) {  /* finished: Stay, Sleep .2 */
            d->landing_step = 4;
            b->state_t = 0;
            bs11_anim(d, "Bs11_Stay", 1, 1);
        } else if (d->landing_step == 4 && t >= .2f) {
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_WALL1:  /* hanging on the wall (PHYS_Flying) */
        if (t >= .2833f) {
            b->facing = -b->facing;
            bs11_begin(b, p, BS11_WALL2);
        }
        break;
    case BS11_WALL2: {
        if ((b->facing > 0 && b->y > d->after_limits[0]) || (b->facing < 0 && b->y < d->after_limits[1])) b->vy = 0;
        if (bs11_fall(b, BS11_GRAVITY, BS11_TERMINAL, dt)) bs11_begin(b, p, BS11_WALL_LANDING);
        break;
    }
    case BS11_WALL_LANDING:
        if (t >= .9667f) {
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_FLAT_HERALD:  /* FinishAnim(Herald), SetGun SE, PreShootHorizonWaitTime */
        if (t >= 1.15f && t - dt < 1.15f) bs11_se(d, "bs11_set_arm");
        if (t >= 1.15f + .5f) bs11_begin(b, p, BS11_FLAT);
        break;
    case BS11_FLAT:
        if (!p->grounded) d->fine_ground = 0;
        if ((d->fire_t -= dt) <= 0) {
            d->fire_t += BS11_SHOOT_SPAN;
            bs11_anim(d, "Bs11_AttackFlat", 0, 1);
            bs11_fire(b, enemies, 0);
        }
        if ((d->rapid_t -= dt) <= 0) {
            d->rapid_t = -1;
            bs11_begin(b, p, BS11_FLAT_RETURN);
        }
        break;
    case BS11_FLAT_RETURN:
        if (!p->grounded) d->fine_ground = 0;
        if (t >= 1.0167f) {
            if (d->fine_ground && !d->fine_done[1]) d->fine_done[1] = 1, d->fine_play++;  /* ResultFinePlay1 */
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_DOWN_HERALD:
        if (!p->grounded) d->fine_ground = 0;
        if (t >= .9333f) {
            bs11_se(d, "bs11_set_arm");
            bs11_begin(b, p, BS11_DOWN_NECK);
        }
        break;
    case BS11_DOWN_NECK:
        if (!p->grounded) d->fine_ground = 0;
        d->neck_t += dt;
        d->neck = d->neck_from + (d->neck_to - d->neck_from) * fminf(1, d->neck_t / d->neck_time);
        if (d->neck_t >= d->neck_time) bs11_begin(b, p, d->blind ? BS11_DOWN_BLIND : BS11_DOWN);
        break;
    case BS11_DOWN:
        if (!p->grounded) d->fine_ground = 0;
        if ((d->fire_t -= dt) <= 0) {
            d->fire_t += BS11_SHOOT_SPAN;
            bs11_anim(d, "Bs11_AttackAbove", 0, 1);
            bs11_fire(b, enemies, 1);
        }
        if ((d->rapid_t -= dt) <= 0) {
            d->rapid_t = -1;
            bs11_begin(b, p, --d->shoot_sets > 0 ? BS11_DOWN_SPAN : BS11_DOWN_RETURN);
        }
        break;
    case BS11_DOWN_SPAN:  /* SpanShootDownhill[0] */
        if (!p->grounded) d->fine_ground = 0;
        if (t >= .6f) bs11_begin(b, p, BS11_DOWN_NECK);
        break;
    case BS11_DOWN_BLIND: {  /* the sweep -20 -> 0, -16, 20, 4, 40 with .3 pauses, firing all along */
        if (!p->grounded) d->fine_ground = 0;
        if ((d->fire_t -= dt) <= 0) {
            d->fire_t += BS11_SHOOT_SPAN;
            bs11_anim(d, "Bs11_AttackAbove", 0, 1);
            bs11_fire(b, enemies, 1);
        }
        if (d->neck_pause > 0) {
            d->neck_pause -= dt;
            break;
        }
        d->neck += BS11_NECK_SPEED * dt * (float)d->neck_dir;
        const float step = (BS11_MAX_NECK - BS11_MIN_NECK) / 3.0f;
        if (d->neck_dir > 0 && d->neck > BS11_MIN_NECK + step * (float)d->neck_phase) {
            if (d->neck_phase >= 3) {
                d->neck = BS11_MAX_NECK;
                bs11_begin(b, p, BS11_DOWN_RETURN);
                break;
            }
            d->neck = BS11_MIN_NECK + step * (float)d->neck_phase;
            d->neck_dir = -1;
            d->neck_pause = .3f;
        } else if (d->neck_dir < 0 && d->neck < BS11_MIN_NECK + step * (float)(d->neck_phase - 1) + 4.0f) {
            d->neck = BS11_MIN_NECK + step * (float)(d->neck_phase - 1) + 4.0f;
            d->neck_dir = 1;
            d->neck_phase++;
            d->neck_pause = .3f;
        }
        break;
    }
    case BS11_DOWN_RETURN:  /* Sleep .8, the neck back to 0 over RotNeckTimeReturn with AttackAbove_Return */
        if (!p->grounded) d->fine_ground = 0;
        if (t >= .8f && t - dt < .8f) bs11_anim(d, "Bs11_AttackAbove_Return", 0, 1);
        if (t >= .8f) d->neck = d->neck_from * (1 - fminf(1, (t - .8f) / .5f));
        if (t >= .8f + .8833f) {
            d->neck = 0;
            if (d->fine_ground && !d->fine_done[1]) d->fine_done[1] = 1, d->fine_play++;
            if (d->bite) {
                d->select = 0;
                b->action = BS11_ACT_BITE;
            } else d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_BITE_PREPARE:
        if (t >= .7333f) bs11_begin(b, p, BS11_BITE_MOVE);
        break;
    case BS11_BITE_MOVE: {
        const float speed = BS11_BITE_SPEED * (d->blind ? .6f : 1.0f);  /* BiteMoveBlindRate */
        b->vy = fminf(speed, fabsf(b->vy) + BS11_BITE_SPEED * dt) * f;
        b->y += b->vy * dt;
        if (bs11_bite_target(b, p, enemies) || bs11_bite_wall(b, 10.0f)) bs11_begin(b, p, BS11_BITE_HERALD);
        break;
    }
    case BS11_BITE_HERALD:  /* FinishAnim(Bite_Herald), BiteHeraldWaitTime */
        if (t >= .25f + .05f) bs11_begin(b, p, BS11_BITE);
        break;
    case BS11_BITE: {
        b->vy = fminf(BS11_BITE_LUNGE, fabsf(b->vy) + 6000.0f * dt) * f;
        b->y += b->vy * dt;
        const int wall = bs11_bite_wall(b, 50.0f);
        if (wall || fabsf(b->y - d->bite_start_y) > BS11_BITE_RANGE) {
            b->vy = 0;
            d->prey = bs11_prey_choice(b, p, enemies);
            if (d->prey != BS11_PREY_NONE && enemies) enemies_bs11_eat(enemies, d->prey_target);  /* StatePreyDeath */
            bs11_begin(b, p, d->prey == BS11_PREY_NONE ? BS11_BITE_RETURN : BS11_PREY_HERALD);
        }
        break;
    }
    case BS11_BITE_RETURN:
        if (t >= .6833f) {
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_PREY_HERALD:
        if (t >= .4833f + .05f) bs11_begin(b, p, BS11_PREY);
        break;
    case BS11_PREY:  /* PreyTime .82: BootPreyeEffect at 40 % */
        if (t >= .328f && t - dt < .328f) d->fx_events |= BS11_FX_PREY;
        if (t >= .82f) {
            if (d->prey == BS11_PREY_ZK35) {
                bs11_begin(b, p, BS11_PREY_DAMAGE);
                b->flash = .3f;
                bs11_damage(b, enemies, BS11_PREY_DAMAGE_NUM, health);  /* BootPreyDamage, FINE PLAY 0 once */
                if (!d->fine_done[0]) d->fine_done[0] = 1, d->fine_play++;
            } else if (d->prey == BS11_PREY_ZK34) bs11_begin(b, p, BS11_PREY_RECOVERY);
            else {
                d->select = 1;
                bs11_begin(b, p, BS11_STAY);
            }
        }
        break;
    case BS11_PREY_DAMAGE:
        if (t >= 2.3333f + .2f) {
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_PREY_RECOVERY:
        if (t >= 1.5333f + .2f) {
            d->blind_index = 0;  /* ResetTableInfo */
            d->eye_accept = 1;   /* EndState */
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS11_CALL_HERALD:
        if (t >= .70f) bs11_begin(b, p, BS11_CALL);
        break;
    case BS11_CALL:  /* Sleep .6, CreateFriend, Sleep 5.4 */
        if (t >= .6f && t - dt < .6f) bs11_call_friend(b, p, enemies);
        if (t >= 6.0f) bs11_begin(b, p, BS11_CALL_RETURN);
        break;
    case BS11_CALL_RETURN:
        if (t >= .5f) {
            d->call_enemy = 0;
            bs11_setting(b, p, BS11_BITE_PREPARE);
        }
        break;
    case BS11_BREAK_EYE:
        b->vy = fmaxf(-1000.0f, fminf(1000.0f, b->vy - f * 1000.0f * dt));
        if (bs11_fall(b, BS11_GRAVITY, BS11_TERMINAL, dt)) bs11_begin(b, p, BS11_BREAK_EYE_LANDING);
        break;
    case BS11_BREAK_EYE_LANDING:
        if (t >= .70f) {
            d->select = 1;
            bs11_begin(b, p, BS11_STAY);
        }
        break;
    case BS05_DYING: {  /* BossBeforeDying, and SubSeq_BossBattleEndScene meanwhile */
        const float before = d->death_t;
        d->death_t += dt;
        if (b->z > b->arena[1]) bs11_fall(b, BS11_GRAVITY, BS11_TERMINAL, dt);
        b->vy = 0;
        if (d->landing_step == 1) {  /* after StatePreyDamage: its Damage clip, then Death */
            if (t >= 2.3333f && strcmp(d->anim, "Bs11_Damage") == 0) bs11_anim(d, "Bs11_Death", 0, 1);
        } else if (strcmp(d->anim, "Bs11_Sight_DM") == 0 && d->anim_t >= .2667f && b->z <= b->arena[1]) {
            bs11_anim(d, "Bs11_Sight_DM_Landing", 0, 1);
        } else if (strcmp(d->anim, "Bs11_Sight_DM_Landing") == 0 && d->anim_t >= .70f) {
            bs11_se(d, "bs11_down");
            bs11_anim(d, "Bs11_Death", 0, 1);
        }
        if (d->death_t < BS11_END_GONE && (d->explode_t -= dt) <= 0) {
            d->explode_t += .2f;
            bs11_explode(b);
        }
        if (before < BS11_END_WARP && d->death_t >= BS11_END_WARP) {
            bs11_warp(p, BS11_CALL_Y, BS11_FLOOR, 1);
            d->demo_events |= BS11_DEMO_SANDA_WIN;  /* Npc03_CallStage_ForcedBattle_Win replaces BsDemo_Npc03 */
        }
        if (before < BS11_END_SNAP && d->death_t >= BS11_END_SNAP) d->demo_events |= BS11_DEMO_SANDA_NEXT;
        if (d->death_t >= BS11_END_CLEAR) bs05_state(b, BS05_DEAD);
        break;
    }
    default: break;
    }
    if (b->state != BS05_INTRO && b->state != BS05_DYING) bs11_clamp(b);
    /* MN9Shell_Bs11Shield HitAttack (Damage 2, bZoneHit), and its touches on the called enemies */
    if (bs11_hittable(b)) {
        float shields[9][4];
        for (int k = 0; k < 9; k++) bs11_shield_box(b, k, shields[k]);
        if (enemies) enemies_bs11_shields(enemies, (const float (*)[4])shields, 9, BS11_HEAD_SHIELD);
        if (p->dead_time <= 0 && player_vulnerable(p))
            for (int k = 0; k < 9; k++)
                if (bs11_player_in(p, shields[k])) {
                    player_hurt_combat(p, BS11_SHIELD_DAMAGE, b->y);
                    break;
                }
    }
    return 0;
}

/* The fight's clip from the state's anim (the AnimTree's sequence for it). */
static inline int bs11_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]) {
    const Bs11Data *d = &b->d11;
    if (b->state == BS05_IDLE || (b->state == BS05_INTRO && d->scene < BS11_SCENE_DROP && b->intro_t < 0)) return 0;
    if ((b->state == BS05_DYING || b->state == BS05_DEAD) && d->death_t >= BS11_END_GONE) return 0;
    *clip = d->anim ? d->anim : "Bs11_Stay";
    *time = d->anim_t;
    *loop = d->anim_loop;
    const float yaw = b->facing > 0 ? 0 : 3.14159265f;
    const float c = cosf(yaw), s = sinf(yaw);
    const float m[12] = {c, s, 0, -s, c, 0, 0, 0, 1, b->plane_x, b->y, b->z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* Bs11_AnimTree's AnimNodeMirror on CurrentYawLR. */
static inline int bs11_mirrored(const BossBs05 *b) { return b->state != BS05_IDLE && b->facing < 0; }

/* After the result (t from ResultBasic's GetWeapon, < 0 before): at 1 Npc03_CallStage_BsBattle_AfterEv replaces
   Sanda, the AlWays walls go and the BsEnd ones ride the Matinee; Elevator_Stop at its end. */
static inline void bs11_epilogue(BossBs05 *b, float t) {
    Bs11Data *d = &b->d11;
    const float before = d->epilogue_t;
    d->epilogue_t = t;
    if (!b->k9 || t < 0) return;
    if (before < BS11_EPILOGUE_SWAP && t >= BS11_EPILOGUE_SWAP) d->demo_events |= BS11_DEMO_SANDA_AFTER;
    if (before < BS11_EPILOGUE_STOP && t >= BS11_EPILOGUE_STOP) bs11_se(d, "elevator_stop");
}

/* InterpData_10's ScrollMesh group (IMF_RelativeToInitial Z): linear to 1600.82 at 2.9587, linear to 1626.63 at
   3.0057, then CurveAuto (leave tangent 540.67, arrive 0) to 3244.05 at 6. */
static inline float bs11_elevator_rise(float t) {
    if (t <= 0) return 0;
    if (t < 2.9586692f) return 1600.8228f * t / 2.9586692f;
    if (t < 3.0056777f) return 1600.8228f + (1626.6309f - 1600.8228f) * (t - 2.9586692f) / (3.0056777f - 2.9586692f);
    if (t >= 6.0f) return 3244.0503f;
    const float span = 6.0f - 3.0056777f, s = (t - 3.0056777f) / span, s2 = s * s, s3 = s2 * s;
    return (2 * s3 - 3 * s2 + 1) * 1626.6309f + (s3 - 2 * s2 + s) * span * 540.6749f + (-2 * s3 + 3 * s2) * 3244.0503f;
}

/* DamageBlink adds equal RGB to the eye material; it doesn't hide the eye. */
static inline int bs11_eye_flash(const BossBs05 *b) {
    return b->d11.eye && b->d11.blink > 0 && b->d11.eye_flash < .05f;
}

static inline uint32_t bs11_body(const BossBs05 *b) {
    return CHAR_BODY_NORMAL | (b->d11.eye ? 0u : (uint32_t)CHAR_WEAPON_HIDDEN);
}

/* Mesh-space rotation of a bone's subtree about the X axis (the depth axis) through a pivot. */
static inline void bs11_rotate_subtree(const Character *c, float (*skin)[12], int root, uint8_t flag, const float pivot[3],
                                       const float axis[3], float angle) {
    const float cs = cosf(angle), sn = sinf(angle), t = 1 - cs;
    const float x = axis[0], y = axis[1], z = axis[2];
    /* Rodrigues rotation as a row-vector matrix: v' = v R */
    const float r[9] = {t * x * x + cs, t * x * y + sn * z, t * x * z - sn * y,
                        t * x * y - sn * z, t * y * y + cs, t * y * z + sn * x,
                        t * x * z + sn * y, t * y * z - sn * x, t * z * z + cs};
    for (uint32_t bone = 0; bone < c->bone_count; bone++) {
        if (!(c->bone_flags[bone] & flag)) continue;
        int k = (int)bone, guard = 0;
        while (k >= 0 && k != root && guard++ < 128) {
            const int parent = c->parents[k];
            if (parent == k) { k = -1; break; }
            k = parent;
        }
        if (k != root) continue;
        float *m = skin[bone];
        float out[12];
        for (int row = 0; row < 3; row++)
            for (int j = 0; j < 3; j++)
                out[row * 3 + j] = m[row * 3] * r[j] + m[row * 3 + 1] * r[3 + j] + m[row * 3 + 2] * r[6 + j];
        const float tr[3] = {m[9] - pivot[0], m[10] - pivot[1], m[11] - pivot[2]};
        for (int j = 0; j < 3; j++) out[9 + j] = tr[0] * r[j] + tr[1] * r[3 + j] + tr[2] * r[6 + j] + pivot[j];
        memcpy(m, out, sizeof(out));
    }
}

/* A bone's posed origin and local X axis in mesh space. */
static inline void bs11_bone_frame(const Character *c, const float (*skin)[12], int bone, float origin[3], float axis[3]) {
    const float *ib = c->inv_bind[bone], *m = skin[bone];
    /* inv_bind maps mesh to bone space; its rotation is orthonormal: the bind origin is -t R^T, the X axis R's column 0 */
    const float o[3] = {-(ib[9] * ib[0] + ib[10] * ib[1] + ib[11] * ib[2]),
                        -(ib[9] * ib[3] + ib[10] * ib[4] + ib[11] * ib[5]),
                        -(ib[9] * ib[6] + ib[10] * ib[7] + ib[11] * ib[8])};
    const float x[3] = {ib[0], ib[3], ib[6]};
    float length = 0;
    for (int j = 0; j < 3; j++) {
        origin[j] = o[0] * m[j] + o[1] * m[3 + j] + o[2] * m[6 + j] + m[9 + j];
        axis[j] = x[0] * m[j] + x[1] * m[3 + j] + x[2] * m[6 + j];
        length += axis[j] * axis[j];
    }
    length = length > 1e-12f ? 1 / sqrtf(length) : 0;
    for (int j = 0; j < 3; j++) axis[j] *= length;
}

#define BS11_BONE_NECK 64  /* asset-importer bosses.rs BS11_BONE_NECK / _SAW */
#define BS11_BONE_SAW 128

/* The blind cylinder is narrower than the mesh in the eye recoil and bite recovery. Fit those poses between
   the shaft walls, without changing the root motion, bite reach, or the eye probe used for the wall rebound. */
static inline void bs11_fit_recovery(const BossBs05 *b, const Character *c, const float (*skin)[12], float model[12]) {
    if (b->state != BS11_BREAK_EYE && b->state != BS11_BREAK_EYE_LANDING &&
        !(b->state == BS11_BITE_RETURN && b->d11.blind)) return;

    /* Project the skin matrices onto world Y and skin only that coordinate. Keep the model translation
       out of the weighted sum so min/max are relative to the pivot. */
    float lateral[c->bone_count][4];
    for (uint32_t bone = 0; bone < c->bone_count; bone++)
        for (int j = 0; j < 4; j++) {
            const float *row = skin[bone] + j * 3;
            lateral[bone][j] = row[0] * model[1] + row[1] * model[4] + row[2] * model[7];
        }
    float lo = 0, hi = 0;
    for (uint32_t i = 0; i < c->vertex_count; i++) {
        const CharVertex *v = &c->vertices[i];
        float y = 0;
        for (int j = 0; j < 4 && v->weight[j]; j++) {
            const float *m = lateral[v->bone[j] < c->bone_count ? v->bone[j] : 0];
            y += (v->pos[0] * m[0] + v->pos[1] * m[1] + v->pos[2] * m[2] + m[3]) *
                 (v->weight[j] * (1.0f / 255.0f));
        }
        if (y < lo) lo = y;
        if (y > hi) hi = y;
    }
    model[10] = fmaxf(b->d11.limits[0] - lo, fminf(model[10], b->d11.limits[1] - hi));
}

/* After the pose and its mirror: Neck_Rotation (M_Head1 subtree, -NowNeckAngle about the depth axis: positive angles
   point the head and gun down ahead) and Saw_Rotation (the five saw subtrees about their own X); then the sockets. */
static inline void bs11_adjust_pose(BossBs05 *b, const Character *c, float (*skin)[12], float model[12]) {
    Bs11Data *d = &b->d11;
    if (c->bone_flags) {
        const int sawing = b->state != BS05_DYING && b->state != BS05_DEAD && !(b->state == BS05_INTRO && b->intro_t >= 0);
        const float saw = sawing ? -fmodf(b->t * BS11_SAW_SPEED, 360.0f) * .017453293f : 0.0f;
        for (uint32_t bone = 0; bone < c->bone_count; bone++) {
            const uint8_t flags = c->bone_flags[bone];
            const int parent = c->parents[bone];
            const uint8_t inherited = parent >= 0 && parent != (int)bone ? c->bone_flags[parent] : 0;
            float origin[3], axis[3];
            if ((flags & BS11_BONE_NECK) && !(inherited & BS11_BONE_NECK) && d->neck != 0) {
                bs11_bone_frame(c, (const float (*)[12])skin, (int)bone, origin, axis);
                const float depth[3] = {1, 0, 0};
                bs11_rotate_subtree(c, skin, (int)bone, BS11_BONE_NECK, origin, depth, -d->neck * .017453293f);
            }
            if ((flags & BS11_BONE_SAW) && !(inherited & BS11_BONE_SAW) && saw != 0) {
                bs11_bone_frame(c, (const float (*)[12])skin, (int)bone, origin, axis);
                bs11_rotate_subtree(c, skin, (int)bone, BS11_BONE_SAW, origin, axis, saw);
            }
        }
    }
    bs11_fit_recovery(b, c, (const float (*)[12])skin, model);
    d->sockets_valid = 1;
    for (int k = 0; k < BS11_SOCKETS; k++)
        if (!character_socket(c, bs11_socket_names[k], (const float (*)[12])skin, model, d->sockets[k])) d->sockets_valid = 0;
    float fire[3], axes[9];
    d->fire_dir[0] = d->fire_dir[1] = 0;
    if (character_socket_frame(c, "Fire", (const float (*)[12])skin, model, fire, axes)) {
        /* Fire's RelativeRotation pitch is +16384: forward is the bone's +Z, projected onto the play plane. */
        const float length = hypotf(axes[7], axes[8]);
        if (length > 1e-6f) d->fire_dir[0] = axes[7] / length, d->fire_dir[1] = axes[8] / length;
    }
}

/* The elevator (CallElevator: Note_2 from the black fade on) and the shaft walls (CallScroll_N: the "AlWays" set
   scrolls up from the teleport, ModifyProperty_31 bMoveFlag). MN9ScrollMoveMesh.LoopUpdate warps a wall whose
   Location.Z passes CameraPos.Z + CheckCameraOutRange (1792) to MeshSize under its LinkScrollMesh; CameraPos is
   MN9GamePlayerCamera.GetCameraLocation = the side-scrolling camera's CameraLocationOld, which stands still while a
   CameraActor is the view target, then follows the player again after Return To Normal.
   camera_z: the gameplay camera this frame. _3 shown, the BsEnd ones hidden. */
static inline void bs11_room(BossBs05 *b, Level *level, float camera_z) {
    if (!level || !level->mover_state) return;
    const int scene_camera = (b->state == BS05_INTRO && b->d11.scene != BS11_SCENE_WAIT &&
                              b->intro_t < bs05_card_white(b)) ||
                             (b->d11.scene == BS11_SCENE_END && (b->state == BS05_DYING || b->state == BS05_DEAD) &&
                              b->d11.death_t >= BS11_END_CAMERA);
    if (!scene_camera) b->d11.wrap_z = camera_z;
    const float wrap_z = b->d11.wrap_z;
    const int down = b->k9 && b->state != BS05_IDLE && b->d11.warped;
    const int ending = down && b->d11.epilogue_t >= BS11_EPILOGUE_SWAP;
    const float scroll = down ? b->t * BS11_SCROLL_SPEED : 0.0f;
    int changed = 0;
    const int elevator = level_mover_find(level, "CallElevator");
    if (elevator >= 0) {
        const float z = down ? BS11_ELEVATOR_DROP : 0.0f;
        changed |= level->mover_state[elevator].offset[2] != z;
        level->mover_state[elevator].offset[2] = z;
    }
    static const int moving[9] = {3, 5, 6, 7, 8, 10, 12, 13, 14};
    static const int end_walls[4] = {15, 16, 2, 4};
    char name[32];
    for (int k = 0; k < 9; k++) {
        snprintf(name, sizeof(name), "CallScroll_%d", moving[k]);
        const int m = level_mover_find(level, name);
        if (m < 0) continue;
        const LevelMover *mover = &level->movers[m];
        const float top = wrap_z + BS11_SCROLL_SIZE, span = 9.0f * BS11_SCROLL_SIZE;
        float z = mover->location[2] + scroll;
        if (down) z = top - fmodf(fmodf(top - z, span) + span, span);
        const float offset = z - mover->location[2];
        /* _3 is hidden without collision (it would shut the door) until the teleport; Destroy_5 takes the AlWays set
           for the ending */
        const int gone = (moving[k] == 3 && !down) || ending;
        changed |= level->mover_state[m].offset[2] != offset || level->mover_state[m].destroyed != gone;
        level->mover_state[m].offset[2] = offset;
        level->mover_state[m].destroyed = gone;
    }
    /* BsEnd_ScrollMesh00..03 wait hidden for the elevator Matinee after the result; _0 (the entrance with the
       door) goes with the door at the teleport. */
    const float rise = ending ? bs11_elevator_rise(b->d11.epilogue_t - BS11_EPILOGUE_SWAP) : 0.0f;
    for (int k = 0; k < 5; k++) {
        snprintf(name, sizeof(name), "CallScroll_%d", k < 4 ? end_walls[k] : 0);
        const int m = level_mover_find(level, name);
        if (m < 0) continue;
        const int gone = k < 4 ? !ending : down;
        const float offset = k < 4 ? rise : 0.0f;
        if (level->mover_state[m].destroyed != gone || level->mover_state[m].offset[2] != offset) {
            level->mover_state[m].destroyed = gone;
            level->mover_state[m].offset[2] = offset;
            changed = 1;
        }
    }
    if (changed) level_movers_update(level);
}

static inline void bs11_loop(AudioMixer *mixer, const char *name, int on, int *playing) {
    if (on == *playing) return;
    const int cue = audio_find_cue(mixer->cue_bank, name);
    if (on) audio_play_bank_cue(mixer, cue, 1);
    else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    *playing = on;
}

static inline void bs11_effects(BossBs05 *b, EffectWorld *world, AudioMixer *mixer) {
    Bs11Data *d = &b->d11;
    if (!b->k9) return;  /* not set up yet (its effect handles are not -1 until bs11_init_stage) */
    const int fighting = b->state != BS05_IDLE && b->state != BS05_DEAD && !(b->state == BS05_DYING && d->death_t >= BS11_END_GONE);
    if (mixer && mixer->cue_bank) {
        for (int k = 0; k < d->se_count; k++) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->se[k]), 1);
        for (int k = 0; k < d->explosion_count; k++) audio_play(mixer, audio_find_cue(mixer->bank, "bomb"), 1.0f);
        for (int k = 0; k < d->reflect_count; k++)
            audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "shield_reflect"), 1);
        /* Gear_LP from BossAppearing for the whole fight, Call_LP while howling, Electric_LP while blind */
        bs11_loop(mixer, "bs11_gear", fighting && (b->state != BS05_INTRO || d->scene >= BS11_SCENE_DROP || b->intro_t >= 0),
                  &d->gear_loop);
        bs11_loop(mixer, "bs11_call", fighting && b->state == BS11_CALL, &d->call_loop);
        bs11_loop(mixer, "bs11_electric", fighting && d->blind && b->state != BS05_DYING, &d->electric_loop);
    }
    d->se_count = 0;
    if (world) {
        const float eye[3] = {bs11_socket(b, BS11_SOCKET_EYE, 0), bs11_socket(b, BS11_SOCKET_EYE, 1),
                              bs11_socket(b, BS11_SOCKET_EYE, 2)};
        const float head[3] = {bs11_socket(b, BS11_SOCKET_SHIELD + BS11_HEAD_SHIELD, 0),
                               bs11_socket(b, BS11_SOCKET_SHIELD + BS11_HEAD_SHIELD, 1),
                               bs11_socket(b, BS11_SOCKET_SHIELD + BS11_HEAD_SHIELD, 2)};
        const float center[3] = {bs11_socket(b, BS11_SOCKET_CENTER, 0), bs11_socket(b, BS11_SOCKET_CENTER, 1),
                                 bs11_socket(b, BS11_SOCKET_CENTER, 2)};
        if (d->fx_events & BS11_FX_DEATH) {
            const float at[3] = {eye[0], eye[1], eye[2] + 20.0f};
            fx_spawn(world, effects_find(world->lib, "death"), at);
        }
        if (d->fx_events & BS11_FX_CREATE) fx_spawn(world, effects_find(world->lib, "bs11_create"), eye);
        if (d->fx_events & BS11_FX_PREY) {  /* BootPreyeEffect: eff_death on Hit_Head, SetScale(3) */
            const int h = fx_spawn(world, effects_find(world->lib, "death"), head);
            fx_set_scale(world, h, 3);
        }
        if (d->fx_events & BS11_FX_DAMAGE) fx_spawn(world, effects_find(world->lib, "bs11_damage"), center);
        for (int k = 0; k < d->explosion_count; k++)
            fx_spawn_impact(world, effects_find(world->lib, d->explosions[k][3] ? "explode_large" : "explode"),
                            d->explosions[k]);
        for (int k = 0; k < d->reflect_count; k++) {
            const float at[3] = {b->plane_x, d->reflect_pos[k][0], d->reflect_pos[k][1]};
            fx_spawn_impact(world, effects_find(world->lib, "shield_reflect"), at);
        }
        struct { int *handle; int on; const char *name; const float *at; } loops[2] = {
            {&d->howl_fx, fighting && b->state == BS11_CALL, "bs11_howling", head},
            {&d->eye_fx, fighting && d->blind && b->state != BS05_DYING, "bs11_eye_damage", eye},
        };
        for (int k = 0; k < 2; k++) {
            if (loops[k].on) {
                if (!fx_alive(world, *loops[k].handle))
                    *loops[k].handle = fx_spawn(world, effects_find(world->lib, loops[k].name), loops[k].at);
                fx_move(world, *loops[k].handle, loops[k].at);
            } else if (*loops[k].handle >= 0) {
                fx_kill(world, *loops[k].handle);
                *loops[k].handle = -1;
            }
        }
    }
    d->fx_events = 0;
    d->explosion_count = 0;
    d->reflect_count = 0;
}

/* Debug: the fight at once (Note_3, the elevator down), as after the card. */
static inline void bs11_debug_fight(BossBs05 *b, Player *p) {
    Bs11Data *d = &b->d11;
    bs05_state(b, BS05_INTRO);
    d->warped = 1;
    d->scene = BS11_SCENE_LANDED;
    b->y = BS11_SPAWN_Y;
    b->z = BS11_FLOOR;
    bs11_warp(p, BS11_CALL_Y, BS11_FLOOR, 1);
    d->select = 1;
    bs11_begin(b, p, BS11_STAY);
}

#endif
