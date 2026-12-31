/* K9 (src/boss_bs11.h, the carriers in src/enemy_prison.h) at difficulty 0: its shields refract Call's shots without
   damage, five eye hits (8 each) break the eye and forward 40, 400 accumulated starts the end scene, the action tables'
   order, and with zk06.bin / zk34.bin / zk35.bin the called carriers: a bitten Zk35 costs 120 (StatePreyDamage), a
   bitten Zk34 grows a new eye (StatePreyRecovery). The start / end scenes with prison_sanda.h's Sanda, door and Call
   demo poses, the skip and the elevator epilogue. Args: [zk06.bin zk34.bin zk35.bin]. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "arena_boss.h"
#include "perf_test.h"
#include "prison_sanda.h"
#include "stage_package.h"

#define DT (1.0f / 60.0f)

static const float segs[][4] = {{34000, BS11_FLOOR, 37000, BS11_FLOOR},
                                {34432, BS11_FLOOR - 400, 34432, 0},
                                {36416, 0, 36416, BS11_FLOOR - 400},
                                {33800, BS11_TOP_FLOOR, 35300, BS11_TOP_FLOOR}};
static Character zk06, zk34, zk35, zk06box;
static int have_models;

static void fixture(Player *p, Level *lv, Enemies *s, BossBs05 *b) {
    *lv = (Level){0};
    lv->segments = segs;
    lv->segment_count = 4;
    lv->spawn_count = 1;
    lv->spawns[0][1] = BS11_CALL_Y;
    lv->spawns[0][2] = BS11_FLOOR;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
    p->unlimited_life = 1;
    const Character *models[ENEMY_TYPES] = {0};
    if (have_models) {
        models[ENEMY_ZK06] = &zk06;
        models[ENEMY_ZK34] = &zk34;
        models[ENEMY_ZK35] = &zk35;
        models[ENEMY_BOX] = &zk06box;
    }
    enemies_init(s, lv, models);
    s->count = 0;
    bs11_init_stage(b, &p->grid, lv, NULL);
    bs11_debug_fight(b, p);
    p->y = p->previous_y = BS11_CALL_Y;
    p->z = p->previous_z = BS11_FLOOR;
}

/* A buster shell crossing previous_y -> y at height z this update. */
static void shoot(Player *p, int k, float from, float to, float z) {
    Shot *s = &p->shots[k];
    memset(s, 0, sizeof(*s));
    s->active = 1;
    s->kind = SHOT_BUSTER;
    s->dir = to > from ? 1 : -1;
    s->life = 1;
    s->speed = 1000;
    s->damage = 8;
    s->previous_y = from;
    s->previous_z = z;
    s->pos[1] = to;
    s->pos[2] = z;
}

static void step(BossBs05 *b, Player *p, Enemies *s, int *health, int frames) {
    for (int f = 0; f < frames; f++) {
        bs11_update(b, p, s, NULL, health, DT);
        bs11_effects(b, NULL, NULL);
    }
}

static void call_barrier_contacts(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    player_set_character(&p, PLAYER_CALL);
    p.unlimited_life = 0;
    p.barrier = 1;
    const int hp = p.health;
    const int round = enemies_fire(&s, p.y + 240, p.z + 64, -BS11_BULLET_SPEED, 0, BS11_BULLET_LIFE, 0, 0,
                                   BS11_BULLET_DAMAGE);
    assert(round >= 0);
    enemies_update(&s, &p, &lv, &p.grid, .04f);
    const EnemyBullet *shot = &s.bullets[round];
    assert(shot->active && shot->shield_refracted && shot->vy > 0 && shot->vz > 0 && p.health == hp);
    assert(fabsf(shot->pos[1] - (p.y + 210)) < .01f && shot->life == .5f);
    assert(s.event_count == 1 && s.events[0].type == EEV_SHIELD && s.events[0].bullet == round);
    p.barrier = 0;  /* reflected shots are harmless even when the barrier drops */
    p.y = p.previous_y = shot->pos[1];
    enemies_update(&s, &p, &lv, &p.grid, .04f);
    assert(p.health == hp);
    enemies_update(&s, &p, &lv, &p.grid, .47f);
    assert(!shot->active && p.health == hp);

    p.barrier = 1;
    const int other = enemies_fire(&s, p.y - 240, p.z + 64, 1600, 0, 2, 0, 0, 2);
    assert(other >= 0);
    s.bullets[other].fx_kind = BULLET_FX_ZK18;
    enemies_update(&s, &p, &lv, &p.grid, .04f);
    assert(!s.bullets[other].active && p.health == hp);

    const int ricochet = enemies_fire_reflect(&s, p.y - 190, p.z + 64, 2500, 0, 0, 2, 2);
    assert(ricochet >= 0);
    enemies_update(&s, &p, &lv, &p.grid, .02f);
    assert(!s.bullets[ricochet].active && p.health == hp);

    p.y = bs11_socket(&b, BS11_SOCKET_SHIELD, 1);
    p.z = bs11_socket(&b, BS11_SOCKET_SHIELD, 2) - 64;
    bs11_update(&b, &p, &s, NULL, &health, 0);
    assert(p.barrier && p.health == hp - BS11_SHIELD_DAMAGE);
}

static void call_barrier_missile(void) {
    Player p; Level lv; static Enemies s; BossBs05 b;
    fixture(&p, &lv, &s, &b);
    player_set_character(&p, PLAYER_CALL);
    p.unlimited_life = 0;
    p.barrier = 1;
    const int hp = p.health;
    s.count = 1;
    s.e[0] = (Enemy){.type = ENEMY_ZK30, .alive = 1, .hold = 1, .y = p.y + 1000};
    EnemyBullet *missile = &s.bullets[0];
    *missile = (EnemyBullet){.active = 1, .fx_kind = BULLET_FX_ZK30, .missile_phase = ZK30_MISSILE_HOME,
                             .missile_owner = 0, .pos = {p.plane_x, p.y - 228, p.z + 64}, .speed = 400, .life = 2};
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(missile->missile_phase == ZK30_MISSILE_BLAST && p.health == hp);
    assert(s.event_count == 2 && s.events[0].type == EEV_SHIELD && s.events[1].type == EEV_BULLET_HIT);
    assert(fabsf(missile->pos[1] - (p.y - 225)) < .01f);
    /* Moving into the blast after interception still hurts: the blast isn't a shell contact. */
    p.y = p.previous_y = missile->pos[1] + 58;
    enemies_update(&s, &p, &lv, &p.grid, .11f);
    assert(!missile->active && p.barrier && p.health == hp - 2);
}

static void zk34_shield_contact(void) {
    Player p; Level lv; static Enemies s; BossBs05 b;
    fixture(&p, &lv, &s, &b);
    const float y = p.y + 250, z = p.z + 150;
    s.count = 1;
    s.e[0] = (Enemy){.type = ENEMY_ZK34, .variant = ZK34_BOSS_BATTLE, .alive = 1, .settled = 1,
                    .facing = -1, .state = EST_MOVE, .health = 2, .y = y, .z = p.z, .shield_y = y, .shield_z = z};
    s.e[0].laser_from[1] = y;
    s.e[0].laser_from[2] = z;
    shoot(&p, 0, y - 200, y + 100, z);
    p.shots[0].swept = 1;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.shots[0].refracted && s.e[0].health == 2 && s.e[0].y == y);
}

static void zk35_shot_contacts(void) {
    Player p; Level lv; static Enemies s; BossBs05 b;
    for (int test = 0; test < 3; test++) {
        fixture(&p, &lv, &s, &b);
        const float y = p.y + 250, z = p.z + 60;
        s.count = 1;
        s.e[0] = (Enemy){.type = ENEMY_ZK35, .alive = 1, .settled = 1, .head = 1, .y = y, .z = z,
                        .facing = -1, .wait = 1, .health = 99, .check_turn = test == 2,
                        .state = test == 2 ? EST_RETURN : EST_IDLE};
        s.e[0].laser_to[1] = y;
        s.e[0].laser_to[2] = z;
        s.e[0].laser_from[1] = y - 100;
        s.e[0].laser_from[2] = z + 140;
        shoot(&p, 0, y - 200, y + 100, test == 2 ? z + 140 : z + 50);
        p.shots[0].swept = 1;
        p.shots[0].collision_extent = test == 0 ? 0 : 40;
        enemies_update(&s, &p, &lv, &p.grid, 0);
        assert(p.shots[0].refracted == (test != 0));
        assert((s.e[0].state == EST_DAMAGE) == (test == 1));
        assert(s.e[0].health == 99);
    }
}

/* MN9Bs11Shield HitShield: refracted (HitAttack None), no damage to K9 or its eye. */
static void shields_refract(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    assert(b.state == BS11_STAY && b.facing == -1 && b.d11.eye && b.d11.eye_accept);
    /* from behind (K9 faces -Y) at the body's height: Hit_Hip / Hit_Center, never the eye */
    shoot(&p, 0, 36300, 35700, BS11_FLOOR + 183);
    step(&b, &p, &s, &health, 1);
    assert(p.shots[0].active && p.shots[0].refracted && p.shots[0].dir == 1);
    assert(b.weaken == 0 && b.d11.eye_health == BS11_EYE_HEALTH);
    /* low from the front: the leg shells, below the eye */
    shoot(&p, 1, 35100, 35600, BS11_FLOOR + 40);
    step(&b, &p, &s, &health, 1);
    assert(p.shots[1].refracted && b.weaken == 0 && b.d11.eye_health == BS11_EYE_HEALTH);
    puts("shields refract: ok");
}

/* MN9Bs11Eye: 40 HP, each hit forwarded; .1 s invulnerable; the fifth 8 breaks it (StateBreakEye, blind). */
static void eye_breaks(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    const float eye_y = bs11_socket(&b, BS11_SOCKET_EYE, 1), eye_z = bs11_socket(&b, BS11_SOCKET_EYE, 2);
    for (int hit = 1; hit <= 5; hit++) {
        b.state_t = 0;  /* hold StateStay */
        shoot(&p, hit, eye_y - 300, eye_y - 60, eye_z);
        step(&b, &p, &s, &health, 1);
        assert(!p.shots[hit].active);
        assert(b.weaken == 8.0f * (float)hit);
        if (hit < 5) {
            assert(b.d11.eye && b.d11.eye_health == BS11_EYE_HEALTH - 8 * hit && !b.d11.blind);
            assert(bs11_eye_flash(&b) && !(bs11_body(&b) & CHAR_WEAPON_HIDDEN));
            /* within DamageInvincibleTime a second shell hits but does not hurt */
            shoot(&p, 6, eye_y - 300, eye_y - 60, eye_z);
            step(&b, &p, &s, &health, 1);
            assert(b.weaken == 8.0f * (float)hit);
            step(&b, &p, &s, &health, 6);
        }
    }
    assert(!b.d11.eye && b.d11.blind && b.state == BS11_BREAK_EYE && b.weaken == 40);
    assert(!bs11_eye_flash(&b) && (bs11_body(&b) & CHAR_WEAPON_HIDDEN));
    /* blind: no eye to hit, the shot refracts off the head */
    step(&b, &p, &s, &health, 120);
    const float head_y = bs11_socket(&b, BS11_SOCKET_SHIELD + BS11_HEAD_SHIELD, 1);
    shoot(&p, 7, head_y - b.facing * 400, head_y - b.facing * 40, bs11_socket(&b, BS11_SOCKET_SHIELD + BS11_HEAD_SHIELD, 2));
    step(&b, &p, &s, &health, 1);
    assert(p.shots[7].refracted && b.weaken == 40);
    puts("eye: 5 hits, 40 forwarded, blind: ok");
}

/* Melee shells (Ray's claws here) hit the eye like a shot: damage forwarded, once per swing. */
static void melee_eye(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    player_set_character(&p, PLAYER_RAY);
    const float eye_y = bs11_socket(&b, BS11_SOCKET_EYE, 1), eye_z = bs11_socket(&b, BS11_SOCKET_EYE, 2);
    b.state_t = 0;
    p.facing = 1;
    p.y = p.previous_y = eye_y - 120;  /* MN9Shell_Pl03Scratch r120 h140 at (0, 120, 40) from the centre */
    p.z = p.previous_z = eye_z - 104;
    p.attack.state = ATTACK_CLAW;
    p.attack.level = 0;
    p.attack.time = 0.01f;
    p.attack.boss_hit = 0;
    float box[4];
    assert(player_attack_box(&p, box));
    step(&b, &p, &s, &health, 1);
    assert(p.attack.boss_hit && b.weaken == 12 && b.d11.eye_health == BS11_EYE_HEALTH - 12);
    step(&b, &p, &s, &health, 10);
    assert(b.weaken == 12);
    puts("melee on the eye: ok");
}

/* 400 accumulated: BossBeforeDying, the end scene, Call back at Note_0, then the result (DEAD). */
static void death(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    s.count = 5;
    s.e[4] = (Enemy){.type = ENEMY_BOX, .variant = BS11_CRATE_ZK35, .alive = 1};
    s.e[0] = (Enemy){.type = ENEMY_ZK34, .variant = ZK34_BOSS_BATTLE, .alive = 1, .state = EST_ATTACK};
    s.e[1] = (Enemy){.type = ENEMY_ZK35, .variant = ZK35_BOSS_BATTLE, .alive = 1};
    s.e[2] = (Enemy){.type = ENEMY_ZK06, .variant = ZK06_BS11_CARRIER, .alive = 1};
    s.e[3] = (Enemy){.type = ENEMY_ZK35, .variant = ZK35_NO_CONTAINER, .alive = 1};
    b.weaken = 384;
    const float eye_y = bs11_socket(&b, BS11_SOCKET_EYE, 1), eye_z = bs11_socket(&b, BS11_SOCKET_EYE, 2);
    shoot(&p, 0, eye_y - 300, eye_y - 60, eye_z);
    step(&b, &p, &s, &health, 1);
    assert(b.state == BS11_STAY && b.weaken == 392);
    step(&b, &p, &s, &health, 7);
    b.state_t = 0;
    shoot(&p, 1, eye_y - 300, eye_y - 60, eye_z);
    step(&b, &p, &s, &health, 1);
    assert(b.state == BS05_DYING && b.weaken == 400 && b.d11.scene == BS11_SCENE_END && bs11_scene(&b));
    assert(!s.e[0].alive && !s.e[1].alive && !s.e[2].alive && s.e[3].alive && !s.e[4].alive);
    assert(!arena_boss_gauge(STAGE_PRISON, &b));
    p.y = p.previous_y = 35000;
    int warped = 0, white = 0;
    for (int f = 0; f < 60 * 13 && b.state == BS05_DYING; f++) {
        step(&b, &p, &s, &health, 1);
        warped |= p.y == BS11_CALL_Y;
        white |= arena_boss_white(&b) >= 1.0f;
    }
    assert(b.state == BS05_DEAD && bs05_defeated(&b) && warped && white);
    const char *clip; float time, model[12]; int loop;
    assert(!bs11_pose(&b, &clip, &time, &loop, model));  /* destroyed at the white peak */
    puts("death at 400, end scene: ok");
}

/* NormalActionTable [Jump, ShootDownhill, Jump, ShootHorizon]; BreakEyeActionTable [Jump, ShootDownhill, Bite after
   CallEnemy]; and in a run the heralds follow the normal table. */
static void action_tables(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    BossBs05 t = b;
    const int normal[8] = {BS11_ACT_JUMP, BS11_ACT_DOWN, BS11_ACT_JUMP, BS11_ACT_FLAT,
                           BS11_ACT_JUMP, BS11_ACT_DOWN, BS11_ACT_JUMP, BS11_ACT_FLAT};
    t.d11.normal_index = 0;
    for (int k = 0; k < 8; k++) {
        bs11_select(&t);
        assert(t.action == normal[k] && !t.d11.call_enemy);
    }
    t.d11.blind = 1;
    const int blind[6] = {BS11_ACT_JUMP, BS11_ACT_DOWN, BS11_ACT_BITE, BS11_ACT_JUMP, BS11_ACT_DOWN, BS11_ACT_BITE};
    for (int k = 0; k < 6; k++) {
        bs11_select(&t);
        assert(t.action == blind[k] && t.d11.call_enemy == (k % 3 == 2));
    }
    /* the fight itself: Call far at the left wall, invulnerable. The first Jump chains hops to the wall; facing it
       (closer than Radius + 50) the later Jumps are skipped (StateJumpSetting), the table goes on. */
    p.y = p.previous_y = 34600;
    int order[5], count = 0, previous = -1;
    for (int f = 0; f < 60 * 40 && count < 5; f++) {
        step(&b, &p, &s, &health, 1);
        player_update(&p, &lv, NULL, &(PlayerInput){0}, DT);
        p.health = PLAYER_MAX_HEALTH;
        const int st = b.state;
        if (st != previous && (st == BS11_JUMP_HERALD || st == BS11_DOWN_HERALD || st == BS11_FLAT_HERALD))
            order[count++] = st;
        previous = st;
        assert(b.y >= b.d11.limits[0] - BS11_RADIUS && b.y <= b.d11.limits[1] + BS11_RADIUS);
    }
    const int expect[5] = {BS11_JUMP_HERALD, BS11_DOWN_HERALD, BS11_FLAT_HERALD, BS11_DOWN_HERALD, BS11_FLAT_HERALD};
    assert(count == 5);
    for (int k = 0; k < 5; k++) assert(order[k] == expect[k]);
    assert(!bs11_can_jump(&b));
    puts("action tables: ok");
}

static void bite_targeting(void) {
    Player p; Level lv; static Enemies s; BossBs05 b;
    fixture(&p, &lv, &s, &b);
    b.facing = 1;
    b.d11.blind = 1;
    float head[3];
    bs11_head(&b, head);
    s.count = 2;
    s.e[0] = (Enemy){.alive = 1, .type = ENEMY_ZK35, .x = head[0], .y = head[1] + 20, .z = head[2] + 245};
    s.e[1] = (Enemy){.alive = 1, .type = ENEMY_ZK35, .x = head[0], .y = head[1] + 90, .z = head[2]};
    assert(bs11_prey_choice(&b, &p, &s) == BS11_PREY_ZK35 && b.d11.prey_target == 1);
    s.e[1].alive = 0;
    p.y = head[1] + BS11_BITE_BOX_Y + 64;
    p.z = head[2] - 64;
    assert(bs11_prey_choice(&b, &p, &s) == BS11_PREY_NONE);

    p.y = BS11_CALL_Y;
    s.e[0].y = 36435;
    s.e[0].z = head[2];
    b.y = 36110;  /* the prey is in range but beyond the shaft's collision wall at 36416 */
    assert(bs11_prey_choice(&b, &p, &s) == BS11_PREY_NONE);

    b.d11.blind = 0;
    b.y = b.d11.limits[1] - BS11_RADIUS - 30;
    assert(!bs11_bite_wall(&b, 10) && bs11_bite_wall(&b, 50));
    b.d11.blind = 1;
    b.y = b.d11.limits[1] - bs11_default_sockets[BS11_SOCKET_FIRE][0] - 40;
    assert(bs11_bite_wall(&b, 50));
    b.y += 80;  /* once the gun itself is beyond the wall there is no crossing */
    assert(!bs11_bite_wall(&b, 50));

    for (int facing = -1; facing <= 1; facing += 2) {
        b.facing = facing;
        const float at_wall = b.d11.limits[facing > 0] - facing * bs11_default_sockets[BS11_SOCKET_EYE][0];
        b.y = at_wall - facing * 110;
        assert(!bs11_jump_hits_wall(&b));
        b.y = at_wall - facing * 90;
        assert(bs11_jump_hits_wall(&b));
        b.y = at_wall + facing * 110;
        assert(!bs11_jump_hits_wall(&b));
    }
}

static void horizontal_fine_play(void) {
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    fixture(&p, &lv, &s, &b);
    p.grounded = 0;
    bs11_setting(&b, &p, BS11_FLAT_HERALD);
    assert(b.state == BS11_FLAT_HERALD);
    step(&b, &p, &s, &health, 60);  /* land during the wind-up, before the volley */
    p.grounded = 1;
    step(&b, &p, &s, &health, 60 * 4);
    assert(arena_boss_take_fine_play(&b) == 1);
}

static void posed_fire(const char *path) {
    Player p; Level lv; static Enemies s; BossBs05 b;
    Character c;
    char error[256];
    if (character_load(&c, path, error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        assert(0);
    }
    fixture(&p, &lv, &s, &b);
    float skin[c.bone_count][12];
    for (int facing = -1; facing <= 1; facing += 2) {
        b.facing = facing;
        bs11_anim(&b.d11, "Bs11_AttackAbove_Capture", 1, 1);
        b.d11.neck = 30;
        const char *clip;
        float time, model[12];
        int loop;
        assert(bs11_pose(&b, &clip, &time, &loop, model));
        /* Pitch the posed rig another 12 degrees without changing the neck command. */
        const float pitch = -facing * .20943951f;
        for (int row = 0; row < 9; row += 3) {
            const float y = model[row + 1], z = model[row + 2];
            model[row + 1] = y * cosf(pitch) - z * sinf(pitch);
            model[row + 2] = y * sinf(pitch) + z * cosf(pitch);
        }
        const AnimLayer layer = {character_clip(&c, clip), time, loop};
        assert(layer.clip >= 0);
        character_pose(&c, NULL, &layer, 1, NULL, 0, 0, skin);
        if (bs11_mirrored(&b)) character_mirror(&c, skin);
        bs11_adjust_pose(&b, &c, skin, model);
        assert(b.d11.sockets_valid);
        const int i = facing > 0 ? 2 : 0;
        bs11_fire(&b, &s, 1);
        assert(s.bullets[i].active && s.bullets[i].vy * facing > 0 && s.bullets[i].vz < 0);
        assert(fabsf(s.bullets[i].speed - BS11_BULLET_SPEED) < .01f);
        assert(fabsf(s.bullets[i].vz + BS11_BULLET_SPEED * sinf(.73303829f)) < 8);
        bs11_fire(&b, &s, 0);
        assert(s.bullets[i + 1].vy == BS11_BULLET_SPEED * facing && s.bullets[i + 1].vz == 0);
    }
    character_free(&c);
}

/* Pose the shipped mesh as the game does, including its mirror and moving saws. */
static void pose_k9(BossBs05 *b, const Character *c, float (*skin)[12], float model[12]) {
    const char *clip;
    float time;
    int loop;
    assert(bs11_pose(b, &clip, &time, &loop, model));
    const AnimLayer layer = {character_clip(c, clip), time, loop};
    assert(layer.clip >= 0);
    character_pose(c, NULL, &layer, 1, NULL, 0, 0, skin);
    if (bs11_mirrored(b)) character_mirror(c, skin);
    bs11_adjust_pose(b, c, skin, model);
}

static void posed_walls(const char *mesh, const char *level) {
    Character c;
    Level lv;
    Player p;
    BossBs05 b;
    char error[256];
    assert(character_load(&c, mesh, error, sizeof(error)) == 0);
    assert(level_load(&lv, level, error, sizeof(error)) == 0);
    player_init(&p, &lv, NULL, 0);
    LevelVertex *verts = malloc(c.vertex_count * sizeof(*verts));
    assert(verts);
    float skin[c.bone_count][12];
    int okay = 1;
    for (int side = -1; side <= 1; side += 2) for (int test = 0; test < 2; test++) {
        const int facing = test ? side : -side;
        bs11_init_stage(&b, &p.grid, &lv, NULL);
        bs11_debug_fight(&b, &p);
        b.facing = facing;
        const float wall = b.d11.limits[side > 0];
        b.y = wall - side * (test ? BS11_BLIND_RADIUS : BS11_RADIUS);
        if (test) {
            b.d11.blind = 1;
            b.d11.eye = 0;
            bs11_begin(&b, &p, BS11_BITE_RETURN);
        } else {
            bs11_begin(&b, &p, BS11_JUMP_UP);
            b.z = BS11_FLOOR + 380;
            bs11_break_eye(&b, &p);
        }
        int health = BS11_HEALTH;
        float worst[2] = {-INFINITY, -INFINITY};
        int frames = 0;
        while (frames < 180 && (b.state == BS11_BREAK_EYE || b.state == BS11_BREAK_EYE_LANDING ||
                               b.state == BS11_BITE_RETURN)) {
            const float pivot = b.y;
            float model[12];
            pose_k9(&b, &c, skin, model);
            assert(b.y == pivot);
            assert(b.d11.sockets_valid);
            frames++;
            character_skin(&c, (const float (*)[12])skin, model, NULL, verts);
            for (uint32_t j = 0; j < c.vertex_count; j++) {
                worst[0] = fmaxf(worst[0], b.d11.limits[0] - verts[j].pos[1]);
                worst[1] = fmaxf(worst[1], verts[j].pos[1] - b.d11.limits[1]);
            }
            bs11_update(&b, &p, NULL, NULL, &health, DT);
        }
        printf("K9 %s facing %+d: %d frames, max overlap %.1f / %.1f\n", test ? "bite return" : "eye recoil",
               facing, frames, worst[0], worst[1]);
        assert(frames < 180 && frames > 30);
        okay &= worst[0] <= .05f && worst[1] <= .05f;
    }
    assert(okay);
    for (int facing = -1; facing <= 1; facing += 2) {
        bs11_init_stage(&b, &p.grid, &lv, NULL);
        bs11_debug_fight(&b, &p);
        b.facing = facing;
        b.d11.blind = 1;
        b.d11.eye = 0;
        bs11_begin(&b, &p, BS11_JUMP_UP);
        b.z += 380;
        float model[12];
        pose_k9(&b, &c, skin, model);
        b.y += b.d11.limits[facing > 0] - bs11_socket(&b, BS11_SOCKET_EYE, 1);
        pose_k9(&b, &c, skin, model);
        assert(bs11_jump_hits_wall(&b) && model[10] == b.y);
        int health = BS11_HEALTH;
        bs11_update(&b, &p, NULL, NULL, &health, DT);
        assert(b.state == BS11_WALL1 && b.vy == 0 && b.vz == 0);
        pose_k9(&b, &c, skin, model);
        assert(model[10] == b.y);
        step(&b, &p, NULL, &health, 17);
        assert(b.state == BS11_WALL2 && b.facing == -facing && b.vy * facing < 0);
        pose_k9(&b, &c, skin, model);
        assert(model[10] == b.y);
    }
    free(verts);
    player_free(&p);
    level_free(&lv);
    character_free(&c);
}

/* CreateFriend -> the carrier descends, drops its freight; the freight lands and starts. Returns the freight. */
static int called(BossBs05 *b, Player *p, Level *lv, Enemies *s, int zk35) {
    const int c = enemies_bs11_call(s, zk35, p->y, p->z + 64 + BS11_CALL_HEIGHT, p);
    assert(c >= 0 && s->e[c].type == ENEMY_ZK06 && s->e[c].carry >= 0);
    const int crate = s->e[c].carry, type = zk35 ? ENEMY_ZK35 : ENEMY_ZK34;
    assert(s->e[crate].type == ENEMY_BOX && s->e[crate].state == EST_CARRIED && s->e[crate].carry == c);
    float lowest = s->e[c].z;
    int f = -1, dropping = 0;
    for (int frames = 0; frames < 60 * 12 && f < 0; frames++) {
        player_update(p, lv, NULL, &(PlayerInput){0}, DT);
        p->health = PLAYER_MAX_HEALTH;
        enemies_update(s, p, lv, &p->grid, DT);
        if (s->e[c].state == EST_DROP && !dropping) {
            assert(s->e[c].anim == EA_DROP_OMEN);
            dropping = 1;
        }
        if (s->e[c].alive) lowest = fminf(lowest, s->e[c].z);
        for (int i = 0; i < s->count; i++)
            if (s->e[i].alive && s->e[i].type == type && s->e[i].settled && (!zk35 || s->e[i].grounded)) f = i;
    }
    assert(dropping && !s->e[crate].alive && f >= 0);
    assert(lowest <= p->z + 64 + BS11_CALL_HEIGHT - 700 + 10);  /* DropHeight 700 */
    assert(s->e[f].z >= BS11_FLOOR && s->e[f].z < BS11_FLOOR + 60);
    /* the empty carrier leaves upwards and is gone */
    for (int k = 0; k < 60 * 6 && s->e[c].alive; k++) enemies_update(s, p, lv, &p->grid, DT);
    assert(!s->e[c].alive);
    (void)b;
    return f;
}

/* Blind K9 with a freight under its mouth: Bite -> the prey. */
static void bite(BossBs05 *b, Player *p, Enemies *s, int *health, int f) {
    b->d11.eye = 0;
    b->d11.blind = 1;
    b->facing = s->e[f].y > b->y ? 1 : -1;
    b->y = s->e[f].y - b->facing * 230;  /* 'Hit_Head' 205 ahead, the bite lunges 90 */
    b->d11.sockets_valid = 0;
    p->y = p->previous_y = b->y - b->facing * 900;
    bs11_begin(b, p, BS11_BITE);
    for (int k = 0; k < 60 && (b->state == BS11_BITE || b->state == BS11_BITE_RETURN); k++) step(b, p, s, health, 1);
}

static void guard_look_back(Enemies *s, Enemy *guard, Player *p, const Level *lv) {
    guard->state = EST_MOVE;
    guard->charge = 3.0f;
    p->hidden = 1;
    p->z = BS11_FLOOR;
    p->y = p->previous_y = guard->y - 1100;
    s->rng = 3;  /* first look-back roll says no */
    for (int frame = 0; frame < 181; frame++) {
        enemies_update(s, p, lv, &p->grid, DT);
        assert(guard->state == EST_MOVE);
    }
    s->rng = 0;  /* second look-back roll says yes */
    for (int frame = 0; frame < 178; frame++) {
        enemies_update(s, p, lv, &p->grid, DT);
        assert(guard->state == EST_MOVE);
    }
    for (int frame = 0; frame < 3 && guard->state == EST_MOVE; frame++)
        enemies_update(s, p, lv, &p->grid, DT);
    assert(guard->state == EST_TURN);
}

static void carrier_early_break(void) {
    if (!have_models) return;
    Player p; Level lv; static Enemies s; BossBs05 b;
    fixture(&p, &lv, &s, &b);
    const int c = enemies_bs11_call(&s, 0, p.y, p.z + 540, &p);
    assert(c >= 0);
    Enemy *carrier = &s.e[c];
    const int crate = carrier->carry;
    assert(crate >= 0 && s.count == 2);
    carrier->state = EST_MOVE;
    carrier->vy = 200;
    carrier->speed_max = 600;
    p.y -= 450;
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(carrier->state == EST_TURN && carrier->vy < 0 && carrier->facing == 1);
    const float y = s.e[crate].y, z = s.e[crate].z;
    shoot(&p, 0, y - 250, y + 100, z);
    p.shots[0].swept = 1;
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(!s.e[crate].alive && carrier->carry < 0 && !p.shots[0].active);
    assert(s.count == 3 && s.e[2].alive && s.e[2].type == ENEMY_ZK34 && s.e[2].y == s.e[crate].y);
    assert(fabsf(s.e[2].y - y) < 10);
}

static void prey(void) {
    if (!have_models) {
        puts("prey: skipped (no zk06/zk34/zk35.bin)");
        return;
    }
    Player p; Level lv; static Enemies s; BossBs05 b; int health = BS11_HEALTH;
    /* Zk35 (bomb biter): StatePreyDamage, BootPreyDamage 120, FINE PLAY once */
    fixture(&p, &lv, &s, &b);
    int f = called(&b, &p, &lv, &s, 1);
    bite(&b, &p, &s, &health, f);
    assert(b.state == BS11_PREY_HERALD && b.d11.prey == BS11_PREY_ZK35 && !s.e[f].alive);
    step(&b, &p, &s, &health, 90);  /* Prey_Start .4833 + .05, PreyTime .82 */
    assert(b.state == BS11_PREY_DAMAGE && b.weaken == BS11_PREY_DAMAGE_NUM);
    assert(arena_boss_take_fine_play(&b) == 1 && arena_boss_take_fine_play(&b) == 0);
    /* Zk34: StatePreyRecovery, a new eye (damageable once it ends), the table back to its start */
    fixture(&p, &lv, &s, &b);
    f = called(&b, &p, &lv, &s, 0);
    bite(&b, &p, &s, &health, f);
    assert(b.state == BS11_PREY_HERALD && b.d11.prey == BS11_PREY_ZK34 && !s.e[f].alive);
    step(&b, &p, &s, &health, 90);
    assert(b.state == BS11_PREY_RECOVERY && b.d11.eye && !b.d11.eye_accept && !b.d11.blind && b.weaken == 0);
    step(&b, &p, &s, &health, 110);  /* Recovery 1.5333 + .2 */
    assert(b.d11.eye && b.d11.eye_accept && b.state == BS11_STAY && b.d11.blind_index == 0);
    /* Call nearer than the freight: no prey */
    fixture(&p, &lv, &s, &b);
    f = called(&b, &p, &lv, &s, 0);
    b.d11.blind = 1;
    b.facing = 1;
    b.y = s.e[f].y - 230;
    b.d11.sockets_valid = 0;
    p.y = p.previous_y = b.y + 300;  /* at 'Hit_Head' once the bite has lunged 90; the Zk34 65 behind it */
    bs11_begin(&b, &p, BS11_BITE);
    for (int k = 0; k < 60 && b.state == BS11_BITE; k++) step(&b, &p, &s, &health, 1);
    assert(b.state == BS11_BITE_RETURN && s.e[f].alive);
    /* a carrier touching K9's shells dies */
    const int c = enemies_bs11_call(&s, 0, b.y, bs11_socket(&b, BS11_SOCKET_CENTER, 2), &p);
    assert(c >= 0);
    b.state = BS11_STAY;
    b.state_t = 0;
    step(&b, &p, &s, &health, 1);
    assert(!s.e[c].alive);
    fixture(&p, &lv, &s, &b);
    f = called(&b, &p, &lv, &s, 0);
    guard_look_back(&s, &s.e[f], &p, &lv);
    puts("prey: Zk35 120, Zk34 new eye: ok");
}

/* ---- the start / end scenes (Map08_CallStage06b SubSeq_BossBattleStartScene / EndScene) with prison_sanda.h ---- */

typedef struct {
    Player p;
    Level lv;
    Enemies s;
    BossBs05 b;
    PrisonSanda ps;
    Prison prison;
    StageDialogueRun run;
    int health;
    float t;
} SceneRig;

/* Who plays the scenes (they never depend on it). */
static int scene_character = PLAYER_CALL;

/* Call at the top (z 640) left of MN9HostPlayerTrigger_2; the scene starts at once (bs11_init_stage + bs05_start). */
static void scene_rig(SceneRig *r) {
    memset(r, 0, sizeof(*r));
    r->lv = (Level){0};
    r->lv.segments = segs;
    r->lv.segment_count = 4;
    r->lv.spawn_count = 1;
    r->lv.spawns[0][1] = 34250;
    r->lv.spawns[0][2] = BS11_TOP_FLOOR;
    player_init(&r->p, &r->lv, NULL, 0);
    player_set_character(&r->p, scene_character);
    r->p.respawn_pending = 0;
    r->p.unlimited_life = 1;
    const Character *models[ENEMY_TYPES] = {0};
    enemies_init(&r->s, &r->lv, models);
    r->s.count = 0;
    prison_sanda_reset(&r->ps, PSD_DOOR_LEN, -1, -1, -1, -1, -1);
    r->health = BS11_HEALTH;
    r->p.y = r->p.previous_y = 34250;
    r->p.z = r->p.previous_z = BS11_TOP_FLOOR;
}

static void scene_start(SceneRig *r) {
    assert(bs11_can_enter(&r->p) == (r->p.y >= BS11_TRIGGER_Y));
    bs11_init_stage(&r->b, &r->p.grid, &r->lv, NULL);
    bs05_start(&r->b, NULL, NULL, NULL);
}

/* One frame in the mains' order: input (the walk), player, boss, its Kismet outputs, Sanda's scenes. */
static void scene_frame(SceneRig *r, float dt) {
    PlayerInput in = {0};
    if (bs11_walking(&r->b)) in.move = 1.0f;
    r->p.demo = bs11_scene(&r->b) && !bs11_walking(&r->b);
    player_update(&r->p, &r->lv, NULL, &in, dt);
    r->p.health = PLAYER_MAX_HEALTH;
    bs11_update(&r->b, &r->p, &r->s, NULL, &r->health, dt);
    bs11_effects(&r->b, NULL, NULL);
    prison_sanda_boss(&r->ps, &r->b.d11, NULL);
    prison_sanda_update(&r->ps, &r->p, &r->lv, &r->p.grid, NULL, &r->prison, &r->run, NULL, dt);
    r->t += dt;
}

static void performance_fight(void) {
    static const int rates[] = {20, 60, 120};
    for (unsigned rate = 0; rate < sizeof(rates) / sizeof(*rates); rate++) {
        const float dt = 1.0f / rates[rate];
        SceneRig r;
        scene_rig(&r);
        PerfTest test;
        perf_test_start(&test, PERF_TEST_PRISON, PERF_TEST_PRISON_ZONES, PERF_VARIANTS_PRISON);
        unsigned measured = 0;
        int places = 0, shots = 0;
        for (int frame = 0; test.active && frame < rates[rate] * 120; frame++) {
            if (places) scene_frame(&r, dt);
            const PerfTestFrame sample = {
                .frame_ms = 1000 * dt, .y = r.p.y, .z = r.p.z,
                .fight = bs05_active(&r.b) && r.b.state != BS05_INTRO,
            };
            const int variant = test.variant;
            PerfTestOut out;
            perf_test_frame(&test, &sample, dt, &out);
            if (out.place) {
                assert(!places++);
                r.p.y = r.p.previous_y = out.y;
                r.p.z = r.p.previous_z = out.z;
                assert(bs11_can_enter(&r.p));
                scene_start(&r);
            }
            if (out.skip_boss) bs11_skip(&r.b);
            assert(!out.kill_boss && !out.hold_finish && !out.boss_hold && !out.scene_start);
            if (test.phase == PERF_PHASE_MEASURE || out.line) {
                assert(sample.fight && r.b.d11.warped && r.p.z < 0);
            }
            shots += out.shot[0] != 0;
            if (out.line) {
                char zone[32], mode[32];
                unsigned frames;
                float fps;
                assert(sscanf(out.line, "T\t%31s\t%31s\t%u\t%f", zone, mode, &frames, &fps) == 4);
                assert(!strcmp(zone, "fight") && !strcmp(mode, perf_test_variant_name(variant)));
                assert(frames >= rates[rate] * PERF_TEST_MEASURE_S - 1 && fabsf(fps - rates[rate]) < .1f);
                assert(!(measured & (1u << variant)));
                measured |= 1u << variant;
            }
        }
        assert(!test.active && places == 1 && measured == PERF_VARIANTS_PRISON && shots == 11);
        player_free(&r.p);
    }
    puts("Prison performance test: live K9 fight, all twelve variants at 20/60/120 Hz: ok");
}

static float degrees(float radians) { return radians * 57.29578f; }

static void gameplay_camera(void) {
    /* Map08_CallStage_Persistent00.MN9CameraLimits_32, including its near face and bottom priority. */
    const CameraZone shaft = {.box = {34336, -4128, 36512, -2912}, .flags = 31, .speed = 4,
        .view = {0, 0, 0, -384}, .limit = {34336, -4128, 36512, -2912}, .too_tall = 2,
        .zoom_speed = 1.5f, .rotation_speed = 1};
    const int rates[] = {20, 60, 120};
    for (unsigned rate = 0; rate < sizeof(rates) / sizeof(*rates); rate++) {
        Player p; Level lv; static Enemies enemies; BossBs05 b;
        fixture(&p, &lv, &enemies, &b);
        Camera game = {.zones = &shaft, .zone_count = 1};
        camera_snap(&game, 0, BS11_LEFT, BS11_FLOOR, 1);
        const float left = game.pos[1], height = game.pos[2], dt = 1.0f / rates[rate];
        for (int direction = 0; direction < 2; direction++) {
            const float from = game.pos[1];
            for (int frame = 0; frame <= rates[rate] * 8; frame++) {
                const float u = (float)frame / (rates[rate] * 8);
                const float y = direction ? BS11_RIGHT - (BS11_RIGHT - BS11_LEFT) * u :
                                            BS11_LEFT + (BS11_RIGHT - BS11_LEFT) * u;
                camera_follow(&game, 0, y, BS11_FLOOR, direction ? -1 : 1, dt);
                Camera rendered = game;
                const float sx = arena_boss_card_camera(STAGE_PRISON, &b, &rendered);
                assert(fabsf(degrees(2 * atanf(1 / sx)) - 47) < .001f);
                assert(fabsf(rendered.pos[0] + 2100) < .01f);
                assert(rendered.pos[1] >= 35082.1f && rendered.pos[1] <= 35765.9f);
                for (int k = 0; k < 3; k++) assert(fabsf(rendered.pos[k] - game.pos[k]) < .001f);
                assert(fabsf(rendered.pos[2] - height) < .01f && rendered.pitch == game.pitch);
            }
            assert(direction ? from - game.pos[1] > 650 : game.pos[1] - from > 650);
        }
        printf("K9 camera %.0f Hz: return to left clamp %.5f -> %.5f\n", (double)rates[rate], left, game.pos[1]);
        fflush(stdout);
        /* Float interpolation at Y ~35000 settles within 0.06 units at 120 Hz. */
        assert(fabsf(game.pos[1] - left) < .1f);
        /* Both normal and skipped cards return at the white peak, not a second later at control release. */
        b.state = BS05_INTRO;
        b.d11.warped = 1;
        b.d11.scene = BS11_SCENE_LANDED;
        b.d11.drop_t = BS11_DROP_CAMERA + 1;
        b.intro_t = bs05_card_white(&b);
        for (int skipped = 0; skipped < 2; skipped++) {
            b.d7.card_skipped = skipped;
            Camera rendered = game;
            assert(arena_boss_card_camera(STAGE_PRISON, &b, &rendered) == VIEW_SX);
            assert(!memcmp(rendered.pos, game.pos, sizeof(game.pos)));
        }
        b.state = BS11_STAY;
        b.t = .1f;
        b.d11.shake = 1;
        b.d11.shake_kind = 1;
        Camera rendered = game;
        assert(bs11_camera(&b, &rendered) == VIEW_SX);
        assert(fabsf(rendered.pos[1] - game.pos[1] - 5 * sinf(10)) < .01f);
        assert(fabsf(rendered.pos[2] - game.pos[2] - sinf(2)) < .01f);
        b.d11.shake = 0;
        b.state = BS05_DYING;
        b.d11.scene = BS11_SCENE_END;
        const float times[] = {.5f, 1.5f, 2.5f}, blends[] = {0, .5f, 1};
        const float actor3[3] = {-2566.741f, 35433.625f, BS11_CAMERA_Z};
        for (int shot = 0; shot < 3; shot++) {
            b.d11.death_t = times[shot];
            rendered = game;
            const float sx = bs11_camera(&b, &rendered);
            assert(fabsf(degrees(2 * atanf(1 / sx)) - (47 - 2 * blends[shot])) < .001f);
            for (int k = 0; k < 3; k++)
                assert(fabsf(rendered.pos[k] - (game.pos[k] + (actor3[k] - game.pos[k]) * blends[shot])) < .01f);
        }
        player_free(&p);
    }
    puts("K9 gameplay camera: authored 47-degree follow/clamps at 20/60/120 Hz, white-peak return, shakes and end shot: ok");
}

static void scrolling_camera(void) {
    LevelMover mover = {.name = "CallScroll_3", .location = {0, 0, 500}};
    LevelMoverState state = {0};
    Level lv = {.movers = &mover, .mover_count = 1, .mover_state = &state};
    BossBs05 b = {.k9 = 1, .state = BS11_STAY};
    b.d11.warped = 1;
    bs11_room(&b, &lv, -1000);
    assert(b.d11.wrap_z == -1000 && state.offset[2] == 0);
    bs11_room(&b, &lv, -3000);
    assert(b.d11.wrap_z == -3000);
    assert(mover.location[2] + state.offset[2] <= -3000 + BS11_SCROLL_SIZE);
    b.state = BS05_INTRO;
    b.d11.scene = BS11_SCENE_SHAFT;
    b.intro_t = -1;
    bs11_room(&b, &lv, 640);
    assert(b.d11.wrap_z == -3000);
    b.intro_t = bs05_card_white(&b);
    bs11_room(&b, &lv, -3500);
    assert(b.d11.wrap_z == -3500);
    b.state = BS05_DYING;
    b.d11.scene = BS11_SCENE_END;
    b.d11.death_t = BS11_END_CAMERA;
    bs11_room(&b, &lv, 640);
    assert(b.d11.wrap_z == -3500);
    puts("K9 shaft scrolling: live gameplay camera, frozen intro/end view targets, white-peak return: ok");
}

/* Door open at the start, closed at the black and destroyed .5 later; Sanda appears (Stay) with the teleport and
   goes WhileWarningStay .2 after the fade-in with Call's GunSetup; DemoStay after the walk, Stay at SetBossReady,
   control at BossNotifyState 7; InterpData_8 tilts CameraActor_4, then CameraActor_1 until the card; K9's white
   fades take 1 s. */
static void start_scene(void) {
    static const float rates[3] = {30, 60, 120};
    for (int rate = 0; rate < 3; rate++) {
        const float dt = 1.0f / rates[rate];
        static SceneRig r;
        scene_rig(&r);
        /* closed door before the trigger: a wall at Y 34368 */
        for (int k = 0; k < 3; k++) scene_frame(&r, dt);
        assert(!r.ps.doors[PSD_BOSS_DOOR].open && (r.prison.room_wall_mask & 4));
        assert(r.prison.room_walls[PSD_BOSS_DOOR][0] == psd_door_y[PSD_BOSS_DOOR] - 32.0f);
        r.p.y = r.p.previous_y = BS11_TRIGGER_Y + 10;
        scene_start(&r);
        float opened = -1, closed = -1, gone = -1, warped = -1, visible = -1, warning = -1, gun = -1;
        float demo_stay = -1, stay = -1, control = -1, tilt = -1, actor1 = -1, white_peak = -1;
        float max_pitch = 0;
        int seq = 0;
        const float start = r.t;
        while (r.t - start < 30.0f && control < 0) {
            scene_frame(&r, dt);
            const float u = r.t - start;
            const PsdDoor *door = &r.ps.doors[PSD_BOSS_DOOR];
            const PsdNpc *npc = &r.ps.npc[PSD_NPC_BOSS];
            if (opened < 0 && door->open) opened = u;
            if (opened >= 0 && closed < 0 && !door->open) closed = u;
            if (gone < 0 && door->gone) gone = u;
            if (warped < 0 && r.b.d11.warped) warped = u;
            if (visible < 0 && psd_npc_visible(npc)) visible = u;
            if (warning < 0 && npc->state == PSD_N_WARNING && psd_npc_visible(npc)) warning = u;
            if (r.ps.call_anim == PSD_CALL_DEMO_STAY && demo_stay < 0) demo_stay = u, assert(seq++ == 0);
            if (r.ps.call_anim == PSD_CALL_GUN && gun < 0) gun = u, assert(seq++ == 1);
            if (r.ps.call_anim == PSD_CALL_STAY && stay < 0) stay = u, assert(seq++ == 2);
            if (stay >= 0 && r.ps.call_anim == PSD_CALL_NONE && control < 0) control = u, assert(r.b.state == BS11_STAY);
            if (white_peak < 0 && arena_boss_white(&r.b) >= 1.0f - 1.01f * dt) white_peak = u;
            if (door->open) assert(!(r.prison.room_wall_mask & 4));
            /* the views */
            if (r.b.state == BS05_INTRO && r.b.d11.drop_t >= 0 && r.b.intro_t < r.b.card_t) {
                Camera cam = {0};
                bs11_camera(&r.b, &cam);
                max_pitch = fmaxf(max_pitch, degrees(cam.pitch));
                if (tilt < 0 && r.b.d11.drop_t > .75f && r.b.d11.drop_t < 1.15f) {
                    tilt = u;
                    assert(fabsf(degrees(cam.pitch) - 33.2227f) < .05f && fabsf(degrees(cam.yaw) + .9448f) < .05f);
                    assert(fabsf(cam.pos[0] + 1926.741f) < 1 && fabsf(cam.pos[2] - BS11_CAMERA_Z) < 1);
                }
                if (actor1 < 0 && r.b.d11.drop_t > BS11_DROP_CAMERA + dt) {
                    actor1 = u;
                    assert(fabsf(cam.pos[0] + 1334.741f) < .01f && fabsf(cam.pos[1] - 35785.625f) < .01f);
                    assert(cam.pitch == 0 && cam.yaw == 0);
                }
            }
        }
        printf("K9 start scene %.0f Hz: door %.2f/%.2f/%.2f, warp %.2f, Sanda %.2f warning %.2f, Call stay %.2f gun %.2f "
               "stay %.2f, tilt %.1f deg, white %.2f, control %.2f\n", rates[rate], opened, closed, gone, warped,
               visible, warning, demo_stay, gun, stay, max_pitch, white_peak, control);
        assert(opened >= 0 && opened <= 2 * dt);
        assert(closed > 0 && gone > closed && fabsf(gone - closed - .5f) < 2 * dt && fabsf(warped - gone - .01f) < 2 * dt);
        assert(fabsf(visible - warped) <= 2 * dt && fabsf(warning - warped - 2.7f) <= 3 * dt);
        assert(demo_stay > 0 && demo_stay < closed && fabsf(gun - warning) <= 2 * dt);
        assert(tilt > 0 && actor1 > tilt && max_pitch < 33.3f);
        /* SetBossReady at the white peak, the fade back 1 s later is BossNotifyState 7 */
        assert(fabsf(stay - white_peak) <= 2 * dt && fabsf(control - stay - 1.0f) <= 2 * dt);
        assert(r.b.y == BS11_SPAWN_Y && r.b.z == BS11_FLOOR && r.b.d11.talk == 1);  /* MS0015 */
        const PsdNpc *npc = &r.ps.npc[PSD_NPC_BOSS];
        assert(psd_npc_visible(npc) && npc->action == 1 && npc->facing == 1);  /* bKismetLastFlag + bChangeLR */
        assert(bs05_card_fade(&r.b) == 1.0f && bs05_card_end(&r.b) - bs05_card_white(&r.b) == 1.0f);
        /* Sanda drawn at Note_1 on the elevator */
        AnimLayer from, to;
        float blend, model[12];
        r.ps.npc_clip[PSD_C_WARNING] = 9;
        r.ps.npc_clip[PSD_C_STAY] = 0;
        assert(prison_sanda_npc_pose(&r.ps, 35433, &from, &to, &blend, model));
        assert(model[9] == 550.0f && model[10] == 35046.0f && fabsf(model[11] - (BS11_FLOOR - 2)) < 1);
        player_free(&r.p);
    }
    puts("K9 start scene: door, Sanda, Call poses, cameras: ok");
}

/* MN9SeqEventKismetSkip_1: closed until the fade-in ends, then white at once, K9 on Note_3, the fight 2 s later; during
   the card the white starts at once and the card stays under it; none once its own white fade began. */
static void start_skip(void) {
    static SceneRig r;
    const float dt = DT;
    scene_rig(&r);
    r.p.y = r.p.previous_y = BS11_TRIGGER_Y + 10;
    scene_start(&r);
    while (!(r.b.d11.scene == BS11_SCENE_SHAFT && r.b.d11.scene_t > BS11_SKIP_FROM - .1f)) {
        assert(!bs11_skip(&r.b));
        scene_frame(&r, dt);
    }
    assert(!bs11_skip(&r.b));
    while (r.b.d11.scene_t < BS11_SKIP_FROM + dt) scene_frame(&r, dt);
    assert(bs11_skip(&r.b) && r.b.d7.card_skipped && !bs11_skip(&r.b));
    assert(r.b.d11.scene == BS11_SCENE_SHAFT && r.ps.call_anim == PSD_CALL_DEMO_STAY);  /* no GunSetup yet */
    float t = 0, peak = -1;
    while (r.b.state == BS05_INTRO && t < 5) {
        scene_frame(&r, dt);
        t += dt;
        if (peak < 0 && arena_boss_white(&r.b) >= 1 - 1.01f * dt) peak = t;
        assert(r.ps.call_anim != PSD_CALL_GUN && r.b.d11.drop_t < 0 && !bs05_showing_encounter(&r.b));
    }
    printf("K9 skip: white %.2f, fight %.2f\n", peak, t);
    assert(fabsf(peak - 1) <= 2 * dt && fabsf(t - 2) <= 2 * dt && r.b.state == BS11_STAY);
    assert(r.b.y == BS11_SPAWN_Y && r.b.z == BS11_FLOOR && r.ps.call_anim == PSD_CALL_NONE);
    assert(r.ps.npc[PSD_NPC_BOSS].action == 1 && psd_npc_visible(&r.ps.npc[PSD_NPC_BOSS]));
    player_free(&r.p);

    /* during the card: the white fade at once, the card goes on under it */
    scene_rig(&r);
    r.p.y = r.p.previous_y = BS11_TRIGGER_Y + 10;
    scene_start(&r);
    while (!bs05_showing_encounter(&r.b)) scene_frame(&r, dt);
    for (int k = 0; k < 30; k++) scene_frame(&r, dt);
    const float white_start = bs05_card_white(&r.b) - bs05_card_fade(&r.b);
    assert(bs11_skip(&r.b) && !r.b.d7.card_skipped && r.b.intro_t == white_start);
    scene_frame(&r, dt);
    assert(bs05_showing_encounter(&r.b) && arena_boss_white(&r.b) > 0 && arena_boss_white(&r.b) < .1f);
    player_free(&r.p);

    /* not once the white fade started on its own */
    scene_rig(&r);
    r.p.y = r.p.previous_y = BS11_TRIGGER_Y + 10;
    scene_start(&r);
    while (!(r.b.intro_t >= bs05_card_white(&r.b) - bs05_card_fade(&r.b))) scene_frame(&r, dt);
    assert(!bs11_skip(&r.b));
    player_free(&r.p);
    puts("K9 skip: ok");
}

/* End scene: Npc03_CallStage_ForcedBattle_Win at 7.5 (Stay), FingerSnap at 11; after the result the epilogue
   swaps in _BsBattle_AfterEv and Elevator_Stop plays as InterpData_10 ends. */
static void end_scene(void) {
    static SceneRig r;
    scene_rig(&r);
    bs11_init_stage(&r.b, &r.p.grid, &r.lv, NULL);
    bs11_debug_fight(&r.b, &r.p);
    r.b.d11.demo_events = 0;
    r.ps.npc[PSD_NPC_BOSS].flag = 1;  /* she stands at Note_1 as after the teleport */
    scene_frame(&r, DT);
    r.b.weaken = BS11_HEALTH;
    bs11_damage(&r.b, &r.s, 0, &r.health);
    assert(r.b.state == BS05_DYING);
    float win = -1, snap = -1;
    while (r.b.state == BS05_DYING) {
        scene_frame(&r, DT);
        const PsdNpc *npc = &r.ps.npc[PSD_NPC_BOSS];
        if (win < 0 && npc->table == psd_table_bs_win && psd_npc_visible(npc)) win = r.b.d11.death_t;
        if (snap < 0 && npc->table == psd_table_bs_win && npc->state == PSD_N_FINGER_SNAP) snap = r.b.d11.death_t;
    }
    printf("K9 end scene: Sanda win %.2f, finger snap %.2f\n", win, snap);
    assert(fabsf(win - BS11_END_WARP) <= 2 * DT && fabsf(snap - BS11_END_SNAP) <= 2 * DT);
    /* the epilogue */
    for (float t = 0; t <= BS11_EPILOGUE_TIME; t += DT) {
        bs11_epilogue(&r.b, t);
        if (t < BS11_EPILOGUE_SWAP) assert(!(r.b.d11.demo_events & BS11_DEMO_SANDA_AFTER));
        prison_sanda_boss(&r.ps, &r.b.d11, NULL);
        prison_sanda_update(&r.ps, &r.p, &r.lv, &r.p.grid, NULL, &r.prison, &r.run, NULL, DT);
        int stop = 0;
        for (int k = 0; k < r.b.d11.se_count; k++) stop |= !strcmp(r.b.d11.se[k], "elevator_stop");
        assert(stop == (t >= BS11_EPILOGUE_STOP && t < BS11_EPILOGUE_STOP + DT));
        r.b.d11.se_count = 0;
    }
    const PsdNpc *npc = &r.ps.npc[PSD_NPC_BOSS];
    assert(npc->table == psd_table_bs_after && psd_npc_visible(npc) && npc->state == PSD_N_STAY);
    /* InterpData_10's rise */
    assert(bs11_elevator_rise(0) == 0 && fabsf(bs11_elevator_rise(2.9586692f) - 1600.82f) < .1f);
    assert(fabsf(bs11_elevator_rise(6) - 3244.05f) < .1f);
    for (float t = 0; t < 6; t += .01f) assert(bs11_elevator_rise(t + .01f) >= bs11_elevator_rise(t) - .01f);
    player_free(&r.p);
    puts("K9 end scene and epilogue: ok");
}

/* K9's drop tilt on the real shaft (level.bin): the CallScroll walls wrap about the side camera frozen when the scene
   camera takes over (Call's feet stand in for it, a lower bound), so the top edge of every tilted view meets them. */
static void shaft_cover(const char *path) {
    static Level lv;
    char error[256];
    assert(level_load(&lv, path, error, sizeof(error)) == 0);
    static SceneRig r;
    scene_rig(&r);
    r.p.y = r.p.previous_y = BS11_TRIGGER_Y + 10;
    scene_start(&r);
    const float dt = 1.0f / 60.0f, vtan = (float)VIEW_H / VIEW_W;
    float worst = 1e9f, frozen = 0;
    int frames = 0;
    for (float t = 0; t < 30.0f && !(r.b.state == BS05_INTRO && r.b.intro_t >= bs05_card_white(&r.b)); t += dt) {
        scene_frame(&r, dt);
        bs11_room(&r.b, &lv, r.p.z);
        if (r.b.d11.scene == BS11_SCENE_WAIT) frozen = r.p.z;
        if (r.b.state != BS05_INTRO || r.b.d11.drop_t < 0 || r.b.d11.drop_t >= BS11_DROP_CAMERA) continue;
        assert(r.b.d11.wrap_z == frozen);
        Camera cam = {0};
        const float sx = bs11_camera(&r.b, &cam);
        const float rise = tanf(cam.pitch + atanf(vtan / sx) + fabsf(cam.roll));
        float top = -1e9f, need = -1e9f;
        int walls = 0;
        for (uint32_t m = 0; m < lv.mover_count; m++) {
            if (strncmp(lv.movers[m].name, "CallScroll_", 11) || lv.mover_state[m].destroyed) continue;
            float zmax = -1e9f, xmax = -1e9f;
            for (uint32_t k = 0; k < lv.movers[m].batch_count; k++) {
                const LevelBatch *b = &lv.batches[lv.movers[m].batches[k]];
                for (uint32_t v = b->first_vertex; v < b->first_vertex + b->vertex_count; v++) {
                    zmax = fmaxf(zmax, lv.vertices[v].pos[2]);
                    xmax = fmaxf(xmax, lv.vertices[v].pos[0]);
                }
            }
            top = fmaxf(top, zmax + lv.mover_state[m].offset[2]);
            need = fmaxf(need, cam.pos[2] + (xmax - cam.pos[0]) * rise);
            walls++;
        }
        assert(walls >= 9);
        worst = fminf(worst, top - need);
        frames++;
    }
    printf("K9 shaft cover: %d tilt frames, wrap %.0f, walls clear the view top by >= %.0f\n", frames, frozen, worst);
    assert(frames > 30 && frozen == BS11_TOP_FLOOR && worst > 0);
    player_free(&r.p);
    level_free(&lv);
}

/* Check exported material flags, not the shaft's rendered brightness or colour. */
static void shaft_materials(const char *path) {
    static Level lv;
    char error[256];
    assert(level_load(&lv, path, error, sizeof(error)) == 0);
    int energy = 0, energy_textures = 0, last_energy = -1;
    for (uint32_t i = 0; i < lv.batch_count; i++) {
        if (!lv.batch_mover || lv.batch_mover[i] < 0 || strncmp(lv.movers[lv.batch_mover[i]].name, "Call", 4)) continue;
        const LevelBatch *b = &lv.batches[i];
        if (b->flags & BATCH_ENERGY) {
            assert(b->flags & BATCH_ADDITIVE);
            assert(fabsf(b->tint[1] - 4.0f * b->tint[0]) < 0.02f);
            energy++;
            if (b->diffuse != last_energy) energy_textures++, last_energy = b->diffuse;
            continue;
        }
        if (b->flags & BATCH_BLENDED) continue;
        assert(b->lightmap < 0 && b->diffuse >= 0);
    }
    printf("K9 shaft materials: %d energy strips on %d textures\n", energy, energy_textures);
    assert(energy >= 20 && energy_textures >= 2);
    level_free(&lv);
}

static void passage_entrance(const char *directory) {
    char path[1024], error[256];
    static SceneRig r;
    static Crates walls;
    StageInfo stage;
    snprintf(path, sizeof(path), "%s/stage.bin", directory);
    assert(!stage_info_load(&stage, path));
    for (int character = PLAYER_BECK; character <= PLAYER_CALL; character++) {
        memset(&r, 0, sizeof(r));
        memset(&walls, 0, sizeof(walls));
        snprintf(path, sizeof(path), "%s/level.bin", directory);
        assert(!level_load(&r.lv, path, error, sizeof(error)));
        player_init(&r.p, &r.lv, NULL, 0);
        player_set_character(&r.p, character);
        r.p.respawn_pending = 0;
        r.p.unlimited_life = 1;
        r.p.y = r.p.previous_y = 33375.94f;
        r.p.z = r.p.previous_z = 640;
        prison_sanda_reset(&r.ps, PSD_DOOR_LEN, -1, -1, -1, -1, -1);
        int started = 0, opened = 0, crossed = 0;
        for (int frame = 0; frame < 60 * 20 && !r.b.d11.warped; frame++) {
            bs11_room(&r.b, &r.lv, 900);
            prison_sanda_update(&r.ps, &r.p, &r.lv, &r.p.grid, NULL, &r.prison, &r.run, NULL, DT);
            prison_update(&r.prison, &r.p, &walls, &r.p.grid, DT);
            const PlayerInput in = {.move = !started || bs11_walking(&r.b) ? 1.0f : 0.0f};
            r.p.demo = started && bs11_scene(&r.b) && !bs11_walking(&r.b);
            player_update(&r.p, &r.lv, NULL, &in, DT);
            if (!started && stage_goal_reached(&stage, r.p.y, r.p.z) && bs11_can_enter(&r.p)) {
                assert(!r.ps.doors[PSD_BOSS_DOOR].open);
                scene_start(&r);
                started = 1;
            }
            if (started) bs11_update(&r.b, &r.p, &r.s, NULL, &r.health, DT);
            prison_sanda_boss(&r.ps, &r.b.d11, NULL);
            opened |= r.ps.doors[PSD_BOSS_DOOR].open;
            crossed |= r.p.y > psd_door_y[PSD_BOSS_DOOR] + 100 && r.p.z > 0;
        }
        printf("Prison passage as %d: started %d opened %d crossed %d warped %d\n",
               character, started, opened, crossed, r.b.d11.warped);
        assert(started && opened && crossed && r.b.d11.warped && r.p.z < 0);
        player_free(&r.p);
        level_free(&r.lv);
    }
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "--walls-prison")) {
        posed_walls(argv[2], argv[3]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--fire-prison")) {
        posed_fire(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--entrance-prison")) {
        passage_entrance(argv[2]);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--camera-prison")) {
        gameplay_camera();
        scrolling_camera();
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--perf-prison")) {
        performance_fight();
        return 0;
    }
    char error[256];
    if (argc >= 6) {
        if (character_load(&zk06, argv[1], error, sizeof(error)) || character_load(&zk34, argv[2], error, sizeof(error)) ||
            character_load(&zk35, argv[3], error, sizeof(error)) || character_load(&zk06box, argv[5], error, sizeof(error))) {
            fprintf(stderr, "%s\n", error);
            return 1;
        }
        have_models = 1;
    }
    shields_refract();
    call_barrier_contacts();
    call_barrier_missile();
    zk34_shield_contact();
    zk35_shot_contacts();
    eye_breaks();
    death();
    action_tables();
    bite_targeting();
    horizontal_fine_play();
    carrier_early_break();
    prey();
    melee_eye();
    gameplay_camera();
    scrolling_camera();
    static const int characters[3] = {PLAYER_CALL, PLAYER_BECK, PLAYER_RAY};
    for (int k = 0; k < 3; k++) {
        scene_character = characters[k];
        start_scene();
        start_skip();
        end_scene();
    }
    puts("K9 scenes as Call, Beck and Ray: ok");
    if (argc >= 5) {
        shaft_cover(argv[4]);
        shaft_materials(argv[4]);
    }
    return 0;
}
