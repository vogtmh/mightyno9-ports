#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ambient_fx.h"
#include "crate_fx.h"
#include "items.h"
#include "mine_machines.h"
#include "mine_battalion.h"
#include "prison.h"
#include "prison_sanda.h"
#include "prison_monitor.h"
#include "radio_tower.h"
#include "colosseum.h"
#include "colosseum_intro.h"
#include "colo_opening.h"
#include "enemy_fx.h"
#include "stage_package.h"
#include "save_game.h"
#include "street_lights.h"

#define DT (1.0f / 60)
#define HALF 101.7f
#define BOTTOM (-96.0f)
#define TOP 100.6f

static const float flat[][4] = {{-3000, 0, 3000, 0}};

static void fixture(Player *p, Level *lv, Crates *s, const float (*pos)[3], int n, float y) {
    *lv = (Level){0};
    lv->segments = flat;
    lv->segment_count = 1;
    lv->spawn_count = 1;
    lv->spawns[0][1] = y;
    lv->spawns[0][2] = 64;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
    crates_setup(s, HALF, BOTTOM, TOP, BOTTOM, 8, 8, pos, n);
    crates_attach(s, &p->grid);
}

static int step(Player *p, Level *lv, Crates *s, const PlayerInput *in, int type) {
    player_update(p, lv, NULL, in, DT);
    crates_update(s, p, lv, DT);
    int seen = 0;
    for (int i = 0; i < s->event_count; i++) seen |= s->events[i].type == type;
    return seen;
}

/* Settles on the floor, blocks walking, carries Beck on top. */
static void solid(void) {
    const float pos[][3] = {{0, 0, 92}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, pos, 1, -400);
    PlayerInput in = {.move = 1};
    for (int f = 0; f < 120; f++) assert(!step(&p, &lv, &s, &in, CEV_LAND));
    assert(fabsf(s.c[0].z + BOTTOM) < 0.01f && s.c[0].grounded);
    assert(fabsf(p.y - (-HALF - 34.0f)) < 0.5f && p.grounded);
    in = (PlayerInput){.move = 1, .jump_pressed = 1, .jump_held = 1};
    for (int f = 0; f < 90; f++) {
        in.move = p.y < 0.0f ? 1.0f : 0.0f;
        step(&p, &lv, &s, &in, -1);
        in.jump_pressed = 0;
    }
    assert(p.grounded && fabsf(p.z - (TOP - BOTTOM)) < 0.01f && fabsf(p.y) < HALF);
    player_free(&p);
}

/* One buster hit breaks a crate. */
static void shots(void) {
    const float pos[][3] = {{0, 0, 96}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, pos, 1, -500);
    int hits = 0, broke = 0;
    for (int f = 0; f < 600 && !broke; f++) {
        PlayerInput in = {.shoot_pressed = f % 20 == 0, .shoot_held = f % 20 == 0};
        broke = step(&p, &lv, &s, &in, CEV_BREAK);
        for (int i = 0; i < s.event_count; i++) hits += s.events[i].type == CEV_HIT;
    }
    assert(broke && hits == 1 && !s.c[0].alive && s.box_count == 0 && p.grid.box_count == 0);
    assert(fabsf(s.events[s.event_count - 1].pos[2] - (96 + CRATE_EFFECT_HEIGHT)) < 0.5f);
    player_free(&p);
}

static void piercing_shots(void) {
    const float positions[][3] = {{0, 0, 96}, {0, 250, 96}};
    Player player; Level level; static Crates crates;
    fixture(&player, &level, &crates, positions, 2, -500);
    player.shots[0] = (Shot){.active=1, .swept=1, .powered=1, .dir=1,
        .previous_y=-300, .previous_z=80, .pos={0, 500, 80}};
    crates_update(&crates, &player, &level, 0.0f);
    assert(!crates.c[0].alive && !crates.c[1].alive && player.shots[0].active);
    assert(player.shots[0].crate_hits[0] == 3);
    player_free(&player);
    fixture(&player, &level, &crates, positions, 2, -110);
    player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
    assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
    player.previous_y = -250;
    player.attack.state = TACKLE_DRIVE;
    player.attack.front = 1;
    crates_update(&crates, &player, &level, 0);
    assert(!crates.c[0].alive && crates.c[1].alive);
    assert(player.attack.crate_hits[0] == 1);
    player_free(&player);
}

static void ricochet_shots(void) {
    const float positions[][3] = {{0, 0, 96}};
    for (int is_switch = 0; is_switch <= 1; is_switch++) for (int facing = -1; facing <= 1; facing += 2) {
        Player player;
        Level level;
        static Crates crates;
        fixture(&player, &level, &crates, positions, 1, -500);
        crates.kinds[0].flags = CRATE_FIXED | (is_switch ? CRATE_SWITCH : 0);
        player.shots[0] = (Shot){.active=1, .kind=SHOT_RICOCHET, .dir=facing, .life=2,
            .pos={0, -300 * facing, 80}, .vel={4000 * facing, 0}};
        int hit = 0;
        for (int frame = 0; frame < 30 && !hit; frame++)
            hit = step(&player, &level, &crates, &(PlayerInput){0}, is_switch ? CEV_SWITCH : CEV_BREAK);
        assert(hit && player.shots[0].active && player.shots[0].pulse == 1);
        assert(crates.c[0].alive == is_switch);
        player_free(&player);
    }
}

/* The top crate of a stack stays while one support is left, then falls and lands with a sound. */
static void stack(void) {
    const float pos[][3] = {{0, 0, 92}, {0, 208, 92}, {0, 104, 285}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, pos, 3, -2000);
    PlayerInput in = {0};
    for (int f = 0; f < 30; f++) step(&p, &lv, &s, &in, -1);
    assert(fabsf(s.c[2].z - (TOP - BOTTOM - BOTTOM)) < 0.01f);
    s.c[0].alive = 0;
    for (int f = 0; f < 60; f++) assert(!step(&p, &lv, &s, &in, CEV_LAND));
    assert(s.c[2].grounded && fabsf(s.c[2].z - (TOP - BOTTOM - BOTTOM)) < 0.01f);
    s.c[1].alive = 0;
    int landed = 0;
    for (int f = 0; f < 90; f++) landed |= step(&p, &lv, &s, &in, CEV_LAND);
    assert(landed && s.c[2].grounded && fabsf(s.c[2].z + BOTTOM) < 0.01f);
    player_free(&p);

    /* Second Tutorial stack (y 13528..13944): supports sunk 4 into the floor, top crate 192 above them. */
    const float deep[][3] = {{0, 0, 92}, {0, 208, 92}, {0, 128, 284}};
    fixture(&p, &lv, &s, deep, 3, -2000);
    for (int f = 0; f < 30; f++) step(&p, &lv, &s, &in, -1);
    assert(s.c[2].grounded && fabsf(s.c[2].z - (TOP - BOTTOM - BOTTOM)) < 0.01f);
    player_free(&p);
}

/* EncroachingOn: a crate falling onto Beck hurts him and breaks. */
static void encroach(void) {
    const float pos[][3] = {{0, 0, 600}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, pos, 1, 0);
    PlayerInput in = {0};
    int broke = 0;
    for (int f = 0; f < 90 && !broke; f++) broke = step(&p, &lv, &s, &in, CEV_BREAK);
    assert(broke && !s.c[0].alive && p.health == PLAYER_MAX_HEALTH - CRATE_ENCROACH_DAMAGE);
    player_free(&p);
}

static void reset(void) {
    const float pos[][3] = {{0, 0, 96}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, pos, 1, -500);
    s.c[0].alive = 0;
    s.c[0].health = 0;
    player_respawn(&p, &lv, 0);
    PlayerInput in = {0};
    step(&p, &lv, &s, &in, -1);
    assert(s.c[0].alive && s.c[0].health == 8 && p.grid.box_count == 1);
    player_free(&p);
}

/* crates.bin: the Tutorial's eight Gm26_TypeWood crates, the first ones behind the first truck. */
static void exported(const char *path) {
    Character c;
    char error[256];
    static Crates s;
    assert(character_load(&c, path, error, sizeof(error)) == 0);
    assert(crates_init(&s, &c) == 0 && s.count == 8 && s.health == 8 && s.broken_health == 8);
    assert(fabsf(s.c[0].y - 6632) < 1 && fabsf(s.c[0].z - 92) < 1 && fabsf(s.mesh_z + 96) < 0.01f);
    assert(s.half_width > 100 && s.half_width < 103 && fabsf(s.bottom + 96) < 0.01f && s.top > 100 && s.top < 101);
    assert(c.section_count == 1 && c.sections[0].diffuse >= 0 && c.sections[0].dash >= 0 &&
           c.sections[0].diffuse != c.sections[0].dash);
    character_free(&c);
}

/* A second kind (Military Base Gm26_TypeIron: box +-96, -96..96, Health 24) keeps its own box and health. */
static void kinds(void) {
    const float wood[][3] = {{0, -400, 96}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, wood, 1, -900);
    struct {
        char magic[4];
        uint32_t version, count;
        float half_width, bottom, top, mesh_z;
        int32_t health, broken_health;
        float pos[2][3];
    } tail = {{'M', 'N', '9', 'G'}, 1, 2, 96, -96, 96, -96, 24, 8, {{0, 0, 96}, {0, 0, 288}}};
    Character iron = {0};
    iron.extra = (const uint8_t *)&tail;
    iron.extra_size = sizeof(tail);
    assert(crates_add_kind(&s, &iron) == 1 && s.count == 3 && s.c[1].kind == 1 && s.c[1].health == 24);
    static Crates full;
    full = s;
    for (int k = 2; k < CRATE_KINDS; k++) assert(crates_add_kind(&full, &iron) == k);
    assert(crates_add_kind(&full, &iron) == -1);
    crates_attach(&s, &p.grid);
    PlayerInput in = {0};
    for (int f = 0; f < 30; f++) step(&p, &lv, &s, &in, -1);
    /* The upper iron crate rests on the lower one: 96 + 96 above its centre. */
    assert(s.c[1].grounded && fabsf(s.c[1].z - 96) < 0.01f && fabsf(s.c[2].z - 288) < 0.01f);
    assert(p.grid.box_count == 3 && fabsf(s.boxes[1][0] + 96) < 0.01f && fabsf(s.boxes[1][3] - 192) < 0.01f);
    p.events[0] = (PlayerEvent){.type = PEV_SHOT_HIT, .shot = 0, .pos = {0, -96, 120}};
    for (int hit = 1; hit <= 3; hit++) {
        p.event_count = 1;
        crates_update(&s, &p, &lv, 0.0f);
        assert(s.c[1].alive == (hit < 3) && (hit == 3 || crate_broken(&s, &s.c[1]) == (hit == 2)));
    }
    p.event_count = 0;
    player_free(&p);
}

/* Gm27 barrels: a shot lights the fuse, the blast hurts Beck within 280 and lights the next barrel; Gm28 mines go off
   when stepped on. */
static void explosives(void) {
    const float wood[][3] = {{0, -2000, 96}};
    Player p; Level lv; static Crates s;
    fixture(&p, &lv, &s, wood, 1, 0);
    struct {
        char magic[4];
        uint32_t version, count;
        float half_width, bottom, top, mesh_z;
        int32_t health, broken_health;
        float pos[2][3];
    } barrels = {{'M', 'N', '9', 'G'}, 1, 2, 64, 0, 192, 0, 4, 8, {{0, 200, 0}, {0, 450, 0}}},
      mines = {{'M', 'N', '9', 'G'}, 1, 1, 78, -24, 8, 0, 4, 8, {{0, -900, 0}, {0}}};
    Character barrel = {0}, mine = {0};
    barrel.extra = (const uint8_t *)&barrels;
    barrel.extra_size = sizeof(barrels);
    mines.count = 1;
    mine.extra = (const uint8_t *)&mines;
    mine.extra_size = sizeof(mines) - 12;
    const int bk = crates_add_kind(&s, &barrel), mk = crates_add_kind(&s, &mine);
    assert(bk == 1 && mk == 2 && s.count == 4);
    crates_stage_blast(&s, bk, 2);
    crates_stage_blast(&s, mk, 3);
    crates_attach(&s, &p.grid);
    PlayerInput in = {0};
    for (int f = 0; f < 10; f++) step(&p, &lv, &s, &in, -1);
    const int health = p.health;
    p.events[0] = (PlayerEvent){.type = PEV_SHOT_HIT, .shot = 0, .pos = {0, 200 - 64, 100}};
    p.event_count = 1;
    crates_update(&s, &p, &lv, 0.0f);
    assert(s.c[1].alive && s.c[1].fuse > 0.0f);  /* Health 4 - 8: lit, not gone */
    int exploded = 0;
    for (int f = 0; f < 30; f++) exploded += step(&p, &lv, &s, &in, CEV_EXPLODE);
    assert(!s.c[1].alive && !s.c[2].alive && exploded == 2 && s.c[3].alive);  /* the chain reached barrel 2 */
    assert(p.health == health - 6);
    /* Beck walks onto the mine at -900. */
    p.y = -1100, p.z = 0, p.vy = 0;
    p.invincible = 0.0f;
    in.move = 1.0f;
    for (int f = 0; f < 120 && s.c[3].alive; f++) step(&p, &lv, &s, &in, -1);
    assert(!s.c[3].alive);
    player_free(&p);
}

static void rock_permissions(void) {
    const float positions[][3] = {{0, 0, 96}};
    Player player; Level level; static Crates crates;
    fixture(&player, &level, &crates, positions, 1, -500);
    crates.kinds[0].flags = CRATE_FIXED | CRATE_ROCK | CRATE_BEDROCK;
    crates.c[0].health = crates.kinds[0].health = 40;
    crates_stage_blast(&crates, 0, 2);
    assert(crates.kinds[0].blast_damage == 0);
    player.events[0] = (PlayerEvent){.type=PEV_SHOT_HIT, .shot=0, .pos={0, -HALF, 96}};
    player.event_count = 1;
    crates_update(&crates, &player, &level, DT);
    assert(crates.c[0].health == 40 && crates.c[0].z == 96);
    player.shots[0].kind = SHOT_STICKY;
    crates_update(&crates, &player, &level, 0);
    assert(crates.c[0].health == 40);
    player.event_count = 0;
    player.shots[0] = (Shot){.active=1, .kind=SHOT_DRILL, .ray=PLAYER_WEAPON_MIC,
        .damage=40, .pos={0, 0, 96}, .extent={300, 300}};
    crates_update(&crates, &player, &level, 0);
    assert(crates.c[0].health == 40);
    player.shots[0] = (Shot){.active=1, .kind=SHOT_BLAST, .ray=PLAYER_WEAPON_PYRO,
        .pos={0, 0, 96}, .extent={300, 300}};
    crates_update(&crates, &player, &level, 0);
    assert(crates.c[0].health == 40);
    player.shots[0].ray = PLAYER_WEAPON_BATTALION;
    crates_update(&crates, &player, &level, 0);
    assert(crates.c[0].health == 24);
    crates_update(&crates, &player, &level, 0);
    assert(crates.c[0].health == 24);
    player.shots[0].ray = 0;
    for (int hit = 0; hit < 3; hit++) {
        memset(player.shots[0].crate_hits, 0, sizeof(player.shots[0].crate_hits));
        crates_update(&crates, &player, &level, 0);
    }
    assert(!crates.c[0].alive && player.grid.box_count == 0);
    crates_reset(&crates);
    crates.kinds[0].flags = CRATE_FIXED | CRATE_ROCK | CRATE_MACHINE_ONLY;
    for (int hit = 0; hit < 6; hit++) {
        memset(player.shots[0].crate_hits, 0, sizeof(player.shots[0].crate_hits));
        crates_update(&crates, &player, &level, 0);
    }
    assert(crates.c[0].alive && crates.c[0].health == 40);
    crates_break(&crates, &player.grid, 0);
    assert(!crates.c[0].alive && player.grid.box_count == 0);
    assert(crates.events[crates.event_count - 1].type == CEV_BREAK);
    assert(crates.events[crates.event_count - 1].pos[2] == 96);
    crates_reset(&crates);
    assert(crates.c[0].alive && crates.c[0].health == 40 && crates.box_count == 1);
    player_free(&player);
}

static void descriptor_v2(void) {
    struct {
        char magic[4];
        uint32_t version, count;
        float half_width, bottom, top, mesh_z;
        int32_t health, broken_health;
        uint32_t flags;
        float pos[1][3];
    } tail = {{'M', 'N', '9', 'G'}, 2, 1, 96, -96, 96, -96, 40, 8,
              CRATE_FIXED | CRATE_ROCK, {{0, 350, 192}}};
    Character model = {.extra=(const uint8_t *)&tail, .extra_size=sizeof(tail)};
    static Crates crates;
    assert(crates_init(&crates, &model) == 0);
    assert(crates.count == 1 && crates.kinds[0].flags == (CRATE_FIXED | CRATE_ROCK));
    assert(crates.c[0].y == 350 && crates.c[0].z == 192 && crates.c[0].health == 40);
    model.extra_size--;
    assert(crates_init(&crates, &model) == -1);
    model.extra_size = sizeof(tail);
    tail.flags = 0x80000000u;
    assert(crates_init(&crates, &model) == -1);
    tail.flags = CRATE_FIXED;
    tail.version = 3;
    assert(crates_init(&crates, &model) == -1);
    tail.version = 2;
    tail.count = CRATE_MAX + 1;
    assert(crates_init(&crates, &model) == -1);
}

static int run_events(Enemies *s, Player *p, const Level *lv, float seconds, int type) {
    int n = 0;
    for (float t = 0.0f; t < seconds; t += DT) {
        enemies_update(s, p, lv, &p->grid, DT);
        for (int i = 0; i < s->event_count; i++) n += s->events[i].type == type;
    }
    return n;
}

/* The Mine's Zk19 / Zk20 placements on the real level and the Zk21 let out of a broken MN9Zk21Rock. */
static void mine_enemies(const char *directory, Crates *crates) {
    static Level level;
    static Character zk19, zk20, zk21;
    static Enemies s;
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    snprintf(path, sizeof(path), "%s/zk19.bin", directory);
    assert(character_load(&zk19, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/zk20.bin", directory);
    assert(character_load(&zk20, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/zk21.bin", directory);
    assert(character_load(&zk21, path, error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK19] = &zk19, [ENEMY_ZK20] = &zk20, [ENEMY_ZK21] = &zk21};
    enemies_init_stage(&s, &level, models, placed, count);
    int n19 = 0, n20 = 0, k19 = -1, k20 = -1;
    for (int i = 0; i < s.count; i++) {
        if (s.e[i].type == ENEMY_ZK19) {
            n19++;
            if (k19 < 0) k19 = i;
        }
        if (s.e[i].type == ENEMY_ZK20) {
            n20++;
            if (k20 < 0 && (s.e[i].variant & 3) == 2) k20 = i;  /* a Right one */
        }
    }
    assert(n19 == 12 && n20 == 6 && k19 >= 0 && k20 >= 0);
    Player player;
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;
    player.respawn_pending = 0;

    /* Zk19: asleep until Beck is in its SearchBox; then out of the rock (dig dust, ground out) and up and down. */
    Enemy *drill = &s.e[k19];
    player.y = drill->spawn_y - 1400.0f;
    player.z = drill->spawn_z + 1450.0f - 64.0f;  /* awake (ACTIVE_RANGE 1500) but above its SearchBox */
    run_events(&s, &player, &level, 0.5f, EEV_HIT);
    assert(drill->state == EST_IDLE && !drill->barrier && drill->settled);
    assert(drill->area[0] > drill->area[1] && drill->area[2] > 170.0f && drill->area[2] < 3000.0f);
    player.y = drill->spawn_y - 600.0f;
    player.z = drill->spawn_z - 64.0f;
    const int digs = run_events(&s, &player, &level, 3.0f, EEV_ZK19_DIG);
    assert(drill->barrier && digs >= 1);
    float low = drill->z, high = drill->z;
    for (float t = 0.0f; t < 12.0f; t += DT) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        low = fminf(low, drill->z);
        high = fmaxf(high, drill->z);
    }
    assert(high - low > drill->area[2] * 0.9f);
    printf("Zk19 at y %.0f: shaft %.0f..%.0f, range %.0f, travelled %.0f..%.0f\n", drill->spawn_y, drill->area[1],
           drill->area[0], drill->area[2], low, high);

    /* Zk20: Beck in front: a herald and three stones per burst, lobbed at ShootSpeedRate x his distance. */
    Enemy *thrower = &s.e[k20];
    assert(thrower->facing > 0);
    player.y = thrower->spawn_y + 600.0f;
    player.z = thrower->spawn_z - 128.0f;
    int heralds = 0, stones = 0, lobbed = 0;
    for (float t = 0.0f; t < 4.5f; t += DT) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        for (int i = 0; i < s.event_count; i++) {
            heralds += s.events[i].type == EEV_ZK20_HERALD && s.events[i].enemy == k20;
            if (s.events[i].type != EEV_FIRE || s.events[i].enemy != k20) continue;
            const EnemyBullet *b = &s.bullets[s.events[i].bullet];
            stones++;
            lobbed += b->fx_kind == BULLET_FX_ZK20 && b->gravity == 900.0f && b->vy > 0.0f && b->vz > 0.0f &&
                      b->speed >= 550.0f && b->speed <= 1188.0f;
        }
    }
    printf("Zk20: %d heralds, %d stones (%d lobbed)\n", heralds, stones, lobbed);
    assert(stones >= 3 && stones == lobbed && heralds == stones);

    /* Zk21: a three-Zk21 rock breaks; they jump out, hop about and blow up after BombTime. */
    crates_reset(crates);
    int rock = -1;
    for (int i = 0; i < crates->count && rock < 0; i++)
        if (crates->c[i].kind == 7) rock = i;
    assert(rock >= 0);
    static MineMachines machines;
    mine_machines_init(&machines);
    const int before = s.count;
    crates->c[rock].alive = 0;
    mine_rock_enemies(&machines, crates, &s, &player);
    mine_rock_enemies(&machines, crates, &s, &player);  /* once per break */
    int bombers = 0;
    for (int i = 0; i < s.count; i++) bombers += s.e[i].alive && s.e[i].type == ENEMY_ZK21;
    assert(bombers == 3 && s.count >= before);
    player.y = crates->c[rock].y + 3000.0f;
    player.z = crates->c[rock].z;
    int jumps = 0, omens = 0, blasts = 0;
    for (float t = 0.0f; t < 8.0f; t += DT) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        for (int i = 0; i < s.event_count; i++) {
            jumps += s.events[i].type == EEV_ZK21_JUMP;
            omens += s.events[i].type == EEV_ZK21_OMEN;
            blasts += s.events[i].type == EEV_ZK21_BOMB;
        }
    }
    bombers = 0;
    for (int i = 0; i < s.count; i++) bombers += s.e[i].alive && s.e[i].type == ENEMY_ZK21;
    printf("Zk21: %d jumps, %d omens, %d blasts, %d left\n", jumps, omens, blasts, bombers);
    assert(jumps >= 3 && omens == 3 && blasts == 3 && bombers == 0);
    player_free(&player);
    free(placed);
    character_free(&zk19);
    character_free(&zk20);
    character_free(&zk21);
    level_free(&level);
    puts("Mine enemies: Zk19 drills its shaft, Zk20 lobs stones, Zk21 jump out of their rock and blow up");
}

/* Events of `type` raised by enemy `k` this frame. */
static int frame_events(const Enemies *s, int type, int k) {
    int n = 0;
    for (int i = 0; i < s->event_count; i++) n += s->events[i].type == type && s->events[i].enemy == k;
    return n;
}

/* One plain buster shot swept from from_y to to_y at height z. */
static void buster_at(Player *p, float x, float from_y, float to_y, float z) {
    memset(p->shots, 0, sizeof(p->shots));
    Shot *shot = &p->shots[0];
    shot->active = shot->swept = 1;
    shot->kind = SHOT_BUSTER;
    shot->dir = to_y > from_y ? 1 : -1;
    shot->life = 1.0f;
    shot->previous_y = from_y;
    shot->pos[0] = x;
    shot->pos[1] = to_y;
    shot->previous_z = shot->pos[2] = z;
}

/* The Prison's Zk36 (tomahawk sentry) on the real level and the Zk35 (bomb biter) out of a broken MN9Zk35Container. */
static void prison_zk36_zk35(const char *directory, const Level *level) {
    static Character zk36, saw, zk35, crate_models[3];
    static Enemies s, bombers;
    static Crates crates;
    static Prison containers;
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/zk36.bin", directory);
    assert(character_load(&zk36, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/zk36saw.bin", directory);
    assert(character_load(&saw, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/zk35.bin", directory);
    assert(character_load(&zk35, path, error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK36] = &zk36, [ENEMY_ZK36SAW] = &saw, [ENEMY_ZK35] = &zk35};
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    enemies_init_stage(&s, level, models, placed, count);
    int sentries = 0, k = -1;
    for (int i = 0; i < s.count; i++)
        if (s.e[i].type == ENEMY_ZK36) {
            sentries++;
            if (k < 0) k = i;
        }
    assert(sentries >= 1 && k >= 0);
    Player player;
    player_init(&player, level, NULL, 0);
    player_set_character(&player, PLAYER_CALL);
    player.unlimited_life = 1;
    player.respawn_pending = 0;
    Enemy *e = &s.e[k];
    const float f = (float)e->spawn_facing;

    /* Call behind it: it settles, searches (orange lights), its tomahawk on its back, but never sees her. */
    player.y = e->spawn_y - 500.0f * f;
    player.z = e->spawn_z - 170.0f;
    int detect = 0;
    for (float t = 0.0f; t < 1.0f; t += DT) {
        enemies_update(&s, &player, level, &player.grid, DT);
        detect += frame_events(&s, EEV_ZK36_DETECT, k);
    }
    assert(detect == 0 && e->settled && e->state == EST_IDLE && e->shell_state == ZK34_LIGHT_SEARCH && e->armor);
    assert(e->satellites[0] >= 0);
    Enemy *tomahawk = &s.e[e->satellites[0]];
    assert(tomahawk->type == ENEMY_ZK36SAW && tomahawk->phase == ZK36SAW_STAY);
    player.z = e->z - 170.0f;

    /* In its wedge: detected, the tomahawk thrown out along its facing, back and caught. */
    player.y = e->y + 500.0f * f;
    int thrown = 0, caught = 0;
    float reach = 0.0f;
    const float home = tomahawk->y;
    for (float t = 0.0f; t < 5.0f && !caught; t += DT) {
        enemies_update(&s, &player, level, &player.grid, DT);
        detect += frame_events(&s, EEV_ZK36_DETECT, k);
        thrown += frame_events(&s, EEV_ZK36_THROW, k);
        caught += frame_events(&s, EEV_ZK36_CATCH, k);
        reach = fmaxf(reach, (tomahawk->y - home) * f);
    }
    printf("Zk36 at y %.0f: detect %d, thrown %d, caught %d, tomahawk out %.0f\n", e->spawn_y, detect, thrown, caught,
           reach);
    assert(detect == 1 && thrown == 1 && caught == 1 && reach > 400.0f);
    assert(tomahawk->phase == ZK36SAW_STAY && e->alive && e->armor);
    player.y = e->y - 500.0f * f;
    for (float t = 0.0f; t < 1.5f; t += DT) enemies_update(&s, &player, level, &player.grid, DT);
    assert(e->state == EST_IDLE);

    /* A shot on its body glances off: no damage. */
    const int health = e->health;
    buster_at(&player, s.plane_x + e->x, e->y - 300.0f * f, e->y, e->z);
    enemies_update(&s, &player, level, &player.grid, DT);
    assert(frame_events(&s, EEV_SHIELD, k) == 1 && player.shots[0].refracted && e->health == health);

    /* Thrown again: with the tomahawk far out its eye takes five buster hits (EyeHealthMax 40) and breaks; the body
       still deflects shots below the eye; the tomahawk flies back into it and that kills it. */
    player.y = e->y + 500.0f * f;
    thrown = 0;
    for (float t = 0.0f; t < 5.0f && !thrown; t += DT) {
        enemies_update(&s, &player, level, &player.grid, DT);
        thrown += frame_events(&s, EEV_ZK36_THROW, k);
    }
    assert(thrown);
    for (float t = 0.0f; t < 0.5f; t += DT) enemies_update(&s, &player, level, &player.grid, DT);
    assert(e->barrier && enemy_zk36_saw_out(tomahawk));
    buster_at(&player, s.plane_x + e->x, e->y + 300.0f * f, e->y, e->z - 140.0f);
    enemies_update(&s, &player, level, &player.grid, DT);
    assert(frame_events(&s, EEV_SHIELD, k) == 1 && player.shots[0].refracted && e->health == health);
    for (int hit = 1; hit <= 5; hit++) {
        buster_at(&player, s.plane_x + e->x, e->laser_from[1] + 150.0f * f, e->laser_from[1], e->laser_from[2]);
        enemies_update(&s, &player, level, &player.grid, DT);
        assert(frame_events(&s, EEV_HIT, k) == 1 && e->health == health - 8 * hit && e->armor == (hit < 5));
    }
    assert(e->state == EST_DAMAGE && e->alive && enemy_eye_pattern(e) == 1);
    int stuck = 0, hit_fx = 0, dead = 0;
    for (float t = 0.0f; t < 6.0f && e->alive; t += DT) {
        enemies_update(&s, &player, level, &player.grid, DT);
        if (tomahawk->phase == ZK36SAW_STUCK && !stuck) {
            assert(enemy_eye_pattern(e) == 2);
            stuck = 1;
        }
        hit_fx += frame_events(&s, EEV_ZK36_HIT, k);
        dead += frame_events(&s, EEV_ZK36_DEAD, k);
    }
    printf("Zk36 eye broken: tomahawk stuck %d, hit %d, dead %d\n", stuck, hit_fx, dead);
    assert(stuck && hit_fx == 1 && dead == 1 && !e->alive && !tomahawk->alive);

    /* MN9Zk35Container: three placed (crates2.bin); breaking one lets out one Zk35. */
    for (int m = 0; m < 3; m++) {
        snprintf(path, sizeof(path), "%s/crates%d.bin", directory, m);
        assert(character_load(&crate_models[m], path, error, sizeof(error)) == 0);
    }
    assert(crates_init(&crates, &crate_models[0]) == 0);
    assert(crates_add_kind(&crates, &crate_models[1]) == 1 && crates_add_kind(&crates, &crate_models[2]) == 2);
    assert(crates.kinds[2].flags & CRATE_ENEMY);
    int box = -1, holders = 0;
    for (int i = 0; i < crates.count; i++)
        if (crates.kinds[crates.c[i].kind].flags & CRATE_ENEMY) {
            holders++;
            if (fabsf(crates.c[i].y - 8320.0f) < 50.0f) box = i;
        }
    assert(holders == 3 && box >= 0);
    enemies_init_stage(&bombers, level, models, NULL, 0);
    const Crate *holder = &crates.c[box];
    player.y = holder->y - 1200.0f;  /* the open side: a shut Gm39 door stands just past it */
    player.z = holder->z + crates.kinds[holder->kind].bottom;
    prison_container_enemies(&containers, &crates, &bombers, &player);
    assert(bombers.count == 0);
    crates.c[box].alive = 0;
    prison_container_enemies(&containers, &crates, &bombers, &player);
    prison_container_enemies(&containers, &crates, &bombers, &player);  /* once per break */
    assert(bombers.count == 1 && bombers.e[0].type == ENEMY_ZK35 && bombers.e[0].alive);
    Enemy *bomber = &bombers.e[0];
    assert(bomber->facing < 0 && bomber->state == EST_APPEAR_UP);

    /* Jumps out, lands (smoke), heralds and lunges at Call. */
    const float start = bomber->y;
    int smoke = 0, ready = 0, bite = 0;
    float lunge = 0.0f, t35 = 0.0f;
    for (; t35 < 5.0f && !(bite && bomber->state == EST_IDLE); t35 += DT) {
        enemies_update(&bombers, &player, level, &player.grid, DT);
        smoke += frame_events(&bombers, EEV_ZK35_SMOKE, 0);
        ready += frame_events(&bombers, EEV_ZK35_READY, 0);
        bite += frame_events(&bombers, EEV_ZK35_BITE, 0);
        if (bomber->state == EST_ATTACK) lunge = fmaxf(lunge, fabsf(bomber->vy));
    }
    printf("Zk35: y %.0f -> %.0f after %.2f s, smoke %d, ready %d, bite %d, lunge %.0f\n", start, bomber->y, t35, smoke,
           ready, bite, lunge);
    assert(smoke >= 1 && ready >= 1 && bite >= 1 && lunge >= 1500.0f && bomber->y < start - 200.0f);
    assert(bomber->state == EST_IDLE && bomber->head);

    /* A shot on its bomb glances off and knocks it back, away from Call. */
    const float before = bomber->y;
    buster_at(&player, bombers.plane_x + bomber->x, bomber->laser_to[1] - 300.0f, bomber->laser_to[1],
              bomber->laser_to[2]);
    enemies_update(&bombers, &player, level, &player.grid, DT);
    t35 += DT;
    assert(frame_events(&bombers, EEV_SHIELD, 0) == 1 && player.shots[0].refracted && bomber->state == EST_DAMAGE);
    for (int frame = 0; frame < 20; frame++, t35 += DT) enemies_update(&bombers, &player, level, &player.grid, DT);
    printf("Zk35 knocked back: y %.0f -> %.0f\n", before, bomber->y);
    assert(bomber->y > before + 50.0f && bomber->facing < 0);

    /* BombTime 10 s after the jump: the bomb blows (omen from 8 s); Call 200 from it is hurt once; it wires off. */
    int omen = 0, blown = 0, gone = 0;
    float blown_at = -1.0f;
    memset(player.shots, 0, sizeof(player.shots));
    for (; t35 < 16.0f && bomber->alive; t35 += DT) {
        if (!blown) player.y = bomber->y - 1200.0f;  /* out of its reach until it blows */
        enemies_update(&bombers, &player, level, &player.grid, DT);
        omen |= bomber->shell_state && bomber->head;
        if (frame_events(&bombers, EEV_ZK35_BOMB, 0)) {
            blown++;
            blown_at = t35 + DT;
            player.y = bomber->barrier_from[1] - 200.0f;
            player.z = bomber->barrier_from[2] - 64.0f;  /* her centre (player_center_z) level with the bomb */
            player.invincible = 0.0f;
            player.unlimited_life = 0;  /* from here on hits count */
            player.health = PLAYER_MAX_HEALTH;
        }
        gone += frame_events(&bombers, EEV_ZK35_GONE, 0);
    }
    printf("Zk35 bomb at %.2f s, Call hp %d, gone %d\n", blown_at, player.health, gone);
    assert(omen && blown == 1 && fabsf(blown_at - 10.0f) < 3.0f * DT);
    assert(player.health == PLAYER_MAX_HEALTH - 2 && gone == 1 && !bomber->alive);
    player_free(&player);
    free(placed);
    for (int m = 0; m < 3; m++) character_free(&crate_models[m]);
    character_free(&zk36);
    character_free(&saw);
    character_free(&zk35);
    puts("Prison Zk36: spots Call in its wedge, throws and catches its tomahawk, deflects body shots, dies by its own "
         "tomahawk after five eye hits; Zk35: out of its container, lunges, knocked back by a bomb shot, blows up "
         "after 10 s");
}

static void prison_platform(const Level *level) {
    Player p;
    player_init(&p, level, NULL, 0);
    const float y = 17579.62f;
    const float bottom = collide_up_solid(&p.grid, level, y, 1600, 1750);
    const float top = collide_down(&p.grid, level, y, 1800, 1600);
    printf("Prison crate crossbeam: bottom %.2f top %.2f\n", bottom, top);
    assert(bottom > 1660 && bottom < 1700 && top > 1700 && top < 1740);
    p.respawn_pending = 0;
    p.y = p.previous_y = y;
    p.z = p.previous_z = top + 50;
    for (int frame = 0; frame < 60; frame++)
        player_update(&p, level, NULL, &(PlayerInput){0}, DT);
    assert(p.grounded && fabsf(p.z - top) < 1);
    p.z = p.previous_z = bottom - 128 - 8;
    p.vz = 500;
    p.grounded = 0;
    float highest = p.z;
    for (int frame = 0; frame < 60; frame++) {
        player_update(&p, level, NULL, &(PlayerInput){0}, DT);
        highest = fmaxf(highest, p.z);
    }
    assert(highest <= bottom - 128 + 1);
    player_free(&p);
}

/* The Prison's two Twin hooks in the Y 26587 shaft (MN9H, src/radio_tower.h): each rises 768 in 3 s while Call
   hangs on it and sinks back once she lets go; she jumps from the first to the second and from its top to the
   upper floor. */
static void prison_hooks(const char *directory, Level *level) {
    static RadioTower radio;
    char path[1024];
    snprintf(path, sizeof(path), "%s/hooks.bin", directory);
    const uint32_t volumes = level->volume_count;
    assert(radio_tower_load(&radio, level, path) && radio.count == 2 && level->volume_count == volumes + 2);
    assert(radio_tower_visuals(&radio) == 2 && level->wind_count == 0);
    for (unsigned i = 0; i < radio.count; i++) {
        const RadioHook *hook = &radio.hooks[i];
        assert(hook->mode == 2 && hook->visual == 1 && hook->curve.length == 3.0f && hook->curve.key_count == 2);
        assert(fabsf(hook->position[1] - 26587.0f) < 1 && fabsf(hook->curve.keys[1].value[2] - 768.0f) < 1);
        assert(level->volumes[hook->volume].type == VOLUME_HANG);
        assert(radio_tower_hook_arrow(&radio, (unsigned)hook->volume) == RADIO_HOOK_UP);
    }
    const RadioHook *low = &radio.hooks[0], *high = &radio.hooks[1];
    assert(low->position[2] < high->position[2]);
    Player player;
    player_init(&player, level, NULL, 0);
    player_set_character(&player, PLAYER_CALL);
    player.unlimited_life = 1;
    player.respawn_pending = 0;
    player.y = player.previous_y = low->position[1];
    player.z = player.previous_z = low->position[2] - 300.0f;
    const PlayerInput idle = {0};
    float t = 0.0f;
    for (; t < 1.0f; t += DT) {
        radio_tower_update(&radio, level, &player, NULL, DT);
        player_update(&player, level, NULL, &idle, DT);
    }
    assert(player.grounded);
    const float floor = player.z;
    /* jump (holding: Call hovers) up to the first hook and ride it */
    int caught = 0;
    for (t = 0.0f; t < 5.0f && !(caught && low->curve.time >= 2.55f); t += DT) {
        const PlayerInput jump = {.jump_pressed = t < DT, .jump_held = t < 0.6f};
        radio_tower_update(&radio, level, &player, NULL, DT);
        player_update(&player, level, NULL, &jump, DT);
        if (!caught && player.hang == HANG_HOOK && player.hook == low->volume) caught = 1;
    }
    printf("Prison hooks: floor %.0f, on the first hook %d, Call z %.0f, hook time %.2f\n", floor, caught, player.z,
           low->curve.time);
    assert(caught && player.hang == HANG_HOOK && low->curve.time < low->curve.length);
    assert(player.z > floor + 600.0f);
    /* to the second one before the first stops: the jump takes the rising hook's speed along (StartJump) */
    caught = 0;
    for (t = 0.0f; t < 5.0f; t += DT) {
        const PlayerInput jump = {.jump_pressed = t < DT, .jump_held = t < 0.8f};
        radio_tower_update(&radio, level, &player, NULL, DT);
        player_update(&player, level, NULL, &jump, DT);
        if (!caught && player.hang == HANG_HOOK && player.hook == high->volume) caught = 1;
    }
    printf("Prison hooks: on the second hook %d, Call z %.0f, first hook back to %.2f\n", caught, player.z,
           low->curve.time);
    assert(caught && player.hook == high->volume && high->curve.time == high->curve.length);
    assert(low->curve.time == 0.0f && low->curve.reverse);
    /* off its top onto the upper floor, either way */
    float landed = 0;
    static RadioTower top;
    top = radio;
    for (int side = -1; side <= 1; side += 2) {
        Player rider = player;  /* shares player's grid; only player is freed */
        radio = top;
        for (t = 0.0f; t < 3.0f; t += DT) {
            const PlayerInput off = {.jump_pressed = t < DT, .jump_held = t < 0.8f, .move = (float)side};
            radio_tower_update(&radio, level, &rider, NULL, DT);
            player_update(&rider, level, NULL, &off, DT);
        }
        printf("Prison hooks: off to %+d -> y %.0f z %.0f %s\n", side, rider.y, rider.z,
               rider.grounded ? "grounded" : "airborne");
        if (rider.grounded && rider.z > landed) landed = rider.z;
    }
    assert(landed > high->position[2]);
    player_free(&player);
}

/* Dr. Sanda's scenes (src/prison_sanda.h) on the real level, stepped like the game: input, player, enemies, scenes,
   Gm39 / Gm38 walls, dialogue. */
typedef struct {
    Level *level;
    Player player;
    Enemies *s;
    Prison *prison;
    Crates *walls;
    PrisonSanda ps;
    StageDialogueRun run;
    float t;
    float start_at;  /* 'EffectStart PlayerStart' (r->t), < 0 = no stage start */
    int opened[24], opened_count;  /* message ids in the order they opened */
    float opened_at[24];
    AutoSave autosave;
    int autosaves;
    const Character *pose_model;  /* the player's model: Call's demo poses are sampled from it each frame */
    int poses;
} SandaRig;

static SaveWorld sanda_save_world(SandaRig *r) {
    static TutorialIntro intro;
    static TutorialMonitor monitor;
    static TutorialBattle battle;
    static TutorialBattle2 battle2;
    static TutorialHelp help;
    static TutorialGm11 gm11;
    static TutorialTrain train;
    static TutorialCalls calls;
    static TutorialBoss boss;
    static const int stage = STAGE_PRISON;
    return (SaveWorld){.player = &r->player, .level = r->level, .enemies = r->s, .crates = r->walls,
        .intro = &intro, .monitor = &monitor, .battle = &battle, .battle2 = &battle2, .help = &help,
        .gm11 = &gm11, .train = &train, .calls = &calls, .boss = &boss, .play_time = &r->t,
        .stage = &stage, .prison = r->prison, .prison_sanda = &r->ps, .dialogue = &r->run};
}

static void sanda_frame(SandaRig *r, PlayerInput in, float dt) {
    prison_sanda_stage_start(&r->ps, r->start_at >= 0.0f ? r->t + dt - r->start_at : -1.0f);
    prison_sanda_input(&r->ps, &r->player, &in);
    r->player.demo = prison_sanda_walking(&r->ps, &r->player) ? 0 : prison_sanda_locks_input(&r->ps);
    player_update(&r->player, r->level, NULL, &in, dt);
    enemies_update(r->s, &r->player, r->level, &r->player.grid, dt);
    prison_sanda_update(&r->ps, &r->player, r->level, &r->player.grid, r->s, r->prison, &r->run, NULL, dt);
    prison_sanda_monitor(&r->ps, r->level);
    prison_update(r->prison, &r->player, r->walls, &r->player.grid, dt);
    stage_dialogue_update(&r->run, NULL, &r->player, 1, dt);
    if (r->pose_model) {  /* as the mains draw PlayerDemoAnim: only bound clips reach character_pose */
        static float skin[128][12];
        AnimLayer from, to;
        float blend;
        if (prison_sanda_call_pose(&r->ps, &r->player, &from, &to, &blend)) {
            assert(to.clip >= 0 && to.clip < (int)r->pose_model->clip_count && from.clip < (int)r->pose_model->clip_count);
            character_pose(r->pose_model, &from, &to, blend, NULL, 0, 0, skin);
            r->poses++;
        }
    }
    /* Both mains check autosave here, after player clears events and the script emits its checkpoint. */
    SaveWorld world = sanda_save_world(r);
    SaveGame save;
    if (save_autosave_due(&r->autosave, &world, &save)) {
        if (save.checkpoint_volume == PRISON_CHECKPOINT4) {
            assert(save.checkpoint[0] == PSD_RESTART4_Y && save.stage_flags & SAVE_PRISON_ROOM);
            assert(save.prison.present && !r->player.demo && !prison_sanda_locks_input(&r->ps));
            r->autosaves++;
        }
        r->autosave.pending = 0;
    }
    r->t += dt;
    const int id = r->run.current >= 0 ? r->run.data->messages[r->run.current].id : -1;
    if (id >= 0 && (!r->opened_count || r->opened[r->opened_count - 1] != id) && r->opened_count < 24) {
        r->opened_at[r->opened_count] = r->t;
        r->opened[r->opened_count++] = id;
    }
}

static void sanda_idle(SandaRig *r, float seconds, float dt) {
    for (float t = 0.0f; t < seconds - dt * 0.5f; t += dt) sanda_frame(r, (PlayerInput){0}, dt);
}

static int sanda_wall(const Player *p, float y) {
    for (int b = 0; b < p->grid.box_count; b++)
        if (p->grid.boxes[b][0] < y && p->grid.boxes[b][2] > y && p->grid.boxes[b][3] - p->grid.boxes[b][1] > 500.0f)
            return 1;
    return 0;
}

static void sanda_rig(SandaRig *r, Level *level, Enemies *s, const Character *const *models, Prison *prison,
                      Crates *walls, const StageDialogue *dialogue, float y) {
    r->level = level;
    r->s = s;
    r->prison = prison;
    r->walls = walls;
    r->t = 0.0f;
    r->start_at = -1.0f;
    r->opened_count = 0;
    r->autosaves = 0;
    r->pose_model = NULL;
    r->poses = 0;
    enemies_init_stage(s, level, models, NULL, 0);
    prison_reset(prison);
    stage_dialogue_reset(&r->run, dialogue, NULL, NULL);
    for (int i = 0; i < DIALOGUE_MAX; i++) r->run.wait[i] = -1.0f;  /* the stage start's MS0000 / MS0001 are long over */
    prison_sanda_reset(&r->ps, 0.0f, -1, -1, -1, -1, -1);
    player_init(&r->player, level, NULL, 0);
    player_set_character(&r->player, PLAYER_CALL);
    r->player.unlimited_life = 1;
    r->player.respawn_pending = 0;
    save_autosave_reset(&r->autosave, &r->player);
    r->player.y = r->player.previous_y = y;
    r->player.z = r->player.previous_z = 660.0f;
    sanda_idle(r, 0.5f, 1.0f / 60);
    assert(r->player.grounded && fabsf(r->player.z - 640.0f) < 8.0f);
}

/* Walks right until the scene starts (or seconds pass); returns 1 when it did. */
static int sanda_walk_in(SandaRig *r, float seconds, float dt) {
    for (float t = 0.0f; t < seconds; t += dt) {
        sanda_frame(r, (PlayerInput){.move = 1.0f}, dt);
        if (prison_sanda_locks_input(&r->ps)) return 1;
    }
    return 0;
}

static int sanda_message(const SandaRig *r) {
    return r->run.current >= 0 ? r->run.data->messages[r->run.current].id : -1;
}

/* SubSeq_StartDemo: Sanda beside Call; MS0000 2 s after 'EffectStart PlayerStart', CameraActor_2 .5 s later; MS0000's
   end: .5 + .5 of fades, MS0001, then control. KismetSkip (at 3 s): 1 s fade, .5, 1 s fade in, no MS0001. */
static void sanda_start(SandaRig *r, int skip, float dt) {
    r->start_at = r->t;
    const float y = r->player.y;
    assert(psd_npc_visible(&r->ps.npc[PSD_NPC_START]) && r->ps.start == PSD_START_ARMED);
    float ms0 = -1, cam = -1, ms0_end = -1, ms1 = -1, black = -1, control = -1, skipped = -1;
    while (control < 0.0f && r->t - r->start_at < 60.0f) {
        if (skip && ms0 >= 0.0f && r->t - r->start_at >= 3.0f && !r->ps.skipping) {
            assert(prison_sanda_skip(&r->ps, &r->run, NULL));
            skipped = r->t - r->start_at;
        }
        sanda_frame(r, (PlayerInput){.move = 1.0f, .jump_pressed = 1}, dt);
        const float u = r->t - r->start_at;
        const int m = sanda_message(r);
        if (ms0 < 0.0f && m == 0) ms0 = u;
        if (cam < 0.0f && r->ps.cam_kind == 3) cam = u;
        if (ms0 >= 0.0f && ms0_end < 0.0f && m != 0) ms0_end = u;
        if (ms1 < 0.0f && m == 1) ms1 = u;
        if (black < 0.0f && r->ps.fade >= 0.999f) black = u;
        if (!prison_sanda_locks_input(&r->ps)) control = u;
        else assert(fabsf(r->player.y - y) < 1.0f && psd_npc_visible(&r->ps.npc[PSD_NPC_START]));
    }
    printf("Prison start demo%s %.0f Hz: MS0000 %.2f camera %.2f end %.2f black %.2f MS0001 %.2f control %.2f\n",
           skip ? " skip" : "", 1.0f / dt, ms0, cam, ms0_end, black, ms1, control);
    assert(fabsf(ms0 - 2.0f) <= 2.0f * dt && fabsf(cam - ms0 - 0.5f) <= 2.0f * dt);
    if (skip) {
        assert(ms1 < 0.0f && fabsf(black - skipped - 1.0f) <= 2.0f * dt && fabsf(control - skipped - 2.5f) <= 3.0f * dt);
        assert(r->ps.npc[PSD_NPC_START].facing > 0);
    } else {
        assert(fabsf(black - ms0_end - 0.5f) <= 2.0f * dt && fabsf(ms1 - ms0_end - 1.0f) <= 3.0f * dt && control > ms1);
    }
    assert(r->ps.start == PSD_START_DONE && !r->ps.cam_kind && r->ps.fade == 0.0f && !r->ps.skip_enabled);
    sanda_idle(r, 0.1f, dt);
    assert(!r->player.demo);
}

/* Runs until the room's battle starts; returns the MS0004 open time after the touch. */
static float sanda_intro(SandaRig *r, float dt) {
    const float touched = r->t;
    float ms4 = -1.0f;
    int walked = 0, camera = 0, door = 0, sanda = 0, lamps = 0, gun = 0;
    while (r->ps.room == PSD_ROOM_INTRO && r->t - touched < 90.0f) {
        const int walking = prison_sanda_walking(&r->ps, &r->player);
        sanda_frame(r, (PlayerInput){.move = -1.0f, .jump_pressed = 1, .shoot_pressed = 1}, dt);
        const float u = r->t - touched;
        if (u < 1.0f - dt) assert(!r->ps.walk && r->ps.cam_kind == 0);
        walked |= r->ps.walk && r->ps.walk_y == PSD_NOTE_7;
        camera |= r->ps.cam_kind == 1;
        if (u > 2.5f + 2 * dt && u < 4.0f) {
            door = !r->ps.doors[0].open && sanda_wall(&r->player, psd_door_y[0]);
            sanda = psd_npc_visible(&r->ps.npc[PSD_NPC_FORCED]) && !psd_npc_visible(&r->ps.npc[PSD_NPC_PATCH]);
        }
        if (u < 2.5f - dt) assert(r->ps.doors[0].open && !psd_npc_visible(&r->ps.npc[PSD_NPC_FORCED]));
        if (ms4 < 0.0f && sanda_message(r) == 4) ms4 = u;
        if (sanda_message(r) == 5) lamps |= r->ps.lamps_on && r->ps.alarm_playing;
        if (sanda_message(r) == 6) assert(!r->ps.lamps_on);
        gun |= r->ps.call_anim == PSD_CALL_GUN;
        if (r->ps.room == PSD_ROOM_INTRO) assert(prison_sanda_locks_input(&r->ps) && !r->player.dead_time);
        if (r->ps.room == PSD_ROOM_INTRO && !walking) assert(r->player.demo);
    }
    printf("Sanda room %.0f Hz: MS0004 at %.3f s, walked %d camera %d door %d sanda %d lamps %d gun %d, Call at %.0f\n",
           1.0f / dt, ms4, walked, camera, door, sanda, lamps, gun, r->player.y);
    assert(walked && camera && door && sanda && lamps && gun);
    assert(r->ps.room == PSD_ROOM_BATTLE && !prison_sanda_locks_input(&r->ps));
    assert(fabsf(r->player.y - PSD_NOTE_21) < 40.0f && r->player.facing < 0);
    return ms4;
}

/* The waves: each spawn noted (time from its set's first, type, variant, facing); a set is shot down once it is all
   out. Returns the spawns seen. */
static int sanda_battle(SandaRig *r, float dt) {
    static const int types[PSD_SPAWNS] = {ENEMY_ZK35, ENEMY_ZK35, ENEMY_ZK35, ENEMY_ZK35, ENEMY_ZK07, ENEMY_ZK07,
                                          ENEMY_ZK07, ENEMY_ZK07, ENEMY_ZK35, ENEMY_ZK36, ENEMY_ZK22, ENEMY_ZK22,
                                          ENEMY_ZK36};
    static const float times[PSD_SPAWNS] = {0, 0.5f, 1.0f, 1.5f, 0, 1.0f, 5.0f, 5.0f, 7.0f, 0, 0, 0, 3.0f};
    int seen[ENEMY_MAX] = {0}, spawns = 0, set = -1;
    float set_start = 0.0f;
    const float start = r->t;
    assert(sanda_wall(&r->player, psd_door_y[0]) && sanda_wall(&r->player, psd_door_y[1]));
    while (r->ps.room == PSD_ROOM_BATTLE && r->t - start < 120.0f) {
        /* the first 2 s Call runs back at the entry: shut */
        sanda_frame(r, (PlayerInput){.move = r->t - start < 2.0f ? -1.0f : 0.0f}, dt);
        if (fabsf(r->t - start - 2.0f) < dt * 0.5f) assert(r->player.y > psd_door_y[0] + 32.0f);
        for (int i = 0; i < r->s->count; i++) {
            const Enemy *e = &r->s->e[i];
            if (!e->alive || !e->spawned || e->type == ENEMY_ZK36SAW || seen[i]) continue;
            seen[i] = 1;
            if (r->ps.set != set) set = r->ps.set, set_start = r->t;
            assert(spawns < PSD_SPAWNS && e->type == types[spawns]);
            assert(fabsf(r->t - set_start - times[spawns]) <= dt * 1.5f);
            const int facing = psd_spawns[spawns].facing ? psd_spawns[spawns].facing
                                                          : (r->player.y >= psd_spawns[spawns].y ? 1 : -1);
            if (e->spawn_facing != facing || e->variant != psd_spawns[spawns].variant)
                printf("spawn %d: type %d facing %d (want %d) variant %d\n", spawns, e->type, e->spawn_facing, facing,
                       e->variant);
            assert(e->spawn_facing == facing && e->variant == psd_spawns[spawns].variant);
            spawns++;
        }
        int first = 0;
        for (int k = 0; k < r->ps.set && k < PSD_SETS; k++) first += psd_set_size[k];
        if (r->ps.set < PSD_SETS && r->ps.next == first + psd_set_size[r->ps.set]) {
            assert(sanda_wall(&r->player, psd_door_y[0]) && sanda_wall(&r->player, psd_door_y[1]));
            for (int i = 0; i < r->s->count; i++)
                if (r->s->e[i].alive && r->s->e[i].spawned) {
                    enemy_remove(r->s, i);
                    seen[i] = 0;
                }
        }
    }
    printf("Sanda room %.0f Hz: %d spawns in %.2f s, quick clear %d\n", 1.0f / dt, spawns, r->t - start,
           r->ps.quick_clear);
    return spawns;
}

static void sanda_after(SandaRig *r, float dt) {
    const float start = r->t;
    int camera = 0, opened_door = 0, first = r->opened_count;
    /* the monitor's TextureNum changes (SetMatInstScalarParam) and the drawn batches following them */
    int tn[16], tn_count = 0, monitor_batches = 0;
    float tn_at[16];
    assert(r->ps.monitor == 0 && r->ps.monitor_first >= 0);
    while (r->ps.room == PSD_ROOM_AFTER && r->t - start < 180.0f) {
        const int before = r->ps.monitor;
        sanda_frame(r, (PlayerInput){.move = 1.0f, .jump_pressed = 1}, dt);
        if (r->ps.monitor != before && tn_count < 16) tn_at[tn_count] = r->t, tn[tn_count++] = r->ps.monitor;
        int seen = 0;
        for (uint32_t i = 0; i < r->level->batch_count; i++) {
            const int d = r->level->batches[i].diffuse - r->ps.monitor_first;
            if (d < 0 || d >= PSD_MONITOR_FRAMES) continue;
            assert(d == r->ps.monitor);
            seen++;
        }
        monitor_batches = seen;
        camera |= r->ps.cam_kind == 2;
        if (sanda_message(r) == 7) opened_door = r->ps.doors[1].open && !sanda_wall(&r->player, psd_door_y[1]);
        if (r->ps.room == PSD_ROOM_AFTER) assert(prison_sanda_locks_input(&r->ps));
        if (sanda_message(r) >= 7) assert(fabsf(r->player.y - PSD_NOTE_8) < 40.0f);
    }
    printf("Sanda after demo %.0f Hz: %.2f s, messages", 1.0f / dt, r->t - start);
    for (int k = first; k < r->opened_count; k++) printf(" %d@%.1f", r->opened[k], r->opened_at[k] - start);
    printf("\n");
    assert(camera && opened_door && r->ps.room == PSD_ROOM_DONE && !prison_sanda_locks_input(&r->ps));
    assert(r->opened_count - first == 8);
    for (int k = 0; k < 8; k++) assert(r->opened[first + k] == 7 + k);
    /* MS0010 end 1, MS0011 2, +1.5 1, +2 3, MS0012 4, its end 1, MS0013 2, its end 1, +.5 0, MS0014 a second later */
    static const int want[9] = {1, 2, 1, 3, 4, 1, 2, 1, 0};
    printf("Sanda monitor: %d batches, TextureNum", monitor_batches);
    for (int k = 0; k < tn_count; k++) printf(" %d@%.2f", tn[k], tn_at[k] - start);
    printf("\n");
    assert(monitor_batches > 0 && tn_count == 9);
    for (int k = 0; k < 9; k++) assert(tn[k] == want[k]);
    const float *at = &r->opened_at[first];  /* MS0007.. */
    assert(fabsf(tn_at[1] - at[4]) <= dt && fabsf(tn_at[1] - tn_at[0] - 0.5f) <= 2.0f * dt);
    assert(fabsf(tn_at[2] - tn_at[1] - 1.5f) <= 2.0f * dt && fabsf(tn_at[3] - tn_at[1] - 2.0f) <= 2.0f * dt);
    assert(fabsf(tn_at[4] - at[5]) <= dt && fabsf(tn_at[6] - at[6]) <= dt && fabsf(tn_at[6] - tn_at[5] - 0.5f) <= 2.0f * dt);
    assert(fabsf(tn_at[8] - tn_at[7] - 0.5f) <= 2.0f * dt && fabsf(at[7] - tn_at[8] - 1.0f) <= 2.0f * dt);
    assert(r->player.checkpoint[0] == PSD_RESTART4_Y);
    const PsdNpc *after = &r->ps.npc[PSD_NPC_AFTER];
    assert(psd_npc_visible(after) && after->action == 7 && after->facing < 0);
    assert(!psd_npc_visible(&r->ps.npc[PSD_NPC_FORCED]));
}

static void prison_saves(SandaRig *r) {
    SaveWorld world = sanda_save_world(r);
    Prison *p = r->prison;
    SaveGame saved, loaded, again;
    int checkpoints = 0;
    const int volume = r->player.checkpoint_volume;
    for (unsigned i = 0; i < r->level->volume_count; i++) {
        const LevelVolume *v = &r->level->volumes[i];
        if (v->type != VOLUME_CHECKPOINT) continue;
        r->player.checkpoint_volume = (int)i;
        const int id = prison_restart_id(&r->player, r->level);
        assert(id != 4 && fabsf((v->box[0] + v->box[2]) * 0.5f - prison_restart_y[id]) < 10);
        checkpoints |= 1 << id;
    }
    assert(checkpoints == (1 | 2 | 4 | 8 | 32));
    r->player.checkpoint_volume = volume;
    prison_reset(p);
    r->ps.start = PSD_START_DONE;
    r->ps.since_player = -1;
    r->player.demo = 0;
    /* A spent card and open shutter, plus an unspent card from the two-card group. */
    for (int i = 0; i < 2; i++) {
        p->taken[i] = 1;
        prison_card_notice(p, p->groups[i]);
    }
    p->collected = 2;
    p->keys = 1;
    p->open[0] = 1;
    p->open_time[0] = p->clip_length;
    p->sup.state[0] = PACK_GONE;
    p->containers_open[0] = 5;
    assert(save_game_allowed(&world));
    p->sup.state[1] = PACK_EXCHANGE;
    assert(!save_game_allowed(&world));
    p->sup.state[1] = PACK_PLACED;
    r->player.exchange = EXCHANGE_LANDING;
    assert(!save_game_allowed(&world));
    r->player.exchange = EXCHANGE_NONE;
    for (unsigned flags = 0; flags <= 3; flags++) {
        prison_sanda_load_flags(&r->ps, flags);
        save_game_capture(&world, &saved);
        assert(save_prison_valid(&saved.prison));
        assert(save_game_write("prison_save_test.bin", &saved) == 0);
        assert(save_game_read("prison_save_test.bin", &loaded) == 0);
        assert(!memcmp(&saved, &loaded, sizeof(saved)));
        for (int in_place = 0; in_place < 2; in_place++) {
            prison_reset(p);
            if (in_place) {
                memset(p->taken, 1, sizeof(p->taken));
                memset(p->open, 1, sizeof(p->open));
                p->keys = 88;
                p->sup.state[0] = PACK_PLACED;
                p->sup.state[1] = PACK_EXCHANGE;
                p->sup.eject = 1;
                r->ps.path = PSD_PATH_DEMO;
                r->ps.room = PSD_ROOM_BATTLE;
                r->ps.fade = 1;
                r->player.demo = 1;
                r->player.exchange = EXCHANGE_PLAY;
                r->player.event_count = 1;
                r->player.events[0].type = PEV_RESPAWN;
            }
            assert(save_game_apply(&world, &loaded) == 0);
            assert(p->keys == 1 && p->collected == 2 && p->taken[0] && p->taken[1] && !p->taken[2]);
            assert(p->open[0] && !prison_door_blocks(p, 0) && !p->open[1]);
            assert(p->sup.state[0] == PACK_GONE && p->sup.state[1] == PACK_PLACED && !p->sup.eject);
            assert(p->walls_published >= 0 && !r->player.event_count && !r->player.exchange);
            save_game_capture(&world, &again);
            assert(!memcmp(&loaded.prison, &again.prison, sizeof(again.prison)));
            assert(again.stage_flags == loaded.stage_flags && again.dialogue_done == loaded.dialogue_done);
        }
    }
    /* With all cards spent, no pickup returns and no unlocked shutter relocks on a file load. */
    prison_reset(p);
    for (int i = 0; i < p->card_count; i++) {
        p->taken[i] = 1;
        prison_card_notice(p, p->groups[i]);
    }
    p->collected = p->card_count;
    assert(p->door_count == p->card_count);
    for (int i = 0; i < p->door_count; i++) p->open[i] = 1, p->open_time[i] = p->clip_length;
    save_game_capture(&world, &again);
    prison_reset(p);
    assert(save_game_apply(&world, &again) == 0 && p->keys == 0 && p->collected == p->card_count);
    for (int i = 0; i < p->door_count; i++) assert(!prison_door_blocks(p, i));
    assert(save_game_apply(&world, &saved) == 0);
    SaveGame bad = saved;
    bad.prison.keys++;
    assert(save_game_apply(&world, &bad) == -1);
    assert(p->keys == 1);
    /* v10 lacks world state. It loads predictably, including after rewriting campaign records as v11. */
    saved.version = 10;
    saved.size = offsetof(SaveGame, prison) - (sizeof(StageProgress) - SAVE_PROGRESS_SIZE_V12);
    FILE *file = fopen("prison_save_test.bin", "wb");
    assert(file && save_game_fwrite_old(file, &saved, SAVE_PROGRESS_SIZE_V12) == 0 && fclose(file) == 0);
    assert(save_game_read("prison_save_test.bin", &loaded) == 0 && !loaded.prison.present);
    assert(save_game_apply(&world, &loaded) == 0 && p->keys == 0 && !p->open[0] && !p->taken[0]);
    assert(save_game_write("prison_save_test.bin", &loaded) == 0);
    assert(save_game_read("prison_save_test.bin", &loaded) == 0 && save_game_apply(&world, &loaded) == 0);
    assert(remove("prison_save_test.bin") == 0);
    /* Restart from the beginning is not a checkpoint retry and carries no old scene/card state. */
    player_respawn(&r->player, r->level, 0);
    r->player.respawn_pending = 0;
    prison_sanda_reset(&r->ps, 0, -1, -1, -1, -1, -1);
    assert(r->player.checkpoint_volume == -1 && r->ps.path == PSD_PATH_ARMED && r->ps.room == PSD_ROOM_ARMED);
    prison_reset(p);
    assert(!p->keys && !p->collected && !p->group_count[1] && !p->group_count[2] && !p->containers_open[0]);
    for (int i = 0; i < p->sup.count; i++) assert(p->sup.state[i] == PACK_PLACED && p->sup.fx[i] == -1);
}

static void prison_sanda_scenes(const char *directory, Level *level) {
    static Character models_store[5], gate, support;
    static Enemies s;
    static Prison prison;
    static Crates walls;
    static StageDialogue dialogue;
    static SandaRig r;
    static const char *const files[5] = {"../../zk07.bin", "../../zk22.bin", "zk35.bin", "zk36.bin", "zk36saw.bin"};
    static const int slots[5] = {ENEMY_ZK07, ENEMY_ZK22, ENEMY_ZK35, ENEMY_ZK36, ENEMY_ZK36SAW};
    const Character *models[ENEMY_TYPES] = {0};
    char path[1024], error[256];
    for (int k = 0; k < 5; k++) {
        snprintf(path, sizeof(path), "%s/%s", directory, files[k]);
        assert(character_load(&models_store[k], path, error, sizeof(error)) == 0);
        models[slots[k]] = &models_store[k];
    }
    assert(PRISON_SANDA_TYPES >> ENEMY_ZK07 & PRISON_SANDA_TYPES >> ENEMY_ZK22 & 1u);
    snprintf(path, sizeof(path), "%s/doors.bin", directory);
    assert(character_load(&gate, path, error, sizeof(error)) == 0 && prison_load(&prison, &gate));
    snprintf(path, sizeof(path), "%s/cut0.bin", directory);
    assert(character_load(&support, path, error, sizeof(error)) == 0);
    prison_supports_load(&prison, &support);
    for (int i = 0; i < prison.door_count; i++)  /* no Gm39 shutter beside the Gm38 pair */
        assert(fabsf(prison.doors[i][1] - psd_door_y[0]) > 200.0f && fabsf(prison.doors[i][1] - psd_door_y[1]) > 200.0f);
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(stage_dialogue_load(&dialogue, path) == 0);
    for (int id = 2; id <= 14; id++) {
        const int index = dialogue_index(&dialogue, id);
        assert(index >= 0 && dialogue.messages[index].kind == DIALOGUE_SCRIPTED);
    }
    /* sanda.bin: every demo clip; call.bin: the demo clips (Pl02_GunSetupStart / Pl02_GunSetup) */
    static Character sanda, call;
    snprintf(path, sizeof(path), "%s/sanda.bin", directory);
    assert(character_load(&sanda, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/../../call.bin", directory);
    assert(character_load(&call, path, error, sizeof(error)) == 0);
    prison_sanda_reset(&r.ps, 0.0f, -1, -1, -1, -1, -1);
    prison_sanda_bind(&r.ps, &call, &sanda);
    for (int k = 0; k < PSD_C_COUNT; k++)
        assert(r.ps.npc_clip[k] >= 0 && fabsf(character_clip_length(&sanda, r.ps.npc_clip[k]) - psd_clip_len[k]) < 0.02f);
    for (int k = 0; k < PSD_CC_COUNT; k++) assert(r.ps.call_clip[k] >= 0);
    assert(fabsf(r.ps.call_len[PSD_CC_GUN_START] - 0.65f) < 0.02f && fabsf(r.ps.call_len[PSD_CC_NEGATIVE] - 0.8167f) < 0.02f);

    sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 11400.0f);
    prison_saves(&r);
    player_free(&r.player);

    static const float rates[3] = {30.0f, 60.0f, 120.0f};
    for (int rate = 0; rate < 3; rate++) {
        const float dt = 1.0f / rates[rate];
        /* Skipping the after scene must also schedule a real autosave after PlayerDemo clears. */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, PSD_NOTE_8);
        prison_sanda_preview_after(&r.ps);
        sanda_idle(&r, 6, dt);
        assert(prison_sanda_skip(&r.ps, &r.run, NULL));
        sanda_idle(&r, 4, dt);
        assert(r.ps.room == PSD_ROOM_DONE && r.autosaves == 1);
        sanda_idle(&r, 1, dt);
        assert(r.autosaves == 1);
        player_free(&r.player);
        for (int skip = 0; skip < 2; skip++) {
            sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 3650.0f);
            sanda_start(&r, skip, dt);
            player_free(&r.player);
        }
        /* SubSeq_CheckRetryPoint: the entry stands open, the exit shut (Call can't pass it). */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 22300.0f);
        for (float t = 0.0f; t < 2.0f; t += dt) sanda_frame(&r, (PlayerInput){.move = 1.0f}, dt);
        assert(r.ps.room == PSD_ROOM_ARMED && r.player.y < psd_door_y[1] - 32.0f);
        assert(sanda_wall(&r.player, psd_door_y[1]) && !sanda_wall(&r.player, psd_door_y[0]));
        /* MN9HostPlayerTrigger_2 */
        r.player.y = r.player.previous_y = 20500.0f;
        assert(sanda_walk_in(&r, 3.0f, dt) && r.ps.room == PSD_ROOM_INTRO);
        assert(fabsf(r.player.y - psd_room_trigger[0]) < psd_room_trigger[2] + 34.0f + 30.0f);
        const float ms4 = sanda_intro(&r, dt);
        assert(fabsf(ms4 - 5.0f) <= 2.0f * dt);
        assert(r.opened_count >= 3 && r.opened[r.opened_count - 3] == 4 && r.opened[r.opened_count - 2] == 5 &&
               r.opened[r.opened_count - 1] == 6);
        assert(sanda_battle(&r, dt) == PSD_SPAWNS);
        assert(r.ps.room == PSD_ROOM_AFTER && prison_sanda_take_reward(&r.ps) == 1 && !prison_sanda_take_reward(&r.ps));
        sanda_after(&r, dt);
        assert(prison_sanda_save_flags(&r.ps) == (SAVE_PRISON_ROOM | SAVE_PRISON_PATH));
        /* done for good: a death returns Call to PlayerStart_6, the room stays cleared, the trigger stays dead */
        sanda_idle(&r, 0.1f, dt);
        assert(r.autosaves == 1 && r.player.checkpoint_volume == PRISON_CHECKPOINT4);
        assert(!r.player.demo);
        r.player.unlimited_life = 0;
        player_hurt(&r.player, PLAYER_MAX_HEALTH, r.player.y);
        int respawned = 0;
        for (float t = 0.0f; t < 10.0f && !respawned; t += dt) {
            sanda_frame(&r, (PlayerInput){0}, dt);
            respawned = player_has_event(&r.player, PEV_RESPAWN);
        }
        printf("Sanda room done: respawned %d at %.0f (checkpoint %.0f %.0f), room %d\n", respawned, r.player.y,
               r.player.checkpoint[0], r.player.checkpoint[1], r.ps.room);
        assert(respawned && fabsf(r.player.y - PSD_RESTART4_Y) < 1.0f && r.ps.room == PSD_ROOM_DONE);
        assert(!r.ps.doors[0].open && r.ps.doors[1].open && sanda_wall(&r.player, psd_door_y[0]));
        assert(!sanda_wall(&r.player, psd_door_y[1]));
        r.player.y = r.player.previous_y = psd_room_trigger[0];
        sanda_idle(&r, 0.5f, dt);
        assert(r.ps.room == PSD_ROOM_DONE && !prison_sanda_locks_input(&r.ps));
        player_free(&r.player);

        /* A death in the battle re-arms the room: entry open, exit shut, Sanda gone, the scene and MS0004 again. */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 20500.0f);
        assert(sanda_walk_in(&r, 3.0f, dt) && r.ps.room == PSD_ROOM_INTRO);
        sanda_intro(&r, dt);
        sanda_idle(&r, 1.0f, dt);
        assert(r.ps.room == PSD_ROOM_BATTLE && r.ps.count > 0);
        r.player.unlimited_life = 0;
        player_hurt(&r.player, PLAYER_MAX_HEALTH, r.player.y);
        int reset = 0;
        for (float t = 0.0f; t < 10.0f && !reset; t += dt) {
            sanda_frame(&r, (PlayerInput){0}, dt);
            reset = player_has_event(&r.player, PEV_RESPAWN);
        }
        assert(reset && r.ps.room == PSD_ROOM_ARMED && r.ps.doors[0].open && !r.ps.doors[1].open);
        assert(!psd_npc_visible(&r.ps.npc[PSD_NPC_FORCED]) && !r.ps.lamps_on && r.ps.fade == 0.0f && !r.ps.cam_kind);
        sanda_idle(&r, 0.1f, dt);
        int alive = 0;
        for (int i = 0; i < s.count; i++) alive += s.e[i].alive && s.e[i].spawned;
        assert(alive == 0 && !sanda_wall(&r.player, psd_door_y[0]) && sanda_wall(&r.player, psd_door_y[1]));
        r.player.unlimited_life = 1;
        r.player.y = r.player.previous_y = 20500.0f;
        r.opened_count = 0;
        assert(sanda_walk_in(&r, 3.0f, dt) && r.ps.room == PSD_ROOM_INTRO);
        assert(fabsf(sanda_intro(&r, dt) - 5.0f) <= 2.0f * dt && r.opened_count == 3 && r.opened[0] == 4);
        player_free(&r.player);

        /* SubSeq_CallPathDemo: Trigger_2, MS0002 5.5 s after the touch, Call takes the patch support at Note_22, MS0003,
           control back at Note_22; Sanda stays (CallPatch's last action). */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 11400.0f);
        prison_sanda_bind(&r.ps, &call, &sanda);
        int pack = -1;
        for (int i = 0; i < prison.sup.count; i++)
            if (fabsf(prison.sup.pos[i][1] - PSD_SUPPORT_Y) < 64.0f) pack = i;
        assert(pack >= 0);
        prison.sup.state[pack] = PACK_PLACED;
        assert(sanda_walk_in(&r, 3.0f, dt) && r.ps.path == PSD_PATH_DEMO);
        const float touched = r.t;
        int exchanged = 0, locked = 1;
        while (r.ps.path == PSD_PATH_DEMO && r.t - touched < 90.0f) {
            const int walking = prison_sanda_walking(&r.ps, &r.player);
            sanda_frame(&r, (PlayerInput){.move = -1.0f}, dt);
            exchanged |= r.player.exchange != EXCHANGE_NONE;
            if (r.ps.path == PSD_PATH_DEMO) locked &= prison_sanda_locks_input(&r.ps);
            if (sanda_message(&r) >= 0 && !walking) assert(r.player.demo);
        }
        printf("Call path demo %.0f Hz: %.2f s, messages", rates[rate], r.t - touched);
        for (int k = 0; k < r.opened_count; k++) printf(" %d@%.2f", r.opened[k], r.opened_at[k] - touched);
        printf(", exchanged %d, Call at %.0f\n", exchanged, r.player.y);
        assert(r.ps.path == PSD_PATH_DONE && locked && exchanged && prison.sup.state[pack] == PACK_GONE);
        assert(!psd_npc_visible(&r.ps.npc[PSD_NPC_START]));  /* StartDemo_Npc03_Destroy */
        assert(r.opened_count == 2 && r.opened[0] == 2 && r.opened[1] == 3);
        assert(fabsf(r.opened_at[0] - touched - 5.5f) <= 2.0f * dt);
        assert(fabsf(r.player.y - PSD_NOTE_22) < 40.0f && !prison_sanda_locks_input(&r.ps));
        const PsdNpc *patch = &r.ps.npc[PSD_NPC_PATCH];
        printf("Call path demo: Sanda action %d state %d finished %d gone %d facing %d\n", patch->action, patch->state,
               patch->finished, patch->gone, patch->facing);
        assert(psd_npc_visible(patch) && patch->finished && patch->state == PSD_N_STAY);
        assert(prison_sanda_save_flags(&r.ps) == SAVE_PRISON_PATH);
        /* A completed path scene replays at RestartID 1, with its support and both messages restored. */
        sanda_idle(&r, 0.1f, dt);
        r.player.checkpoint[0] = prison_restart_y[1];
        r.player.checkpoint[1] = 640;
        r.player.checkpoint_volume = -1;
        r.player.unlimited_life = 0;
        player_hurt(&r.player, PLAYER_MAX_HEALTH, r.player.y);
        int retry = 0;
        for (int frame = 0; frame < (int)(10 * rates[rate]) && !retry; frame++) {
            sanda_frame(&r, (PlayerInput){0}, dt);
            retry = player_has_event(&r.player, PEV_RESPAWN);
        }
        assert(retry && r.ps.path == PSD_PATH_ARMED && prison.sup.state[pack] == PACK_PLACED);
        assert(!r.run.done[dialogue_index(&dialogue, 2)] && !r.run.done[dialogue_index(&dialogue, 3)]);
        r.opened_count = 0;
        r.player.unlimited_life = 1;
        r.player.y = r.player.previous_y = 11400;
        assert(sanda_walk_in(&r, 3, dt));
        const float replay = r.t;
        while (r.ps.path == PSD_PATH_DEMO && r.t - replay < 90) sanda_frame(&r, (PlayerInput){0}, dt);
        assert(r.ps.path == PSD_PATH_DONE && r.opened_count == 2 && prison.sup.state[pack] == PACK_GONE);
        assert(r.opened[0] == 2 && r.opened[1] == 3);
        /* RestartID 0 also re-arms an interrupted scene and its in-progress exchange. */
        r.ps.path = PSD_PATH_DEMO;
        prison.sup.state[pack] = PACK_EXCHANGE;
        r.player.y = r.player.checkpoint[0] = prison_restart_y[0];
        r.player.checkpoint_volume = -1;
        r.player.event_count = 1;
        r.player.events[0].type = PEV_RESPAWN;
        prison_sanda_update(&r.ps, &r.player, level, &r.player.grid, &s, &prison, &r.run, NULL, 0);
        assert(r.ps.path == PSD_PATH_ARMED && prison.sup.state[pack] == PACK_PLACED);
        for (int id = 2; id <= 5; id++) {
            r.player.y = r.player.checkpoint[0] = prison_restart_y[id];
            r.player.checkpoint_volume = id == 4 ? PRISON_CHECKPOINT4 : -1;
            r.player.event_count = 1;
            r.player.events[0].type = PEV_RESPAWN;
            prison_sanda_update(&r.ps, &r.player, level, &r.player.grid, &s, &prison, &r.run, NULL, 0);
            assert(r.ps.path == PSD_PATH_DONE && r.ps.room == (id < 4 ? PSD_ROOM_ARMED : PSD_ROOM_DONE));
            assert(psd_npc_visible(&r.ps.npc[PSD_NPC_PATCH]) == (id < 4));
            assert(prison.sup.state[pack] == PACK_PLACED && prison.keys == 0 && prison.collected == 0);
        }
        player_free(&r.player);
    }

    /* KismetSkip: the intro jumps to Call at Note_21 and the battle; the after demo to its end. */
    const float dt = 1.0f / 60;
    sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 20500.0f);
    StageDialogueRun *run = &r.run;
    assert(sanda_walk_in(&r, 3.0f, dt));
    sanda_idle(&r, 4.0f, dt);
    assert(!prison_sanda_skip(&r.ps, run, NULL));  /* not before 4.5 s */
    sanda_idle(&r, 1.1f, dt);
    assert(sanda_message(&r) == 4 && prison_sanda_skip(&r.ps, run, NULL));
    float skip_t = 0.0f;
    while (r.ps.room == PSD_ROOM_INTRO && skip_t < 10.0f) sanda_frame(&r, (PlayerInput){0}, dt), skip_t += dt;
    printf("Sanda room skip: battle after %.2f s, Call at %.0f\n", skip_t, r.player.y);
    assert(r.ps.room == PSD_ROOM_BATTLE && skip_t < 3.5f && fabsf(r.player.y - PSD_NOTE_21) < 40.0f);
    const PsdNpc *forced = &r.ps.npc[PSD_NPC_FORCED];
    assert(forced->facing > 0 && forced->keyboard && !r.ps.lamps_on && sanda_message(&r) < 0);
    assert(dialogue_index(&dialogue, 5) >= 0 && !run->done[dialogue_index(&dialogue, 5)]);
    assert(sanda_battle(&r, dt) == PSD_SPAWNS);
    sanda_idle(&r, 6.0f, dt);
    assert(r.ps.room == PSD_ROOM_AFTER && r.ps.skip_enabled && prison_sanda_skip(&r.ps, run, NULL));
    skip_t = 0.0f;
    while (r.ps.room == PSD_ROOM_AFTER && skip_t < 10.0f) sanda_frame(&r, (PlayerInput){0}, dt), skip_t += dt;
    printf("Sanda after demo skip: done after %.2f s\n", skip_t);
    assert(r.ps.room == PSD_ROOM_DONE && skip_t < 2.7f && r.player.checkpoint[0] == PSD_RESTART4_Y);
    assert(r.ps.npc[PSD_NPC_AFTER].action == 7 && r.ps.npc[PSD_NPC_AFTER].facing < 0 && !r.ps.cam_kind);
    assert(r.ps.doors[1].open && !r.ps.doors[0].open && sanda_message(&r) < 0);
    /* a save of the cleared room loads it cleared */
    static PrisonSanda loaded;
    prison_sanda_reset(&loaded, 0.0f, -1, -1, -1, -1, -1);
    prison_sanda_load_flags(&loaded, prison_sanda_save_flags(&r.ps));
    assert(loaded.room == PSD_ROOM_DONE && loaded.path == PSD_PATH_DONE && loaded.doors[1].open && !loaded.doors[0].open);
    assert(psd_npc_visible(&loaded.npc[PSD_NPC_AFTER]) && !psd_npc_visible(&loaded.npc[PSD_NPC_PATCH]));
    prison_sanda_load_flags(&loaded, SAVE_PRISON_PATH);
    assert(loaded.room == PSD_ROOM_ARMED && psd_npc_visible(&loaded.npc[PSD_NPC_PATCH]) && loaded.doors[0].open);
    player_free(&r.player);

    /* Whoever plays: Call, Beck or Ray (when imported). PlayerDemoAnim samples only the clips the model has (Beck:
       Stay / Surprise, Ray: Stay; GunSetup is Call's) and otherwise leaves the normal pose; the patch supports only
       recharge Call; every scene runs to its end and hands control back; a save keeps the character. */
    static const char *const player_files[3] = {"../../call.bin", "../../beck.bin", "../../dlc/ray/ray.bin"};
    static const int player_ids[3] = {PLAYER_CALL, PLAYER_BECK, PLAYER_RAY};
    static const char *const player_names[3] = {"Call", "Beck", "Ray"};
    for (int k = 0; k < 3; k++) {
        static Character model;
        snprintf(path, sizeof(path), "%s/%s", directory, player_files[k]);
        if (character_load(&model, path, error, sizeof(error)) != 0) {
            printf("Prison as %s: skipped (%s)\n", player_names[k], error);
            continue;
        }
        int pack = -1;
        for (int i = 0; i < prison.sup.count; i++)
            if (fabsf(prison.sup.pos[i][1] - PSD_SUPPORT_Y) < 64.0f) pack = i;
        /* stage start demo */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 3650.0f);
        player_set_character(&r.player, player_ids[k]);
        prison_sanda_bind(&r.ps, &model, &sanda);
        r.pose_model = &model;
        sanda_start(&r, 0, dt);
        const int start_poses = r.poses;
        player_free(&r.player);
        /* Call's path demo at the patch support */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 11400.0f);
        player_set_character(&r.player, player_ids[k]);
        prison_sanda_bind(&r.ps, &model, &sanda);
        r.pose_model = &model;
        prison.sup.state[pack] = PACK_PLACED;
        assert(sanda_walk_in(&r, 3.0f, dt) && r.ps.path == PSD_PATH_DEMO);
        int exchanged = 0;
        for (float t = 0; r.ps.path == PSD_PATH_DEMO && t < 90.0f; t += dt) {
            sanda_frame(&r, (PlayerInput){.move = -1.0f}, dt);
            exchanged |= r.player.exchange != EXCHANGE_NONE;
        }
        assert(r.ps.path == PSD_PATH_DONE && r.opened_count == 2 && !prison_sanda_locks_input(&r.ps));
        assert(exchanged == (player_ids[k] == PLAYER_CALL));
        assert(prison.sup.state[pack] == (player_ids[k] == PLAYER_CALL ? PACK_GONE : PACK_PLACED));
        sanda_idle(&r, 0.1f, dt);
        assert(!r.player.demo && r.player.exchange == EXCHANGE_NONE);
        /* the save carries the character */
        SaveWorld world = sanda_save_world(&r);
        SaveGame saved, read;
        save_game_capture(&world, &saved);
        assert(saved.character == (uint32_t)player_ids[k]);
        assert(save_game_write("prison_character_test.bin", &saved) == 0);
        assert(save_game_read("prison_character_test.bin", &read) == 0 && read.character == (uint32_t)player_ids[k]);
        assert(remove("prison_character_test.bin") == 0);
        const int path_poses = r.poses;
        player_free(&r.player);
        /* the Sanda room: intro (GunSetup), battle, after demo */
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 20500.0f);
        player_set_character(&r.player, player_ids[k]);
        prison_sanda_bind(&r.ps, &model, &sanda);
        r.pose_model = &model;
        assert(sanda_walk_in(&r, 3.0f, dt) && r.ps.room == PSD_ROOM_INTRO);
        sanda_intro(&r, dt);
        assert(sanda_battle(&r, dt) == PSD_SPAWNS);
        sanda_after(&r, dt);
        sanda_idle(&r, 0.1f, dt);
        assert(r.ps.room == PSD_ROOM_DONE && !r.player.demo && !prison_sanda_locks_input(&r.ps));
        printf("Prison as %s: start / path / room scenes done, %d + %d + %d demo poses, support %s\n",
               player_names[k], start_poses, path_poses, r.poses, exchanged ? "exchanged" : "left alone");
        /* the start demo has no PlayerDemoAnim; without Pl01_SurpriseStay (Ray) every demo pose is the normal one */
        assert(r.ps.call_clip[PSD_CC_DEMO_STAY] < 0 ? !path_poses && !r.poses : path_poses > 0 && r.poses > 0);
        assert((r.ps.call_clip[PSD_CC_GUN] >= 0) == (player_ids[k] == PLAYER_CALL));
        player_free(&r.player);
        character_free(&model);
    }
    /* v11 files (no character) continue Prison as Call, as they did */
    {
        sanda_rig(&r, level, &s, models, &prison, &walls, &dialogue, 11400.0f);
        player_set_character(&r.player, PLAYER_BECK);
        SaveWorld world = sanda_save_world(&r);
        SaveGame saved, read;
        save_game_capture(&world, &saved);
        saved.version = 11;
        saved.size = offsetof(SaveGame, character) - (sizeof(StageProgress) - SAVE_PROGRESS_SIZE_V12);
        FILE *file = fopen("prison_character_test.bin", "wb");
        assert(file && save_game_fwrite_old(file, &saved, SAVE_PROGRESS_SIZE_V12) == 0 && fclose(file) == 0);
        assert(save_game_read("prison_character_test.bin", &read) == 0 && read.character == PLAYER_CALL);
        saved.version = SAVE_VERSION;
        saved.size = sizeof(saved);
        saved.character = PLAYER_CHARACTERS;
        file = fopen("prison_character_test.bin", "wb");
        assert(file && fwrite(&saved, saved.size, 1, file) == 1 && fclose(file) == 0);
        assert(save_game_read("prison_character_test.bin", &read) == -1);
        assert(remove("prison_character_test.bin") == 0);
        player_free(&r.player);
    }
    stage_dialogue_free(&dialogue);
    for (int k = 0; k < 5; k++) character_free(&models_store[k]);
    character_free(&gate);
    character_free(&support);
    character_free(&sanda);
    character_free(&call);
    puts("Prison Sanda room: trigger, door walls, MS0004..MS0006 with the red lights, 13 spawns in GenerateEnemySet "
         "order, after demo MS0007..MS0014, RestartID 4, re-armed by a death, kept once cleared, skips; Call path demo "
         "MS0002 / MS0003 with the patch support (30 / 60 / 120 Hz)");
}

/* The Sanda room monitor (src/prison_monitor.h): page 0 is Map08_SceneCapture_Lv05 SceneCapture2DActor_2's live view
   at its 30 Hz FrameRate, and M_Call_Monitor00_09 samples every page at UV0 (scroll.w 0). */
static void prison_monitor_pages(void) {
    static PrisonMonitor m;
    static PrisonSanda s;
    prison_monitor_init(&m, NULL, NULL);
    s.monitor = 0;
    int due = 0;
    for (int f = 0; f < 60; f++) {
        prison_monitor_update(&m, &s, PRISON_ROOM_SCREEN_Y, 1.0f / 60.0f);
        due += m.due;
    }
    assert(due >= 29 && due <= 31 && m.source == PRISON_SOURCE_ROOM && prison_monitor_level_view(&m));
    Camera cam;
    const float sx = prison_monitor_camera(&m, &cam);
    assert(cam.pos[0] == -270 && cam.pos[1] == 22436 && cam.pos[2] == 975 && cam.draw_distance == 5000);
    assert(fabsf(sx - 1 / tanf(40 * 0.017453293f)) < 1e-4f);
    assert(fabsf(cam.pitch + 0.51867f) < 1e-3f && fabsf(cam.yaw + 0.57812f) < 1e-3f && fabsf(cam.roll - 0.03480f) < 1e-3f);
    /* far from the room nothing is captured */
    prison_monitor_update(&m, &s, PRISON_ROOM_SCREEN_Y - PRISON_CAPTURE_RANGE - 10, 1.0f);
    assert(!m.due && m.source == PRISON_SOURCE_NONE && !prison_monitor_room_shown(&m));
    s.monitor = 3;
    prison_monitor_update(&m, &s, PRISON_ROOM_SCREEN_Y, 1.0f);
    assert(!m.due);
    for (int page = 0; page < 5; page++) {
        float uv[4], scroll[4], flash[4];
        m.page = page;
        prison_monitor_params(&m, uv, scroll, flash);
        assert(scroll[3] == 0 && flash[3] == (page == 0 ? 4 : page == 1 ? 7 : page >= 3 ? 5 : 6));
    }
    puts("Prison monitor: room capture 30 Hz from SceneCapture2DActor_2, pages at UV0");
}

/* The corridor CCTV (visuals.bin captures, Call_Monitor00_NN screens flagged LEVEL_TEXTURE_CAPTURE): each screen
   belongs to its SceneCapture2DActor; the one nearest the camera owns the shared target at its FrameRate, the
   entrance one (Map08_SceneCapture_Lv00, y 5966) sees the player walking in, and the room page 0 still wins at the
   Sanda room. */
static void prison_cctv(const char *directory, const Level *level) {
    static PrisonVisuals v;
    static PrisonMonitor m;
    static PrisonSanda s;
    char path[1024];
    snprintf(path, sizeof(path), "%s/visuals.bin", directory);
    assert(prison_visuals_load(&v, path) && v.capture_count == 6);
    prison_monitor_init(&m, NULL, NULL);
    prison_monitor_bind(&m, &v, level);
    int per_capture[PRISON_CAPTURES] = {0};
    for (int k = 0; k < m.screen_count; k++) {
        const LevelBatch *b = &level->batches[m.screen_batch[k]];
        assert(b->lightmap < 0 && (level->textures[b->diffuse].flags & LEVEL_TEXTURE_CAPTURE));
        per_capture[m.screen_capture[k]]++;
    }
    for (int c = 0; c < v.capture_count; c++) assert(per_capture[c] == 1);
    const PrisonCapture *entrance = &v.captures[0];
    assert(entrance->pos[0] == -270 && entrance->pos[1] == 5966 && entrance->pos[2] == 975 && entrance->fov == 80);
    assert(entrance->rot[0] == -4369 && entrance->rot[1] == -7463 && entrance->rot[2] == -910);
    assert(entrance->far == 5000 && entrance->rate == 30 && entrance->screen[1] == 5945);
    /* the entrance: Call walking in from PlayerStart */
    s.monitor = -1;
    s.monitor_first = -1;
    int due = 0;
    for (int f = 0; f < 60; f++) {
        prison_monitor_update(&m, &s, 5300, 1.0f / 60.0f);
        due += m.due;
        if (m.due) m.valid = 1;
    }
    assert(m.source == 0 && due >= 29 && due <= 31 && prison_monitor_level_view(&m));
    assert(prison_monitor_capture_shown(&m, 0) && !prison_monitor_capture_shown(&m, 1));
    Camera cam;
    const float sx = prison_monitor_camera(&m, &cam);
    assert(cam.pos[1] == 5966 && fabsf(sx - 1 / tanf(40 * 0.017453293f)) < 1e-4f && cam.draw_distance == 5000);
    const float player[3] = {0, 5000, 704}, behind[3] = {0, 7000, 704};
    assert(prison_monitor_sees(&m, player, 100) && !prison_monitor_sees(&m, behind, 100));
    /* moving on: the next screen takes over (cleared image first), none between far screens */
    prison_monitor_update(&m, &s, 9100, 1.0f / 60.0f);
    assert(m.source == 1 && m.due && !prison_monitor_capture_shown(&m, 0));
    prison_monitor_update(&m, &s, 11500, 1.0f / 60.0f);
    assert(m.source == PRISON_SOURCE_NONE && !m.due);
    /* the Sanda room: page 0 beats the nearby corridor screen at y 20602 */
    s.monitor = 0;
    prison_monitor_update(&m, &s, 21905, 1.0f / 60.0f);
    assert(m.source == PRISON_SOURCE_ROOM);
    s.monitor = 1;
    prison_monitor_update(&m, &s, 21000, 1.0f / 60.0f);
    assert(m.source >= 0 && v.captures[m.source].screen[1] == 20602);
    printf("Prison CCTV: %d corridor captures, %d screens, entrance 30 Hz sees the player\n", v.capture_count,
           m.screen_count);
}

static void water_works_cctv(const char *directory) {
    char path[1024], error[256];
    Level level;
    PrisonVisuals v;
    PrisonMonitor m;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    const float arena_y = 55800.0f;
    for (int fps = 60; fps <= 120; fps *= 2) {
        prison_monitor_init(&m, NULL, NULL);
        snprintf(path, sizeof(path), "%s/captures.bin", directory);
        assert(prison_captures_load(&v, m.aspect, path) && v.capture_count == WWB_CAPTURES);
        assert(m.aspect[0] == 180.0f / 320.0f && m.aspect[1] == 320.0f / 180.0f);
        prison_monitor_bind(&m, &v, &level);
        const unsigned both = (1u << WWB_CAPTURES) - 1;
        assert(m.screen_count == WWB_CAPTURES && m.screen_capture[0] != m.screen_capture[1]);
        for (int c = 0; c < WWB_CAPTURES; c++)
            assert(v.captures[c].rate == 30 && v.captures[c].fov == 60 && v.captures[c].far == 10000);
        const float dt = 1.0f / fps;
        int updates[WWB_CAPTURES] = {0};
        for (int f = 0; f < fps; f++) {
            const unsigned due = wwb_monitor_update(&m, arena_y, dt);
            if (!f) assert(due == both && m.live_valid == 0);
            m.live_valid |= due;  /* simulate successful rendering */
            for (int c = 0; c < WWB_CAPTURES; c++) updates[c] += !!(due & (1u << c));
        }
        assert(updates[0] == 30 && updates[1] == 30);
        const float time = m.time;
        assert(!wwb_monitor_update(&m, arena_y, 0) && m.time == time && m.live_valid == both);
        assert(!wwb_monitor_update(&m, arena_y - 5000, dt) && m.live_valid == both);
        /* Enter from the left: the landscape screen is closer and starts first. */
        assert(wwb_monitor_update(&m, v.captures[1].screen[1] - PRISON_CAPTURE_RANGE + 1, dt) == 2);
        assert(wwb_monitor_update(&m, arena_y, dt) == 1);
    }
    level_free(&level);
    puts("Water Works CCTV: only the two authored screens, independent 30 Hz feeds with pause and re-entry");
}

/* Reproduce the reported Water Works ledge on the actual stage collision and placed Gm17 ice. */
static void water_works_seismic_ledge(const char *directory) {
    char path[1024], error[256];
    Level level;
    Character model;
    Crates crates;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates0.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    assert(crates_init(&crates, &model) == 0 && crates.count >= 8);
    const unsigned flags = crates.kinds[0].flags;
    crates.plane_x = level.plane_x;
    for (int slippery = 0; slippery <= 1; slippery++) {
        /* Control run: the same collision with bSlipFloor removed should still allow the grapple. */
        crates.kinds[0].flags = slippery ? flags | CRATE_SLIPPERY : flags & ~CRATE_SLIPPERY;
        crates_reset(&crates);
        Player p;
        player_init(&p, &level, NULL, 0);
        player_set_character(&p, PLAYER_RAY);
        player_set_weapons(&p, 1u << PLAYER_WEAPON_MIC);
        assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
        p.y = p.previous_y = 29442;
        p.z = p.previous_z = -4248;
        p.grounded = 0;
        p.facing = -1;
        crates_attach(&crates, &p.grid);
        player_update(&p, &level, NULL, &(PlayerInput){.shoot_pressed = 1}, DT);
        assert(p.weapon_energy[PLAYER_WEAPON_MIC] < 100.0f);
        int stuck = 0;
        for (int f = 0; f < 40 && p.hang == HANG_NONE; f++) {
            player_update(&p, &level, NULL, NULL, DT);
            for (int k = 0; k < p.event_count; k++) stuck |= p.events[k].type == PEV_SHOT_STICK;
        }
        if (!slippery) assert(stuck && p.hang == HANG_HOLD && fabsf(p.ledge_z + 4303.4f) < 1);
        else assert(!stuck && p.hang == HANG_NONE);
        player_free(&p);
    }
    character_free(&model);
    level_free(&level);
    puts("Water Works Seismic: intact ice near (29338, -4416) is not a grapple target");
}

/* The kill floors after Dr. Sanda's room: instant death for Call, damage for characters without her hover (G8). */
static void prison_kill_floors(const Level *level) {
    for (int damage = 0; damage < 2; damage++) {
        static Player p;
        player_init(&p, level, NULL, 0);
        p.y = 28000.0f;
        p.z = 2560.0f;
        p.kill_floor_damage = damage ? KILL_FLOOR_PRISON : KILL_FLOOR_OFF;
        int crossed = 0, died = 0;
        for (int f = 0; f < 60 * 12 && !crossed && !died; f++) {
            const PlayerInput in = {.move = 1.0f};
            player_update(&p, level, NULL, &in, 1.0f / 60);
            crossed = p.y > 31500.0f;
            died = player_has_event(&p, PEV_DEATH);
        }
        if (damage) assert(crossed && !died && p.health > 0 && p.health < PLAYER_MAX_HEALTH);
        else assert(died && !crossed);
    }
}

/* The Prison's Zk34 guards on the real level: they patrol in place until Call walks into the light, then spot
   her (red light, neck spin), close in and fire; shots at the barriers turn them on her, shots at the feet stun. */
static void prison_enemies(const char *directory) {
    static Level level;
    static Character zk34;
    static Enemies s;
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    prison_cctv(directory, &level);
    prison_kill_floors(&level);
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    snprintf(path, sizeof(path), "%s/zk34.bin", directory);
    assert(character_load(&zk34, path, error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK34] = &zk34};
    enemies_init_stage(&s, &level, models, placed, count);
    int guards = 0, k = -1;
    for (int i = 0; i < s.count; i++)
        if (s.e[i].type == ENEMY_ZK34) {
            guards++;
            if (k < 0 && (s.e[i].variant & 7) == 0 && fabsf(s.e[i].spawn_y - 7168.0f) < 1.0f) k = i;
        }
    assert(guards == 12 && k >= 0);
    Player player;
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;
    player.respawn_pending = 0;
    Enemy *guard = &s.e[k];
    /* Behind it (MoveRight faces +Y): it settles on the floor, searches and patrols right without seeing her. */
    player.y = guard->spawn_y - 900.0f;
    player.z = guard->spawn_z - 100.0f;
    run_events(&s, &player, &level, 0.2f, EEV_HIT);
    assert(guard->settled && guard->facing > 0);
    player.z = guard->z - 5.0f;
    const float start = guard->y;
    const int sightings = run_events(&s, &player, &level, 3.0f, EEV_ZK34_SIGHT);
    printf("Zk34 patrol: y %.0f -> %.0f, state %d, light %d\n", start, guard->y, guard->state, guard->shell_state);
    assert(sightings == 0 && guard->y > start + 100.0f && guard->shell_state == ZK34_LIGHT_SEARCH);
    /* In front within MaxSearchRadius: found, then a burst of MaxFireNum bullets. */
    player.y = guard->y + 450.0f;
    int found = 0, shots = 0;
    for (float t = 0.0f; t < 3.0f; t += DT) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        player.health = PLAYER_MAX_HEALTH;
        for (int i = 0; i < s.event_count; i++) {
            found += s.events[i].type == EEV_ZK34_SIGHT && s.events[i].enemy == k;
            shots += s.events[i].type == EEV_FIRE && s.events[i].enemy == k;
        }
    }
    printf("Zk34 at y %.0f: found %d, %d shots, state %d\n", guard->spawn_y, found, shots, guard->state);
    assert(found >= 1 && shots >= 5);
    /* Call's standing shot (83 up, extent 40): shut, the barriers refract it; open to fire, it reaches the body a
       little ahead of them. Stunned (no health lost), repaired and back to searching. */
    player.y = guard->y + 300.0f;
    for (int open = 0; open < 2; open++) {
        for (int frame = 0; frame < 600 && guard->attack_collision != open; frame++) {
            enemies_update(&s, &player, &level, &player.grid, DT);
            player.health = PLAYER_MAX_HEALTH;
        }
        assert(guard->attack_collision == open && guard->state != EST_DAMAGE);
        memset(player.shots, 0, sizeof(player.shots));
        Shot *standing = &player.shots[0];
        standing->active = standing->swept = 1;
        standing->kind = SHOT_BUSTER;
        standing->collision_extent = 40.0f;
        standing->dir = -1;
        standing->life = 1.0f;
        standing->previous_y = guard->y + 120.0f;
        standing->pos[1] = guard->y + 60.0f;
        standing->previous_z = standing->pos[2] = guard->z + 78.0f;
        enemies_update(&s, &player, &level, &player.grid, DT);
        assert((guard->state == EST_DAMAGE) == open && standing->refracted == !open);
        assert(guard->alive && guard->health == 2);
    }
    memset(player.shots, 0, sizeof(player.shots));
    player.z = guard->z + 1000.0f;  /* awake but out of its sight */
    run_events(&s, &player, &level, 5.0f, EEV_HIT);
    assert(guard->state != EST_DAMAGE && guard->alive);
    /* Gm39: a shut door blocks Call (a wall published with the crates) until she brings a card to it. */
    static Character gate;
    static Prison prison;
    static Crates walls_owner;
    snprintf(path, sizeof(path), "%s/doors.bin", directory);
    assert(character_load(&gate, path, error, sizeof(error)) == 0);
    assert(prison_load(&prison, &gate) && prison.door_count == 8 && prison.card_count == 8);
    assert(prison.clip_length > 0.5f && prison.clip_length < 1.5f);
    prison_reset(&prison);
    const float *door = prison.doors[0], *card = prison.cards[0];
    assert(card[1] < door[1]);
    player.y = door[1] - 150.0f;
    player.z = door[2];
    prison_update(&prison, &player, &walls_owner, &player.grid, DT);
    int blocked = 0;
    for (int b = 0; b < player.grid.box_count; b++)
        blocked |= player.grid.boxes[b][0] < door[1] && player.grid.boxes[b][2] > door[1];
    assert(blocked && !prison.open[0] && prison.keys == 0);
    player.y = card[1];
    player.z = card[2] - 40.0f;
    prison_update(&prison, &player, &walls_owner, &player.grid, DT);
    assert(prison.keys == 1 && prison.picked == 1);
    player.y = door[1] - 150.0f;
    player.z = door[2];
    prison_update(&prison, &player, &walls_owner, &player.grid, DT);
    assert(prison.open[0] && prison.keys == 0 && prison.unlocked == 1);
    for (int frame = 0; frame < 60; frame++) prison_update(&prison, &player, &walls_owner, &player.grid, DT);
    blocked = 0;
    for (int b = 0; b < player.grid.box_count; b++)
        blocked |= player.grid.boxes[b][0] < door[1] && player.grid.boxes[b][2] > door[1];
    assert(!blocked);
    /* Spt02: touching a patch support stops time, Call lands and swaps packs (the old one flies off, the union
       effect), the support goes and her energy is full again. */
    static Character support;
    snprintf(path, sizeof(path), "%s/cut0.bin", directory);
    assert(character_load(&support, path, error, sizeof(error)) == 0);
    prison_supports_load(&prison, &support);
    assert(prison.sup.count == 5 && prison.sup.exchange_length > 0.5f && prison.sup.flight_length > 0.5f);
    player_set_character(&player, PLAYER_CALL);
    const float *pack = prison.sup.pos[0];
    player.y = pack[1] - 40.0f;
    player.z = pack[2];
    player.vy = player.vz = 0.0f;
    player.weapon_energy[player.weapon] = 10.0f;
    const PlayerInput idle = {0};
    int started = 0, ejected = 0, union_fx = 0;
    for (int frame = 0; frame < 240; frame++) {
        player_update(&player, &level, NULL, &idle, DT);
        prison_update(&prison, &player, &walls_owner, &player.grid, DT);
        started |= prison.sup.state[0] == PACK_EXCHANGE;
        ejected |= prison.sup.eject;
        union_fx |= prison.sup.events & PACK_EV_UNION;
        assert(!player.exchange || player_time_stop(&player));
    }
    assert(started && ejected && union_fx && prison.sup.state[0] == PACK_GONE && !player.exchange);
    assert(player.weapon_energy[player.weapon] == PLAYER_WEAPON_ENERGY);
    character_free(&support);
    /* SubSeq_HelpInfoMessage: each card's group picks its "Got a Security Card! (n/m)" pop-up. */
    static const int groups[PRISON_CARDS] = {0, 1, 1, 2, 2, 2, 3, 4};
    prison_reset(&prison);
    for (int i = 0; i < prison.card_count; i++) {
        assert(prison.groups[i] == groups[i]);
        player.y = prison.cards[i][1];
        player.z = prison.cards[i][2] - 40.0f;
        player.dead_time = 0.0f;
        prison_update(&prison, &player, &walls_owner, &player.grid, DT);
        assert(prison.picked == 1 << i && prison.notices == 1 << i);
    }
    assert(prison.keys == PRISON_CARDS);
    prison_platform(&level);
    prison_hooks(directory, &level);
    player_free(&player);
    free(placed);
    character_free(&zk34);
    prison_zk36_zk35(directory, &level);
    prison_sanda_scenes(directory, &level);
    level_free(&level);
    puts("Prison enemies: Zk34 patrols, spots Call ahead, fires, shrugs off hits; card keys open the Gm39 doors; a patch support refills her energy");
}

/* The Colosseum: Gm45 blocks move as movers; a Gm46 cluster hurts, turns into a standable block when shot down to
   32, breaks at 0 (no collision) and comes back once Beck is 600 away. */
static void colosseum_opening(const char *directory) {
    const StageDialogue data = {.message_count = 3, .messages = {
        {.id = 0, .kind = DIALOGUE_SCRIPTED}, {.id = 1, .kind = DIALOGUE_SCRIPTED},
        {.id = 2, .kind = DIALOGUE_SCRIPTED},
    }};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    ColoIntro intro = colo_intro_begin(1);
    colo_intro_update(&intro, &run, 0, 5);
    Camera camera = {0};
    colo_intro_camera(&intro, &camera);
    assert(intro.active && camera.pos[0] < -950 && camera.pitch > 0);
    CharClip clips[] = {{.name = "Bs06_FlyMove"}, {.name = "Bs06_FlyMove2"}, {.name = "Bs06_Stay"},
                        {.name = "Bs06_Bombing", .frames = 15, .rate = 20}};
    Character aviator = {.clips = clips, .clip_count = sizeof(clips) / sizeof(clips[0])};
    AnimLayer pose;
    float model[12];
    assert(colo_intro_aviator(&intro, NULL, &aviator, &pose, model) && pose.clip == 3 && !pose.loop);
    assert(fabsf(pose.time - .7f) < .001f);
    assert(fabsf(fabsf(model[5]) - sinf(22.5f * STAGE_FLIGHT_DEG)) < .001f);
    aviator.clip_count--;
    assert(colo_intro_aviator(&intro, NULL, &aviator, &pose, model) && pose.clip == 1 && pose.loop);
    colo_intro_update(&intro, &run, 0, 1.43f);
    assert(intro.active && intro.sound && !intro.photon);
    colo_intro_update(&intro, &run, 0, .03f);
    assert(intro.active && !intro.sound && intro.photon);
    ColoIntro skipped = intro;
    assert(colo_intro_skip(&skipped));
    colo_intro_update(&skipped, &run, 0, .5f);
    assert(skipped.active && skipped.photon && fabsf(colo_intro_fade(&skipped) - .5f) < .001f);
    colo_intro_update(&skipped, &run, 0, .61f);
    assert(!skipped.active && !skipped.photon);
    colo_intro_update(&intro, &run, 0, COLO_INTRO_FADE + .5f - intro.time);
    assert(intro.active && fabsf(colo_intro_fade(&intro) - .5f) < .001f);
    colo_intro_update(&intro, &run, 0, .7f);
    assert(!intro.active && !intro.photon && run.wait[0] < 0);
    colo_intro_update(&intro, &run, 1.09f, .01f);
    assert(run.wait[0] < 0 && intro.flyby < 0);
    colo_intro_update(&intro, &run, 1.1f, .01f);
    assert(run.wait[0] >= 0 && run.wait[1] < 0 && intro.flyby < 0);
    colo_intro_update(&intro, &run, 2, .01f);
    assert(run.wait[1] < 0 && intro.flyby < 0);
    run.wait[0] = -1;
    run.done[0] = 1;
    colo_intro_update(&intro, &run, 3, .01f);
    assert(run.wait[1] >= 0 && intro.flyby == 0 && run.wait[2] < 0);
    assert(!colo_intro_aviator(&intro, NULL, &aviator, &pose, model));
    run.wait[1] = -1;
    run.done[1] = 1;
    colo_intro_update(&intro, &run, 4, .11f);
    assert(run.wait[2] >= 0 && intro.flyby == .11f);
    assert(colo_intro_aviator(&intro, NULL, &aviator, &pose, model) && pose.clip == 2 && pose.loop);
    assert(pose.time > 0 && pose.time < .01f);
    intro.flyby = 9;
    assert(colo_intro_aviator(&intro, NULL, &aviator, &pose, model));
    assert(fabsf(model[1] + 1) < .001f && fabsf(model[3] - 1) < .001f);
    assert(fabsf(model[9] + 332) < .001f && fabsf(model[10] - 2188) < .001f && fabsf(model[11] - 694) < .001f);
    intro.flyby = 20;
    assert(!colo_intro_aviator(&intro, NULL, &aviator, &pose, model));

    char path[1024];
    snprintf(path, sizeof(path), "%s/" COLO_OPENING_FILE, directory);
    size_t size;
    uint8_t *bytes = file_read_all(path, &size);
    if (bytes) {
        ColoOpeningData authored;
        assert(!colo_opening_parse(&authored, bytes, size));
        assert(fabsf(colo_opening_camera(&authored, 6.45404f, &camera) - 1) < .001f);
        assert(fabsf(camera.pos[0] + 354.048f) < .1f && fabsf(camera.pos[1] - 1705.181f) < .1f);
        assert(fabsf(camera.pos[2] - 2421.711f) < .1f && fabsf(camera.pitch / STAGE_FLIGHT_DEG - 46.498f) < .01f);
        float beck[12], avi[12];
        assert(colo_opening_actor(&authored, COLO_OPENING_BECK, 6.45404f, beck));
        assert(colo_opening_actor(&authored, COLO_OPENING_AVIATOR, 6.45404f, avi));
        assert(avi[11] - beck[11] > 50);
        assert(colo_opening_actor(&authored, COLO_OPENING_BECK, 0, beck));
        assert(colo_opening_actor(&authored, COLO_OPENING_AVIATOR, 0, avi));
        assert(fabsf(beck[1] + 1) < .001f && fabsf(beck[3] - 1) < .001f);
        assert(fabsf(avi[1] + 1) < .001f && fabsf(avi[3] - 1) < .001f);
        assert(fabsf(beck[11] - 1448) < .001f && fabsf(avi[11] - 1570) < .001f);
        assert(fabsf(avi[10] + 130) < .001f);
        assert(colo_opening_actor(&authored, COLO_OPENING_BECK, 2.1524f, beck));
        assert(colo_opening_actor(&authored, COLO_OPENING_AVIATOR, 2.1524f, avi));
        assert(avi[11] - beck[11] > 100);
        assert(authored.light_count == 5);
        float tint[3];
        colo_opening_tint(&authored, authored.lights[0].pos, tint);
        assert(tint[0] > 1 && tint[1] > 1 && tint[2] > 1);
        assert(colo_opening_parse(&authored, bytes, size - 1) < 0);
        assert(!colo_opening_camera(&authored, 6.45404f, &camera));
        free(bytes);
    }

    snprintf(path, sizeof(path), "%s/" COLO_CAMEO_FILE, directory);
    bytes = file_read_all(path, &size);
    if (bytes) {
        ColoCameoData cameo;
        assert(!colo_cameo_parse(&cameo, bytes, size));
        assert(cameo.length == 20 && fabsf(cameo.reveal - .102946f) < .000001f);
        assert(cameo.track.count[0] == 15 && cameo.track.count[1] == 15);
        intro.flyby = .102f;
        assert(!colo_intro_cameo_model(&intro, &cameo, model));
        intro.flyby = cameo.reveal;
        assert(colo_intro_aviator(&intro, &cameo, &aviator, &pose, model) && pose.clip == 2 && pose.time == 0);
        intro.flyby = .6f;
        assert(colo_intro_cameo_model(&intro, &cameo, model));
        assert(fabsf(model[9] + 708.566f) < .02f && fabsf(model[10] - 4020.779f) < .02f);
        assert(fabsf(model[11] - 2136.754f) < .02f);
        for (int t = 8; t <= 10; t++) {
            intro.flyby = (float)t;
            assert(colo_intro_cameo_model(&intro, &cameo, model));
            assert(fabsf(model[1] + 1) < .001f && fabsf(model[3] - 1) < .001f && fabsf(model[8] - 1) < .001f);
            assert(fabsf(model[9] + 332) < .02f && fabsf(model[10] - 2188) < .02f && fabsf(model[11] - 694) < .02f);
        }
        intro.flyby = 19.99f;
        assert(colo_intro_cameo_model(&intro, &cameo, model));
        intro.flyby = 20;
        assert(!colo_intro_cameo_model(&intro, &cameo, model));
        assert(colo_cameo_parse(&cameo, bytes, size - 1) < 0 && !cameo.loaded);
        free(bytes);

        Character exported;
        char error[256];
        snprintf(path, sizeof(path), "%s/aviator.bin", directory);
        assert(!character_load(&exported, path, error, sizeof(error)));
        unsigned missiles = 0;
        for (unsigned i = 0; i < exported.section_count; i++) {
            const CharSection *section = &exported.sections[i];
            if ((section->flags & CHAR_FORM_MASK) != CHAR_FORM(1)) continue;
            assert(character_section_visible(section, 0, COLO_CAMEO_BODY));
            assert(!character_section_visible(section, 0, CHAR_BODY_NORMAL));
            missiles++;
        }
        assert(missiles >= 6);
        character_free(&exported);
    }
    intro.flyby = 9;
    colo_intro_abort(&intro, NULL);
    assert(!colo_intro_cameo_model(&intro, NULL, model) && intro.message < 0);
}

static void colosseum_needle_profile(const FxVertex *vertices, uint32_t count, const EnemyBullet *bullet,
                                     float tail, float tip) {
    const float fractions[] = {0.1f, 0.35f, 0.5f, 0.65f, 0.9f};
    float width[5];
    for (int s = 0; s < 5; s++) {
        const float at = tail + (tip - tail) * fractions[s];
        float lo = 1e30f, hi = -1e30f;
        for (uint32_t t = 0; t < count; t += 3) {
            for (int edge = 0; edge < 3; edge++) {
                const float *a = vertices[t + edge].pos, *b = vertices[t + (edge + 1) % 3].pos;
                const float ay = a[1] - bullet->pos[1], az = a[2] - bullet->pos[2];
                const float by = b[1] - bullet->pos[1], bz = b[2] - bullet->pos[2];
                const float ax = 0.6f * ay - 0.8f * az, bx = 0.6f * by - 0.8f * bz;
                if (ax == bx || (at < ax && at < bx) || (at > ax && at > bx)) continue;
                const float across = 0.8f * ay + 0.6f * az +
                                     (at - ax) / (bx - ax) * (0.8f * (by - ay) + 0.6f * (bz - az));
                lo = fminf(lo, across);
                hi = fmaxf(hi, across);
            }
        }
        width[s] = hi - lo;
        assert(lo < 0 && hi > 0 && fabsf(hi + lo) < 0.1f * width[s]);
    }
    assert(width[1] > 2.5f * width[0] && width[3] > 2.5f * width[4]);
    assert(width[2] >= 0.9f * fmaxf(width[1], width[3]));
}

static void colosseum_needle_shape(EffectWorld *world, EnemyFx *fx, Enemies *enemies) {
    const float camera[3] = {-2200, 0, 0};
    const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    static FxVertex vertices[32768];
    FxDraw draws[32];
    enemies->count = 0;
    enemies->bullets[0] = (EnemyBullet){.active = 1, .angled = 1, .fx_kind = BULLET_FX_ZK40,
                                       .piece = ZK40_PIECE_STOP};
    enemies->event_count = 1;
    enemies->events[0] = (EnemyEvent){.type = EEV_FIRE, .bullet = 0, .enemy = -1};
    enemy_fx_update(fx, world, NULL, enemies);
    const int cube = fx->bullets[0];
    assert(fx_alive(world, cube));
    fx_update(world, DT);
    uint32_t count;
    assert(fx_build(world, camera, right, up, vertices, 32768, draws, 32, &count) > 0);

    EnemyBullet *bullet = &enemies->bullets[0];
    bullet->piece = ZK40_PIECE_HOMING;
    bullet->vy = 300;
    bullet->vz = -400;
    enemies->events[0].type = EEV_ZK40_HOMING;
    enemy_fx_update(fx, world, NULL, enemies);
    assert(!fx_alive(world, cube) && fx_alive(world, fx->bullets[0]));
    const int needle = fx->bullets[0];
    enemies->event_count = 0;
    for (int frame = 1; frame <= 210; frame++) {
        bullet->pos[1] += bullet->vy * DT;
        bullet->pos[2] += bullet->vz * DT;
        enemy_fx_update(fx, world, NULL, enemies);
        fx_update(world, DT);
        if (frame < 6) continue;
        const uint32_t batches = fx_build(world, camera, right, up, vertices, 32768, draws, 32, &count);
        assert(batches == 1);
        for (uint32_t batch = 0; batch < batches; batch++) {
            const FxDraw *d = &draws[batch];
            /* A white texture: any other picture turns the red needle black. */
            const LevelTexture *white = &world->lib->textures[d->texture];
            for (uint32_t i = 0; frame == 6 && i < white->size; i++) assert(white->data[i] == 255);
            float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
            for (uint32_t i = d->first; i < d->first + d->count; i++) {
                const FxVertex *v = &vertices[i];
                const float y = v->pos[1] - bullet->pos[1], z = v->pos[2] - bullet->pos[2];
                const float axes[3] = {0.6f * y - 0.8f * z, 0.8f * y + 0.6f * z, v->pos[0]};
                for (int a = 0; a < 3; a++) {
                    lo[a] = fminf(lo[a], axes[a]);
                    hi[a] = fmaxf(hi[a], axes[a]);
                }
                assert(v->color[3] >= 240 && v->color[0] > 32 && !v->color[1] && !v->color[2]);
            }
            const float width = fmaxf(hi[1] - lo[1], hi[2] - lo[2]);
            assert(lo[0] < 0 && hi[0] > 0 && width > 1.0f &&
                   hi[0] - lo[0] >= 128.0f && hi[0] - lo[0] > 3.0f * width);
            colosseum_needle_profile(vertices + d->first, d->count, bullet, lo[0], hi[0]);
        }
    }
    bullet->active = 0;
    enemies->event_count = 1;
    enemies->events[0].type = EEV_BULLET_HIT;
    enemies->events[0].bullet_kind = bullet->fx_kind;
    enemy_fx_update(fx, world, NULL, enemies);
    assert(!fx_alive(world, needle) && fx->bullets[0] < 0);
}

static void colosseum_virus_fx(const char *directory, const Character *model) {
    char path[512], error[256];
    snprintf(path, sizeof(path), "%s/effects.bin", directory);
    EffectLibrary library;
    if (effects_load(&library, path, error, sizeof(error)) != 0) {
        fprintf(stderr, "%s: %s\n", path, error);
        abort();
    }
    static Enemies enemies;
    static EffectWorld world;
    EnemyFx fx;
    const AudioBank bank = {0};
    fx_world_init(&world, &library);
    enemy_fx_init(&fx, &library, &bank);
    enemies.count = 1;
    enemies.models[ENEMY_ZK40M] = model;
    Enemy *virus = &enemies.e[0];
    *virus = (Enemy){.type = ENEMY_ZK40M, .alive = 1, .active = 1, .y = 120, .z = 84};
    const int stay = character_clip(model, "Zk40_Stay");
    assert(stay >= 0);
    virus->from = virus->to = (AnimLayer){stay, 0.2f, 1};
    LevelVertex *vertices = malloc(model->vertex_count * sizeof(*vertices));
    assert(vertices);
    assert(fx.sys_zk40_noise >= 0);
    const FxSystem *system = &library.systems[fx.sys_zk40_noise];
    for (uint32_t i = 0; i < system->count; i++) {
        const FxEmitter *emitter = &library.emitters[system->first + i];
        assert(emitter->mesh >= 0 && (emitter->flags & FXF_LOCAL) && emitter->texture >= 0);
        const LevelTexture *texture = &library.textures[emitter->texture];
        assert(texture->format == TEX_RGBA8);
        unsigned peak = 0;
        for (size_t texel = 0; texel < (size_t)texture->width * texture->height; texel++) {
            const unsigned alpha = texture->data[4 * texel + 3];
            if (alpha > peak) peak = alpha;
        }
        assert(peak > 0 && peak <= 13);
    }
    int handle = -1;
    for (int facing = 0; facing < 2; facing++) {
        virus->facing = facing ? -1 : 1;
        virus->yaw = facing * 3.14159265f;
        enemy_fx_update(&fx, &world, NULL, &enemies);
        if (!facing) handle = fx.zk40_noise[0];
        assert(fx_alive(&world, handle) && handle == fx.zk40_noise[0]);
        const FxInstance *instance = &world.inst[handle & 0xff];
        float at[3], basis[9];
        assert(enemy_socket_frame(&enemies, virus, "Center", 0, at, basis));
        for (int i = 0; i < 3; i++) assert(fabsf(instance->origin[i] - at[i]) < 0.001f);
        for (int i = 0; i < 9; i++)
            assert(fabsf(instance->rot[i] - basis[i] * enemy_effect_scale(virus->type)) < 0.001f);
        float matrix[12], skin[128][12], eye_x = 0.0f;
        uint32_t samples = 0;
        enemy_model(&enemies, virus, matrix);
        enemy_pose(&enemies, virus, skin);
        character_skin(model, skin, matrix, NULL, vertices);
        for (uint32_t i = 0; i < model->section_count; i++) {
            const CharSection *section = &model->sections[i];
            if (!(section->flags & CHAR_EYE)) continue;
            for (uint32_t j = section->first; j < section->first + section->count; j++)
                eye_x += vertices[model->indices[j]].pos[0];
            samples += section->count;
        }
        assert(samples && eye_x / samples < enemies.plane_x - 8.0f);
    }
    free(vertices);
    fx_world_init(&world, &library);
    colosseum_needle_shape(&world, &fx, &enemies);
    effects_free(&library);
}

static void colosseum_wall_pulses(const Level *level) {
    const float periods[] = {6.2831853f, 6.0f};
    int textures[] = {-1, -1};
    for (uint32_t i = 0; i < level->batch_count; i++) {
        const LevelBatch *batch = &level->batches[i];
        if (!(batch->flags & BATCH_FLICKER)) continue;
        const int id = BATCH_FLICKER_CURVE(batch->flags);
        assert((uint32_t)id < level->curve_count);
        for (int k = 0; k < 2; k++) {
            const float p = periods[k];
            if (fabsf(level->curves[id].length - p) > 0.001f) continue;
            assert((batch->flags & (BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY)) ==
                   (BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY));
            assert(batch->lightmap < 0 && batch->diffuse >= 0);
            assert(fabsf(flicker_tint_scale(level, batch->flags, p / 4) - powf(2, 1.0f / 2.2f)) < .002f);
            assert(flicker_tint_scale(level, batch->flags, 3 * p / 4) < .002f);
            assert(fabsf(flicker_tint_scale(level, batch->flags, 9.137f)
                         - powf(1 + sinf(6.2831853f * 9.137f / p), 1.0f / 2.2f)) < .002f);
            textures[k] = batch->diffuse;
        }
    }
    assert(textures[0] >= 0 && textures[1] >= 0 && textures[0] != textures[1]);
}

static void colosseum_floor_pulse(const Level *level) {
    const int floor = level_mover_find(level, "MN9Gm45Pawn_3");
    const float period = 6.2831853f;
    assert(floor >= 0 && level->batch_mover);
    int animated = 0, lit_top = 0, shaded = 0;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        if (level->batch_mover[i] != floor) continue;
        const LevelBatch *batch = &level->batches[i];
        if (!(batch->flags & BATCH_BLENDED)) {
            assert(!(batch->flags & BATCH_FLICKER));
            assert(batch->diffuse >= 0);
            const LevelTexture *base = &level->textures[batch->diffuse];
            assert(base->format == TEX_RGBA8 && base->mips > 1);
            int low = 255, high = 0;
            for (size_t j = 1; j < (size_t)base->width * base->height * 4; j += 4) {
                if (base->data[j] < low) low = base->data[j];
                if (base->data[j] > high) high = base->data[j];
            }
            assert(low >= 12 && high <= 40 && high - low >= 8);
            if (batch->tint[2] > 2.0f)
                lit_top++;
            else {
                assert(batch->tint[2] <= 1.0f);
                shaded++;
            }
        } else if (batch->flags & BATCH_EMISSIVE_OVERLAY) {
            assert((batch->flags & (BATCH_ADDITIVE | BATCH_FLICKER)) == (BATCH_ADDITIVE | BATCH_FLICKER));
            assert(flicker_tint_scale(level, batch->flags, period / 4) > 1.35f);
            assert(flicker_tint_scale(level, batch->flags, 3 * period / 4) < .002f);
            animated++;
        }
    }
    assert(lit_top > 0 && shaded > 0 && animated > 0);
}

/* Trinity's floor: seven blocks, each with its own light, a circuit glow and an own colour that only shows in motion. */
static void colosseum_boss_floor(const Level *level) {
    int lightmaps[7], blocks = 0;
    for (uint32_t m = 0; m < level->mover_count; m++) {
        if (!strstr(level->movers[m].name, "Gm45PawnBoss")) continue;
        assert(blocks < 7);
        int base = 0, own = 0, circuit = 0;
        for (uint32_t k = 0; k < level->movers[m].batch_count; k++) {
            const uint32_t i = level->movers[m].batches[k];
            const LevelBatch *b = &level->batches[i];
            float tint[3];
            level->mover_state[m].light = 0;
            const int shines = level_mover_light(level, i, tint);
            if (!(b->flags & BATCH_BLENDED)) {
                assert(!shines && b->lightmap >= 0 && b->diffuse >= 0 && level->textures[b->diffuse].width >= 256);
                for (int j = 0; j < blocks; j++) assert(lightmaps[j] != b->lightmap);
                lightmaps[blocks] = b->lightmap;
                base++;
            } else if (shines) {
                assert(tint[0] == 0);
                level->mover_state[m].light = 3;
                assert(level_mover_light(level, i, tint) && fabsf(tint[2] - powf(3, 1 / 2.2f)) < .001f);
                level->mover_state[m].light = 0;
                own++;
            } else circuit += (b->flags & BATCH_FLICKER) != 0;
        }
        assert(base == 1 && own == 1 && circuit == 1);
        blocks++;
    }
    assert(blocks == 7);
}

static void colo_block_texel(const LevelTexture *tex, float u, float v, unsigned rgb[3]) {
    assert(tex->format == TEX_DXT1 && u >= 0 && u < 1 && v >= 0 && v < 1);
    const unsigned x = u * tex->width, y = v * tex->height;
    const uint8_t *block = tex->data + 8 * ((y / 4) * (tex->width / 4) + x / 4);
    const unsigned c[2] = {block[0] | (block[1] << 8), block[2] | (block[3] << 8)};
    const unsigned code = (block[4 + y % 4] >> (2 * (x % 4))) & 3;
    const unsigned shift[] = {11, 5, 0}, max[] = {31, 63, 31};
    for (int k = 0; k < 3; k++) {
        const unsigned a = ((c[0] >> shift[k]) & max[k]) * 255 / max[k];
        const unsigned b = ((c[1] >> shift[k]) & max[k]) * 255 / max[k];
        rgb[k] = code == 0 ? a : code == 1 ? b : c[0] > c[1] ?
            ((4 - code) * a + (code - 1) * b) / 3 : code == 2 ? (a + b) / 2 : 0;
    }
}

static void colosseum_latter_block(const Level *level) {
    const int mover = level_mover_find(level, "MN9Gm45Pawn_52");  /* left edge sweeps past Y=48740 */
    assert(mover >= 0);
    const LevelBatch *stone = NULL, *glow = NULL;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        if (level->batch_mover[i] != mover) continue;
        const LevelBatch *batch = &level->batches[i];
        if (batch->flags & BATCH_EMISSIVE_OVERLAY) {
            assert(batch->tint[0] > batch->tint[2] && batch->tint[2] > batch->tint[1]);
            assert((batch->flags & (BATCH_ADDITIVE | BATCH_FLICKER)) == (BATCH_ADDITIVE | BATCH_FLICKER));
            assert(flicker_tint_scale(level, batch->flags, 6.2831853f / 4) > 1.35f);
            assert(flicker_tint_scale(level, batch->flags, 3 * 6.2831853f / 4) < .002f);
            glow = batch;
        } else {
            assert(batch->diffuse >= 0 && batch->tint[0] == 1 && batch->tint[1] == 1 && batch->tint[2] == 1);
            stone = batch;
        }
    }
    assert(stone && glow && stone->first_vertex != glow->first_vertex);
    const LevelTexture *tex = &level->textures[stone->diffuse];
    assert(tex->mips > 1);
    unsigned total[3] = {0}, samples = 0;
    const float front = level->batch_bounds[stone - level->batches].min[0];
    for (uint32_t i = 0; i < stone->index_count; i += 3) {
        const uint16_t *tri = level->indices + stone->first_index + i;
        const LevelVertex *verts = level->vertices + stone->first_vertex;
        const LevelVertex *a = &verts[tri[0]], *b = &verts[tri[1]], *c = &verts[tri[2]];
        if (a->pos[0] > front + 1 || b->pos[0] > front + 1 || c->pos[0] > front + 1) continue;
        for (int j = 1; j < 5; j++) for (int k = 1; j + k < 6; k++) {
            const float u = ((6 - j - k) * a->uv0[0] + j * b->uv0[0] + k * c->uv0[0]) / 6;
            const float v = ((6 - j - k) * a->uv0[1] + j * b->uv0[1] + k * c->uv0[1]) / 6;
            unsigned rgb[3];
            colo_block_texel(tex, u, v, rgb);
            for (int chan = 0; chan < 3; chan++) total[chan] += rgb[chan];
            samples++;
        }
    }
    /* The old violet side bake averaged about (28, 10, 30) before the missing direct light. */
    assert(samples && total[0] > 40 * samples && total[2] > 60 * samples);
    assert(total[2] > total[0] && total[0] > total[1]);
}

static void colosseum_moving_ledge(Colosseum *colo, Level *level) {
    const int mover = level_mover_find(level, "MN9Gm45Pawn_37");
    assert(mover >= 0);
    colosseum_reset(colo, level);
    for (int i = 0; i < 43; i++) colosseum_update(colo, level, NULL, DT);
    Player p;
    player_init(&p, level, NULL, 0);
    p.y = 45274;
    p.z = -813;
    p.facing = 1;
    p.grounded = 0;
    p.vz = -100;
    const PlayerInput toward = {.move = 1};
    player_update(&p, level, NULL, &toward, DT);
    assert(p.hang == HANG_HOLD && fabsf(p.ledge_y - 45312) < 1);
    const float relative = p.z - level->mover_state[mover].offset[2];
    const float anchor = p.ledge_z - p.z, from = p.hang_from[1] - p.z;
    float bottom = p.z, top = p.z;
    for (int i = 0; i < 150; i++) {
        colosseum_update(colo, level, &p, DT);
        player_update(&p, level, NULL, &toward, DT);
        assert(p.hang == HANG_HOLD && p.hang_moving);
        assert(fabsf(p.z - level->mover_state[mover].offset[2] - relative) < .02f);
        assert(fabsf(p.ledge_z - p.z - anchor) < .02f && fabsf(p.hang_from[1] - p.z - from) < .02f);
        bottom = fminf(bottom, p.z);
        top = fmaxf(top, p.z);
    }
    assert(top - bottom > 400);
    player_update(&p, level, NULL, &(PlayerInput){.climb = 1}, DT);
    assert(p.hang == HANG_CLIMB);
    for (int i = 0; i < 50 && !p.grounded; i++) {
        colosseum_update(colo, level, &p, DT);
        player_update(&p, level, NULL, &(PlayerInput){0}, DT);
        if (!p.grounded) assert(fabsf(p.z - p.ledge_z) < .02f);
    }
    assert(p.grounded && p.hang == HANG_NONE && highway_support_mover(&p, level) == mover);
    for (int i = 0; i < 30; i++) {
        colosseum_update(colo, level, &p, DT);
        player_update(&p, level, NULL, &(PlayerInput){0}, DT);
        assert(p.grounded && fabsf(p.z - level->mover_state[mover].offset[2] + 640) < .02f);
    }
    player_free(&p);
    colosseum_reset(colo, level);
}

/* MN9Gm45Pawn_52 slides 540 to the left over the floor at -640 and leaves less than Beck's width to the wall there:
   it pushes him ahead, then stops at him instead of closing over him. */
static void colosseum_sliding_block(Colosseum *colo, Level *level) {
    const int mover = level_mover_find(level, "MN9Gm45Pawn_52");
    assert(mover >= 0);
    colosseum_reset(colo, level);
    Player p;
    player_init(&p, level, NULL, 0);
    p.respawn_pending = 0;
    p.y = p.previous_y = 49000;
    p.z = p.previous_z = -640;
    p.grounded = 1;
    float furthest = p.y, travel = 0;
    for (int i = 0; i < 600; i++) {
        colosseum_update(colo, level, &p, DT);
        player_update(&p, level, NULL, &(PlayerInput){0}, DT);
        const float offset = level->mover_state[mover].offset[1];
        assert(p.dead_time <= 0 && p.y + 34 <= 49280 + offset + 1);
        furthest = fminf(furthest, p.y);
        travel = fminf(travel, offset);
    }
    assert(furthest < 48800 && travel < -450);
    player_free(&p);
    colosseum_reset(colo, level);
}

static void colosseum_updraft_particles(const Level *level, const EffectLibrary *lib, EffectWorld *fx) {
    AmbientFx ambient;
    ambient_fx_init(&ambient, level, lib);
    assert(ambient.reserve_updraft);
    static EffectWorld combat;
    fx_world_init(&combat, lib);
    const int noise = effects_find(lib, "zk40_noise");
    assert(noise >= 0);
    unsigned placements = 0;
    for (uint32_t i = 0; i < level->emitter_count; i++) {
        const LevelEmitter *e = &level->emitters[i];
        if (strncmp(e->system, "Gm30_antigravity_", sizeof("Gm30_antigravity_") - 1)) continue;
        placements++;
        assert(i < ambient.count && ambient.system[i] >= 0);
        const FxSystem *s = &lib->systems[ambient.system[i]];
        assert(s->count == 2);
        const FxEmitter *sheet = &lib->emitters[s->first + 1];
        assert(sheet->blend == FX_BLEND_ADDITIVE && sheet->material == FX_MAT_UPDRAFT && sheet->tex2 >= 0);
        Camera cam = {.pos = {e->pos[0] - 1400, e->pos[1], e->pos[2]}};
        View view;
        camera_view(&cam, &view);
        ambient_fx_update(&ambient, fx, level, &view, &cam);
        const int handle = ambient.handle[i];
        assert(handle >= 0 && fx_alive(fx, handle));
        const FxInstance *in = &fx->inst[handle & 0xff];
        assert(in->age >= AMBIENT_WARM_SECONDS && in->em[0].count > 0);
        assert(in->em[1].count == 1 && in->em[1].p[0].inv_life == 0);
        static FxVertex vertices[32768];
        FxDraw draws[16];
        if (placements == 1) {
            const float origin[] = {e->pos[0], e->pos[1], e->pos[2] + 250};
            const int enemy = fx_spawn(&combat, noise, origin);
            assert(enemy >= 0);
            fx_warm(&combat, enemy, 0.45f);
            uint32_t nv, combat_draws;
            const uint32_t nd = fx_build_scene(&combat, NULL, fx, 0, ambient.reserved_system, 0, 0, &cam, &view,
                                               vertices, 32768, draws, 16, &nv, &combat_draws);
            assert(combat_draws > 0);
            unsigned sheets = 0;
            for (uint32_t j = 0; j < nd; j++)
                if (draws[j].material == FX_MAT_UPDRAFT && draws[j].source_system == (unsigned)ambient.system[i] + 1)
                    sheets++;
            assert(sheets == 1 && fx_alive(fx, handle));
            /* Spend the entire draw budget on the sheet: no rising sprites or gameplay effects can go first. */
            assert(fx_build_scene(&combat, NULL, fx, 0, ambient.reserved_system, 0, 0, &cam, &view,
                                  vertices, 6, draws, 1, &nv, &combat_draws) == 1);
            assert(nv == 6 && combat_draws == 0 && draws[0].material == FX_MAT_UPDRAFT);
            fx_kill(&combat, enemy);
        }
        float phase = -1;
        for (int frame = 0; frame < 2; frame++) {
            uint32_t nv;
            const uint32_t nd = fx_build(fx, cam.pos, (float[]){0, 1, 0}, (float[]){0, 0, 1},
                                         vertices, 2048, draws, 8, &nv);
            unsigned found = 0;
            for (uint32_t j = 0; j < nd; j++) if (draws[j].material == FX_MAT_UPDRAFT) {
                assert(draws[j].count == 6 && draws[j].tex2 == sheet->tex2);
                assert(draws[j].scroll == fx->time && draws[j].scroll > phase);
                found += draws[j].source_system == (unsigned)ambient.system[i] + 1;
            }
            assert(found > 0);
            phase = fx->time;
            fx_update(fx, DT);
        }
        ambient_fx_stop(&ambient, fx);
    }
    assert(placements == 5);
}

static void colosseum_particles(const char *directory, const Level *level, ColoLift lift) {
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/effects.bin", directory);
    EffectLibrary lib;
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    const char *const xels[] = {"bs13_piece", "bs13_piece_omen", "bs13_emission"};
    for (unsigned k = 0; k < sizeof(xels) / sizeof(*xels); k++) {
        const int id = effects_find(&lib, xels[k]);
        assert(id >= 0);
        unsigned mesh_count = 0;
        const FxSystem *s = &lib.systems[id];
        for (unsigned j = 0; j < s->count; j++) {
            const FxEmitter *e = &lib.emitters[s->first + j];
            if (e->mesh < 0) {
                assert(e->material != FX_MAT_TRINITY_XEL);
                continue;
            }
            assert(e->material == FX_MAT_TRINITY_XEL && e->blend == FX_BLEND_OPAQUE && e->texture == -1);
            assert(lib.meshes[e->mesh].basis && e->dists[FXD_DYNAMIC].count);
            mesh_count++;
        }
        assert(mesh_count);
    }
    const int system = effects_find(&lib, "gm47_chip");
    assert(system >= 0 && lib.systems[system].count == 4);
    unsigned local = 0;
    for (unsigned i = 0; i < lib.systems[system].count; i++) {
        const FxEmitter *e = &lib.emitters[lib.systems[system].first + i];
        assert(e->mesh >= 0 && e->loops == 0 && (e->flags & FXF_KILL_ON_DEACTIVATE));
        if (e->flags & FXF_LOCAL) {
            local++;
            assert(e->blend == FX_BLEND_OPAQUE && fabsf(e->delay - .3f) < .001f);
        } else {
            assert(e->blend == FX_BLEND_TRANSLUCENT && (e->flags & FXF_SIZE_LIFE_SECONDS));
        }
    }
    assert(local == 1);
    static EffectWorld fx;
    fx_world_init(&fx, &lib);
    colosseum_updraft_particles(level, &lib, &fx);
    lift.state = COLO_LIFT_SIGN;
    lift.z = lift.from_z = lift.base_z;
    lift.t = lift.speed = 0;
    int handle = -1;
    unsigned stops = 0;
    for (int i = 0; i < 70 * 60 && lift.state != COLO_LIFT_END; i++) {
        colosseum_lift_update(&lift, DT);
        colosseum_lift_fx(&lift, level, &fx);
        if (lift.state == COLO_LIFT_SIGN) assert(!lift.chip_fx);
        else if (lift.state != COLO_LIFT_END) {
            assert(lift.chip_fx > 0);
            if (handle < 0) handle = lift.chip_fx - 1;
            const FxInstance *in = &fx.inst[handle & 0xff];
            assert(lift.chip_fx - 1 == handle && fx_active(&fx, handle));
            assert(in->origin[2] == lift.z);
            if (lift.state == COLO_LIFT_STOP1) stops |= 1;
            if (lift.state == COLO_LIFT_STOP2) stops |= 2;
        }
        fx_update(&fx, DT);
    }
    assert(stops == 3 && lift.state == COLO_LIFT_END && !lift.chip_fx && !fx_alive(&fx, handle));
    lift.state = COLO_LIFT_MOVE1;
    colosseum_lift_fx(&lift, level, &fx);
    assert(lift.chip_fx > 0 && lift.chip_fx - 1 != handle);
    handle = lift.chip_fx - 1;
    lift.state = COLO_LIFT_IDLE;
    colosseum_lift_fx(&lift, level, &fx);
    fx_update(&fx, DT);
    assert(!lift.chip_fx && !fx_alive(&fx, handle));
    effects_free(&lib);
}

static void colosseum_updraft_voice(AudioMixer *m, int cue, unsigned expected, float gain) {
    audio_mix(m, NULL, 0);
    unsigned count = 0;
    for (int i = 0; i < AUDIO_VOICES; i++) {
        const AudioVoice *v = &m->voices[i];
        if (v->cue != AUDIO_BANK_CUE + cue || (!v->pcm && !v->stream)) continue;
        assert(v->loop && fabsf(v->multiplier - gain) < .001f);
        count++;
    }
    assert(count == expected);
}

static void colosseum_updraft(const char *directory, Level *level, ColoUpdraft *wind) {
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/updraft.bin", directory);
    size_t size;
    uint8_t *raw = file_read_all(path, &size);
    assert(raw && size == 220);
    assert(!colosseum_updraft_parse(wind, level, raw, size - 1));
    assert(!level->winds && !level->wind_count);
    /* A nonfinite velocity is rejected even with -ffast-math. */
    const uint32_t infinity = 0x7f800000u;
    memcpy(raw + 12 + 8 * 4, &infinity, 4);
    assert(!colosseum_updraft_parse(wind, level, raw, size));
    assert(!level->winds && !level->wind_count);
    free(raw);

    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    AudioBank bank;
    assert(audio_load(&bank, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/updraft.bin", directory);
    assert(colosseum_updraft_load(wind, level, path, &bank));
    assert(level->winds == wind->winds && level->wind_count == COLO_WINDS);
    const float y[COLO_WINDS][2] = {{34880, 37888}, {38400, 39936}, {40448, 42496}, {43008, 43520}, {44032, 44544}};
    const Level air = {.plane_x = level->plane_x, .winds = level->winds, .wind_count = level->wind_count};
    for (unsigned i = 0; i < COLO_WINDS; i++) {
        const LevelWind *w = &level->winds[i];
        assert(w->min[0] == -512 && w->max[0] == 512 && w->min[1] == y[i][0] && w->max[1] == y[i][1]);
        assert(fabsf(w->min[2] + 2396.304f) < .001f && fabsf(w->max[2] - 1820.304f) < .001f);
        assert(w->velocity[0] == 0 && w->velocity[1] == 0 && w->velocity[2] == 400);
    }
    for (int i = -1; i < COLO_WINDS; i++) {
        Player beck;
        player_init(&beck, &air, NULL, 0);
        beck.weapons |= 1u << PLAYER_WEAPON_AVIATOR;
        assert(player_select_weapon(&beck, PLAYER_WEAPON_AVIATOR));
        beck.y = i < 0 ? 34730 : (y[i][0] + y[i][1]) * .5f;
        beck.z = -1088;
        beck.vz = -234;
        beck.grounded = 0;
        const PlayerInput hold = {.shoot_held = 1};
        for (int frame = 0; frame < 60; frame++) player_update(&beck, &air, NULL, &hold, DT);
        assert(beck.attack.state == ATTACK_HOVER && !beck.dead_time);
        assert(i < 0 ? beck.z < -1188 : beck.z > -988);
        player_free(&beck);
    }

    for (int hz = 30; hz <= 120; hz *= 2) {
        Player beck;
        player_init(&beck, level, NULL, 0);
        beck.y = 36384;
        const float roof = collide_up(&beck.grid, level, beck.y, 150, 230);
        assert(fabsf(roof - 192) < 1);
        float box[4];
        player_box(&beck, box);
        const float start = roof - (box[3] - box[1]) - .2f;
        beck.z = start;
        beck.grounded = 0;
        beck.vz = -20;
        const PlayerInput idle = {0};
        for (int frame = 0; frame < hz / 2; frame++) {
            player_update(&beck, level, NULL, &idle, 1.0f / hz);
            player_box(&beck, box);
            assert(box[3] <= roof && !beck.dead_time);
        }
        assert(beck.z < start - 64);

        Level still = *level;
        still.wind_count = 0;
        beck.z = start;
        beck.vz = 700;
        beck.grounded = 0;
        player_update(&beck, &still, NULL, &idle, 1.0f / hz);
        player_box(&beck, box);
        assert(box[3] <= roof && beck.vz <= 0);
        player_free(&beck);
    }

    assert(wind->cue >= 0 && wind->inner == 7000 && wind->outer == 7300);
    static AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_cue_bank(&mixer, &bank);
    const float *nearby = wind->origin;
    const float edge[3] = {nearby[0] + 7150, nearby[1], nearby[2]};
    const float outside[3] = {nearby[0] + 7400, nearby[1], nearby[2]};
    AudioCheckpoint silent, audible;
    audio_checkpoint_capture(&mixer, &silent);
    colosseum_updraft_audio(wind, &mixer, nearby);
    colosseum_updraft_audio(wind, &mixer, nearby);
    colosseum_updraft_voice(&mixer, wind->cue, 1, .75f);
    colosseum_updraft_audio(wind, &mixer, edge);
    colosseum_updraft_voice(&mixer, wind->cue, 1, .375f);
    audio_checkpoint_capture(&mixer, &audible);
    colosseum_updraft_audio(wind, &mixer, outside);
    colosseum_updraft_voice(&mixer, wind->cue, 0, 0);
    audio_checkpoint_restore(&mixer, &audible);
    colosseum_updraft_sync(wind, &mixer);
    colosseum_updraft_audio(wind, &mixer, nearby);
    colosseum_updraft_voice(&mixer, wind->cue, 1, .75f);
    audio_checkpoint_restore(&mixer, &silent);
    colosseum_updraft_sync(wind, &mixer);
    colosseum_updraft_audio(wind, &mixer, nearby);
    colosseum_updraft_voice(&mixer, wind->cue, 1, .75f);
    colosseum_updraft_audio(wind, &mixer, NULL);
    colosseum_updraft_voice(&mixer, wind->cue, 0, 0);
    ColoCameoRotor rotor = {.cue = audio_find_cue(&bank, "colo_cameo_rotor")};
    snprintf(path, sizeof(path), "%s/" COLO_CAMEO_FILE, directory);
    raw = file_read_all(path, &size);
    if (raw) assert(rotor.cue >= 0);
    free(raw);
    if (rotor.cue >= 0) {
        const AudioLayer *layer = &bank.cues[rotor.cue].variants[0].layers[0];
        assert(layer->loop && fabsf(layer->volume - .2f * .75f) < .001f); /* cue × inherited wave volume */
        const float source[] = {-332, 2188, 694}, far[] = {-4332, 2188, 694};
        colo_intro_rotor(&rotor, &mixer, source, source);
        colo_intro_rotor(&rotor, &mixer, source, source);
        colosseum_updraft_voice(&mixer, rotor.cue, 1, 1);
        audio_checkpoint_capture(&mixer, &audible);
        colo_intro_rotor(&rotor, &mixer, source, NULL); /* pause */
        colosseum_updraft_voice(&mixer, rotor.cue, 0, 0);
        audio_checkpoint_restore(&mixer, &audible);
        colo_intro_rotor_reset(&rotor, &mixer);
        colosseum_updraft_voice(&mixer, rotor.cue, 0, 0);
        colo_intro_rotor(&rotor, &mixer, source, source);
        colosseum_updraft_voice(&mixer, rotor.cue, 1, 1);
        colo_intro_rotor(&rotor, &mixer, source, far);
        colosseum_updraft_voice(&mixer, rotor.cue, 0, 0);
    }
    audio_shutdown(&mixer);
    audio_free(&bank);
}

static void colosseum_trinity_materials(const char *directory) {
    Character body, worm, core;
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/bs13a.bin", directory);
    assert(!character_load(&body, path, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/bs13b.bin", directory);
    assert(!character_load(&worm, path, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/bs13core.bin", directory);
    assert(!character_load(&core, path, error, sizeof(error)));
    const CharTrinityLook *cloud = &body.sections[0].trinity, *eye = &body.sections[1].trinity;
    assert(cloud->kind == CHAR_TRINITY_BODY && eye->kind == CHAR_TRINITY_EYE && eye->alpha == 1);
    assert((body.sections[1].flags & (BATCH_MASKED | BATCH_TWO_SIDED)) == (BATCH_MASKED | BATCH_TWO_SIDED));
    assert(body.sections[5].trinity.kind == CHAR_TRINITY_BODY_NO_RIM);
    assert(cloud->maps[0] == body.sections[5].trinity.maps[0]);
    assert(cloud->maps[4] != body.sections[4].trinity.maps[4]);
    assert(eye->maps[1] == eye->maps[2] && eye->maps[2] == eye->maps[3]);
    assert(body.textures[eye->maps[4]].flags & LEVEL_TEXTURE_CLAMP);
    unsigned inner = 0, outer = 0;
    for (uint32_t i = 0; i < worm.section_count; i++) {
        const CharSection *s = &worm.sections[i];
        const unsigned segment = CHAR_SEGMENT(s->flags);
        if (!segment) continue;
        const unsigned bit = 1u << ((segment - 1) / 8);
        if (s->trinity.kind == CHAR_TRINITY_FOOT_INNER) inner |= bit;
        if (s->trinity.kind == CHAR_TRINITY_FOOT_OUTER) outer |= bit;
    }
    assert(inner == 15 && outer == 15);
    assert(worm.sections[5].trinity.maps[4] != worm.sections[6].trinity.maps[4]);
    int shell = 0;
    for (uint32_t i = 0; i < worm.section_count; i++) {
        const CharSection *s = &worm.sections[i];
        if (s->trinity.kind != CHAR_TRINITY_WURM_SPHERE) continue;
        assert(s->diffuse == s->dash && (s->flags & BATCH_MASKED));
        assert(worm.textures[s->trinity.maps[3]].flags & LEVEL_TEXTURE_CLAMP);
        shell++;
    }
    assert(shell > 0);
    int alternate_eye = 0;
    for (uint32_t i = 0; i < core.section_count; i++) {
        const CharTrinityLook *t = &core.sections[i].trinity;
        if (t->kind != CHAR_TRINITY_EYE) continue;
        const LevelTexture *a = &body.textures[eye->maps[4]], *b = &core.textures[t->maps[4]];
        assert(a->size == b->size && memcmp(a->data, b->data, a->size));
        alternate_eye++;
    }
    assert(alternate_eye == 1);
    character_free(&body);
    character_free(&worm);
    character_free(&core);
}

static void colosseum_objects(const char *directory) {
    colosseum_opening(directory);
    colosseum_trinity_materials(directory);
    static Level level;
    static Character gm46;
    static Enemies s;
    static Colosseum colo;
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    assert(level.has_colo_battle_barrier && !level.colo_battle_barrier_on);
    assert(level.has_fog && level.fog_rays && level.fog.start_distance == 1000);
    assert(fabsf(level.fog.density - .15f) < .001f && fabsf(level.fog.height - 513.1934f) < .01f);
    unsigned sky_variants[2] = {0, 0};
    for (uint32_t i = 0; i < level.batch_count; i++) {
        const LevelBatch *b = &level.batches[i];
        if ((b->flags & (BATCH_COLO_SKY_VARIANT | BATCH_FLICKER)) != BATCH_COLO_SKY_VARIANT) continue;
        const int opening = !!(b->flags & BATCH_SKY);
        assert(b->diffuse >= 0 && (uint32_t)b->diffuse + opening < level.texture_count);
        const LevelTexture *tex = &level.textures[b->diffuse];
        if (opening) {
            assert(tex->width > 1 || tex->height > 1);
            assert(level.textures[b->diffuse + 1].size > 0);
        } else {
            assert(tex->format == TEX_RGBA8 && tex->width == 8 && tex->height == 8);
            assert(!memcmp(tex->data, (const uint8_t[]){71, 71, 83, 255}, 4));
            /* It fills the view up to Y 900 and covers the path from Y 18900 on. */
            assert(!level_colo_dome_passed(b, -3000) && !level_colo_dome_passed(b, 1500));
            assert(level_colo_dome_passed(b, 18000) && level_colo_dome_passed(b, 22149));
        }
        sky_variants[opening]++;
    }
    assert(sky_variants[0] && sky_variants[0] == sky_variants[1]);
    unsigned lift_batches = 0;
    for (uint32_t i = 0; i < level.batch_count; i++) {
        float spec[3];
        if (!level_gm47_highlight(&level, &level.batches[i], spec)) continue;
        assert(level.batch_mover && level.batch_mover[i] >= 0);
        assert(spec[0] > 0 && spec[1] > 0 && spec[2] > spec[0] && spec[2] > spec[1]);
        lift_batches++;
    }
    assert(lift_batches > 0);
    const float roof = level.colo_battle_barrier[1];
    assert(fabsf(roof - 291.517f) < .1f);
    Player probe;
    player_init(&probe, &level, NULL, 0);
    assert(collide_up(&probe.grid, &level, 52864, 250, 350) > 350);
    for (int active = 0; active <= 1; active++) {
        level.colo_battle_barrier_on = active;
        probe.y = 52864;
        probe.z = 0;
        float box[4];
        player_box(&probe, box);
        probe.z = roof - box[3] - .2f;
        probe.vz = 700;
        probe.grounded = 0;
        player_update(&probe, &level, NULL, &(PlayerInput){0}, DT);
        player_box(&probe, box);
        assert((box[3] > roof) == !active);
        assert(collide_up(&probe.grid, &level, 52864, 250, 350) > 350);
    }
    level.colo_battle_barrier_on = 0;
    player_free(&probe);
    ColoUpdraft wind = {.cue = -1};
    colosseum_updraft(directory, &level, &wind);
    colosseum_wall_pulses(&level);
    colosseum_floor_pulse(&level);
    colosseum_boss_floor(&level);
    colosseum_latter_block(&level);
    snprintf(path, sizeof(path), "%s/blocks.bin", directory);
    assert(colosseum_load_file(&colo, &level, path) == 61);
    colosseum_moving_ledge(&colo, &level);
    colosseum_sliding_block(&colo, &level);
    snprintf(path, sizeof(path), "%s/camera.bin", directory);
    unsigned zone_count = 0;
    CameraZone *zones = stage_camera_load(path, &zone_count);
    assert(zones);
    const float shaft[][2] = {{31581.24f, -676.54f}, {31715.67f, -1086.91f},
                              {31899.32f, -646.62f}, {32926, -740.54f}};
    for (unsigned k = 0; k < sizeof(shaft) / sizeof(*shaft); k++) for (int facing = -1; facing <= 1; facing += 2) {
        Camera camera = {.zones = zones, .zone_count = zone_count};
        camera_snap(&camera, level.plane_x, shaft[k][0], shaft[k][1], facing);
        assert(camera.zone > 0);
        assert(fabsf(camera.pos[1] - 32192) < .1f);
        View view;
        camera_view(&camera, &view);
        for (int wall = 0; wall < 2; wall++) {
            const float y = wall ? 32960 : 31424;
            const float x_clip = view.matrix[0] * level.plane_x + view.matrix[4] * y + view.matrix[8] * shaft[k][1] + view.matrix[12];
            const float w_clip = view.matrix[3] * level.plane_x + view.matrix[7] * y + view.matrix[11] * shaft[k][1] + view.matrix[15];
            assert(w_clip > 0 && fabsf(x_clip / w_clip) < 1);
        }
    }
    free(zones);
    /* Simple bloom from the lift's trigger past the last updraft, with some slack once it is on */
    assert(colo.lift.loaded && colosseum_simple_bloom(colo.lift.start_box[0] + 1.0f, 0));
    for (int i = 0; i < COLO_WINDS; i++)
        assert(colosseum_simple_bloom(wind.winds[i].min[1], 0) && colosseum_simple_bloom(wind.winds[i].max[1], 0));
    assert(!colosseum_simple_bloom(30337, 1) && !colosseum_simple_bloom(50693, 1));
    assert(!colosseum_simple_bloom(46100, 0) && colosseum_simple_bloom(46100, 1));
    colosseum_reset(&colo, &level);
    float travel = 0.0f;
    for (int frame = 0; frame < 300; frame++) {
        colosseum_update(&colo, &level, NULL, DT);
        for (int i = 0; i < colo.count; i++)
            travel = fmaxf(travel, fabsf(level.mover_state[colo.blocks[i].mover].offset[2]));
    }
    assert(travel > 500.0f);
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    snprintf(path, sizeof(path), "%s/gm46.bin", directory);
    assert(character_load(&gm46, path, error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_GM46] = &gm46};
    enemies_init_stage(&s, &level, models, placed, count);
    Player player;
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;
    player.respawn_pending = 0;
    int k = -1, clusters = 0;
    for (int i = 0; i < s.count; i++)
        if (s.e[i].type == ENEMY_GM46) {
            clusters++;
            if (k < 0) k = i;
        }
    assert(clusters == 57 && k >= 0);
    Enemy *virus = &s.e[k];
    player.y = virus->spawn_y - 800.0f;
    player.z = virus->spawn_z;
    enemies_update(&s, &player, &level, &player.grid, DT);
    colosseum_clusters(&colo, &level, &s);
    assert(colo.clusters == 57 && virus->state == EST_IDLE);
    const int mover = colo.cluster_mover[0];
    assert(colo.cluster_enemy[0] == k && level.mover_state[mover].hidden && !level.mover_state[mover].destroyed);
    /* Shots: down to DisableCollisionDamageHealth it is a block (drawn mover), then it breaks. */
    int shots = 0;
    while (virus->state != EST_BACK && shots < 20) {
        memset(player.shots, 0, sizeof(player.shots));
        Shot *shot = &player.shots[0];
        shot->active = shot->swept = 1;
        shot->kind = SHOT_BUSTER;
        shot->dir = 1;
        shot->life = 1.0f;
        shot->previous_y = virus->y - 120.0f;
        shot->pos[1] = virus->y - 60.0f;
        shot->previous_z = shot->pos[2] = virus->z;
        enemies_update(&s, &player, &level, &player.grid, DT);
        shots++;
    }
    colosseum_clusters(&colo, &level, &s);
    assert(virus->state == EST_BACK && virus->health <= 32 && virus->alive);
    assert(!level.mover_state[mover].hidden && !level.mover_state[mover].destroyed);
    while (virus->state == EST_BACK && shots < 40) {
        memset(player.shots, 0, sizeof(player.shots));
        Shot *shot = &player.shots[0];
        shot->active = shot->swept = 1;
        shot->kind = SHOT_BUSTER;
        shot->dir = 1;
        shot->life = 1.0f;
        shot->previous_y = virus->y - 120.0f;
        shot->pos[1] = virus->y - 60.0f;
        shot->previous_z = shot->pos[2] = virus->z;
        enemies_update(&s, &player, &level, &player.grid, DT);
        shots++;
    }
    colosseum_clusters(&colo, &level, &s);
    assert(virus->state == EST_GENERATE && level.mover_state[mover].destroyed);
    /* Close by it stays broken; once Beck is away it recovers. */
    player.y = virus->spawn_y - 300.0f;
    run_events(&s, &player, &level, 0.5f, EEV_HIT);
    assert(virus->state == EST_GENERATE);
    player.y = virus->spawn_y - 800.0f;
    const int revived = run_events(&s, &player, &level, 0.2f, EEV_GM46_REVIVE);
    colosseum_clusters(&colo, &level, &s);
    assert(revived == 1 && virus->state == EST_IDLE && virus->health == 56 && !level.mover_state[mover].destroyed);
    printf("Colosseum: Gm45 travel %.0f, Gm46 block after %d shots\n", travel, shots);
    /* Ray's dashes: the first turns it into the block, each hit throws her back unhurt, the third goes through. */
    {
        int block = -1;
        for (int i = 0; i < s.count; i++) {
            if (s.e[i].type != ENEMY_GM46) s.e[i].alive = 0;
            else if (fabsf(s.e[i].spawn_y - 27936.0f) < 1.0f) block = i;
        }
        assert(block >= 0);
        Enemy *e = &s.e[block];
        e->state = EST_IDLE;
        colosseum_clusters(&colo, &level, &s);
        player_set_character(&player, PLAYER_RAY);
        player.unlimited_life = 0;
        player.y = e->y - 330.0f;
        player.z = collide_down(&player.grid, &level, player.y, e->z + 20.0f, e->z - 130.0f);
        player.grounded = 1;
        player.facing = 1;
        player.invincible = player.hurt_time = 0.0f;
        const int health = player.health;
        int dashes = 0, bumps = 0, was_bumped = 0;
        for (int f = 0; f < 240 && e->state != EST_GENERATE; f++) {
            const int press = player.grounded && !player.dashing && player.redash_lock <= 0.0f &&
                              player.attack.state != TACKLE_BUMP;
            dashes += press;
            player_update(&player, &level, NULL, &(PlayerInput){.move = press || player.dashing, .dash_pressed = press,
                                                                       .dash_held = 1}, DT);
            enemies_update(&s, &player, &level, &player.grid, DT);
            colosseum_clusters(&colo, &level, &s);
            bumps += player.attack.state == TACKLE_BUMP && !was_bumped;
            was_bumped = player.attack.state == TACKLE_BUMP;
        }
        assert(e->state == EST_GENERATE && dashes == 3 && bumps == 2 && player.dashing && player.health == health);
        /* bNoLedgeCheck: nobody hangs from the virus cluster, only from its block */
        for (int solid = 0; solid <= 1; solid++) {
            e->state = solid ? EST_BACK : EST_IDLE;
            e->health = solid ? 32 : 56;
            colosseum_clusters(&colo, &level, &s);
            player_set_character(&player, PLAYER_BECK);
            player.hang = HANG_NONE;
            player.dashing = 0;
            player.ledge_ignore = 0.0f;
            player.y = e->y - (solid ? 96.0f : 79.0f) - 36.0f;
            player.z = e->z - 40.0f;
            player.vy = player.vz = 0.0f;
            player.grounded = 0;
            player.facing = 1;
            int hung = 0;
            for (int f = 0; f < 12; f++) {
                player_update(&player, &level, NULL, &(PlayerInput){.move = 1}, DT);
                hung |= player.hang == HANG_HOLD;
            }
            assert(hung == solid);
        }
        player_set_character(&player, PLAYER_BECK);
        player.unlimited_life = 1;
        player.hang = HANG_NONE;
    }
    /* Zk40: the eights circle their home, the homing ones close in; a buster hit breaks off a piece that flies out,
       stops, then homes in on Beck. */
    static Character zk40[3];
    const Character *zk40_models[ENEMY_TYPES] = {[ENEMY_GM46] = &gm46};
    for (int size = 0; size < 3; size++) {
        snprintf(path, sizeof(path), "%s/zk40%c.bin", directory, "sml"[size]);
        assert(character_load(&zk40[size], path, error, sizeof(error)) == 0);
        zk40_models[ENEMY_ZK40S + size] = &zk40[size];
    }
    colosseum_virus_fx(directory, &zk40[1]);
    enemies_init_stage(&s, &level, zk40_models, placed, count);
    colosseum_reset(&colo, &level);
    enemies_update(&s, &player, &level, &player.grid, DT);
    colosseum_clusters(&colo, &level, &s);
    int eight = -1, homing = -1, sizes[3] = {0};
    for (int i = 0; i < s.count; i++) {
        if (!enemy_is_zk40(s.e[i].type)) continue;
        sizes[s.e[i].type - ENEMY_ZK40S]++;
        if ((s.e[i].variant & 7) == 4 && homing < 0) homing = i;
        if ((s.e[i].variant & 7) < 4 && eight < 0) eight = i;
    }
    assert(sizes[0] == 14 && sizes[1] == 4 && sizes[2] == 1 && eight >= 0 && homing >= 0);
    Enemy *e8 = &s.e[eight];
    player.y = e8->spawn_y - 600.0f;
    player.z = e8->spawn_z - 64.0f;
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (int frame = 0; frame < 480; frame++) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        if (e8->state != EST_MOVE && e8->state != EST_TURN) continue;
        lo[0] = fminf(lo[0], e8->y), hi[0] = fmaxf(hi[0], e8->y);
        lo[1] = fminf(lo[1], e8->z), hi[1] = fmaxf(hi[1], e8->z);
    }
    const float scale = e8->param[0];
    assert(hi[0] - lo[0] > scale && hi[1] - lo[1] > scale);
    assert(fabsf((lo[0] + hi[0]) * 0.5f - e8->spawn_y) < scale && fabsf((lo[1] + hi[1]) * 0.5f - e8->spawn_z) < scale);
    Enemy *hz = &s.e[homing];
    player.y = hz->spawn_y - 800.0f;
    player.z = hz->spawn_z - 64.0f;
    for (int frame = 0; frame < 130; frame++) enemies_update(&s, &player, &level, &player.grid, DT);
    const float before = fabsf(hz->y - player.y);
    for (int frame = 0; frame < 60; frame++) enemies_update(&s, &player, &level, &player.grid, DT);
    assert(hz->state == EST_MOVE && fabsf(hz->y - player.y) < before - 200.0f);
    memset(s.bullets, 0, sizeof(s.bullets));
    memset(player.shots, 0, sizeof(player.shots));
    Shot *shot = &player.shots[0];
    shot->active = shot->swept = 1;
    shot->kind = SHOT_BUSTER;
    shot->dir = 1;
    shot->life = 1.0f;
    shot->previous_y = hz->y - 120.0f;
    shot->pos[1] = hz->y - 30.0f;
    shot->previous_z = shot->pos[2] = hz->z;
    enemies_update(&s, &player, &level, &player.grid, DT);
    int piece = -1;
    for (int b = 0; b < ENEMY_MAX_BULLETS; b++)
        if (s.bullets[b].active && s.bullets[b].piece) piece = b;
    /* an s_size weakens at its first hit (WeakenThreshold 8): StateAttack, then StateWeaken; this one rests on the
       floor, so its piece goes up and away */
    assert(piece >= 0 && hz->state == EST_WEAK && s.bullets[piece].vy > 0.0f && s.bullets[piece].vz > 0.0f);
    for (int frame = 0; frame < 20; frame++) enemies_update(&s, &player, &level, &player.grid, DT);
    assert(s.bullets[piece].piece == ZK40_PIECE_STOP && s.bullets[piece].vy == 0.0f);
    const int homed = run_events(&s, &player, &level, 1.2f, EEV_ZK40_HOMING);
    for (int frame = 0; frame < 10; frame++) enemies_update(&s, &player, &level, &player.grid, DT);
    assert(homed >= 1 && s.bullets[piece].vy * (player.y - s.bullets[piece].pos[1]) > 0.0f);
    assert(s.bullets[piece].active && s.bullets[piece].piece_parent == homing);
    int waiting = -1, unrelated = -1;
    for (int b = 0; b < ENEMY_MAX_BULLETS; b++) {
        if (s.bullets[b].active) continue;
        if (waiting < 0) waiting = b;
        else { unrelated = b; break; }
    }
    assert(waiting >= 0 && unrelated >= 0);
    s.bullets[waiting] = s.bullets[piece];
    s.bullets[waiting].piece = ZK40_PIECE_STOP;
    s.bullets[waiting].piece_time = s.bullets[waiting].vy = s.bullets[waiting].vz = 0.0f;
    s.bullets[unrelated] = s.bullets[waiting];
    s.bullets[unrelated].piece_parent = eight;
    player.previous_y = player.y = hz->y;
    player.previous_z = player.z = hz->z - 64.0f;
    player.dashing = 1;
    enemies_update(&s, &player, &level, &player.grid, DT);
    assert(!hz->alive && !s.bullets[piece].active && !s.bullets[waiting].active && s.bullets[unrelated].active);
    int absorbed = 0, vanished = 0;
    for (int i = 0; i < s.event_count; i++) {
        const EnemyEvent *event = &s.events[i];
        absorbed += event->type == EEV_ABSORB && event->enemy == homing;
        vanished += event->type == EEV_BULLET_VANISH && (event->bullet == piece || event->bullet == waiting);
    }
    assert(absorbed == 1 && vanished == 2);
    printf("Colosseum: Zk40 eight %.0f x %.0f, homing in from %.0f\n", hi[0] - lo[0], hi[1] - lo[1], before);

    /* blocks.bin v2: Gimmicks' Gm45_MoveStart chains, StartForceBattle, ElevatorBattle and the Gm47 elevator. */
    assert(colo.event_count == 12 && colo.battle_count == 6 && colo.lift.loaded && colo.lift.kills_needed == 16);
    colosseum_reset(&colo, &level);
    const ColoEvent *chain = &colo.events[0];
    assert(chain->kind == COLO_EVENT_TOUCH && chain->count == 4 && fabsf(chain->time[3] - 0.3f) < 1e-4f);
    {
        Player toucher;
        player_init(&toucher, &level, NULL, 0);
        toucher.respawn_pending = 0;
        toucher.y = (chain->box[0] + chain->box[2]) * 0.5f;
        toucher.z = chain->box[1] + 100.0f;
        toucher.grounded = 0;
        colosseum_update(&colo, &level, &toucher, DT);
        assert(chain->started == 1 && colo.blocks[chain->block[0]].state == COLO_BLOCK_START);
        toucher.y = -100000.0f;
        for (int frame = 0; frame < 20; frame++) colosseum_update(&colo, &level, &toucher, DT);
        assert(chain->started == 15);
        player_free(&toucher);
    }
    static Character zk12;
    snprintf(path, sizeof(path), "%s/../../zk12.bin", directory);
    assert(character_load(&zk12, path, error, sizeof(error)) == 0);
    zk40_models[ENEMY_ZK12] = &zk12;
    enemies_init_stage(&s, &level, zk40_models, placed, count);
    ColoBattle *start = &colo.battles[0];
    assert(start->kind == COLO_BATTLE_START && start->clear == 60.0f && start->waves.set_count == 4);
    player.y = (start->waves.trigger[0] + start->waves.trigger[2]) * 0.5f;
    player.z = start->waves.trigger[1] + 500.0f;
    colosseum_battles(&colo, &s, &player, 0, DT);
    assert(start->waves.step == CHALLENGE_WAVES_WAIT);
    colosseum_battles(&colo, &s, &player, 1, DT);
    assert(start->waves.step == CHALLENGE_WAVES_DELAY);
    int frames = 0, spawned = 0;
    while (start->waves.step != CHALLENGE_WAVES_DONE && frames < 60 * 50) {
        colosseum_battles(&colo, &s, &player, 1, DT);
        for (int n = 0; n < start->waves.live_count; n++)
            if (s.e[start->waves.live[n]].alive) s.e[start->waves.live[n]].alive = 0, spawned++;
        frames++;
    }
    assert(start->waves.step == CHALLENGE_WAVES_DONE && spawned >= 8);
    assert(colosseum_take_rewards(&colo) == COLO_REWARD_TIME_CLEAR);
    const ColoEvent *after = &colo.events[colo.event_count - 1];
    assert(after->kind == COLO_EVENT_START_BATTLE && after->fired && after->count == 2);
    for (int frame = 0; frame < 36; frame++) colosseum_update(&colo, &level, NULL, DT);
    assert(after->started == 3);
    printf("Colosseum: start battle %d enemies in %.1f s\n", spawned, frames * DT);

    /* Stepping onto the elevator starts ElevatorBattle; it lowers Beck 1536 + 256 with a rest after each leg. */
    ColoLift *lift = &colo.lift;
    const LevelMover *platform = &level.movers[lift->mover];
    colosseum_particles(directory, &level, *lift);
    assert(platform->batch_count == 3);
    int lift_base = 0;
    int lift_curves[2];
    unsigned lift_glows = 0;
    for (uint32_t i = 0; i < platform->batch_count; i++) {
        const uint32_t index = platform->batches[i];
        const LevelBatch *batch = &level.batches[index];
        assert(level.batch_mover[index] == lift->mover);
        if (batch->flags & BATCH_EMISSIVE_OVERLAY) {
            assert((batch->flags & (BATCH_ADDITIVE | BATCH_FLICKER)) == (BATCH_ADDITIVE | BATCH_FLICKER));
            assert(lift_glows < 2);
            lift_curves[lift_glows++] = BATCH_FLICKER_CURVE(batch->flags);
        } else {
            assert(batch->diffuse >= 0 && batch->index_count == 3678);
            assert(batch->tint[0] == 1.0f && batch->tint[1] == 1.0f && batch->tint[2] == 1.0f);
            lift_base++;
        }
    }
    assert(lift_base == 1 && lift_glows == 2 && lift_curves[0] != lift_curves[1]);
    int shaft_glows = 0;
    for (uint32_t i = 0; i < level.batch_count; i++) {
        const LevelBatch *batch = &level.batches[i];
        if (batch->center[1] >= lift->start_box[0] && batch->center[1] <= lift->start_box[2] &&
            batch->center[2] < lift->base_z - lift->distance[0] * 0.5f)
            shaft_glows += (batch->flags & (BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY)) ==
                           (BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY);
    }
    assert(shaft_glows > 0);
    Player rider;
    player_init(&rider, &level, NULL, 3);
    /* The sky dome used to cross this corridor at player height, above its real floor. */
    assert(collide_sweep(&rider.grid, &level, -870.0f, -770.0f, 22240.0f, 22370.0f) == 22370.0f);
    assert(fabsf(collide_down(&rider.grid, &level, 22246.5f, -860.0f, -940.0f) + 896.0f) < 0.1f);
    rider.respawn_pending = 0;
    rider.unlimited_life = 1;
    rider.y = 22150.0f;
    rider.z = -892.0f;
    const PlayerInput right = {.move = 1.0f};
    for (int frame = 0; frame < 60 && rider.y < 22370.0f; frame++)
        player_update(&rider, &level, NULL, &right, DT);
    assert(rider.y >= 22370.0f && rider.grounded && fabsf(rider.z + 896.0f) < 1.0f);
    rider.y = 32176.0f;
    rider.z = lift->base_z + 4.0f;
    PlayerInput idle = {0};
    for (int frame = 0; frame < 30; frame++) player_update(&rider, &level, NULL, &idle, DT);
    assert(rider.grounded && fabsf(rider.z - lift->base_z) < 2.0f && lift->state == COLO_LIFT_IDLE);
    float lowest_gap = 0.0f, stop1 = 0.0f;
    for (int frame = 0; frame < 60 * 70 && lift->state < COLO_LIFT_STOP2; frame++) {
        colosseum_update(&colo, &level, &rider, DT);
        player_update(&rider, &level, NULL, &idle, DT);
        colosseum_battles(&colo, &s, &rider, 1, DT);
        if (lift->state == COLO_LIFT_STOP1 && stop1 == 0.0f) stop1 = lift->z;
        if (lift->state >= COLO_LIFT_MOVE1) lowest_gap = fmaxf(lowest_gap, fabsf(rider.z - lift->z));
    }
    assert(lift->state == COLO_LIFT_STOP2 && colo.kill_active);
    assert(fabsf(stop1 - (lift->base_z - 1536.0f)) < 0.01f && fabsf(lift->z - (lift->base_z - 1792.0f)) < 0.01f);
    assert(lowest_gap < 4.0f && rider.grounded);
    int elevator_sets = 0;
    for (int k = 1; k < colo.battle_count; k++) elevator_sets += colo.battles[k].waves.step != CHALLENGE_WAVES_WAIT;
    assert(elevator_sets == 5);
    /* Survivors sleep once Beck is past the lift exit and out of range, and wake when he goes back. */
    int survivor = -1;
    for (int i = 0; i < s.count; i++) if (s.e[i].alive && s.e[i].type == ENEMY_ZK12) survivor = i;
    assert(survivor >= 0 && s.e[survivor].spawned && colo.tracked[survivor]);
    Player passer;
    player_init(&passer, &level, NULL, 0);
    passer.respawn_pending = 0;
    const float passes[][2] = {{lift->end_box[0] - 4000.0f, 1}, {lift->end_box[0] + 4000.0f, 0},
                               {lift->end_box[0] - 4000.0f, 1}};
    for (unsigned n = 0; n < sizeof(passes) / sizeof(passes[0]); n++) {
        passer.y = passer.previous_y = passes[n][0];
        passer.z = passer.previous_z = -2000.0f;
        colosseum_battles(&colo, &s, &passer, 1, 0.0f);
        s.e[survivor].appear = 0.0f;
        enemies_update(&s, &passer, &level, &passer.grid, DT);
        assert(s.e[survivor].alive && s.e[survivor].active == (int)passes[n][1]);
    }
    player_free(&passer);
    /* A downstream respawn must not rewind the lift. */
    const int death_frames = (int)ceilf(PLAYER_DEATH_TIME / DT) + 1;
    Player downstream;
    player_init(&downstream, &level, NULL, 4);
    downstream.respawn_pending = 0;
    player_kill(&downstream, level.plane_x);
    for (int frame = 0; frame < death_frames && downstream.dead_time > 0.0f; frame++)
        player_update(&downstream, &level, NULL, &idle, DT);
    assert(player_has_event(&downstream, PEV_RESPAWN));
    colosseum_respawn(&colo, &level, &downstream);
    assert(lift->state == COLO_LIFT_STOP2);
    player_free(&downstream);

    /* A real unlimited-life death at the lift returns to the upstream checkpoint and replays the ride. */
    player_kill(&rider, level.plane_x);
    for (int frame = 0; frame < death_frames && rider.dead_time > 0.0f; frame++)
        player_update(&rider, &level, NULL, &idle, DT);
    assert(player_has_event(&rider, PEV_RESPAWN) && !player_has_event(&rider, PEV_WARP));
    assert(rider.y < lift->start_box[0]);
    enemies_update(&s, &rider, &level, &rider.grid, DT);
    colosseum_respawn(&colo, &level, &rider);
    assert(lift->state == COLO_LIFT_IDLE && lift->z == lift->base_z && !colo.kill_active);
    assert(colo.battles[1].waves.step == CHALLENGE_WAVES_WAIT && colo.battles[0].waves.step == CHALLENGE_WAVES_DONE);
    assert(level.mover_state[lift->mover].offset[2] == 0.0f);
    rider.y = 32176.0f;
    rider.z = lift->base_z + 4.0f;
    for (int frame = 0; frame < 30; frame++) {
        player_update(&rider, &level, NULL, &idle, DT);
        colosseum_battles(&colo, &s, &rider, 1, DT);
    }
    assert(rider.grounded && lift->state == COLO_LIFT_SIGN && colo.kill_active);
    printf("Colosseum: elevator rides %.0f down, Beck within %.2f\n", lift->base_z - stop1 + 256.0f, lowest_gap);
    player_free(&rider);
    for (int size = 0; size < 3; size++) character_free(&zk40[size]);
    character_free(&zk12);
    player_free(&player);
    free(placed);
    character_free(&gm46);
    level_free(&level);
    puts("Colosseum: Gm45 blocks move, Gm46 clusters turn to blocks, break and recover");
}

/* Mine collision on the real level (port): only up-facing segments are floors, so Beck can't stand on a tunnel's
   roof (the rock above it); the spikes hurt instead of killing, and a spiked shaft floor has its way out. */
static void mine_collision(const char *directory) {
    static Level level;
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0 && level.one_sided);
    static Player p;
    player_init(&p, &level, NULL, 0);
    assert(fabsf(collide_down(&p.grid, &level, 11500.0f, 13300.0f, 13200.0f) - 13248.0f) < 1.0f);
    const float roof = collide_up(&p.grid, &level, 11500.0f, 13800.0f, 13950.0f);
    assert(fabsf(roof - 13887.4f) < 0.1f);
    /* Trace through the rock ceiling, below the separate pipe collision top at 13888. */
    assert(collide_down(&p.grid, &level, 11500.0f, roof + 0.25f, 13800.0f) < 13000.0f);
    for (int spikes = 0; spikes < 2; spikes++) {
        player_init(&p, &level, NULL, 0);
        p.kill_floor_damage = spikes ? KILL_FLOOR_SPIKES : KILL_FLOOR_OFF;
        p.y = 7300.0f, p.z = 12960.0f;  /* on the spikes at the foot of the shaft */
        for (int f = 0; f < 60 * 4 && p.dead_time <= 0.0f; f++) {
            const PlayerInput in = {.move = 1.0f, .jump_pressed = f == 40, .jump_held = f >= 40 && f < 80,
                                    .climb = f >= 90 && f < 150 ? 1.0f : 0.0f};
            player_update(&p, &level, NULL, &in, DT);
        }
        if (spikes) assert(p.dead_time <= 0.0f && p.health < PLAYER_MAX_HEALTH && p.y > 7800.0f && p.z > 13200.0f);
        else assert(p.dead_time > 0.0f);
    }
    player_free(&p);
    level_free(&level);
    puts("Mine collision: one-sided floors, spikes hurt and the shaft floor leads on into the tunnel");
}

static void exported_mine(const char *directory) {
    static const int counts[CRATE_KINDS] = {54, 11, 15, 3, 0, 1, 3, 4, 0};
    static const uint32_t flags[CRATE_KINDS] = {
        CRATE_FIXED | CRATE_ROCK, CRATE_FIXED | CRATE_ROCK | CRATE_BEDROCK,
        CRATE_FIXED | CRATE_ROCK | CRATE_MACHINE_ONLY, CRATE_BARREL, CRATE_ROCK | CRATE_MACHINE_ONLY,
        CRATE_FIXED | CRATE_ROCK, CRATE_FIXED | CRATE_ROCK, CRATE_FIXED | CRATE_ROCK, CRATE_CARRIED
    };
    static Crates crates;
    Character model = {0};
    char path[1024], error[256];
    int total = 0;
    for (int kind = 0; kind < CRATE_KINDS; kind++) {
        snprintf(path, sizeof(path), "%s/crates%d.bin", directory, kind);
        assert(character_load(&model, path, error, sizeof(error)) == 0);
        assert((kind == 0 ? crates_init(&crates, &model) : crates_add_kind(&crates, &model)) == kind);
        assert(crates.count - total == counts[kind]);
        assert(crates.kinds[kind].flags == flags[kind]);
        assert(model.section_count == 1 && model.sections[0].diffuse >= 0);
        assert(model.vertex_count > 0 && model.index_count > 0);
        crates_stage_blast(&crates, kind, kind);
        assert(crates.kinds[kind].blast_damage == (kind == 3 ? 6 : 0));
        assert(crates.kinds[kind].touch == 0);
        for (int index = total; index < crates.count; index++) {
            assert(crates.c[index].kind == kind && crates.c[index].alive);
            assert(crates.c[index].health == (kind == 3 ? 4 : 40));
            if (index > total) assert(crates.c[index].y >= crates.c[index - 1].y);
        }
        total = crates.count;
        character_free(&model);
    }
    assert(crates.count == 91 && crates.box_count == 86);  /* the five background Gm23_25 rocks block nothing */
    snprintf(path, sizeof(path), "%s/items.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    Items items = {0};
    assert(items_init(&items, &model) == 0 && items.count - items.placed_one_ups == 5);
    for (int index = 0; index < 5; index++) assert(items.it[index].heal == 2);
    character_free(&model);
    puts("Mine object bank: 88 rocks (8 with Zk21 inside), 3 barrels, 5 standard health pickups");

    /* The route machines: each starts at its trigger, crushes the rocks and barrels on the plane in its path
       (the background Gm23_25 rocks at x -442/-682 stay) and kills Beck on contact. */
    static MineMachines machines;
    Player player;
    Level level = {.segments = flat, .segment_count = 1, .spawn_count = 1};
    player_init(&player, &level, NULL, 0);
    crates_attach(&crates, &player.grid);
    mine_machines_init(&machines);
    player.y = 31500, player.z = 576, player.demo = 1;
    mine_machines_update(&machines, &player, &crates, &player.grid, NULL, DT);
    assert(machines.state[MINE_GM23] == MINE_MOVE && machines.state[MINE_GM25] == MINE_WAIT);
    player.y = 23781, player.z = 2368;
    for (int f = 0; f < 60 * 61; f++) mine_machines_update(&machines, &player, &crates, &player.grid, NULL, DT);
    assert(machines.state[MINE_GM23] == MINE_DONE && machines.state[MINE_GM25] == MINE_DONE);
    assert(fabsf(mine_machine_y(&machines, MINE_GM23) - 40400.0f) < 1.0f && !mine_machine_present(&machines, MINE_GM25));
    int broken = 0, background = 0, lit = 0;
    for (int index = 0; index < crates.count; index++) {
        const Crate *c = &crates.c[index];
        if (c->kind == 2 && c->x == 0.0f) broken += !c->alive;
        if (c->kind == 2 && c->x != 0.0f) background += c->alive;
        if (c->kind == 0 && c->y > 30400 && c->y < 38000) assert(!c->alive);
        if (c->kind == 3) lit += c->fuse > 0.0f;
    }
    assert(broken == 10 && background == 5 && lit == 3);
    mine_machines_reset(&machines);
    player.demo = 0;
    player.y = 31700, player.z = 576;
    for (int f = 0; f < 60 * 5 && player.health == PLAYER_MAX_HEALTH; f++)
        mine_machines_update(&machines, &player, NULL, NULL, NULL, DT);
    assert(player.dead_time <= 0.0f && player.health == PLAYER_MAX_HEALTH - MINE_MACHINE_DAMAGE && player.vy > 0.0f);
    assert(machines.t[MINE_GM23] > 3.0f && machines.t[MINE_GM23] < 4.2f);
    player_free(&player);
    {  /* PlDistanceCameraShake: within 960 of a running (or waiting) machine, +-10 around the camera */
        static MineMachines shaking;
        Player beck;
        player_init(&beck, &level, NULL, 0);
        mine_machines_init(&shaking);
        beck.y = 29600, beck.z = 576;  /* 400 from the waiting last Gm23 */
        float lo = 0, hi = 0;
        for (int f = 0; f < 60; f++) {
            mine_machines_update(&shaking, &beck, NULL, NULL, NULL, DT);
            Camera cam = {0};
            mine_machines_camera(&shaking, &cam);
            lo = fminf(lo, fminf(cam.pos[1], cam.pos[2]));
            hi = fmaxf(hi, fmaxf(cam.pos[1], cam.pos[2]));
        }
        assert(shaking.shake == 1.0f && hi - lo > 4.0f && lo >= -10.0f && hi <= 10.0f);
        beck.y = 28000;
        for (int f = 0; f < 15; f++) mine_machines_update(&shaking, &beck, NULL, NULL, NULL, DT);
        Camera cam = {0};
        mine_machines_camera(&shaking, &cam);
        assert(shaking.shake == 0.0f && cam.pos[1] == 0.0f && cam.pos[2] == 0.0f);
        player_free(&beck);
    }
    puts("Mine machines: the Gm25 and the last Gm23 crush the route rocks and hurt Beck on contact");
    {  /* Battalion's help (Military Base cleared): his main gun stops the last drill short of the wall, the second
          shot breaks the four Gm24 rocks ahead of Beck */
        static MineMachines helped;
        static MineBattalion bat;
        Player beck;
        int rocks = 0;
        crates_reset(&crates);
        player_init(&beck, &level, NULL, 0);
        crates_attach(&crates, &beck.grid);
        mine_machines_init(&helped);
        mine_battalion_reset(&bat, &helped, 1);
        assert(helped.help && !mine_patrol_present(&helped, MINE_PATROL_GONE) && mine_patrol_present(&helped, 0));
        for (int index = 0; index < crates.count; index++) {
            const Crate *c = &crates.c[index];
            rocks += c->alive && fabsf(c->x) <= 50.0f && (fabsf(c->y - 38502.5f) < 1.0f || fabsf(c->y - 38711.0f) < 1.0f);
        }
        assert(rocks == 4);
        beck.y = 31500, beck.z = 576, beck.demo = 1;
        mine_machines_update(&helped, &beck, &crates, &beck.grid, NULL, DT);
        mine_battalion_update(&bat, &beck, &helped, &crates, &beck.grid, NULL, NULL, DT);
        assert(helped.state[MINE_GM23] == MINE_MOVE && bat.step1 == MBAT1_MOVE && bat.piles);
        beck.y = 39500;
        for (int f = 0; f < 60 * 40; f++) {
            mine_machines_update(&helped, &beck, &crates, &beck.grid, NULL, DT);
            mine_battalion_update(&bat, &beck, &helped, &crates, &beck.grid, NULL, NULL, DT);
        }
        assert(bat.step1 == MBAT1_GONE && !bat.piles && helped.last_stop && helped.state[MINE_GM23] == MINE_DONE);
        assert(mine_machine_y(&helped, MINE_GM23) < 37145.0f);
        for (int index = 0; index < crates.count; index++) {
            const Crate *c = &crates.c[index];
            rocks -= !c->alive && fabsf(c->x) <= 50.0f &&
                     (fabsf(c->y - 38502.5f) < 1.0f || fabsf(c->y - 38711.0f) < 1.0f);
        }
        assert(rocks == 0);
        player_respawn(&beck, &level, 0);
        player_update(&beck, &level, NULL, &(PlayerInput){0}, DT);
        crates_update(&crates, &beck, &level, DT);
        mine_machines_checkpoint(&helped, &beck);
        mine_battalion_update(&bat, &beck, &helped, &crates, &beck.grid, NULL, NULL, DT);
        assert(helped.last_stop && helped.state[MINE_GM23] == MINE_DONE);
        for (int index = 0; index < crates.count; index++)
            assert(!crate_mine_gate_rock(&crates.c[index], &crates.kinds[crates.c[index].kind]) ||
                   !crates.c[index].alive);
        player_free(&beck);
        puts("Mine Battalion: the main gun stops the last drill and breaks the four rocks ahead");
    }
    {  /* Gm23_Move at the foot of the ladder: drill 0 chews the riprap tunnel under it open, bedrock stays */
        static MineMachines patrols;
        Player beck;
        int before = 0, bedrock = 0;
        crates_reset(&crates);
        player_init(&beck, &level, NULL, 0);
        crates_attach(&crates, &beck.grid);
        mine_machines_init(&patrols);
        for (int index = 0; index < crates.count; index++)
            bedrock += crates.c[index].alive && (crates.kinds[crates.c[index].kind].flags & CRATE_BEDROCK);
        beck.y = 22559, beck.z = 9600, beck.demo = 1;
        mine_machines_update(&patrols, &beck, &crates, &beck.grid, NULL, DT);
        assert(patrols.patrols_on);
        for (int index = 0; index < crates.count; index++) {
            const Crate *c = &crates.c[index];
            before += c->alive && c->kind == 0 && c->y > 21900 && c->y < 24200 && c->z > 9000 && c->z < 9500;
        }
        assert(before > 0);
        for (int f = 0; f < 60 * 9 / 2; f++) mine_machines_update(&patrols, &beck, &crates, &beck.grid, NULL, DT);
        for (int index = 0; index < crates.count; index++) {
            const Crate *c = &crates.c[index];
            if (c->kind == 0 && c->y > 21900 && c->y < 24200 && c->z > 9000 && c->z < 9500) assert(!c->alive);
            bedrock -= c->alive && (crates.kinds[c->kind].flags & CRATE_BEDROCK);
        }
        assert(bedrock == 0);
        int facing, moving;
        assert(fabsf(mine_patrol_y(&patrols, 0, &facing, &moving) - 21552.0f) < 1.0f && facing > 0 && !moving);
        player_free(&beck);
        printf("Mine patrol drills: drill 0 breaks the %d riprap rocks under the ladder, never bedrock\n", before);
    }
    mine_enemies(directory, &crates);
    mine_collision(directory);
}

static void conveyor_stack(void) {
    for (int direction = -1; direction <= 1; direction += 2)
        for (int rate = 30; rate <= 120; rate *= 2) {
            const float height = TOP - BOTTOM;
            const float positions[2][3] = {{0, 0, -BOTTOM}, {0, 0, -BOTTOM + height}};
            Player player;
            Level level;
            static Crates crates;
            fixture(&player, &level, &crates, positions, 2, 0);
            LevelMoveFloor belt = {{-1000, -100, 1000, 0}, direction * 200.0f};
            level.move_floors = &belt;
            level.move_floor_count = 1;
            player.z = height * 2;
            player.grounded = 1;
            for (int frame = 0; frame < rate; frame++) crates_update(&crates, &player, &level, 1.0f / rate);
            assert(fabsf(crates.c[0].y - direction * 200) < .1f);
            assert(fabsf(crates.c[1].y - crates.c[0].y) < .1f);
            assert(fabsf(player.y - crates.c[1].y) < .1f);
            assert(crates.c[0].grounded && crates.c[1].grounded && player.health == PLAYER_MAX_HEALTH);
            player_free(&player);
        }
}

static void fallen_crates(void) {
    const float position[1][3] = {{0, 0, -1000}};
    Player player;
    Level level;
    static Crates crates;
    fixture(&player, &level, &crates, position, 1, 500);
    const LevelVolume hazard = {VOLUME_KILL, {-200, -1200, 200, -900}};
    level.volumes = &hazard;
    level.volume_count = 1;
    crates_update(&crates, &player, &level, DT);
    assert(!crates.c[0].alive && crates.box_count == 0);
    player_free(&player);
}

/* Oil Platform: crates on scenery behind the plane have no collision under them, but must not fall. */
static void background_crates(void) {
    const float positions[2][3] = {{1345, 0, 0}, {0, 0, 0}};
    Player player;
    Level level;
    static Crates crates;
    fixture(&player, &level, &crates, positions, 2, 500);
    const LevelVolume pit = {VOLUME_FALL_OUT, {-200, -1200, 200, -500}};
    level.volumes = &pit;
    level.volume_count = 1;
    int breaks = 0;
    for (int i = 0; i < 120; i++) {
        crates_update(&crates, &player, &level, DT);
        breaks += crates.event_count;
    }
    assert(crates.c[0].alive && crates.c[0].z == 0 && !crates.c[1].alive && breaks == 1);
    player_free(&player);
}

static void wood_crate_volume(void) {
    const Player listener = {.y = 1200, .z = 1700};
    CrateEvent event = {.pos = {1347, 70820, 1773}};  /* Oil Platform entry: crates at Pyrogen's arena */
    assert(crate_wood_volume(&event, &listener) == 0.0f);
    event.pos[0] = 0;
    event.pos[1] = listener.y + 2200;
    event.pos[2] = listener.z + 64;
    assert(fabsf(crate_wood_volume(&event, &listener) - 0.5f) < 1e-5f);
    event.pos[1] = listener.y + 100;
    assert(crate_wood_volume(&event, &listener) == 1.0f);
}

int main(int argc, char **argv) {
    wood_crate_volume();
    if (argc == 3 && !strcmp(argv[1], "--mine")) {
        exported_mine(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--prison")) {
        prison_monitor_pages();
        prison_enemies(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--wwb-ledge")) {
        water_works_seismic_ledge(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--wwb-cctv")) {
        water_works_cctv(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--colo")) {
        colosseum_objects(argv[2]);
        return 0;
    }
    solid();
    shots();
    piercing_shots();
    ricochet_shots();
    stack();
    encroach();
    reset();
    kinds();
    explosives();
    rock_permissions();
    descriptor_v2();
    conveyor_stack();
    fallen_crates();
    background_crates();
    if (argc > 1) exported(argv[1]);
    puts("crate tests passed");
    return 0;
}
