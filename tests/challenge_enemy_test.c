/* EX challenge 1 on its real stage: MN9Zk08Pawn's StateStay / SearchPlayer / bWild behaviour and the Item_Speed
   pickups. challenge_enemy_test <stages dir> <zk07.bin> <zk08.bin> */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "enemy.h"
#include "items.h"
#include "stage_package.h"

#define DT (1.0f / 60.0f)

static void run(Enemies *s, Player *p, const Level *lv, float seconds) {
    for (float t = 0.0f; t < seconds; t += DT) enemies_update(s, p, lv, &p->grid, DT);
}

/* The Zk32 head's world-space centre as skinned (its CHAR_FORM(head) sections). */
static int head_centre(const Enemies *s, const Enemy *e, float out[3]) {
    const Character *c = s->models[e->type];
    const uint32_t form = enemy_body(e) & CHAR_FORM_MASK;
    static float skin[128][12];
    float model[12];
    enemy_model(s, e, model);
    enemy_pose(s, e, skin);
    double sum[3] = {0, 0, 0};
    int n = 0;
    for (uint32_t i = 0; i < c->section_count; i++) {
        const CharSection *sec = &c->sections[i];
        if (!form || (sec->flags & CHAR_FORM_MASK) != form) continue;
        for (uint32_t v = sec->vertex_first; v < sec->vertex_end; v++, n++) {
            const CharVertex *cv = &c->vertices[v];
            const float *m = skin[cv->bone[0]];
            float p[3];
            for (int k = 0; k < 3; k++) p[k] = cv->pos[0] * m[k] + cv->pos[1] * m[3 + k] + cv->pos[2] * m[6 + k] + m[9 + k];
            for (int k = 0; k < 3; k++)
                sum[k] += p[0] * model[k] + p[1] * model[3 + k] + p[2] * model[6 + k] + model[9 + k];
        }
    }
    for (int k = 0; k < 3; k++) out[k] = n ? (float)(sum[k] / n) : 0.0f;
    return n;
}

/* MN9Zk32Head StateBreakOff then StateDisappear: throw, drop and fade, independent of the body going inactive. */
static void zk32_head(const char *path, const Level *level, float y, float z) {
    static Character zk32;
    char error[256];
    assert(character_load(&zk32, path, error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK32] = &zk32};
    const EnemyPlacement placed = {"zk32", {level->plane_x, y, z}, -1, 0, {0, 0}, 0};
    static Enemies s;
    enemies_init_stage(&s, level, models, &placed, 1);
    assert(s.count == 1 && s.e[0].head >= 1);
    Player p;
    player_init(&p, level, NULL, 0);
    p.y = y + 1000.0f;  /* in the active range, outside its SearchBox */
    p.z = z - 64.0f;
    p.unlimited_life = 1;
    run(&s, &p, level, 0.5f);
    Enemy *e = &s.e[0];
    float before[3], top[3], late[3];
    assert(head_centre(&s, e, before) > 0);
    enemy_weaken(&s, 0);
    enemies_update(&s, &p, level, &p.grid, DT);
    assert(!e->head && e->head_debris >= 1);
    /* The weakened statue uses PickupXel_Stock for both the body pulse and the particles. */
    const Enemy stock = {.type = ENEMY_ZK07, .state = EST_WEAK, .weak_time = e->weak_time};
    float tint[3], stock_tint[3];
    enemy_tint(e, tint);
    enemy_tint(&stock, stock_tint);
    for (int k = 0; k < 3; k++) assert(fabsf(tint[k] - stock_tint[k]) < 0.001f);
    enemy_weaken_effect_color(ENEMY_ZK32, tint);
    assert(tint[0] == 0.0f && fabsf(tint[1] - 0.518f) < 0.001f && tint[2] == 1.0f);
    run(&s, &p, level, 0.2f);
    assert(head_centre(&s, e, top) > 0);
    assert(top[2] > before[2] + 60.0f && fabsf(top[1] - before[1]) > 30.0f);
    run(&s, &p, level, 0.7f);
    assert(e->head_debris && head_centre(&s, e, late) > 0 && late[2] < top[2] - 50.0f);
    assert(enemy_head_opacity(e) > 0.65f && enemy_head_opacity(e) < 0.75f);
    p.y = y + 10000.0f;
    run(&s, &p, level, 0.5f);
    assert(!e->active && e->head_debris && enemy_head_opacity(e) > 0.15f && enemy_head_opacity(e) < 0.25f);
    run(&s, &p, level, 0.25f);
    assert(!e->head_debris && !(enemy_body(e) & CHAR_FORM_MASK));
    character_free(&zk32);
}

/* A walker thrown upwards under a solid ceiling stops at it instead of rising through (Oil: Zk12 / Zk11 jumps). */
static void walker_ceiling(const Level *level, const Character *const models[ENEMY_TYPES], const EnemyPlacement *placed,
                           int count, int k) {
    static Enemies s;
    enemies_init_stage(&s, level, models, placed, count);
    Level roofed = *level;
    const Enemy *e = &s.e[k];
    float box[4];
    enemy_collision_box(e, box);
    const float roof = box[3] + 100.0f;
    float (*segments)[4] = malloc((level->segment_count + 1) * sizeof(*segments));
    memcpy(segments, level->segments, level->segment_count * sizeof(*segments));
    segments[level->segment_count][0] = e->y - 200.0f;
    segments[level->segment_count][1] = roof;
    segments[level->segment_count][2] = e->y + 200.0f;
    segments[level->segment_count][3] = roof;
    roofed.segments = (const float (*)[4])segments;
    roofed.segment_count++;
    roofed.segment_through = NULL;
    Player p;
    player_init(&p, &roofed, NULL, 0);
    p.unlimited_life = 1;
    p.y = e->y + 1450.0f;  /* outside SearchBox, inside ACTIVE_RANGE */
    p.z = e->z - 64.0f;
    enemies_init_stage(&s, &roofed, models, placed, count);
    Enemy *w = &s.e[k];
    w->vz = 1400.0f;
    w->grounded = 0;
    float top = -1e30f;
    for (int frame = 0; frame < 30; frame++) {
        enemies_update(&s, &p, &roofed, &p.grid, DT);
        enemy_collision_box(w, box);
        top = fmaxf(top, box[3]);
    }
    printf("walker under roof %.0f: head peaked %.0f\n", roof, top);
    assert(top <= roof + 0.5f && top > roof - 20.0f);
    player_free(&p);
    free(segments);
}

int main(int argc, char **argv) {
    assert(argc >= 4);
    char path[1024], error[256];
    static Level level;
    snprintf(path, sizeof(path), "%s/ch01/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    int count = 0;
    snprintf(path, sizeof(path), "%s/ch01/enemies.bin", argv[1]);
    EnemyPlacement *placed = stage_enemies_load(path, &count);  /* none: the level file places them */
    static Character zk07, zk08;
    assert(character_load(&zk07, argv[2], error, sizeof(error)) == 0);
    assert(character_load(&zk08, argv[3], error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK07] = &zk07, [ENEMY_ZK08] = &zk08};
    static Enemies s;
    enemies_init_stage(&s, &level, models, placed, count);
    int n07 = 0, n08 = 0, k = -1;
    for (int i = 0; i < s.count; i++) {
        n07 += s.e[i].type == ENEMY_ZK07;
        if (s.e[i].type == ENEMY_ZK08 && k < 0) k = i;
        n08 += s.e[i].type == ENEMY_ZK08;
    }
    printf("zk07 %d, zk08 %d\n", n07, n08);
    assert(n07 == 4 && n08 == 5);
    /* Ray's City layout replaces the level's Zk07 / Zk08 instead of adding to them. */
    const EnemyPlacement ray = {"zk08", {0, s.e[0].spawn_y + 64.0f, s.e[0].spawn_z}, -1, 0, {0, 0}, 0};
    enemies_init_layout(&s, &level, models, &ray, 1);
    assert(s.count == 1 && s.e[0].type == ENEMY_ZK08 && s.e[0].spawn_facing == -1);
    enemies_init_stage(&s, &level, models, placed, count);
    if (argc >= 5) zk32_head(argv[4], &level, s.e[k].spawn_y, s.e[k].spawn_z);
    walker_ceiling(&level, models, placed, count, k);

    Player player;
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;
    Enemy *e = &s.e[k];

    /* StateStay: Beck outside SearchBox (1400 along the stage) leaves it standing. */
    player.y = e->y + 1450.0f;  /* outside SearchBox, inside ACTIVE_RANGE */
    player.z = e->z - 64.0f;
    run(&s, &player, &level, 1.0f);
    assert(e->state == EST_IDLE && fabsf(e->y - e->spawn_y) < 1.0f && !e->wild);

    /* In SearchBox but well above ChangeWildBox: it patrols without going wild. */
    player.y = e->y + (float)e->facing * 1000.0f;
    player.z = e->z + 300.0f;
    run(&s, &player, &level, 0.5f);
    assert(e->state != EST_IDLE && !e->wild);

    /* Right ahead at its height: StateChangeWild, still for ChangeWildTime, then running wild for good. */
    player.y = e->y + (float)e->facing * 120.0f;
    player.z = e->z - 64.0f;
    run(&s, &player, &level, DT * 2.0f);
    assert(e->state == EST_HERALD && e->wild && e->anim == EA_HERALD && e->vy == 0.0f);
    const float herald_y = e->y;
    run(&s, &player, &level, 0.9f);
    /* The herald played out; Run_Wildy in place for the rest of ChangeWildTime. */
    assert(e->state == EST_HERALD && fabsf(e->y - herald_y) < 1.0f && e->anim == EA_WILD);
    player.y = e->y + 1450.0f;  /* outside SearchBox, inside ACTIVE_RANGE */
    run(&s, &player, &level, 0.2f);
    assert(e->state == EST_IDLE && e->anim == EA_WILD);  /* StateStay waits for SearchPlayer, still revving */
    player.y = e->y + (float)e->facing * 900.0f;
    player.z = e->z + 300.0f;
    run(&s, &player, &level, 0.1f);
    assert(e->state == EST_WILD);
    run(&s, &player, &level, 4.0f);
    assert(e->wild && (e->state == EST_WILD || e->state == EST_IDLE || e->state == EST_FALL));

    /* A hit makes another one wild: StateDamage, then StateChangeWild. */
    int other = -1;
    for (int i = k + 1; i < s.count && other < 0; i++)
        if (s.e[i].type == ENEMY_ZK08 && s.e[i].alive && !s.e[i].wild) other = i;
    assert(other >= 0);
    enemy_damage(&s, other, 1, 1, 0);
    assert(s.e[other].wild && s.e[other].state == EST_DAMAGE);

    /* Item_Speed (the three in CH_SINGLE_01): StartResorptionEffect(1, ItemToGive1 30). */
    static Character items_char;
    snprintf(path, sizeof(path), "%s/ch01/items.bin", argv[1]);
    assert(character_load(&items_char, path, error, sizeof(error)) == 0);
    static Items items;
    assert(items_init(&items, &items_char) == 0);
    int speed = -1, speeds = 0;
    for (int i = 0; i < items.count; i++)
        if (items.it[i].body == ITEM_BODY_SPEED) speeds++, speed = speed < 0 ? i : speed;
    printf("items %d, speed %d\n", items.count, speeds);
    assert(speeds == 3 && items.it[speed].heal == 30);
    assert(items_char.body_flags & ITEM_BODY_SPEED);
    player.dead_time = 0.0f;
    player.y = items.it[speed].pos[1];
    player.z = items.it[speed].pos[2] - 20.0f;
    const int health = player.health;
    items_update(&items, &player, DT);
    assert(items.it[speed].taken && fabsf(player.xel_time[ACXEL_SPEED] - 30.0f) < 1e-3f && player.health == health);

    character_free(&items_char);
    /* The bridge over the third Item_Speed is eight 64-wide jump-through pieces (17664..18176, top 2304): Down + Jump
       drops through anywhere clear of the solid columns, seams included; at a column it is a normal jump. */
    int drops = 0, tries = 0;
    for (float y = 17664.0f + 24.0f; y <= 18176.0f - 24.0f; y += 8.0f, tries++) {
        Player bridge;
        player_init(&bridge, &level, NULL, 0);
        bridge.unlimited_life = 1;
        bridge.y = y;
        bridge.z = 2304.0f;
        for (int frame = 0; frame < 10; frame++) player_update(&bridge, &level, NULL, &(PlayerInput){0}, DT);
        assert(bridge.grounded && fabsf(bridge.z - 2304.0f) < 1.0f);
        player_update(&bridge, &level, NULL, &(PlayerInput){.climb = -1, .jump_pressed = 1, .jump_held = 1}, DT);
        for (int frame = 0; frame < 30; frame++) player_update(&bridge, &level, NULL, &(PlayerInput){.climb = -1}, DT);
        drops += bridge.z < 2200.0f;
    }
    printf("bridge drops %d of %d\n", drops, tries);
    assert(drops == tries);
    character_free(&zk07);
    character_free(&zk08);
    level_free(&level);
    free(placed);
    puts("challenge enemies ok");
    return 0;
}
