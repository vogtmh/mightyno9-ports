/* Zk07 (MN9Zk07Pawn) with the exported zk07.bin: AnimNodeMirror facing, propeller states, Buster hit extent and the
   weaken colour. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "enemy.h"

#define DT (1.0f / 60.0f)

static const float floor_seg[][4] = {{-3000, 0, 3000, 0}};
static Character model;

static void fixture(Player *p, Level *lv, Enemies *s, float beck_y, float zk_z) {
    *lv = (Level){0};
    lv->segments = floor_seg;
    lv->segment_count = 1;
    lv->spawn_count = 1;
    lv->spawns[0][1] = beck_y;
    lv->spawns[0][2] = 64;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
    const Character *models[ENEMY_TYPES] = {&model, NULL, NULL};
    enemies_init(s, lv, models);
    s->count = 1;
    s->e[0].type = ENEMY_ZK07;
    s->e[0].spawn_y = 0;
    s->e[0].spawn_z = zk_z;
    s->e[0].spawn_facing = -1;
    enemies_reset(s);
}

static void mirror_and_propellers(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -600, 128);
    Enemy *e = &s.e[0];
    float m[12];
    /* Facing -Y: a mirror along Y (the face stays towards the camera), not a half turn. */
    assert(enemy_mirrored(e));
    enemy_model(&s, e, m);
    assert(fabsf(m[0] - 1) < 1e-4f && fabsf(m[4] + 1) < 1e-4f && fabsf(m[1]) < 1e-4f && fabsf(m[3]) < 1e-4f);
    assert(e->overlay.clip == s.propellers[0] && s.propellers[0] >= 0);
    int moved = 0, omen = 0;
    for (int f = 0; f < 240 && !omen; f++) {
        const PlayerInput in = {0};
        player_update(&p, &lv, NULL, &in, DT);
        enemies_update(&s, &p, &lv, &p.grid, DT);
        if (e->state == EST_MOVE && e->state_time > 0.0f && !moved) {
            moved = 1;
            assert(e->overlay.clip == s.propellers[1]);
        }
        if (e->state == EST_OMEN && e->state_time >= 0.06f) {
            omen = 1;
            assert(e->overlay.clip == s.propellers[2]);
        }
    }
    assert(moved && omen);
    e->yaw = 0.0f;
    e->facing = 1;
    assert(!enemy_mirrored(e));
    enemy_model(&s, e, m);
    assert(fabsf(m[0] - 1) < 1e-4f && fabsf(m[4] - 1) < 1e-4f);
}

/* MN9Shell_Spw09Buster's 20 x 20 cylinder touches the Zk07's 30 x 36 one: hits up to 56 above the centre. */
static int shot_hits(float z) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -1400, 400);
    memset(p.shots, 0, sizeof(p.shots));
    p.shots[0] = (Shot){.active = 1, .pos = {0, 60, z}, .speed = 2000, .life = 0.5f, .previous_y = -60,
                        .previous_z = z, .swept = 1, .dir = 1};
    const int before = s.e[0].health;
    enemies_update(&s, &p, &lv, &p.grid, DT);
    return s.e[0].health < before;
}

static void weaken_colour(void) {
    Enemy e = {.type = ENEMY_ZK07, .alive = 1};
    float c[3];
    enemy_tint(&e, c);
    assert(c[0] == 0.9f && c[1] == 0.9f && c[2] == 0.9f);
    e.weak = 1;
    for (float t = 0; t < 2.0f; t += 0.1f) {
        e.weak_time = t;
        enemy_tint(&e, c);
        assert(c[2] > 0.89f && c[0] < c[1] && c[1] < c[2] && c[0] <= 0.64f);
    }
}

/* StateWeaken: Damage, then hanging in Stay (MN9Zk07Pawn StateStay); crossed eyes on the flagged eye section. */
static void weakened_pose(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -1400, 400);
    enemy_weaken(&s, 0);
    Enemy *e = &s.e[0];
    assert(enemy_eye_pattern(e) == 1);
    int damage = 0, stay = 0;
    for (int f = 0; f < 200; f++) {
        const PlayerInput in = {0};
        player_update(&p, &lv, NULL, &in, DT);
        enemies_update(&s, &p, &lv, &p.grid, DT);
        if (e->to.clip == character_clip(&model, "Zk07_Damage")) damage = 1;
        if (damage && e->to.clip == character_clip(&model, "Zk07_Stay")) stay = 1;
    }
    assert(damage && stay && e->state == EST_WEAK);
    int eyes = 0;
    for (uint32_t i = 0; i < model.section_count; i++) eyes += !!(model.sections[i].flags & CHAR_EYE);
    assert(eyes == 1);
}

/* MN9Shell_Resorption (200 x 200 around Beck while dashing): dashing well below a weakened Zk07 absorbs it; the
   dropped xel then flies to Beck and is picked up (GiveTo). */
static void absorb_from_below(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -300, 64 + 180);
    enemy_weaken(&s, 0);
    int absorbed = 0, picked = 0;
    for (int f = 0; f < 120 && !picked; f++) {
        const PlayerInput in = {.move = 1.0f, .dash_pressed = f == 2, .dash_held = f >= 2 && f < 20};
        player_update(&p, &lv, NULL, &in, DT);
        enemies_update(&s, &p, &lv, &p.grid, DT);
        for (int i = 0; i < s.event_count; i++) {
            if (s.events[i].type == EEV_ABSORB) {
                absorbed = 1;
                assert(s.events[i].bullet >= 0 && s.xels[s.events[i].bullet].active);
            }
            if (s.events[i].type == EEV_XEL_PICKUP) picked = 1;
        }
    }
    assert(absorbed && picked && !s.e[0].alive);
}

/* SearchBox half height: Zk07 600, Zk07_CallForceBattle 800; Call 700 below. */
static int sees_below(int variant) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -300, 128 + 700);
    s.e[0].variant = variant;
    for (int f = 0; f < 30; f++) {
        const PlayerInput in = {0};
        player_update(&p, &lv, NULL, &in, DT);
        enemies_update(&s, &p, &lv, &p.grid, DT);
    }
    return s.e[0].state != EST_IDLE;
}

int main(int argc, char **argv) {
    char error[256];
    if (argc < 2 || character_load(&model, argv[1], error, sizeof(error)) != 0) {
        fprintf(stderr, "usage: zk07_test zk07.bin\n");
        return 1;
    }
    mirror_and_propellers();
    assert(shot_hits(400 + 55));
    assert(!shot_hits(400 + 58));
    assert(shot_hits(400 - 55));
    weaken_colour();
    weakened_pose();
    absorb_from_below();
    assert(!sees_below(0) && sees_below(ZK07_FORCE_BATTLE));
    character_free(&model);
    puts("zk07 tests passed");
    return 0;
}
