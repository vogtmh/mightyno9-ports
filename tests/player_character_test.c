/* Call's and Ray's abilities (src/player.c) on a flat test floor. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "beck_fx.h"

static const float flat[][4] = {{-4000, 0, 4000, 0}};
static const float DT = 1.0f / 60.0f;

static void fixture(Player *p, Level *lv, int character) {
    *lv = (Level){0};
    lv->segments = flat;
    lv->segment_count = 1;
    lv->spawn_count = 1;
    lv->spawns[0][2] = 64;
    player_init(p, lv, NULL, 0);
    player_set_character(p, character);
    p->respawn_pending = 0;
}

static const PlayerEvent *find_event(const Player *p, int type) {
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == type) return &p->events[i];
    return NULL;
}

static int has_event(const Player *p, int type) {
    return find_event(p, type) != NULL;
}

static int has_socket(const Character *c, const char *name) {
    for (uint32_t i = 0; i < c->socket_count; i++)
        if (!strcmp(c->sockets[i].name, name)) return 1;
    return 0;
}

static void run(Player *p, const Level *lv, const PlayerInput *in, int frames) {
    for (int f = 0; f < frames; f++) player_update(p, lv, NULL, in, DT);
}

/* Dash 1200 for 0.3 s at a constant speed; no squat dash; no swoop; no forms. */
static void call_moves(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_CALL);
    player_set_weapons(&p, 0x1feu);
    assert(p.weapons == 1u);
    run(&p, &lv, &(PlayerInput){.dash_pressed = 1, .dash_held = 1, .climb = -1}, 1);
    assert(p.dashing && !p.crouch && fabsf(fabsf(p.vy) - 1200) < 1);
    run(&p, &lv, &(PlayerInput){.dash_held = 1}, 12);
    assert(p.dashing && fabsf(fabsf(p.vy) - 1200) < 1);
    run(&p, &lv, &(PlayerInput){.dash_held = 1}, 8);
    assert(!p.dashing);
    /* in the air, down + dash does not swoop */
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){.jump_pressed = 1}, 1);
    run(&p, &lv, &(PlayerInput){0}, 10);
    run(&p, &lv, &(PlayerInput){.dash_pressed = 1, .climb = -1}, 1);
    assert(p.swoop == SWOOP_NONE);
    /* Shift + Jump is no reverse jump for her */
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){.shift_held = 1, .jump_pressed = 1, .jump_held = 1}, 1);
    assert(p.shift == SHIFT_NONE);
}

/* Holding jump while falling hovers: the fall stops and sinks far slower than Beck's. */
static void call_hover(void) {
    Player call, beck;
    Level lv;
    fixture(&call, &lv, PLAYER_CALL);
    fixture(&beck, &lv, PLAYER_BECK);
    const PlayerInput jump = {.jump_pressed = 1, .jump_held = 1}, hold = {.jump_held = 1};
    run(&call, &lv, &jump, 1);
    run(&beck, &lv, &jump, 1);
    int hovered = 0;
    for (int f = 0; f < 90; f++) {
        run(&call, &lv, &hold, 1);
        run(&beck, &lv, &hold, 1);
        hovered |= has_event(&call, PEV_CALL_HOVER);
    }
    assert(hovered && call.hover && !call.grounded && beck.grounded);
    assert(call.vz < 0 && call.vz > -200);
    run(&call, &lv, &(PlayerInput){0}, 1);
    assert(!call.hover);
}

/* Down crouches her (CheckCrouch): half height, half speed, no dash; a jump stands her up; release stands. */
static void call_creep(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){.climb = -1}, 2);
    float box[4];
    player_box(&p, box);
    assert(p.crouch && box[3] - box[1] < 64);
    run(&p, &lv, &(PlayerInput){.climb = -1, .move = 1}, 10);
    assert(p.crouch && fabsf(p.vy - 250) < 1);
    run(&p, &lv, &(PlayerInput){.climb = -1, .dash_pressed = 1, .dash_held = 1}, 1);
    assert(!p.dashing && p.crouch);
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) assert(!p.shots[i].active);
    run(&p, &lv, &(PlayerInput){.climb = -1, .jump_pressed = 1, .jump_held = 1}, 1);
    assert(!p.crouch && !p.grounded && p.vz > 0);
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){.climb = -1}, 2);
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(!p.crouch);
    /* Beck only crouches in a squat dash */
    fixture(&p, &lv, PLAYER_BECK);
    run(&p, &lv, &(PlayerInput){.climb = -1}, 2);
    assert(!p.crouch);
}

/* The barrier: costs 10, drains 6/s after 0.2 s, locks the buster, and ends on release. */
static void call_barrier(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){.shift_held = 1}, 1);
    assert(p.barrier && has_event(&p, PEV_BARRIER) && fabsf(p.weapon_energy[0] - 90) < .01f);
    run(&p, &lv, &(PlayerInput){.shift_held = 1}, 72);
    assert(p.barrier && fabsf(p.weapon_energy[0] - (90 - 6 * (1.2f - .2f))) < .2f);
    run(&p, &lv, &(PlayerInput){.shift_held = 1, .shoot_pressed = 1}, 1);
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) assert(!p.shots[i].active);
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(!p.barrier && has_event(&p, PEV_BARRIER_END));
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){.shift_held = 1}, 1);
    player_hurt_combat(&p, 4, p.y + 100);  /* direct contact isn't shell interception */
    assert(p.barrier && p.health == PLAYER_MAX_HEALTH - 4);
    /* not enough energy: no barrier */
    fixture(&p, &lv, PLAYER_CALL);
    p.weapon_energy[0] = 9;
    run(&p, &lv, &(PlayerInput){.shift_held = 1}, 1);
    assert(!p.barrier);
}

/* Three shells at a time with or without the Power Xel (port G9; the original allows one unpowered), MN9Shell_Pl02Buster
   speeds and damage. */
static void call_buster(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_CALL);
    int shots = 0;
    for (int f = 0; f < 6; f++) {
        run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
        run(&p, &lv, &(PlayerInput){0}, 1);
    }
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) shots += p.shots[i].active;
    assert(shots == 3);
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) {
            assert(player_shot_damage(&p.shots[i]) == 8 && p.shots[i].speed <= 1500);
        }
    fixture(&p, &lv, PLAYER_CALL);
    player_give_xel(&p, ACXEL_POWER);
    for (int f = 0; f < 6; f++) {
        run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
        run(&p, &lv, &(PlayerInput){0}, 1);
    }
    shots = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) shots += p.shots[i].active;
    assert(shots == 3);
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) assert(player_shot_damage(&p.shots[i]) == 16);
}

/* Port choice: Ray keeps her health over time, and a hit only takes its own damage. */
static void ray_no_health_drain(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_RAY);
    run(&p, &lv, &(PlayerInput){0}, 90 * 10);
    assert(p.health == PLAYER_MAX_HEALTH);
    player_hurt(&p, 2, p.y + 100);
    assert(p.health == PLAYER_MAX_HEALTH - 2);
}

/* Claws: three scratches while standing (the third after its herald, twice as wide); the dash is a tackle. */
static void ray_claws(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_RAY);
    float box[4];
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(p.attack.state == ATTACK_CLAW && p.attack.level == 0 && has_event(&p, PEV_CLAW));
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) assert(!p.shots[i].active);
    assert(player_attack_box(&p, box) && player_attack_damage(&p) == 12);
    assert(fabsf((box[0] + box[2]) * .5f - (p.y + 120)) < 1 && fabsf(box[2] - box[0] - 240) < 1);
    run(&p, &lv, &(PlayerInput){0}, 9);
    assert(!player_attack_box(&p, box));
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 4);
    assert(p.attack.level == 1);
    run(&p, &lv, &(PlayerInput){0}, 8);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    run(&p, &lv, &(PlayerInput){0}, 4);
    assert(p.attack.level == 2 && !player_attack_box(&p, box));
    int waited = 0;
    while (!player_attack_box(&p, box) && waited < 30) run(&p, &lv, &(PlayerInput){0}, 1), waited++;
    assert(p.attack.time >= .2f && p.attack.time < .22f);
    assert(player_attack_box(&p, box) && player_attack_damage(&p) == 36 && fabsf(box[2] - box[0] - 480) < 1);
    run(&p, &lv, &(PlayerInput){0}, 60);
    assert(p.attack.state == 0);
    assert(player_shot_bones(&p) == BONE_SHOT);
    /* dash tackle */
    run(&p, &lv, &(PlayerInput){.dash_pressed = 1, .dash_held = 1}, 1);
    assert(p.dashing && player_attack_tackle(&p) && player_attack_box(&p, box) && player_attack_damage(&p) == 24);
    assert(fabsf((box[0] + box[2]) * .5f - (p.y + 80)) < 1);
    /* a reverse jump, but no back jump shots */
    fixture(&p, &lv, PLAYER_RAY);
    run(&p, &lv, &(PlayerInput){.shift_held = 1, .shoot_pressed = 1}, 1);
    assert(p.shift == SHIFT_NONE);
    run(&p, &lv, &(PlayerInput){.shift_held = 1, .jump_pressed = 1, .jump_held = 1}, 1);
    assert(p.shift == SHIFT_REVERSE_SIGN);
}

/* Her dash runs its time against a wall with the tackle out (PlayerDashing has no HitWall); what it can't finish throws
   her back, or up off a dive (StartTackleBump), and nothing hurts her meanwhile. */
static void ray_tackle_recoil(void) {
    static const float walled[][4] = {{-4000, 0, 4000, 0}, {100, 0, 100, 600}};
    const PlayerInput dash = {.dash_pressed = 1, .dash_held = 1, .move = 1}, held = {.dash_held = 1, .move = 1};
    Player p;
    Level lv;
    float box[4];
    fixture(&p, &lv, PLAYER_RAY);
    lv.segments = walled;
    lv.segment_count = 2;
    player_init(&p, &lv, NULL, 0);
    player_set_character(&p, PLAYER_RAY);
    p.respawn_pending = 0;
    p.y = 66;
    run(&p, &lv, &dash, 1);
    for (int f = 1; f < 24; f++) {
        assert(p.dashing && player_attack_tackle(&p) && player_attack_box(&p, box) && box[2] > 100 && p.y <= 66.01f);
        run(&p, &lv, &held, 1);
    }
    run(&p, &lv, &held, 2);
    assert(!p.dashing);
    player_set_character(&p, PLAYER_BECK);
    run(&p, &lv, &(PlayerInput){0}, 30);
    run(&p, &lv, &dash, 2);
    assert(!p.dashing);

    fixture(&p, &lv, PLAYER_RAY);
    run(&p, &lv, &dash, 1);
    player_ray_tackle_bump(&p);
    assert(!player_vulnerable(&p));
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(p.attack.state == TACKLE_BUMP && !p.dashing && !p.grounded && p.vy < -500 && p.vz > 800);
    int frames = 1;
    while (p.attack.state == TACKLE_BUMP && frames < 60) {
        assert(!player_vulnerable(&p));
        run(&p, &lv, &(PlayerInput){.jump_pressed = 1, .dash_pressed = 1}, 1);
        if (p.attack.state != TACKLE_BUMP) break;
        assert(!p.dashing && !has_event(&p, PEV_JUMP));
        frames++;
    }
    assert(frames >= 23 && frames <= 25 && p.dashing);  /* then she dashes again */

    fixture(&p, &lv, PLAYER_RAY);
    p.z = 800;
    p.grounded = 0;
    p.swoop = SWOOP_DIVE;
    player_tackle_bump(&p);
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(p.swoop == SWOOP_NONE && p.attack.state == TACKLE_BUMP && fabsf(p.vy) < 1 && p.vz > 900);

    /* only her tackle: not her claws, not Beck's dash */
    fixture(&p, &lv, PLAYER_RAY);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    player_ray_tackle_bump(&p);
    assert(!p.tackle_bump);
    fixture(&p, &lv, PLAYER_BECK);
    run(&p, &lv, &dash, 1);
    player_tackle_bump(&p);
    assert(!p.tackle_bump && p.dashing);
}

/* Variation codes: Battalion's held gatling, Cryosphere's bouncing freeze bullet, Countershade's cloak, Pyrogen's
   blast; the arms follow the code; Call still has none. */
static void ray_codes(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_RAY);
    player_set_weapons(&p, 0x1feu);
    assert(p.weapons == 0x1ffu && player_select_weapon(&p, PLAYER_WEAPON_BATTALION));
    assert((player_arm_form(&p) >> CHAR_FORM_SHIFT) == PLAYER_WEAPON_BATTALION);
    assert(player_ray_arms(&p) == CHAR_RAY_ARMS(PLAYER_RAY_HAND_FORM, PLAYER_WEAPON_BATTALION));
    /* held: a shell every 0.12 s, at most five, 2 energy each, 12 damage */
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    assert(p.weapon_rumble == RUMBLE_TICK);
    assert(player_ray_arms(&p) == CHAR_RAY_ARMS(PLAYER_WEAPON_BATTALION, PLAYER_RAY_CLAW_FORM));
    for (int f = 0; f < 8; f++) {
        run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 1);
        assert(p.weapon_rumble == RUMBLE_NONE);
    }
    int shots = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) {
            shots++;
            assert(p.shots[i].ray == PLAYER_WEAPON_BATTALION && player_shot_damage(&p.shots[i]) == 12);
        }
    assert(shots == 2 && fabsf(p.weapon_energy[PLAYER_WEAPON_BATTALION] - 96) < .01f);
    assert(player_shot_weight(&p) == 1.0f);
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        Shot *shot = &p.shots[i];
        if (!shot->active) continue;
        assert(player_shot_shield(&p, i, shot->pos[1] + 20));
        assert(shot->active && shot->refracted && shot->life == 0.5f && shot->dir == -1 && shot->pitch > 0);
        run(&p, &lv, &(PlayerInput){0}, 1);
        assert(!shot->swept && player_shot_inert(shot));
        run(&p, &lv, &(PlayerInput){0}, 30);
        assert(!shot->active);
        break;
    }
    /* changing the code destroys her shells */
    assert(player_select_weapon(&p, PLAYER_WEAPON_CRYO));
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) assert(!p.shots[i].active);
    /* Cryosphere: falls after 0.2 s, bounces off the floor at 1200 */
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    int freeze = -1;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) freeze = i;
    assert(freeze >= 0 && p.shots[freeze].kind == SHOT_FREEZE && player_shot_damage(&p.shots[freeze]) == 24);
    int bounced = 0;
    for (int f = 0; f < 90 && !bounced; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        bounced = has_event(&p, PEV_SHOT_BOUNCE);
    }
    assert(bounced && p.shots[freeze].active && p.shots[freeze].vel[1] > 1000);
    assert(p.weapon_rumble == RUMBLE_NONE);
    /* Both power levels rebound off actors; BoundTimer does not reverse velocity immediately. */
    for (int powered = 0; powered < 2; powered++) {
        Shot *shot = &p.shots[freeze];
        *shot = (Shot){.active = 1, .kind = SHOT_FREEZE, .ray = PLAYER_WEAPON_CRYO, .powered = powered,
                       .pos = {0, 0, 200}, .vel = {1000, -50}, .dir = 1, .life = 1};
        assert(player_shot_strike(&p, freeze, 0, 0, 200) == (powered ? 36 : 24));
        assert(shot->dir == 1 && shot->vel[0] == 1000 && !shot->swept);
        player_update(&p, &lv, NULL, NULL, .005f);
        assert(shot->pos[1] == 0 && !has_event(&p, PEV_SHOT_BOUNCE));
        player_update(&p, &lv, NULL, NULL, .006f);
        assert(shot->dir == -1 && shot->vel[0] == -800 && shot->pos[1] < 0 && has_event(&p, PEV_SHOT_BOUNCE));
    }
    /* Countershade: 20 to cloak, untouchable, 10/s after 0.2 s, ends on release */
    assert(player_select_weapon(&p, PLAYER_WEAPON_COUNTERSHADE));
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    const PlayerEvent *stealth = find_event(&p, PEV_STEALTH);
    assert(p.stealth && stealth && stealth->shot == STEALTH_FRESH);
    assert(fabsf(p.weapon_energy[PLAYER_WEAPON_COUNTERSHADE] - 80) < .01f);
    assert(p.weapon_rumble == RUMBLE_TICK);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 72);
    assert(p.stealth && fabsf(p.weapon_energy[PLAYER_WEAPON_COUNTERSHADE] - 70) < .3f);
    player_hurt_combat(&p, 4, p.y + 100);
    assert(p.health == PLAYER_MAX_HEALTH && player_tackle_recovery(&p) == 1.0f);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1, .dash_pressed = 1, .dash_held = 1}, 1);
    assert(p.dashing && !p.stealth && has_event(&p, PEV_STEALTH_END));
    assert(player_attack_damage(&p) == 32 && player_tackle_recovery(&p) == 1.5f);
    const float energy = p.weapon_energy[PLAYER_WEAPON_COUNTERSHADE];
    for (int i = 0; i < 30 && !p.stealth; i++) run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 1);
    stealth = find_event(&p, PEV_STEALTH);
    assert(p.stealth && !p.stealth_saved && stealth && stealth->shot == STEALTH_RESUME);
    assert(p.weapon_energy[PLAYER_WEAPON_COUNTERSHADE] == energy);
    p.z = 1000;
    p.grounded = 0;
    p.coyote = p.redash_lock = 0;
    run(&p, &lv, &(PlayerInput){.shoot_held = 1, .dash_pressed = 1, .climb = -1}, 1);
    for (int i = 0; i < 30 && p.swoop != SWOOP_DIVE; i++) run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 1);
    assert(p.swoop == SWOOP_DIVE && !p.stealth);
    run(&p, &lv, &(PlayerInput){0}, 1);
    float swoop[4];
    assert(!p.stealth_saved && player_attack_damage(&p) == 32 && player_tackle_recovery(&p) == 1.5f);
    assert(player_attack_box(&p, swoop) && swoop[2] - swoop[0] == 80 && swoop[3] - swoop[1] == 144);
    /* Pyrogen: a scratch striking an enemy detonates once for 20 energy */
    fixture(&p, &lv, PLAYER_RAY);
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_PYRO));
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(p.attack.state == ATTACK_CLAW);
    player_attack_struck(&p, p.y + 120, p.z + 64);
    player_attack_struck(&p, p.y + 120, p.z + 64);
    float area[4];
    shots = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) {
            shots++;
            assert(p.shots[i].kind == SHOT_BLAST && player_shot_area(&p.shots[i], area) && area[2] - area[0] == 640);
            assert(player_shot_damage(&p.shots[i]) == 16);
        }
    assert(shots == 1 && fabsf(p.weapon_energy[PLAYER_WEAPON_PYRO] - 80) < .01f);
    assert(p.weapon_rumble == RUMBLE_HIT);
    /* absorbed Xels give energy back: (GradeRate * 2 - 1) * 5 */
    p.weapon_energy[PLAYER_WEAPON_PYRO] = 50;
    player_xel_energy(&p, 0, 1.0f);
    assert(fabsf(p.weapon_energy[PLAYER_WEAPON_PYRO] - 65) < .01f);
    /* A wall below the horizontal scratch trace still crosses the authored diagonal. */
    player_free(&p);
    static const float pyro_wall[][4] = {{-4000, 0, 4000, 0}, {180, 130, 180, 160}};
    lv = (Level){.segments = pyro_wall, .segment_count = 2, .spawn_count = 1};
    lv.spawns[0][2] = 64;
    player_init(&p, &lv, NULL, 0);
    player_set_character(&p, PLAYER_RAY);
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_PYRO));
    p.z = 100;
    p.grounded = 0;
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(fabsf(p.weapon_energy[PLAYER_WEAPON_PYRO] - 80) < .01f);
    player_free(&p);
    /* Call: no codes */
    fixture(&p, &lv, PLAYER_CALL);
    player_set_weapons(&p, 0x1feu);
    assert(p.weapons == 1u && player_arm_form(&p) == 0);
}

static void ray_pyrogen_blast(void) {
    for (int powered = 0; powered < 2; powered++) {
        Player p;
        Level lv;
        fixture(&p, &lv, PLAYER_RAY);
        player_set_weapons(&p, 0x1feu);
        assert(player_select_weapon(&p, PLAYER_WEAPON_PYRO));
        if (powered) player_give_acxel(&p, ACXEL_POWER, 1.0f);
        p.attack.state = ATTACK_CLAW;
        player_attack_struck_at(&p, 250, 500, 600);
        assert(p.attack.pulse > 0);
        const int index = p.attack.pulse - 1;
        const Shot *blast = &p.shots[index];
        assert(player_shot_is_pyro_blast(blast) && blast->pos[0] == 250 && blast->life == 0.15f);
        assert(p.events[p.event_count - 1].type == PEV_SHOT_FIRED && p.events[p.event_count - 1].pos[0] == 250);
        assert(p.weapon_energy[PLAYER_WEAPON_PYRO] == (powered ? 90 : 80));

        /* A corner of the old rectangle misses; high targets within the horizontal disk still hit. */
        const float corner[4] = {750, 600, 750, 600}, high[4] = {800, 900, 800, 900};
        const float above[4] = {500, 921, 500, 930};
        assert(!player_pyro_blast_hits_cylinder(blast, 500, corner));
        assert(!player_pyro_blast_hits_box(blast, 500, 0, corner));
        assert(player_pyro_blast_hits_cylinder(blast, 250, high));
        assert(player_pyro_blast_hits_box(blast, 250, 0, high));
        assert(!player_pyro_blast_hits_cylinder(blast, 250, above));
        assert(!player_pyro_blast_hits_box(blast, 250, 20, above));

        /* Test the target's near edge, not its centre. The box is off plane but inside the blast in depth. */
        const float cylinder_edge[4] = {810, 915, 870, 935}, box_edge[4] = {490, 595, 510, 605};
        assert(player_pyro_blast_hits_cylinder(blast, 250, cylinder_edge));
        assert(player_pyro_blast_hits_box(blast, 590, 25, box_edge));
        assert(!player_pyro_blast_hits_box(blast, 590, 10, box_edge));

        const float boss_edge[4] = {690, 900, 740, 940};
        assert(!player_shot_boss(&p, index, corner, 0));
        assert(player_shot_boss(&p, index, boss_edge, 0) == (powered ? 24 : 16));
        assert(!player_shot_boss(&p, index, boss_edge, 0));  /* once per target */
        run(&p, &lv, &(PlayerInput){0}, 8);
        float area[4];
        assert(player_shot_area(blast, area));
        run(&p, &lv, &(PlayerInput){0}, 2);
        assert(!player_shot_area(blast, area));
        player_free(&p);
    }
}

/* The gun/drill mesh and its firing socket pick the same arm in either direction and on ladders and hooks. */
static void ray_firing_arms(void) {
    static const float ladder[][4] = {{-40, 0, 40, 1000}};
    static const LevelVolume hook = {.type = VOLUME_HANG, .box = {0, 490, 0, 490}};
    for (int weapon = PLAYER_WEAPON_CRYO; weapon <= PLAYER_WEAPON_BATTALION; weapon++) {
        const int w05 = weapon == PLAYER_WEAPON_BATTALION;
        for (int facing = -1; facing <= 1; facing += 2) for (int pose = 0; pose < (w05 ? 5 : 3); pose++) {
            Player p;
            Level lv;
            fixture(&p, &lv, PLAYER_RAY);
            player_set_weapons(&p, 0x1feu);
            assert(player_select_weapon(&p, weapon));
            p.facing = facing;
            if (pose == 1 || pose == 4) {
                lv.ladders = ladder;
                lv.ladder_count = 1;
                p.ladder = 0;
                p.grounded = 0;
                p.z = 100;
            } else if (pose == 2) {
                lv.volumes = &hook;
                lv.volume_count = 1;
                p.hang = HANG_HOOK;
                p.hook = 0;
                p.grounded = 0;
            }
            if (pose == 3) {  /* W05 back-jump shots use the whole-body pose. */
                run(&p, &lv, &(PlayerInput){.shift_held = 1, .shoot_pressed = 1, .shoot_held = 1}, 1);
                for (int f = 0; f < 40 && !has_event(&p, PEV_SHOT_FIRED); f++) run(&p, &lv, &(PlayerInput){0}, 1);
                assert(p.shift == SHIFT_BACK);
            } else {
                run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1, .jump_pressed = pose == 4}, 1);
                if (pose == 4) assert(p.ladder < 0);  /* fired on the ladder, drawn off it */
            }
            const int left = (facing > 0) ^ (weapon == PLAYER_WEAPON_MIC ? pose != 2 : pose == 1);
            assert(player_ray_arms(&p) == (left ? CHAR_RAY_ARMS(weapon, PLAYER_RAY_CLAW_FORM) :
                                                 CHAR_RAY_ARMS(PLAYER_RAY_HAND_FORM, weapon)));
            int fired = 0;
            for (int i = 0; i < PLAYER_MAX_SHOTS; i++) if (p.shots[i].active) {
                assert(p.shots[i].muzzle_left == left);
                fired++;
            }
            assert(fired == 1 && has_event(&p, PEV_SHOT_FIRED));
            player_free(&p);
        }
    }
}

/* Brandish: a free slash (one shell at a time) that deflects bullets; a 0.6 s charge with 60 energy, and the release
   stops the world for the bomb, which strikes everything within 1000 harder with the absorb combo. */
static void ray_brandish(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_RAY);
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_BRANDISH));
    float box[4];
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(p.attack.state == ATTACK_SLASH && has_event(&p, PEV_SLASH) && player_attack_reflects(&p));
    assert(player_attack_box(&p, box) && player_attack_damage(&p) == 12 && fabsf(box[2] - box[0] - 240) < 1);
    assert(fabsf((box[0] + box[2]) * .5f - (p.y + 120)) < 1 && p.weapon_energy[PLAYER_WEAPON_BRANDISH] == 100);
    run(&p, &lv, &(PlayerInput){0}, 2);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(!has_event(&p, PEV_SLASH));
    run(&p, &lv, &(PlayerInput){0}, 8);
    assert(!player_attack_box(&p, box) && !player_attack_reflects(&p));
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(has_event(&p, PEV_SLASH));
    /* charge */
    int charged = 0;
    for (int f = 0; f < 40; f++) {
        run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 1);
        charged |= has_event(&p, PEV_CHARGE_LEVEL);
    }
    assert(charged && p.attack.level == 1 && !p.attack.state && player_shot_weight(&p) == 1.0f);
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(p.attack.state == ATTACK_BOMB && player_time_stop(&p) && !player_vulnerable(&p));
    assert(player_select_weapon(&p, PLAYER_WEAPON_CRYO) == 0);
    lv.plane_x = 128;
    const float eye[3] = {-672, -180, 330}, ray[3] = {.5f, .25f, -.125f};
    player_brandish_set_view(&p, lv.plane_x, eye, ray);
    assert(p.bomb_view_valid);
    run(&p, &lv, &(PlayerInput){.move = 1, .jump_pressed = 1}, 17);
    assert(!p.attack.pulse && !player_brandish_bomb_visible(&p));
    run(&p, &lv, &(PlayerInput){.move = 1, .jump_pressed = 1}, 1);
    const PlayerEvent *appear = find_event(&p, PEV_BOMB), *slash = find_event(&p, PEV_BOMB_SLASH);
    assert(appear && appear->pos[0] == 128 && appear->pos[1] == 220 && appear->pos[2] == 130);
    assert(slash && slash->shot == 0 && fabsf(p.weapon_energy[PLAYER_WEAPON_BRANDISH] - 40) < .01f && p.vy == 0);
    assert(p.weapon_rumble == RUMBLE_NONE && player_brandish_bomb_visible(&p));
    player_brandish_set_view(&p, lv.plane_x, eye, (const float[3]){0, 0, -1});
    assert(!p.bomb_view_valid);
    player_brandish_set_view(&p, lv.plane_x, eye, (const float[3]){-.5f, .25f, -.125f});
    assert(!p.bomb_view_valid);
    int slashes = 1;
    for (int f = 0; f < 61; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        slash = find_event(&p, PEV_BOMB_SLASH);
        if (slash) {
            assert(slash->shot == slashes && slash->pos[1] == 220 && slash->pos[2] == 130);
            slashes++;
        }
        if (f == 58) assert(player_brandish_bomb_visible(&p));
    }
    assert(slashes == 6 && !player_brandish_bomb_visible(&p) && player_time_stop(&p));
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) assert(!p.shots[i].active);
    /* The shell keeps its spawn X and continues tracking after Ray returns. */
    lv.plane_x = 256;
    player_brandish_set_view(&p, lv.plane_x, (const float[3]){-672, -100, 330}, ray);
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(p.bomb_center[0] == 128 && p.bomb_center[1] == 300 && p.bomb_center[2] == 130);
    player_brandish_set_view(&p, lv.plane_x, (const float[3]){-672, INFINITY, 330}, ray);
    assert(!p.bomb_view_valid);
    int struck = -1;
    for (int f = 0; f < 28; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            if (p.shots[i].active && p.shots[i].ray == PLAYER_WEAPON_BRANDISH) {
                assert(f == 27);
                struck = i;
            }
    }
    float area[4];
    assert(struck >= 0 && player_shot_area(&p.shots[struck], area) && area[2] - area[0] == 2000);
    const Shot *bomb = &p.shots[struck];
    assert(player_shot_damage(bomb) == 36 && bomb->pos[0] == 128 && bomb->pos[1] == 300 && bomb->pos[2] == 130);
    assert(player_shot_area_reaches(bomb, 928, 660, 610));   /* 800^2 + 360^2 + 480^2 == 1000^2 */
    assert(!player_shot_area_reaches(bomb, 929, 660, 610));
    assert(!p.attack.state && !player_time_stop(&p));
    assert(p.weapon_rumble == RUMBLE_HEAVY);
    run(&p, &lv, &(PlayerInput){0}, 31);
    assert(!p.attack.state && !player_time_stop(&p) && player_vulnerable(&p));
    /* not enough energy: no charge; a big combo: Bomb2 */
    p.weapon_energy[PLAYER_WEAPON_BRANDISH] = 59;
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 40);
    assert(!p.attack.level);
    run(&p, &lv, &(PlayerInput){0}, 30);
    p.weapon_energy[PLAYER_WEAPON_BRANDISH] = 100;
    p.combo = 40;
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 40);
    run(&p, &lv, &(PlayerInput){0}, 1);
    run(&p, &lv, &(PlayerInput){0}, 18);
    appear = find_event(&p, PEV_BOMB);
    assert(appear && appear->pos[0] == 256 && appear->pos[1] == p.y && appear->pos[2] == p.z + 64);
    run(&p, &lv, &(PlayerInput){0}, 90);
    struck = -1;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active && p.shots[i].ray == PLAYER_WEAPON_BRANDISH) struck = i;
    assert(struck >= 0 && player_shot_damage(&p.shots[struck]) == 64);
    player_free(&p);
}

/* Aviator: a press searches while attack is held; with a target (kept by enemies_update) a dash homes in on it for
   10 energy, untouchable; without one it is a plain dash. */
static void ray_aviator(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_RAY);
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_AVIATOR));
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    assert(p.search && !p.target && player_shot_weight(&p) == 1.0f);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 30);
    assert(p.search && p.weapon_energy[PLAYER_WEAPON_AVIATOR] == 100 && player_shot_weight(&p) == 1.0f);
    const float spin = p.aviator_arm_roll;
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(!p.search && p.search_return && p.aviator_arm_roll < spin);
    run(&p, &lv, &(PlayerInput){0}, 7);
    assert(!p.search_return && p.aviator_arm_roll == 0);
    /* homing dash up and ahead */
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    p.target = 1;
    p.target_pos[0] = p.y + 300.0f;
    p.target_pos[1] = p.z + 64.0f + 300.0f;
    run(&p, &lv, &(PlayerInput){.shoot_held = 1, .dash_pressed = 1, .dash_held = 1}, 1);
    assert(p.dashing && !p.search && !p.target && fabsf(p.weapon_energy[PLAYER_WEAPON_AVIATOR] - 90) < .01f);
    assert(fabsf(p.dash_dir[0] - p.dash_dir[1]) < .01f && p.vz > 500 && fabsf(p.vy - p.vz) < 1);
    float box[4];
    assert(!player_vulnerable(&p) && player_attack_box(&p, box) && player_attack_damage(&p) == 24);
    float body[4];
    player_box(&p, body);
    assert(fabsf((box[1] + box[3]) * .5f - (body[1] + body[3]) * .5f - 80 * p.dash_dir[1]) < 1);
    assert(fabsf((box[0] + box[2]) * .5f - p.y - 80 * p.dash_dir[0]) < 1);
    run(&p, &lv, &(PlayerInput){.dash_held = 1}, 12);
    assert(p.dashing && !player_vulnerable(&p) && !p.grounded);
    /* a plain dash: only DashInvinsibleTImer */
    fixture(&p, &lv, PLAYER_RAY);
    run(&p, &lv, &(PlayerInput){.dash_pressed = 1, .dash_held = 1}, 1);
    assert(p.dashing && p.dash_dir[0] == 0 && !player_vulnerable(&p));
    run(&p, &lv, &(PlayerInput){.dash_held = 1}, 7);
    assert(p.dashing && player_vulnerable(&p));
    player_free(&p);
    fixture(&p, &lv, PLAYER_RAY);
    static const float ladder[][4] = {{-40, 0, 40, 1000}};
    lv.ladders = ladder;
    lv.ladder_count = 1;
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_AVIATOR));
    p.ladder = 0;
    p.grounded = 0;
    p.z = 100;
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    assert(p.search);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1, .climb = 1}, 1);
    assert(!p.search && !p.search_return && p.z > 100 && p.aviator_arm_roll == 0);
    run(&p, &lv, &(PlayerInput){.shoot_held = 1}, 4);
    assert(!p.search);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    assert(p.search);
    player_free(&p);
}

/* Seismic: the drill arm flies 500 ahead at 3000, stops 0.2 s, comes back; one at a time for 20 energy, 24 damage to
   everything it passes; Up shoots it 400 up; no turning while it is out. */
static void ray_seismic(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_RAY);
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
    run(&p, &lv, &(PlayerInput){0}, 30);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    int d = -1;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) d = i;
    assert(d >= 0 && p.shots[d].kind == SHOT_DRILL && player_shot_damage(&p.shots[d]) == 24);
    assert(fabsf(p.weapon_energy[PLAYER_WEAPON_MIC] - 80) < .01f && player_shot_inert(&p.shots[d]));
    float area[4];
    assert(player_shot_area(&p.shots[d], area) && area[2] - area[0] == 120 && area[3] - area[1] == 80);
    run(&p, &lv, &(PlayerInput){.move = -1}, 9);
    assert(p.facing == 1 && p.vy == 0 && fabsf(p.shots[d].pos[1] - (p.y + 500)) < 1);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    assert(fabsf(p.weapon_energy[PLAYER_WEAPON_MIC] - 80) < .01f);  /* AmmoCount 1 */
    run(&p, &lv, &(PlayerInput){0}, 5);
    assert(p.shots[d].active && fabsf(p.shots[d].pos[1] - (p.y + 500)) < 1);
    run(&p, &lv, &(PlayerInput){0}, 15);
    assert(!p.shots[d].active);
    /* straight up */
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .climb = 1}, 1);
    d = -1;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) d = i;
    run(&p, &lv, &(PlayerInput){0}, 8);
    assert(d >= 0 && fabsf(p.shots[d].pos[1] - p.y) < 1 && p.shots[d].pos[2] > p.z + 400);
    /* a ledge in reach: the drill sticks on its edge and pulls her into the hang */
    static const float block[][4] = {{-4000, 0, 4000, 0}, {400, 0, 400, 300}, {400, 300, 800, 300}, {800, 300, 800, 0}};
    lv = (Level){0};
    lv.segments = block;
    lv.segment_count = 4;
    lv.spawn_count = 1;
    lv.spawns[0][2] = 64;
    player_init(&p, &lv, NULL, 0);
    player_set_character(&p, PLAYER_RAY);
    p.respawn_pending = 0;
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
    run(&p, &lv, &(PlayerInput){0}, 30);
    assert(p.grounded && p.y < 300);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    int stuck = 0, pulses = 0;
    for (int f = 0; f < 60 && p.hang == HANG_NONE; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        stuck |= has_event(&p, PEV_SHOT_STICK);
        pulses += p.weapon_rumble == RUMBLE_LIGHT;
    }
    assert(pulses == 1);
    assert(stuck && p.hang == HANG_HOLD && fabsf(p.ledge_y - 400) < 1 && fabsf(p.ledge_z - 300) < 1);
    const float energy = p.weapon_energy[PLAYER_WEAPON_MIC];
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1);
    assert(p.weapon_energy[PLAYER_WEAPON_MIC] == energy && !player_shot_weight(&p));
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) assert(!p.shots[i].active);
    player_free(&p);

    /* An overhang 64 units above the top blocks climbing, not hanging. Fire above the hanging height. */
    static const float recess[][4] = {{-4000, 0, 4000, 0}, {400, 0, 400, 300}, {400, 300, 800, 300},
                                      {800, 300, 800, 0}, {410, 364, 800, 364}};
    for (int shift = 0; shift < 2; shift++) {
        lv.segments = recess;
        lv.segment_count = 5;
        player_init(&p, &lv, NULL, 0);
        player_set_character(&p, PLAYER_RAY);
        p.respawn_pending = 0;
        player_set_weapons(&p, 0x1feu);
        assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
        p.z = 250;
        p.grounded = 0;
        run(&p, &lv, &(PlayerInput){.shoot_pressed = 1, .climb = 1, .shift_held = shift}, 1);
        run(&p, &lv, &(PlayerInput){0}, 22);
        assert((p.hang == HANG_HOLD) == !shift);
        if (!shift) {
            run(&p, &lv, &(PlayerInput){.climb = 1}, 15);
            assert(p.hang == HANG_HOLD);
        }
        player_free(&p);
    }
}

/* Dynatron: one electric bullet at a time (15 energy); on a wall it sticks, zaps along its line to Ray every 0.3 s for
   3 s and sends a current each way along the wall every 0.6 s. */
static void ray_dynatron(void) {
    static const float block[][4] = {{-4000, 0, 4000, 0}, {400, 0, 400, 300}, {400, 300, 800, 300}, {800, 300, 800, 0}};
    Player p;
    Level lv = {0};
    lv.segments = block;
    lv.segment_count = 4;
    lv.spawn_count = 1;
    lv.spawns[0][2] = 64;
    player_init(&p, &lv, NULL, 0);
    player_set_character(&p, PLAYER_RAY);
    p.respawn_pending = 0;
    player_set_weapons(&p, 0x1feu);
    assert(player_select_weapon(&p, PLAYER_WEAPON_DYNA));
    run(&p, &lv, &(PlayerInput){0}, 30);
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    int b = -1, zaps = 0, ripples = 0, wrapped = 0, pulses = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active) b = i;
    assert(b >= 0 && p.shots[b].kind == SHOT_BIT && player_shot_damage(&p.shots[b]) == 24);
    assert(fabsf(p.weapon_energy[PLAYER_WEAPON_DYNA] - 85) < .01f);
    for (int f = 0; f < 90; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        zaps += player_shot_zap(&p.shots[b]);
        pulses += p.weapon_rumble == RUMBLE_TICK;
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            if (p.shots[i].active && p.shots[i].kind == SHOT_RIPPLE) {
                float area[4];
                assert(player_shot_area(&p.shots[i], area) && player_shot_damage(&p.shots[i]) == 16);
                /* ElecBall crawls 36 off the block's faces and wraps its convex corners */
                const float y = p.shots[i].pos[1], z = p.shots[i].pos[2];
                const float dy = fmaxf(fmaxf(400 - y, y - 800), 0), dz = fmaxf(z - 300, 0);
                assert(fabsf(sqrtf(dy * dy + dz * dz) - 36) < 3);
                wrapped |= fabsf(z - (300 + 36)) < 2 && y > 400 && y < 800;
                ripples++;
            }
    }
    assert(p.shots[b].active && p.shots[b].stuck < 0 && fabsf(p.shots[b].pos[1] - 400) < 2);
    assert(zaps >= 3 && ripples > 0 && wrapped && pulses == 1);
    /* a new bullet replaces it */
    run(&p, &lv, &(PlayerInput){.shoot_pressed = 1}, 1);
    int bullets = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) bullets += p.shots[i].active && p.shots[i].kind == SHOT_BIT;
    assert(bullets == 1 && has_event(&p, PEV_SHOT_VANISH));
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p.shots[i].active && p.shots[i].kind == SHOT_BIT) b = i;
    Shot *bit = &p.shots[b];
    const float y = bit->pos[1], z = bit->pos[2];
    assert(player_shot_shield(&p, b, y + 20));
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(bit->active && bit->refracted && !bit->swept && !player_shot_zap(bit));
    assert(bit->pos[1] < y && bit->pos[2] > z && bit->vel[1] < 600);
    run(&p, &lv, &(PlayerInput){0}, 90);
    assert(!bit->active);
    player_free(&p);
}

static void ray_mirror_model(void) {
    static const float anim[7] = {0, 0, 0, 1, 7, 11, 13};
    CharClip clip = {.name = "Pl03_W00_AttackNormal", .frames = 1, .data = anim};
    float inv_bind[1][12] = {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    float factor[1][12] = {{-1, 0, 0, 0, 1, 0, 0, 0, 1}};
    static const uint8_t table[4] = {0, 0, 0, 0};
    CharSocket sockets[] = {{"FireR05", 0, {10, 20, 30}}, {"FireR05_Aim", 0, {10, 20, 130}},
                            {"FireR05_Up", 0, {10, 120, 30}}};
    int32_t parent = -1;
    Character c = {.bone_count = 1, .parents = &parent, .inv_bind = inv_bind, .clips = &clip, .clip_count = 1,
                   .sockets = sockets, .mirror_table = table};
    const Level lv = {.plane_x = 25};
    const AnimLayer layer = {0, 0, 0};
    for (int cooked = 0; cooked < 2; cooked++) {
        c.mirror = cooked ? factor : NULL;
        c.socket_count = cooked ? 3 : 1;
        Player p;
        player_init(&p, &lv, &c, 0);
        assert(p.character == PLAYER_RAY && p.ray_pose_mirror == cooked);
        p.facing = -1;
        p.y = p.z = 0;
        float m[12], skin[1][12], at[3], basis[9];
        player_model(&p, &lv, m);
        player_pose(&p, &c, NULL, &layer, 1, 0, skin);
        assert(m[0] == (cooked ? -1 : 1) && m[4] == -1 && m[8] == 1 && m[9] == 25);
        assert(player_mirrored(&p) == !cooked && skin[0][9] == (cooked ? -7 : 7));
        assert(beck_fx_ray_muzzle_frame(&c, PLAYER_WEAPON_BATTALION, 0, (const float (*)[12])skin, m, at, basis));
        assert(at[0] == (cooked ? 22 : 42) && at[1] == -31 && at[2] == 43);
        if (cooked) assert(basis[2] == 1 && basis[3] == -1 && basis[7] == -1);  /* +X, +Y, +Z socket axes */
        else assert(basis[0] == -1 && basis[4] == -1 && basis[8] == 1);  /* hand-axis fallback */
        assert(!beck_fx_ray_muzzle_frame(&c, PLAYER_WEAPON_BATTALION, 1, (const float (*)[12])skin, m, at, basis));
        p.ladder = 0;
        player_model(&p, &lv, m);
        player_pose(&p, &c, NULL, &layer, 1, 0, skin);
        assert(m[0] == 0 && m[1] == -1 && m[3] == 1 && m[4] == 0 && !player_mirrored(&p));
        assert(skin[0][9] == (cooked ? -7 : 7));
        player_free(&p);
    }
}

static void ray_w05_pose(Player *p, const Level *lv, const Character *c, int clip) {
    /* PL03_Body: head is self-mirrored; the hands and shell branches pair up. */
    const int head = 41;
    assert(c->bone_count > 83);
    assert(c->mirror_table[head * 4] == head && c->mirror_table[head * 4 + 1] == 0 && c->mirror_table[head * 4 + 2] == 0);
    assert(c->mirror_table[10 * 4] == 64 && c->mirror_table[64 * 4] == 10);
    assert(c->mirror_table[29 * 4] == 83 && c->mirror_table[83 * 4] == 29);
    assert(c->bone_count <= 128);
    const AnimLayer base = {character_clip(c, "Pl01_Stay"), 0, 0};
    const int old_facing = p->facing, old_grounded = p->grounded, old_weapon = p->weapon;
    const float old_y = p->y, old_z = p->z, old_timer = p->shot_timer;
    const AnimLayer old_shot = p->shot_anim;
    p->y = p->z = 0;
    p->grounded = 1;
    p->weapon = PLAYER_WEAPON_BATTALION;
    p->shot_anim = (AnimLayer){clip, 0, 0};
    p->shot_timer = 0;
    float muzzle[2][3], head_basis[2][9];
    for (int left = 0; left < 2; left++) {
        p->facing = left ? -1 : 1;
        assert(player_ray_arms(p) == (left ? CHAR_RAY_ARMS(PLAYER_RAY_HAND_FORM, PLAYER_WEAPON_BATTALION) :
                                            CHAR_RAY_ARMS(PLAYER_WEAPON_BATTALION, PLAYER_RAY_CLAW_FORM)));
        float skin[128][12], model[12], basis[9];
        player_pose(p, c, NULL, &base, 1, 1, skin);
        player_model(p, lv, model);
        assert(!player_mirrored(p));
        assert(beck_fx_ray_muzzle_frame(c, PLAYER_WEAPON_BATTALION, !left, (const float (*)[12])skin, model,
                                        muzzle[left], basis));
        /* Undo inverse bind to check the animated head joint basis in world space, not just its origin. */
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
            float v = 0;
            for (int k = 0; k < 3; k++) v += c->inv_bind[head][k * 3 + i] * skin[head][k * 3 + j];
            head_basis[left][i * 3 + j] = v * model[j * 3 + j];
        }
    }
    /* Independently sampled cooked W05 ShotNormal frame 0, with zero translation. */
    const float expected[2][3] = {{0.181f, 102.982f, 77.398f}, {0.181f, -102.982f, 77.398f}};
    for (int side = 0; side < 2; side++) for (int j = 0; j < 3; j++)
        assert(fabsf(muzzle[side][j] - expected[side][j]) < 0.1f);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        const float sign = (i == 0) != (j == 1) ? -1.0f : 1.0f;  /* X flip, X mirror, then XY yaw */
        assert(fabsf(head_basis[1][i * 3 + j] - sign * head_basis[0][i * 3 + j]) < 1e-3f);
    }
    p->facing = old_facing; p->grounded = old_grounded; p->weapon = old_weapon;
    p->y = old_y; p->z = old_z; p->shot_timer = old_timer; p->shot_anim = old_shot;
}

/* Recover the joint frame, without the socket helper's X-axis conversion. */
static void ray_w04_joint_world(const float inv[12], const float skin[12], const float model[12], float out[12]) {
    for (int row = 0; row < 4; row++) {
        float component[3];
        for (int j = 0; j < 3; j++) {
            component[j] = row == 3 ? skin[9 + j] : 0.0f;
            for (int k = 0; k < 3; k++) {
                const float bind = row < 3 ? inv[k * 3 + row] :
                    -(inv[9] * inv[k * 3] + inv[10] * inv[k * 3 + 1] + inv[11] * inv[k * 3 + 2]);
                component[j] += bind * skin[k * 3 + j];
            }
        }
        for (int j = 0; j < 3; j++)
            out[row * 3 + j] = component[0] * model[j] + component[1] * model[3 + j] + component[2] * model[6 + j] +
                               (row == 3 ? model[9 + j] : 0.0f);
    }
}

static void ray_w04_check_pose(Player *p, const Level *lv, const Character *c, Shot *s, int up) {
    const uint8_t flag = s->muzzle_left ? BONE_DRILL_L : BONE_DRILL_R;
    int shell = -1;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        if ((c->bone_flags[b] & flag) && (c->parents[b] < 0 || !(c->bone_flags[c->parents[b]] & flag))) {
            assert(shell < 0);
            shell = (int)b;
        }
    }
    assert(shell >= 0);
    float skin[128][12], anim[128][12], model[12], actual[12];
    player_pose(p, c, &p->from, &p->to, p->blend, 1, skin);
    /* Keep the same animation layers and mirror, but omit the shell control. */
    s->active = 0;
    player_pose(p, c, &p->from, &p->to, p->blend, 1, anim);
    s->active = 1;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        /* In particular, W_Top (the shaft base) and the opposite shell stay animated. */
        if (p->ray_pose_mirror ? (int)b != shell : !(c->bone_flags[b] & flag))
            assert(!memcmp(skin[b], anim[b], sizeof(skin[b])));
    }
    player_model(p, lv, model);
    ray_w04_joint_world(c->inv_bind[shell], skin[shell], model, actual);
    assert(fabsf(actual[10] - s->pos[1]) < 0.02f && fabsf(actual[11] - s->pos[2]) < 0.02f);
    if (p->ray_pose_mirror) {
        assert(fabsf(actual[9] - s->pos[0]) < 0.02f);
        float expected[12];
        if (p->ladder < 0) {
            /* Reference the hold frame of the cooked attack clip, after its launch animation. */
            assert(p->shot_anim.clip == character_clip(c, up ? "Pl03_W04_ShotUpper" : "Pl03_W04_ShotNormal"));
            const CharClip *clip = &c->clips[p->shot_anim.clip];
            const AnimLayer hold = {p->shot_anim.clip, (float)(clip->frames - 1) / clip->rate, 0};
            character_pose(c, NULL, &hold, 1, NULL, 0, BONE_ALL, anim);
            player_mirror_pose(p, c, anim);
            ray_w04_joint_world(c->inv_bind[shell], anim[shell], model, expected);
        } else {
            const float horizontal[9] = {0, -1, 0, -1, 0, 0, 0, 0, -1};
            memcpy(expected, horizontal, sizeof(horizontal));
        }
        for (int j = 0; j < 9; j++) {
            if (fabsf(actual[j] - expected[j]) >= 1e-3f)
                fprintf(stderr, "Seismic hold alignment (facing %d, up %d, phase %d): axis %d is %g, expected %g\n",
                        p->facing, up, s->pulse, j, actual[j], expected[j]);
            assert(fabsf(actual[j] - expected[j]) < 1e-3f);
        }
        if (has_socket(c, "FireL04_Aim")) {
            /* The spin emitter travels on local +Y, outward on both physical arms. */
            float at[3], basis[9];
            assert(beck_fx_ray_drill_frame(c, !s->muzzle_left, (const float (*)[12])skin, model, at, basis));
            const float side = s->muzzle_left ? 1.0f : -1.0f;
            for (int j = 0; j < 3; j++) {
                assert(fabsf(at[j] - s->pos[j]) < 0.02f);
                assert(fabsf(basis[3 + j] - side * actual[j]) < 1e-3f);
            }
        }
    } else {
        /* The legacy horizontal path keeps the animated orientation and world depth. */
        float before[12];
        ray_w04_joint_world(c->inv_bind[shell], anim[shell], model, before);
        for (int j = 0; j < 10; j++) assert(fabsf(actual[j] - before[j]) < 1e-3f);
    }
}

static void ray_w04_pose(const Character *c) {
    const Level lv = {.segments = flat, .segment_count = 1, .plane_x = 37, .spawn_count = 1,
                      .spawns = {{0, 41, 64}}};
    assert(c->bone_count <= 128);
    for (int facing = -1; facing <= 1; facing += 2) for (int up = 0; up <= (c->mirror != NULL); up++) {
        Player p;
        player_init(&p, &lv, c, 0);
        player_set_weapons(&p, 0x1feu);
        assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
        for (int f = 0; f < 30; f++) player_update(&p, &lv, c, &(PlayerInput){0}, DT);
        p.facing = facing;
        player_update(&p, &lv, c, &(PlayerInput){.shoot_pressed = 1, .climb = (float)up}, DT);
        Shot *s = NULL;
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            if (p.shots[i].active && p.shots[i].kind == SHOT_DRILL) s = &p.shots[i];
        assert(s && s->muzzle_left == (facing < 0));
        int outbound = 0, hold = 0, returning = 0;
        for (int f = 0; f < 40 && s->active; f++) {
            assert(!s->retarget && s->pulse < 3);
            const float distance = up ? s->offset[1] : (s->pos[1] - p.y) * (float)facing;
            const float limit = up ? 400.0f : 500.0f;
            outbound |= s->pulse == 0 && distance > (up ? 122.0f : 100.0f) && distance < limit;
            hold |= s->pulse == 1 && fabsf(distance - limit) < 0.01f;
            returning |= s->pulse == 2 && distance < limit - 1.0f;
            ray_w04_check_pose(&p, &lv, c, s, up);
            if (f == 0 && !up && c->mirror) {
                /* Pose only: a quarter-turned model and an off-plane target must still reach the world frame. */
                const float x = s->pos[0];
                p.ladder = 0;
                s->pos[0] = x + 23.0f;
                ray_w04_check_pose(&p, &lv, c, s, 0);
                s->pos[0] = x;
                p.ladder = -1;
            }
            player_update(&p, &lv, c, &(PlayerInput){0}, DT);
        }
        assert(outbound && hold && returning && !s->active);
        player_free(&p);
    }
}

static void ray_cape(const Character *c) {
    int joints[2], count = 0;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        if (!(c->bone_flags[b] & BONE_SCARF)) continue;
        assert(count < 2);
        joints[count++] = (int)b;
    }
    if (!count) return; /* older banks keep their static cape pose */
    assert(count == 2 && c->parents[joints[1]] == joints[0]);
    const int anchor = c->parents[joints[0]];
    assert(anchor >= 0 && !(c->bone_flags[anchor] & BONE_SCARF));
    for (int facing = -1; facing <= 1; facing += 2) {
        Player p;
        Level lv;
        fixture(&p, &lv, PLAYER_RAY);
        p.ray_pose_mirror = c->mirror != NULL;
        run(&p, &lv, &(PlayerInput){0}, 45);
        assert(p.scarf_ready && p.weapon == PLAYER_WEAPON_BUSTER);
        const float idle_angle = p.scarf[0];
        run(&p, &lv, &(PlayerInput){.move = facing}, 4);
        run(&p, &lv, &(PlayerInput){.move = facing, .dash_pressed = 1, .dash_held = 1}, 10);
        assert(p.dashing && p.facing == facing && p.scarf[0] < idle_angle);
        assert(fabsf(p.scarf[0]) <= 0.523599f && fabsf(p.scarf[1]) <= 0.523599f && p.scarf[2] == 0);
        const AnimLayer idle = {0, 0, 1};
        float skin[128][12], posed[128][12];
        assert(c->bone_count <= 128);
        player_pose(&p, c, NULL, &idle, 1, 0, skin);
        memcpy(posed, skin, c->bone_count * sizeof(*skin));
        player_scarf_pose(&p, c, posed);
        assert(!memcmp(skin[anchor], posed[anchor], sizeof(*skin)));
        assert(memcmp(skin[joints[0]], posed[joints[0]], sizeof(*skin)));
        assert(memcmp(skin[joints[1]], posed[joints[1]], sizeof(*skin)));
        player_free(&p);
    }
}

/* The exported models pick their character and resolve Beck's clip names (args: beck.bin call.bin [ray.bin]). */
static void models(int argc, char **argv) {
    for (int k = 1; k < argc; k++) {
        Character c;
        char error[256];
        if (character_load(&c, argv[k], error, sizeof(error)) != 0) {
            fprintf(stderr, "%s\n", error);
            assert(0);
        }
        Player p;
        Level lv = {0};
        lv.segments = flat;
        lv.segment_count = 1;
        player_init(&p, &lv, &c, 0);
        assert(p.character == k - 1);
        static const char *const shared[] = {"Pl01_Stay", "Pl01_Run", "Pl01_JumpUp", "Pl01_DashNormalLoop",
                                             "Pl01_HangLoop", "Pl01_LadderLoop", "PL01_DamageFront"};
        for (unsigned n = 0; n < sizeof(shared) / sizeof(*shared); n++) assert(character_clip(&c, shared[n]) >= 0);
        assert(character_clip(&c, "Pl01_Stay") == 0);
        /* Sockets are looked up by name; Beck's export adds AviatorFireL for the Aviator form. */
        assert(has_socket(&c, "Center") && has_socket(&c, "FireL"));
        assert(has_socket(&c, "AviatorFireL") == (p.character == PLAYER_BECK));
        int backpack_bones = 0;
        for (uint32_t b = 0; b < c.bone_count; b++) backpack_bones += (c.bone_flags[b] & BONE_BACKPACK) != 0;
        if (p.character == PLAYER_CALL) {
            /* MN9Pl02SupportMesh on the Backpack socket, its own clips, a jet socket on each arm */
            assert(backpack_bones > 1 && p.backpack.clip == character_clip(&c, "Pl02sp_Stay") && p.backpack.clip >= 0);
            assert(character_clip(&c, "Pl02sp_Hover") >= 0 && character_clip(&c, "Pl02_CreepMove") >= 0);
            float skin[128][12], at[3];
            const float model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
            player_pose(&p, &c, &p.from, &p.to, 1, 1, skin);
            assert(character_socket(&c, "R_vernier", (const float (*)[12])skin, model, at) && at[2] > 40);
            assert(character_socket(&c, "L_vernier_Aim", (const float (*)[12])skin, model, at));
        } else if (p.character == PLAYER_RAY) {
            /* the claws and each variation code's arm pair carry their form; the codes' muzzle sockets */
            int claws = 0, codes[PLAYER_WEAPON_COUNT] = {0};
            for (uint32_t s = 0; s < c.section_count; s++) {
                const uint32_t form = (c.sections[s].flags & CHAR_FORM_MASK) >> CHAR_FORM_SHIFT;
                if (form == PLAYER_RAY_CLAW_FORM) claws++;
                else if (form > 0 && form < PLAYER_WEAPON_COUNT) codes[form]++;
            }
            assert(claws >= 2);
            for (int w = 1; w < PLAYER_WEAPON_COUNT; w++) assert(codes[w] >= 2);
            const int w04_probes = has_socket(&c, "FireL04_Aim");
            assert(c.socket_count == (c.mirror ? 13u : 9u) + 4u * w04_probes && !backpack_bones && p.backpack.clip < 0);
            assert(has_socket(&c, "FireL04") && has_socket(&c, "FireR04"));
            if (w04_probes) {
                assert(has_socket(&c, "FireL04_Up") && has_socket(&c, "FireR04_Aim") && has_socket(&c, "FireR04_Up"));
                int arms = 0;
                for (uint32_t s = 0; s < c.section_count; s++) {
                    const CharSection *part = &c.sections[s];
                    if ((part->flags & CHAR_FORM_MASK) != CHAR_FORM(PLAYER_WEAPON_MIC)) continue;
                    assert(part->diffuse >= 0 && part->dash == part->diffuse);
                    const LevelTexture *atlas = &c.textures[part->diffuse];
                    assert(atlas->mips == 1 && atlas->width == atlas->height);
                    assert(atlas->width == 256 || atlas->width == 512);
                    arms++;
                }
                assert(arms == 2);
            }
            assert(has_socket(&c, "EndLaser") && has_socket(&c, "FireL05") && has_socket(&c, "FireR05"));
            assert(p.ray_pose_mirror == (c.mirror != NULL));
            const int w05 = character_clip(&c, "Pl03_W05_ShotNormal");
            assert(w05 >= 0 && character_clip(&c, "Pl03_W00_ShotNormal") >= 0);
            if (c.mirror) {
                assert(has_socket(&c, "FireL05_Aim") && has_socket(&c, "FireL05_Up"));
                assert(has_socket(&c, "FireR05_Aim") && has_socket(&c, "FireR05_Up"));
                ray_w05_pose(&p, &lv, &c, w05);
            }
            ray_w04_pose(&c);
            ray_cape(&c);
            assert(character_clip(&c, "Pl03_W00_AttackLadderReturn") >= 0 && character_clip(&c, "Pl03_W00_ShotNormalReturn") >= 0);
            int propellers = 0, sword = 0, right_claw = 0;
            const uint32_t bomb = CHAR_BODY_NORMAL | CHAR_RAY_ARMS(PLAYER_WEAPON_BRANDISH, PLAYER_RAY_CLAW_FORM);
            for (uint32_t bone = 0; bone < c.bone_count; bone++) propellers += !!(c.bone_flags[bone] & BONE_AVIATOR_ARM);
            for (uint32_t s = 0; s < c.section_count; s++) {
                const CharSection *part = &c.sections[s];
                if (!character_section_visible(part, 0, bomb)) continue;
                const uint32_t form = (part->flags & CHAR_FORM_MASK) >> CHAR_FORM_SHIFT;
                if (form == PLAYER_WEAPON_BRANDISH) {
                    assert(part->flags & CHAR_RAY_ARM_LEFT);
                    sword++;
                } else if (form == PLAYER_RAY_CLAW_FORM) {
                    assert(part->flags & CHAR_RAY_ARM_RIGHT);
                    right_claw++;
                } else assert(form == 0);
            }
            assert(sword && right_claw && propellers >= 2);
        } else {
            assert(c.socket_count == 6 && !backpack_bones && p.backpack.clip < 0);  /* incl. AviatorFireL */
            int headfire = 0, lightning = 0;
            for (uint32_t socket = 0; socket < c.socket_count; socket++) {
                headfire |= !strcmp(c.sockets[socket].name, "FireHead");
                lightning |= !strcmp(c.sockets[socket].name, "FireH");
            }
            assert(headfire && lightning);
            assert(character_clip(&c, "Spw04_CaterReversionFirst") >= 0);
            assert(character_clip(&c, "Spw04_CaterReversionSecond") >= 0);
            assert(character_clip(&c, "Spw04_CaterNormalReversionFirst") >= 0);
            assert(character_clip(&c, "Spw04_CaterNormalTurnSecond") >= 0);
        }
        player_update(&p, &lv, &c, &(PlayerInput){.move = 1}, DT);
        player_free(&p);
        character_free(&c);
    }
}

/* MN9PlayerPawn's wink while waiting (Eye7, Close, Eye7 every 4..7 s) and the moribund eyes (Health 6 .. 10). */
static void eyes(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, PLAYER_CALL);
    run(&p, &lv, &(PlayerInput){0}, 30);
    assert(p.grounded && player_eye_pattern(&p) == 0 && p.wink_wait >= 3.4f && p.wink_wait <= 7.0f);
    int seen[8] = {0}, first = -1, winks = 0, previous = 0;
    for (int f = 0; f < 60 * 15; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        const int eye = player_eye_pattern(&p);
        assert(eye == 0 || eye == 1 || eye == 7);
        if (eye && !previous) winks++;
        if (eye && first < 0) first = f;
        seen[eye]++;
        previous = eye;
    }
    assert(first >= 60 * 3 && winks >= 2 && seen[1] && seen[7]);
    assert(seen[1] < seen[7] * 2);
    p.health = 6;
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(p.moribund && player_eye_pattern(&p) == 6);
    for (int f = 0; f < 60 * 10; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        assert(player_eye_pattern(&p) == 6);  /* ResetWink: no wink until the next wait */
    }
    run(&p, &lv, &(PlayerInput){.move = 1}, 10);
    run(&p, &lv, &(PlayerInput){0}, 30);
    int moribund_wink = 0;
    for (int f = 0; f < 60 * 8; f++) {
        run(&p, &lv, &(PlayerInput){0}, 1);
        const int eye = player_eye_pattern(&p);
        assert(eye == 6 || eye == 1);
        moribund_wink |= eye == 1;
    }
    assert(moribund_wink);
    p.health = 9;
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(p.moribund);
    p.health = 10;
    run(&p, &lv, &(PlayerInput){0}, 1);
    assert(!p.moribund && player_eye_pattern(&p) == 0);
    p.hurt_time = 0.3f;
    assert(player_eye_pattern(&p) == 1);
}

int main(int argc, char **argv) {
    models(argc, argv);
    call_moves();
    call_hover();
    call_creep();
    call_barrier();
    call_buster();
    eyes();
    ray_no_health_drain();
    ray_claws();
    ray_tackle_recoil();
    ray_codes();
    ray_pyrogen_blast();
    ray_firing_arms();
    ray_mirror_model();
    ray_brandish();
    ray_aviator();
    ray_seismic();
    ray_dynatron();
    printf("player characters ok\n");
    return 0;
}
