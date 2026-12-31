/* Standalone Item_1Up placements, visuals, chime and touch behavior with imported game assets. */
#include <assert.h>
#include <stdio.h>

#include "items_fx.h"
#include "support_npc.h"

static void asset_path(char *path, size_t size, const char *root, const char *file) {
    assert((size_t)snprintf(path, size, "%s/%s", root, file) < size);
}

static void placements(const char *root, const char *only, Items *wwb, Items *mine) {
    static const struct {
        const char *path;
        int legacy, one_ups;
    } stages[] = {
        {"items.bin", 9, 2}, {"stages/oil/items.bin", 1, 2}, {"stages/wwb/items.bin", 4, 3},
        {"stages/egp/items.bin", 2, 3}, {"stages/mine/items.bin", 5, 2}, {"stages/mib/items.bin", 3, 2},
        {"stages/rt/items.bin", 5, 4}, {"stages/hiw/items.bin", 2, 1}, {"stages/wh/items.bin", 8, 0},
        {"stages/prison/items.bin", 3, 0}, {"stages/factory/items.bin", 2, 2}, {"stages/colo/items.bin", 3, 2},
        {"stages/ray/items.bin", 3, 2},
    };
    for (size_t stage = 0; stage < sizeof(stages) / sizeof(stages[0]); stage++) {
        Character model = {0};
        char path[1024], error[256];
        const char *file = stages[stage].path;
        const int water_works = !strcmp(file, "stages/wwb/items.bin");
        const int mine_stage = !strcmp(file, "stages/mine/items.bin");
        if (only && strcmp(file, only)) continue;
        asset_path(path, sizeof(path), root, file);
        if (!strcmp(file, "stages/ray/items.bin")) {
            FILE *f = fopen(path, "rb");
            if (!f) continue;  /* optional Ray DLC */
            fclose(f);
        }
        assert(character_load(&model, path, error, sizeof(error)) == 0);
        Items items;
        assert(items_init(&items, &model) == 0 && items.placed_one_ups == stages[stage].one_ups &&
               items.placed == stages[stage].legacy + stages[stage].one_ups);
        for (int i = 0; i < items.placed; i++) {
            const Item *it = &items.it[i];
            assert((it->body == ITEM_BODY_ONE_UP) == (i >= stages[stage].legacy));
            if (it->body == ITEM_BODY_ONE_UP) assert(it->radius == 60.0f && it->height == 60.0f);
        }
        if (!strcmp(file, "items.bin")) {
            const Item *street = &items.it[stages[stage].legacy];
            assert(fabsf(street[0].pos[1] - 32152.285f) < 0.01f && fabsf(street[0].pos[2] + 865.0f) < 0.01f);
            assert(fabsf(street[1].pos[1] - 52102.602f) < 0.01f && fabsf(street[1].pos[2] - 160.63217f) < 0.01f);
        }
        SupportNpcs support;
        support_npcs_init(&support, &model);
        assert(!support.kind[SUPPORT_SLOTS - 1].body);  /* no Item_1UpFromSpt01 */
        if (water_works) *wwb = items;
        if (mine_stage) *mine = items;
        character_free(&model);
    }
}

static void cave_pickup(const char *root, const Items *original, int mine) {
    const int index = 5;
    const Item *cave = &original->it[index];
    assert(cave->body == ITEM_BODY_ONE_UP);
    if (mine) {
        assert(cave->pos[0] == 0.0f && fabsf(cave->pos[1] - 7872.982f) < 0.01f && cave->pos[2] == 13919.0f);
    } else {
        assert(fabsf(cave->pos[1] - 25422.2734f) < 0.01f && cave->pos[2] == -6369.0f);
        assert(fabsf(original->it[4].pos[1] - 19548.8652f) < 0.01f);
        assert(fabsf(original->it[6].pos[1] - 39358.7539f) < 0.01f);
    }

    char path[1024], error[256];
    AudioBank bank = {0};
    EffectLibrary lib = {0};
    asset_path(path, sizeof(path), root, "audio.bin");
    assert(audio_load(&bank, path, error, sizeof(error)) == 0);
    asset_path(path, sizeof(path), root, "effects.bin");
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    static EffectWorld world;
    fx_world_init(&world, &lib);
    ItemsFx fx;
    items_fx_init(&fx, &bank, &lib);
    assert(fx.cue_one_up >= 0 && fx.cue_pickup >= 0 && fx.cue_one_up != fx.cue_pickup && fx.one_up_system >= 0);
    const AudioCue *cue = &bank.cues[fx.cue_one_up];
    assert(cue->variant_count == 1 && cue->variants[0].layer_count == 1);
    const int wave = cue->variants[0].layers[0].wave;
    assert(wave >= 0 && (unsigned)wave < bank.wave_count && fabsf(bank.waves[wave].duration - 1.019f) < 0.05f);
    const FxSystem *system = &lib.systems[fx.one_up_system];
    assert(system->count == 2);  /* Itm07_1up: Core and panel, both mesh particles */
    for (unsigned i = 0; i < system->count; i++) assert(lib.emitters[system->first + i].mesh >= 0);
    AudioMixer mixer;
    audio_init(&mixer, &bank);

    Items items = *original;
    Camera camera = {.pos = {-2100.0f, cave->pos[1], cave->pos[2]}};
    View view;
    camera_view(&camera, &view);
    assert(!(items_visible(&items, 0, &view, &camera) & (1u << index)));  /* no pickup mesh */
    items_fx_update(&fx, &mixer, &items, &world, 0, cave->pos[1] - 3000.0f);
    assert(!fx_alive(&world, fx.one_up[index]));
    items_fx_update(&fx, &mixer, &items, &world, 0, cave->pos[1] - 199.0f);
    const int panel = fx.one_up[index], glow = fx.glow[index];
    assert(fx_alive(&world, panel) && fx_alive(&world, glow));
    const FxInstance *panel_fx = &world.inst[panel & 0xff];
    assert(panel_fx->origin[1] == cave->pos[1] && panel_fx->origin[2] == cave->pos[2] - 30.0f);
    const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    static FxVertex vertices[8192];
    FxDraw draws[64];
    for (int frame = 0; frame < 60; frame++) fx_update(&world, 1.0f / 60);
    uint32_t vertex_count;
    const uint32_t count = fx_build(&world, camera.pos, right, up, vertices, 8192, draws, 64, &vertex_count);
    unsigned rendered = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (draws[i].source_system != (unsigned)fx.one_up_system + 1) continue;
        for (unsigned j = 0; j < system->count; j++)
            if (draws[i].texture == lib.emitters[system->first + j].texture) rendered |= 1u << j;
    }
    assert(rendered == 3 && vertex_count > 0);

    Player p = {.character = PLAYER_BECK, .health = 3, .z = cave->pos[2], .y = cave->pos[1] - 199.0f};
    items_update(&items, &p, 1.0f / 60);
    assert(!items.it[index].taken && items.event_count == 0 && p.health == 3);
    p.y = cave->pos[1];
    p.dead_time = 1.0f;
    items_update(&items, &p, 1.0f / 60);
    assert(!items.it[index].taken && items.event_count == 0 && p.health == 3);
    p.dead_time = 0;
    items_update(&items, &p, 1.0f / 60);
    assert(items.it[index].taken && p.health == PLAYER_BOOST_HEALTH && items.event_count == 1 &&
           items.events[0].item == index && items_one_ups_taken(&items) == (1u << index));
    items_fx_update(&fx, &mixer, &items, &world, 0, p.y);
    assert(!fx_alive(&world, panel) && !fx_alive(&world, glow));
    assert(mixer.head == 1 && mixer.queue[0].index == fx.cue_one_up);
    p.health = 1;
    items_update(&items, &p, 1.0f / 60);
    items_fx_update(&fx, &mixer, &items, &world, 0, p.y);
    assert(p.health == 1 && mixer.head == 1);  /* no refill or cue while standing on a taken item */
    p.events[0].type = PEV_RESPAWN;
    p.event_count = 1;
    items_update(&items, &p, 1.0f / 60);
    assert(p.health == 1 && items.it[index].taken && !items.it[index + 1].taken);

    for (int character = PLAYER_BECK; character < PLAYER_CHARACTERS; character++) {
        for (int no_boost = 0; no_boost <= 1; no_boost++) {
            const int limit = no_boost ? PLAYER_MAX_HEALTH : PLAYER_BOOST_HEALTH;
            const int health[] = {1, PLAYER_MAX_HEALTH + 1, PLAYER_BOOST_HEALTH - 1, limit};
            for (unsigned i = 0; i < sizeof(health) / sizeof(health[0]); i++) {
                p = (Player){.character = character, .no_boost = no_boost, .health = health[i],
                             .y = cave->pos[1], .z = cave->pos[2]};
                items_restore_one_ups(&items, 0);
                items_update(&items, &p, 1.0f / 60);
                assert(p.health == (health[i] > limit ? health[i] : limit) && items.it[index].taken);
            }
        }
    }
    effects_free(&lib);
    audio_free(&bank);
}

int main(int argc, char **argv) {
    const int mine_only = argc == 3 && !strcmp(argv[2], "--mine-only");
    assert(argc == 2 || (argc == 3 && (mine_only || !strcmp(argv[2], "--cave-only"))));
    const char *only = argc == 2 ? NULL : mine_only ? "stages/mine/items.bin" : "stages/wwb/items.bin";
    Items wwb = {0}, mine = {0};
    placements(argv[1], only, &wwb, &mine);
    if (wwb.placed) cave_pickup(argv[1], &wwb, 0);
    if (mine.placed) cave_pickup(argv[1], &mine, 1);
    puts("Standalone 1-Up placements, refill, particle and chime passed");
    return 0;
}
