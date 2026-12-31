/* Forced battle 2 enemies on a flat floor with the exported zk06.bin / zk06box.bin / zk01.bin:
   Zk06 appear -> carry -> drop (container lands and breaks) -> swoop attack; Zk01 shield and burst. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "enemy.h"

#define DT (1.0f / 60.0f)

static const float floor_seg[][4] = {{-4000, 0, 4000, 0}};
static Character zk06, box, zk01, drum;
static int verbose;

static void fixture(Player *p, Level *lv, Enemies *s, float beck_y) {
    *lv = (Level){0};
    lv->segments = floor_seg;
    lv->segment_count = 1;
    lv->spawn_count = 1;
    lv->spawns[0][1] = beck_y;
    lv->spawns[0][2] = 64;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
    const Character *models[ENEMY_TYPES] = {NULL, NULL, NULL, &zk06, &zk01, &box, [ENEMY_DRUM] = &drum};
    enemies_init(s, lv, models);
    s->count = 0;
}

static int has(const Enemies *s, int type) {
    for (int i = 0; i < s->event_count; i++)
        if (s->events[i].type == type) return 1;
    return 0;
}

static void step(Player *p, const Level *lv, Enemies *s) {
    const PlayerInput in = {0};
    player_update(p, lv, NULL, &in, DT);
    p->health = 20;  /* keep Beck standing: these runs look at the enemies */
    enemies_update(s, p, lv, &p->grid, DT);
}

/* Spawned at a point 390 above the floor (like Note_72 above the arena floor): StateAppearUp from Beck's side,
   AppearMove to the point, AppearEnd; it carries the container on 'Box' towards Beck, drops it once he is in
   the box ahead and below; the container falls, lands and breaks. Then the empty Zk06 swoops. */
static void carry_drop_attack(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -600);
    const int i = enemies_spawn_plain(&s, ENEMY_ZK06, 900, 390, -1, &p);
    assert(i >= 0);
    const int b = s.e[i].carry;
    assert(b >= 0 && s.e[b].type == ENEMY_BOX && s.e[b].carry == i && s.e[i].state == EST_APPEAR_UP);
    assert(s.e[i].x < -700.0f);
    float stay = -1, drop = -1, land = -1, attack = -1, brake = -1, back = -1;
    for (int f = 0; f < 60 * 20 && back < 0; f++) {
        step(&p, &lv, &s);
        const float t = (f + 1) * DT;
        const Enemy *e = &s.e[i];
        if (verbose && f % 6 == 0)
            printf("t %.2f zk06 st %d x %.0f y %.0f z %.0f | box alive %d carry %d y %.0f z %.0f\n", t, e->state, e->x,
                   e->y, e->z, s.e[b].alive, s.e[b].carry, s.e[b].y, s.e[b].z);
        if (stay < 0 && e->state == EST_IDLE) {
            stay = t;
            assert(fabsf(e->x) < 1e-3f && fabsf(e->y - 900) < 1e-3f && fabsf(e->z - 390) < 1e-3f);
            /* The container hangs below the carrier. */
            assert(s.e[b].z < e->z && fabsf(s.e[b].y - e->y) < 60.0f);
        }
        if (drop < 0 && has(&s, EEV_ARM_OPEN)) drop = t;
        if (land < 0 && has(&s, EEV_BOX_LAND)) {
            land = t;
            assert(has(&s, EEV_BOX_BREAK) && !s.e[b].alive && e->carry < 0);
        }
        if (attack < 0 && e->state == EST_ATTACK) attack = t;
        if (attack > 0 && brake < 0 && e->state == EST_BRAKE) brake = t;
        if (brake > 0 && e->state == EST_IDLE) back = t;
    }
    printf("zk06: stay %.2f, drop %.2f, land %.2f, attack %.2f, brake %.2f, back %.2f\n", stay, drop, land, attack,
           brake, back);
    /* AppearUp 0.75 + AppearMove 0.8 + AppearEnd (-500 up at +2000 / +1500 back to the point). */
    assert(stay > 1.55f && stay < 2.2f);
    assert(drop > stay && land > drop && attack > land && brake > attack && back > brake);
    assert(fabsf(s.e[i].z - 390) < 1.0f);
}

/* A container shot while carried breaks at once (MN9Shell_Zk06Container.TakeDamage). */
static void shot_container(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -2000);
    const int i = enemies_spawn_plain(&s, ENEMY_ZK06, 900, 390, -1, &p);
    const int b = s.e[i].carry;
    for (int f = 0; f < 60 * 3; f++) step(&p, &lv, &s);
    assert(s.e[i].carry == b && s.e[b].alive);
    p.y = s.e[b].y - 300.0f;
    p.z = s.e[b].z - 64.0f;
    p.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = p.y, .previous_z = s.e[b].z,
                        .pos = {0, p.y + 400.0f, s.e[b].z}};
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(has(&s, EEV_BOX_BREAK) && !s.e[b].alive && s.e[i].carry < 0);
}

/* Weakened (user decision), a Zk06 drops its container and hovers where it is: no more moving or swooping. */
static void weakened_hovers(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -600);
    const int i = enemies_spawn_plain(&s, ENEMY_ZK06, 900, 390, -1, &p);
    const int b = s.e[i].carry;
    for (int f = 0; f < 60 * 3; f++) step(&p, &lv, &s);
    assert(s.e[i].state == EST_MOVE);
    enemy_weaken(&s, i);
    assert(s.e[i].state == EST_WEAK && s.e[i].carry < 0 && s.e[b].carry < 0);
    const float y = s.e[i].y, z = s.e[i].z;
    for (int f = 0; f < 60 * 6; f++) {
        step(&p, &lv, &s);
        assert(!has(&s, EEV_FALL_ATTACK) && !has(&s, EEV_ARM_CLOSE));
    }
    assert(s.e[i].state == EST_WEAK && fabsf(s.e[i].y - y) < 1e-3f && fabsf(s.e[i].z - z) < 1e-3f);
}

/* Zk01_Left dropped from a container: falls, Landing 0.7 s, sees Beck within 700 ahead, Begin 1.2 s, AttackOmen,
   0.4 s, one shot (ProjectileMax[0]). Guarding (before it) its shield is in front: a shot from Beck's side does no
   damage; firing, it swings the shield behind. A shot from behind always hurts. */
static void zk01_shot_and_shield(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -500);
    const int i = enemies_spawn_plain(&s, ENEMY_ZK01, 0, 200, -1, &p);
    assert(i >= 0 && s.e[i].state == EST_FALL);
    float landed = -1, first = -1, guard = 0;
    int shots = 0;
    for (int f = 0; f < 60 * 6 && !shots; f++) {
        step(&p, &lv, &s);
        const float t = (f + 1) * DT;
        if (landed < 0 && s.e[i].grounded) landed = t;
        if (s.e[i].state == EST_OMEN && s.e[i].phase == 0) guard = (s.e[i].shield_y - s.e[i].y) * s.e[i].facing;
        if (has(&s, EEV_FIRE)) {
            first = t;
            shots++;
        }
    }
    printf("zk01: landed %.2f, first shot %.2f; shield %+.0f ahead guarding, %+.0f firing\n", landed, first,
           guard, (s.e[i].shield_y - s.e[i].y) * s.e[i].facing);
    assert(shots == 1 && first - landed > 0.7f + 1.2f + 0.4f - 0.1f);
    assert(guard > 0.0f && (s.e[i].shield_y - s.e[i].y) * s.e[i].facing < 0.0f);
    /* Back to guarding: AttackReturn, then the next AfterBegin. */
    for (int f = 0; f < 60 && !(s.e[i].state == EST_OMEN && s.e[i].phase == 4); f++) step(&p, &lv, &s);
    for (int f = 0; f < 40; f++) step(&p, &lv, &s);
    assert((s.e[i].shield_y - s.e[i].y) * s.e[i].facing > 0.0f);
    const int health = s.e[i].health;
    const float z = s.e[i].z;
    p.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = -300, .previous_z = z, .pos = {0, 100, z}};
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(s.e[i].health == health && has(&s, EEV_SHIELD));
    p.shots[0] = (Shot){.active = 1, .swept = 1, .dir = -1, .previous_y = 300, .previous_z = z, .pos = {0, -100, z}};
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(s.e[i].health < health && s.e[i].state == EST_DAMAGE);
}

/* ProcessShield returns false for bZoneHit: Brandish's slash and Pyro's blast hurt a Zk01 guarding Beck's side. */
static void zk01_zone_attacks(int weapon) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -180);
    p.all_weapons = 1;
    player_set_weapons(&p, ~0u);
    assert(player_select_weapon(&p, weapon));
    const int i = enemies_spawn_plain(&s, ENEMY_ZK01, 0, 80, -1, &p);
    s.e[i].dont_move = 1;
    for (int f = 0; f < 90; f++) step(&p, &lv, &s);
    assert(s.e[i].state == EST_OMEN && (s.e[i].shield_y - s.e[i].y) * s.e[i].facing > 0.0f && p.y < s.e[i].shield_y);
    const int health = s.e[i].health;
    int shielded = 0;
    for (int f = 0; f < 60 && s.e[i].health == health; f++) {
        const PlayerInput in = {.shoot_pressed = f == 0, .shoot_held = f < 10};
        player_update(&p, &lv, NULL, &in, DT);
        p.health = 20;
        enemies_update(&s, &p, &lv, &p.grid, DT);
        shielded |= has(&s, EEV_SHIELD);
    }
    assert(s.e[i].health < health && !shielded);
}

static void placed_zk01(void) {
    Player player;
    Level level;
    static Enemies enemies;
    fixture(&player, &level, &enemies, -1000);
    const uint32_t header[] = {0x4e394e4d, 2, 1};
    const float position[] = {0, 0, 80};
    const int32_t facing = -1;
    const uint32_t flags = 1;
    unsigned char data[32];
    memcpy(data, header, 12);
    memcpy(data + 12, position, 12);
    memcpy(data + 24, &facing, 4);
    memcpy(data + 28, &flags, 4);
    Character model = zk01;
    model.extra = data;
    model.extra_size = sizeof(data);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK01] = &model};
    enemies_init(&enemies, &level, models);
    assert(enemies.count == 1 && enemies.e[0].dont_move);
    for (int frame = 0; frame < 600; frame++) step(&player, &level, &enemies);
    assert(fabsf(enemies.e[0].y) < 0.01f && enemies.e[0].facing == -1);
    enemies_reset(&enemies);
    assert(enemies.e[0].alive && enemies.e[0].dont_move);
    model.extra_size--;
    enemies_init(&enemies, &level, models);
    assert(enemies.count == 0);
}

static int drum_carrier(Enemies *s, float y) {
    const int i = enemies_spawn_variant(s, ENEMY_ZK06, y, 390, -1, ZK06_DRUM, 0, 0);
    assert(i >= 0 && s->e[i].carry >= 0 && s->e[s->e[i].carry].type == ENEMY_DRUM);
    return i;
}

static int drum_falling(Player *p, Level *lv, Enemies *s, float beck_y) {
    fixture(p, lv, s, beck_y);
    const int i = drum_carrier(s, 300), d = s->e[i].carry;
    for (int f = 0; f < 600 && s->e[d].carry >= 0; f++) {
        step(p, lv, s);
        float m[12];
        enemy_model(s, &s->e[d], m);
        assert(m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
               m[2] * (m[3] * m[7] - m[4] * m[6]) > 0.9f);  /* never drawn inside out */
    }
    assert(s->e[d].alive && s->e[d].state == EST_FALL && s->e[d].facing == -1);
    return d;
}

/* Zk06_Normal_Drum: Beck within CheckPlayerSizeDrum ahead; the drum lands, hops on, rolls and ends with its Lifetime. */
static void drum_rolls(void) {
    Player p; Level lv; static Enemies s;
    const int d = drum_falling(&p, &lv, &s, -600);
    const float from = s.e[d].y;
    assert(from - p.y > 300);
    p.hidden = 1;
    int lands = 0, blasts = 0;
    float first = -1, end = -1, fastest = 0;
    for (int f = 0; f < 600 && end < 0; f++) {
        enemies_update(&s, &p, &lv, &p.grid, DT);
        fastest = fmaxf(fastest, fabsf(s.e[d].vy));
        for (int i = 0; i < s.event_count; i++) {
            if (s.events[i].type == EEV_DRUM_LAND && ++lands == 1) first = f * DT;
            if (s.events[i].type == EEV_DRUM_EXPLODE) blasts++, end = f * DT;
        }
    }
    assert(lands == 2 && blasts == 1 && !s.e[d].alive);
    assert(fabsf(end - first - 3.0f) < 0.05f && fastest == 250.0f && s.e[d].y < from - 400);
}

/* A shot, Beck or a wall sets it off; the blast hurts Beck and other enemies. Ice only delays it. */
static void drum_set_off(void) {
    Player p; Level lv; static Enemies s;
    int d = drum_falling(&p, &lv, &s, -600);
    while (s.e[d].z > 120) enemies_update(&s, &p, &lv, &p.grid, DT);
    const int other = enemies_spawn(&s, ENEMY_ZK01, s.e[d].y + 150, 80, -1, 0);
    s.e[other].appear = 0;
    s.e[other].active = 1;
    enemy_damage(&s, d, 0, 1, 1);
    enemy_damage(&s, d, 4, 1, 0);
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(s.e[d].alive);
    s.e[d].armor = 0;
    p.y = s.e[d].y - 200;
    const int beck = p.health, enemy = s.e[other].health;
    enemy_damage(&s, d, 4, 1, 0);
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(!s.e[d].alive && has(&s, EEV_DRUM_EXPLODE));
    assert(p.health == beck - 6 && s.e[other].health == enemy - 2);

    d = drum_falling(&p, &lv, &s, -600);
    for (int f = 0; f < 12; f++) enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(s.e[d].alive);
    p.y = p.previous_y = s.e[d].y;
    p.z = p.previous_z = s.e[d].z - 64;
    enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(!s.e[d].alive && p.health < 20);

    d = drum_falling(&p, &lv, &s, -600);
    p.hidden = 1;
    const float wall[1][4] = {{s.e[d].y - 400, -100, s.e[d].y - 300, 600}};
    p.grid.boxes = wall;
    p.grid.box_count = 1;
    int frames = 0;
    for (; frames < 600 && s.e[d].alive; frames++) enemies_update(&s, &p, &lv, &p.grid, DT);
    assert(frames < 200 && s.e[d].y > wall[0][2]);
}

int main(int argc, char **argv) {
    char error[256];
    if (argc < 5) {
        fprintf(stderr, "usage: %s zk06.bin zk06box.bin zk01.bin zk06drum.bin [-v]\n", argv[0]);
        return 2;
    }
    verbose = argc > 5;
    if (character_load(&zk06, argv[1], error, sizeof(error)) || character_load(&box, argv[2], error, sizeof(error)) ||
        character_load(&zk01, argv[3], error, sizeof(error)) ||
        character_load(&drum, argv[4], error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    carry_drop_attack();
    shot_container();
    drum_rolls();
    drum_set_off();
    weakened_hovers();
    zk01_shot_and_shield();
    zk01_zone_attacks(PLAYER_WEAPON_BRANDISH);
    zk01_zone_attacks(PLAYER_WEAPON_PYRO);
    placed_zk01();
    character_free(&zk06);
    character_free(&box);
    character_free(&zk01);
    character_free(&drum);
    puts("zk06 / zk01 ok");
    return 0;
}
