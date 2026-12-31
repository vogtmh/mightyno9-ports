/* Zk52 regression on the real Ray stage: zk52_test <stages/ray dir>. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "enemy_fx.h"
#include "stage_package.h"

#define HZ 64
#define DT (1.0f / HZ)  /* Exact binary steps at the 1 s and 0.5 s boundaries. */
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static Level level;
static Character model;
static Enemies enemies;
static Player beck;

static void frame(void) {
    enemies_update(&enemies, &beck, &level, &beck.grid, DT);
}

static void place_beck(float y, float center_z) {
    beck.y = beck.previous_y = y;
    beck.z = beck.previous_z = center_z - 64.0f;
}

static int clip(const char *name) {
    const int id = character_clip(&model, name);
    assert(id >= 0);
    return id;
}

static int events(int type) {
    int count = 0;
    for (int i = 0; i < enemies.event_count; i++) {
        if (enemies.events[i].type != type) continue;
        assert(enemies.events[i].enemy == 0);
        count++;
    }
    return count;
}

static EnemyEvent only_event(int type) {
    assert(events(type) == 1);
    for (int i = 0; i < enemies.event_count; i++)
        if (enemies.events[i].type == type) return enemies.events[i];
    abort();
}

static void check_floor(const Enemy *dog, int wire) {
    const float floor = collide_down(&beck.grid, &level, dog->y, dog->z, dog->z - 128.0f);
    assert(COLLIDE_HIT_GROUND(floor));
    assert(level_wire_floor_at(&level, dog->y, floor) == wire);
}

static const Enemy *start_dog(const EnemyPlacement *all, int count, float y) {
    const EnemyPlacement *placement = NULL;
    for (int i = 0; i < count; i++) {
        if (strcmp(all[i].type, "zk52") || fabsf(all[i].pos[1] - y) > 0.5f) continue;
        assert(!placement);
        placement = &all[i];
    }
    assert(placement);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK52] = &model};
    enemies_init_stage(&enemies, &level, models, placement, 1);
    assert(enemies.count == 1 && enemies.e[0].type == ENEMY_ZK52);
    return &enemies.e[0];
}

static EnemyEvent check_sewer(const Enemy *dog, int wire) {
    const int up = clip("Zk52_JumpUp"), top = clip("Zk52_JumpTop"), down = clip("Zk52_JumpDown");
    const float hidden_z = dog->z;
    assert(hidden_z < dog->spawn_z);
    place_beck(dog->spawn_y - 200.0f, dog->spawn_z);
    frame();
    assert(dog->state == EST_GENERATE && !enemy_drawn(dog) && events(EEV_ZK52_BUBBLE) == 1);

    place_beck(dog->spawn_y, dog->spawn_z + 80.0f);
    frame();
    for (int i = 0; i < HZ; i++) {
        assert(dog->state == EST_HERALD && !enemy_drawn(dog) && dog->z == hidden_z);
        assert(events(EEV_ZK52_OUT) == 0);
        frame();
    }
    assert(dog->state == EST_WILD && enemy_drawn(dog) && dog->to.clip == up);
    assert(events(EEV_ZK52_BUBBLE_END) == 1 && events(EEV_ZK52_OUT) == 1);

    place_beck(dog->spawn_y - 200.0f, dog->spawn_z);
    frame();
    assert(dog->state == EST_WILD && dog->to.clip == top && dog->z > hidden_z);
    for (int i = 0; i < HZ && dog->state == EST_WILD; i++) {
        frame();
        assert(dog->to.clip == top);
    }
    assert(dog->state == EST_DROP);
    const float apex = dog->z;
    for (int i = 1; i * DT < 0.1f; i++) {
        frame();
        assert(dog->state == EST_DROP && dog->to.clip == top && dog->z < apex);
    }
    frame();
    assert(dog->state == EST_DROP && dog->to.clip == down);
    for (int i = 0; i < HZ && dog->state == EST_DROP; i++) frame();
    assert(dog->state == EST_APPEAR_END && dog->grounded);
    check_floor(dog, wire);
    const EnemyEvent land = only_event(EEV_ZK52_LAND);
    assert(!!(land.level & ZK52_EVENT_WIRE_FLOOR) == wire);
    return land;
}

/* Script notify times in Map16_Enemy_Lv10.Zk52_Motion, in clip seconds (not wall seconds). */
static const float chase_steps[] = {0.167f, 0.220f, 0.330f, 0.353f, 0.500f, 0.660f, 0.669f,
                                    0.830f, 0.835f, 1.000f, 1.125f, 1.165f, 1.253f, 1.315f};
static const float before_steps[] = {0.183f, 0.351f};
static const float behind_steps[] = {0.159f, 0.352f, 0.406f, 0.530f};

static int check_steps(float before, float after, const float *notifies, size_t count) {
    int expected = 0;
    for (size_t i = 0; i < count; i++) expected += before < notifies[i] && notifies[i] <= after;
    assert(events(EEV_ZK52_FOOTSTEP) == expected);
    for (int i = 0; i < enemies.event_count; i++)
        if (enemies.events[i].type == EEV_ZK52_FOOTSTEP)
            assert(!(enemies.events[i].level & ZK52_EVENT_WIRE_FLOOR));
    return expected;
}

static void check_turn_clip(const Enemy *dog, int turning, int facing, const float *notifies, size_t count) {
    assert(dog->to.clip == turning);
    float before = 0.0f;
    size_t steps = 0;
    for (int i = 0; i < HZ && dog->to.clip == turning; i++) {
        assert(dog->state == EST_TURN && dog->facing == facing && dog->anim_rate == 1.0f);
        steps += check_steps(before, dog->to.time, notifies, count);
        before = dog->to.time;
        frame();
    }
    assert(dog->to.clip != turning && steps == count);
}

static void settle_ground(const Enemy *dog) {
    assert(dog->state == EST_FALL);
    place_beck(dog->spawn_y - 650.0f, dog->spawn_z + 600.0f);
    for (int i = 0; i < HZ && dog->state == EST_FALL; i++) frame();
    assert(dog->state == EST_IDLE && dog->grounded && dog->facing == -1);
}

static void check_ground(const Enemy *dog) {
    const int stay = clip("Zk52_Stay"), chase = clip("Zk52_Chase");
    settle_ground(dog);

    place_beck(dog->spawn_y - 650.0f, dog->z);
    frame();
    assert(dog->state == EST_MOVE && dog->to.clip == chase);
    int steps = check_steps(0.0f, dog->to.time, chase_steps, COUNT(chase_steps));
    for (int i = 1; i <= 5 * HZ / 2 + 36; i++) {
        const float before = dog->to.time;
        frame();
        assert(dog->state == EST_MOVE && dog->to.clip == chase);
        if (i <= 5 * HZ / 2) assert(-dog->vy <= 100.5f);
        if (i == 5 * HZ / 2) assert(-dog->vy >= 95.0f);
        if (i == 5 * HZ / 2 + 1) assert(-dog->vy > 110.0f);
        steps += check_steps(before, dog->to.time, chase_steps, COUNT(chase_steps));
    }
    assert(-dog->vy > 600.0f && dog->spawn_y - dog->y > 140.0f && steps >= 2);

    place_beck(dog->y + 400.0f, dog->z);
    frame();
    assert(dog->state == EST_BRAKE);
    for (int i = 0; i < 2 * HZ && (dog->state == EST_BRAKE || dog->state == EST_IDLE); i++) frame();
    for (int i = 0; i < HZ; i++) {
        assert(dog->state == EST_TURN && dog->facing == -1 && dog->to.clip == stay);
        assert(events(EEV_ZK52_FOOTSTEP) == 0);
        frame();
    }
    check_turn_clip(dog, clip("Zk52_ReversalBefore"), -1, before_steps, COUNT(before_steps));
    check_turn_clip(dog, clip("Zk52_ReversalBehind"), 1, behind_steps, COUNT(behind_steps));
    assert(dog->state == EST_IDLE && dog->facing == 1);
}

static EnemyEvent check_wire_footstep(const Enemy *dog) {
    settle_ground(dog);
    check_floor(dog, 1);
    /* Turning in place keeps the first footfall on the same grate. */
    place_beck(dog->y + 400.0f, dog->z);
    for (int i = 0; i < 2 * HZ; i++) {
        frame();
        if (events(EEV_ZK52_FOOTSTEP)) break;
    }
    assert(dog->state == EST_TURN);
    const EnemyEvent step = only_event(EEV_ZK52_FOOTSTEP);
    assert(step.level == (ZK52_EVENT_WIRE_FLOOR | 3));
    return step;
}

static void check_audio_cue(const AudioBank *bank, EnemyEvent event, const char *name) {
    static Enemies playback;
    static const EffectLibrary no_effects;
    static EffectWorld world;
    static AudioMixer mixer;
    EnemyFx fx = {0};
    fx_world_init(&world, &no_effects);
    enemy_fx_init(&fx, &no_effects, bank);
    audio_init(&mixer, NULL);
    audio_cue_bank(&mixer, bank);
    playback.events[0] = event;
    playback.event_count = 1;
    enemy_fx_update(&fx, &world, &mixer, &playback);
    assert(mixer.head == 1 && mixer.queue[0].index == audio_find_cue(bank, name));
}

static void check_audio(const char *path, EnemyEvent normal_land, EnemyEvent wire_land, EnemyEvent wire_step) {
    AudioBank bank;
    char error[256];
    if (audio_load(&bank, path, error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        abort();
    }
    static const char *const normal_names[] = {
        "zk52_foot1", "zk52_foot2", "zk52_foot3", "zk52_foot4", "zk52_land", "zk52_down",
    };
    for (size_t i = 0; i < COUNT(normal_names); i++) {
        char wire_name[32];
        snprintf(wire_name, sizeof(wire_name), "%s_wire", normal_names[i]);
        const int normal = audio_find_cue(&bank, normal_names[i]), wire = audio_find_cue(&bank, wire_name);
        assert(normal >= 0 && wire >= 0 && bank.cues[normal].variant_count && bank.cues[wire].variant_count);
    }
    check_audio_cue(&bank, normal_land, "zk52_land");
    check_audio_cue(&bank, wire_land, "zk52_land_wire");
    check_audio_cue(&bank, wire_step, "zk52_foot3_wire");

    /* Model a legacy bank by exposing only the real non-wire cue. */
    const AudioBank legacy_land = {.cue_count = 1, .cues = &bank.cues[audio_find_cue(&bank, "zk52_land")]};
    const AudioBank legacy_step = {.cue_count = 1, .cues = &bank.cues[audio_find_cue(&bank, "zk52_foot3")]};
    check_audio_cue(&legacy_land, wire_land, "zk52_land");
    check_audio_cue(&legacy_step, wire_step, "zk52_foot3");
    audio_free(&bank);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    int count;
    snprintf(path, sizeof(path), "%s/enemies.bin", argv[1]);
    EnemyPlacement *all = stage_enemies_load(path, &count);
    assert(all);
    snprintf(path, sizeof(path), "%s/zk52.bin", argv[1]);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    player_init(&beck, &level, NULL, 0);

    const int refreshed = level.wire_floor_count && model.extra && model.extra_size >= 12 &&
                          !memcmp(model.extra, "MN9f", 4);
    if (refreshed) {
        const EnemyEvent normal_land = check_sewer(start_dog(all, count, 17872.0f), 0);
        const EnemyEvent wire_land = check_sewer(start_dog(all, count, 50848.0f), 1);
        check_ground(start_dog(all, count, 35088.0f));
        const EnemyEvent wire_step = check_wire_footstep(start_dog(all, count, 49662.0f));
        snprintf(path, sizeof(path), "%s/audio.bin", argv[1]);
        check_audio(path, normal_land, wire_land, wire_step);
    } else {
        fprintf(stderr, "%s: refresh Ray stages and stage-levels with the current importer for footstep and wire data.\n",
                argv[1]);
    }

    player_free(&beck);
    character_free(&model);
    level_free(&level);
    free(all);
    return refreshed ? 0 : 1;
}
