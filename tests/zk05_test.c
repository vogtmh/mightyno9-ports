/* Dust Boxer (MN9Zk05Pawn) and its trash (MN9Shell_Zk05Trash) on a flat floor, with the exported zk05.bin. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "enemy.h"

#define DT (1.0f / 60.0f)

static const float floor_seg[][4] = {{-3000, 0, 3000, 0}};
static Character model;

static void fixture(Player *p, Level *lv, Enemies *s, float beck_y) {
    *lv = (Level){0};
    lv->segments = floor_seg;
    lv->segment_count = 1;
    lv->spawn_count = 1;
    lv->spawns[0][1] = beck_y;
    lv->spawns[0][2] = 64;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
    const Character *models[ENEMY_TYPES] = {NULL, NULL, &model};
    enemies_init(s, lv, models);
    /* One Dust Boxer at y 0, its Location 50 above the floor: AdjustSet puts it down. */
    s->count = 1;
    s->e[0].spawn_y = 0;
    s->e[0].spawn_z = 76 + 50;
    s->e[0].spawn_facing = -1;
    enemies_reset(s);
}

static int has(const Enemies *s, int type) {
    for (int i = 0; i < s->event_count; i++)
        if (s->events[i].type == type) return 1;
    return 0;
}

static void step(Player *p, const Level *lv, Enemies *s) {
    const PlayerInput in = {0};
    player_update(p, lv, NULL, &in, DT);
    enemies_update(s, p, lv, &p->grid, DT);
}

/* Stay 0.5 s, Generate 0.5 s, lid + AttackHerald, Attack: trash at 'Fire', released after 0.1 s at
   RandInitialVelocity * FaceLR; it lands and, with bIsHoming[0] off on Normal, hops back and forth with MoveSpeed
   (CalcMoveVec reverses MoveVec after each landing) wherever Beck is, until ExplosionTime. */
static void throw_and_hit(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -500);
    float lid = -1, spawn = -1, release = -1, land = -1;
    int hopped = 0, exploded = 0;
    for (int f = 0; f < 600 && !exploded; f++) {
        step(&p, &lv, &s);
        const float t = (f + 1) * DT;
        const EnemyTrash *tr = &s.trash[0];
        if (f == 0) assert(fabsf(s.e[0].z - 76) < 0.01f);
        if (has(&s, EEV_LID) && lid < 0) lid = t;
        if (has(&s, EEV_TRASH_SPAWN) && spawn < 0) {
            spawn = t;
            assert(tr->state == TRASH_HELD && tr->pos[2] > 76);
        }
        if (release < 0 && tr->active && tr->state == TRASH_MOVE) {
            release = t;
            assert(tr->vy < 0 && tr->vy >= -600 && tr->vz > 1300);
            p.y = 800;  /* Beck gets behind it: only Hard and Hyper would turn it round */
        }
        if (land < 0 && tr->active && tr->state == TRASH_LAND) land = t;
        if (land > 0 && tr->active && tr->state == TRASH_MOVE && !tr->hit_world && tr->vz > 250 && tr->vz < 1000) {
            /* First frame after CalcMoveVec following StartJump: (Normal(V - (V.N) N) + N) * MoveSpeed. */
            assert(fabsf(tr->vy - (hopped & 1 ? 300 : -300)) < 1 && tr->vz < 300);
            hopped++;
        }
        exploded = has(&s, EEV_TRASH_EXPLODE);
    }
    printf("lid %.2f spawn %.2f release %.2f land %.2f health %d\n", lid, spawn, release, land, p.health);
    assert(lid > 0.99f && lid < 1.05f);
    assert(spawn - lid > 0.4f && spawn - lid < 0.45f);   /* Zk05_AttackHerald 0.417 s */
    assert(release - spawn > 0.09f && release - spawn < 0.12f);
    assert(land > release && hopped >= 2 && exploded);
    player_free(&p);
}

/* Beck close in front: the throw comes down on him instead of flying over. */
static void close_throw(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -200);
    float land_y = 1e9f;
    for (int f = 0; f < 300 && p.health == PLAYER_MAX_HEALTH; f++) {
        step(&p, &lv, &s);
        if (land_y > 1e8f && s.trash[0].active && s.trash[0].state == TRASH_LAND) land_y = s.trash[0].pos[1];
    }
    printf("close throw: health %d, landed %.0f (Beck %.0f)\n", p.health, land_y, p.y);
    assert(p.health == PLAYER_MAX_HEALTH - 2 && (land_y > 1e8f || fabsf(land_y - p.y) < 60));
    player_free(&p);
}

/* Beck behind it: StateStay's IsPlayerBack (doubled box) turns it via Reversal / ReversalRev. */
static void turn(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, 1200);
    int f = 0;
    for (; f < 120 && s.e[0].facing < 0; f++) step(&p, &lv, &s);
    assert(s.e[0].facing > 0 && s.e[0].state == EST_TURN && enemy_mirrored(&s.e[0]) == 0);
    for (; f < 240 && s.e[0].state == EST_TURN; f++) step(&p, &lv, &s);
    assert(s.e[0].state == EST_IDLE);  /* out of the normal box: it stays */
    player_free(&p);
}

/* No StateWeaken: weakened, it keeps throwing every WeakenSpanSpawnChildPawnTime; a dash absorbs it. Shots hit
   the trash (bProjTarget) and blow it up; a restart removes it. */
static void weak_and_shots(void) {
    Player p; Level lv; static Enemies s;
    fixture(&p, &lv, &s, -500);
    s.e[0].health = 30;
    p.shots[0] = (Shot){.active = 1, .pos = {0, -300, 120}, .speed = 2000, .life = 1, .dir = 1};
    int weakened = 0;
    float t = 0, first = -1, second = -1;
    for (int f = 0; f < 60 * 8; f++, t += DT) {
        step(&p, &lv, &s);
        weakened |= has(&s, EEV_WEAKEN);
        if (has(&s, EEV_LID) && first < 0) first = t;
        if (s.trash[0].active && s.trash[0].state == TRASH_MOVE && s.trash[0].pos[1] < -150) break;
    }
    assert(weakened && enemy_weakened(&s.e[0]) && s.e[0].alive && first > 0);
    /* Shoot the flying trash. */
    const EnemyTrash *tr = &s.trash[0];
    p.shots[0] = (Shot){.active = 1, .pos = {0, tr->pos[1] - 60, tr->pos[2]}, .speed = 2000, .life = 1, .dir = 1};
    PlayerInput in = {0};
    player_update(&p, &lv, NULL, &in, DT);
    enemies_update(&s, &p, &lv, &p.grid, DT);
    t += DT;
    assert(has(&s, EEV_TRASH_EXPLODE) && !s.trash[0].active && !p.shots[0].active);
    for (int f = 0; f < 60 * 6 && second < 0; f++, t += DT) {
        step(&p, &lv, &s);
        if (has(&s, EEV_LID)) second = t;
    }
    /* Herald + Attack (1.4 s) + WeakenSpanSpawnChildPawnTime 2.5 s. */
    printf("weak throws %.2f s apart\n", second - first);
    assert(second - first > 3.8f && second - first < 4.0f);
    /* Respawn wipes any trash. */
    for (int f = 0; f < 120 && !s.trash[0].active; f++) step(&p, &lv, &s);
    player_respawn(&p, &lv, 0);
    step(&p, &lv, &s);
    assert(!s.trash[0].active && s.e[0].alive && !s.e[0].weak);
    player_free(&p);
}

int main(int argc, char **argv) {
    char error[256];
    if (argc < 2 || character_load(&model, argv[1], error, sizeof(error)) != 0) {
        fprintf(stderr, "usage: zk05_test zk05.bin (%s)\n", argc < 2 ? "no file" : error);
        return 1;
    }
    throw_and_hit();
    close_throw();
    turn();
    weak_and_shots();
    /* PickupXel_Power: a weakened Dust Boxer turns red, its weaken particles too; the photon glow is red. */
    Enemy e = {.type = ENEMY_ZK05, .alive = 1, .weak = 1, .weak_time = 0.3f};
    float c[3];
    enemy_tint(&e, c);
    assert(c[0] > 0.89f && c[1] < c[0] && c[2] < c[0]);
    enemy_weaken_effect_color(ENEMY_ZK05, c);
    assert(c[0] == 1.0f && c[1] == 0.0f && c[2] == 0.0f);
    assert(model.sections[0].photon[0] > 0.0f && model.sections[0].photon[2] == 0.0f);
    character_free(&model);
    puts("zk05 ok");
    return 0;
}
