/* Checks the real exported shots/dash still produce visible geometry.
   Does not test the Vita runtime shader compiler or GPU. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bs13_shot.h"
#include "particles.h"
#include "perf_effects.h"
#include "stage_start.h"

static void entrance_fx_under_load(const EffectLibrary *library) {
    const float origin[3] = {0, 0, 0};
    const float model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, -64};
    const float camera[3] = {-2200, 150, 230}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    const int debris = effects_find(library, "Gm15_vernier");
    static EffectWorld crowded, isolated;
    static FxVertex actual[32768], expected[32768];
    FxDraw draws[256];
    StageStart start = {.active = 1, .core_time = STAGE_START_CORE_TIME};
    StageStartFx entrance;
    stage_start_fx_init(&entrance, &start, library);
    assert(debris >= 0 && entrance.core >= 0 && entrance.appear >= 0);

    for (int arrival = 0; arrival < 2; arrival++) {
        start.t = arrival ? 2 : 1;
        start.events = arrival ? STAGE_START_EV_BECK_APPEAR : STAGE_START_EV_CORE_START;
        int core = -1;
        fx_world_init(&crowded, library);
        fx_world_init(&isolated, library);
        for (int i = 0; i < FX_MAX_INSTANCES; i++)
            assert(fx_spawn_projectile(&crowded, debris, origin) >= 0);
        fx_update(&crowded, 0.25f);
        stage_start_fx_update(&start, &entrance, &crowded, &core, NULL, NULL, model);
        if (!arrival) assert(fx_active(&crowded, core));
        for (int frame = 0; frame < 24; frame++) fx_update(&crowded, 1.0f / 60);
        const int system = arrival ? entrance.appear : entrance.core;
        for (int i = 0; i < FX_MAX_INSTANCES; i++)
            if (crowded.inst[i].alive && crowded.inst[i].system == system) isolated.inst[0] = crowded.inst[i];
        uint32_t count, reference;
        const uint32_t batches = fx_build(&isolated, camera, right, up, expected, 32768, draws, 256, &reference);
        assert(batches && reference);
        assert(fx_build(&crowded, camera, right, up, actual, 32768, draws, batches, &count) == batches);
        assert(count == reference);
        assert(memcmp(actual, expected, reference * sizeof(*actual)) == 0);
    }
}

/* The pool report: who held the slots when a spawn failed, what was dropped or replaced, and which effects leaked. */
static void pool_report(void) {
    static EffectWorld w, idle;
    FxSystem systems[] = {{.name = "enemy", .count = 1}, {.name = "blast", .count = 1}};
    FxEmitter e = {.texture = -1, .mesh = -1, .duration = 1, .sub_h = 1, .sub_v = 1};
    EffectLibrary lib = {.system_count = 2, .emitter_count = 1, .systems = systems, .emitters = &e};
    const EffectWorld *const worlds[3] = {&w, &idle, &idle};
    const float far_away[3] = {0, 300, 400};
    int handles[FX_MAX_INSTANCES];
    fx_world_init(&w, &lib);
    fx_world_init(&idle, &lib);
    PerfPool pool = {0};
    perf_pool_reset(&pool);
    for (int i = 0; i < FX_MAX_INSTANCES; i++) handles[i] = fx_spawn(&w, 0, far_away);
    assert(!fx_pool_full.world);
    w.inst[3].age = PERF_EFFECTS_LEAK_S;

    assert(fx_spawn(&w, 1, far_away) == -1);
    assert(fx_pool_full.world == &w && fx_pool_full.wanted == 1 && fx_pool_full.count == FX_MAX_INSTANCES);
    char text[256];
    fx_pool_text(text, sizeof(text), &lib, fx_pool_full.entry, fx_pool_full.count, 0, 0);
    char expected[64];
    snprintf(expected, sizeof(expected), "enemy x%d (oldest 10.0 s, farthest 500, 0 ending)", FX_MAX_INSTANCES);
    assert(!strcmp(text, expected));
    /* A prioritised effect finds the pool full as well, but gets its slot. */
    assert(fx_spawn_projectile(&w, 1, far_away) >= 0);
    assert(perf_pool_dropped(&pool) == 1 && perf_pool_replaced(&pool) == 1);
    perf_pool_frame(&pool, worlds, 600);
    assert(pool.peak[0] == FX_MAX_INSTANCES && !pool.peak[1] && pool.vertices == 600);
    perf_pool_reset(&pool);
    assert(!perf_pool_dropped(&pool) && !pool.peak[0] && !fx_pool_full.world);

    FxPoolEntry entry = {.handle = handles[3], .age = PERF_EFFECTS_LEAK_S};
    const FxOwner owner = {handles, sizeof(handles)};
    assert(!fx_entry_leaked(&entry, &owner, 1));
    handles[3] = -1;
    assert(fx_entry_leaked(&entry, &owner, 1));
    entry.age = 1;
    assert(!fx_entry_leaked(&entry, &owner, 1));
}

static void compare_mesh_reuse(EffectLibrary *library, const EffectWorld *world) {
    static FxVertex actual[32769], reference[32769];
    FxDraw actual_draws[129], reference_draws[129];
    uint16_t *reuse[256];
    const float camera[3] = {-760, 250, 150}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    const uint32_t limits[][2] = {{0, 128}, {32768, 0}, {5, 1}, {2051, 128}, {32768, 1}, {32768, 128}};
    for (unsigned limit = 0; limit < sizeof(limits) / sizeof(limits[0]); limit++) {
        uint32_t actual_count, reference_count;
        memset(actual, 0x5a, sizeof(actual));
        memset(reference, 0x5a, sizeof(reference));
        memset(actual_draws, 0x5a, sizeof(actual_draws));
        memset(reference_draws, 0x5a, sizeof(reference_draws));
        const uint32_t actual_draw_count = fx_build(world, camera, right, up, actual, limits[limit][0], actual_draws,
                                                    limits[limit][1], &actual_count);
        for (uint32_t mesh = 0; mesh < library->mesh_count; mesh++) {
            reuse[mesh] = library->meshes[mesh].reuse;
            library->meshes[mesh].reuse = NULL;
        }
        const uint32_t reference_draw_count = fx_build(world, camera, right, up, reference, limits[limit][0],
                                                       reference_draws, limits[limit][1], &reference_count);
        for (uint32_t mesh = 0; mesh < library->mesh_count; mesh++) library->meshes[mesh].reuse = reuse[mesh];
        assert(actual_count == reference_count && actual_count <= limits[limit][0]);
        assert(actual_draw_count == reference_draw_count && actual_draw_count <= limits[limit][1]);
        assert(memcmp(actual, reference, sizeof(actual)) == 0);
        assert(memcmp(actual_draws, reference_draws, sizeof(actual_draws)) == 0);
        FxVertex guard;
        memset(&guard, 0x5a, sizeof(guard));
        assert(memcmp(&actual[limits[limit][0]], &guard, sizeof(guard)) == 0);
    }
}

static void finisher_budget_test(const EffectLibrary *library) {
    const int space = effects_find(library, "boss_space"), release = effects_find(library, "boss_xell");
    const int jet = effects_find(library, "Gm15_vernier");
    assert(space >= 0 && release >= 0 && jet >= 0);
    static EffectWorld gameplay, scripted, ambient;
    static FxVertex vertices[32769], reference[32768];
    FxDraw draws[257], reference_draws[256];
    const float origin[3] = {0, 0, 0}, tunnel[3] = {0, -15000, 0}, cloud[3] = {0, -14792, 0};
    const float camera[3] = {-760, -15000, 150}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    const Camera cam = {.pos = {-760, -15000, 150}};
    View view;
    camera_view(&cam, &view);
    fx_world_init(&gameplay, library);
    fx_world_init(&ambient, library);
    for (int instance = 0; instance < FX_MAX_INSTANCES; instance++) {
        assert(fx_spawn(&gameplay, jet, origin) >= 0);
        assert(fx_spawn(&ambient, jet, origin) >= 0);
    }
    for (int frame = 0; frame < 120; frame++) {
        fx_update(&gameplay, 1.0f / 60.0f);
        fx_update(&ambient, 1.0f / 60.0f);
    }
    const int frames[] = {60, 270};
    for (unsigned point = 0; point < sizeof(frames) / sizeof(frames[0]); point++) {
        fx_world_init(&scripted, library);
        const int room = fx_spawn(&scripted, space, tunnel);
        assert(room >= 0);
        fx_set_rotation(&scripted, room, 1.57079633f, 0);
        const int xell = fx_spawn_projectile(&scripted, release, cloud);
        assert(xell >= 0);
        fx_set_yaw(&scripted, xell, 1.57079633f);
        for (int frame = 0; frame < frames[point]; frame++) fx_update(&scripted, 1.0f / 60.0f);
        uint32_t expected_vertices = 0, count = 0;
        const uint32_t expected_draws = fx_build(&scripted, camera, right, up, reference, 32768,
                                                 reference_draws, 256, &expected_vertices);
        int has_tunnel = 0;
        for (uint32_t draw = 0; draw < expected_draws; draw++)
            has_tunnel |= reference_draws[draw].material == FX_MAT_XELL_SPACE;
        assert(has_tunnel && expected_vertices > 0);
        const uint32_t limits[][2] = {{32768, 256}, {32768, expected_draws}, {24576, 256}, {0, 256}, {32768, 0}};
        for (unsigned limit = 0; limit < sizeof(limits) / sizeof(limits[0]); limit++) {
            const uint32_t standalone_draws = fx_build(&scripted, camera, right, up, reference, limits[limit][0],
                                                        reference_draws, limits[limit][1], &expected_vertices);
            memset(vertices, 0x5a, sizeof(vertices));
            memset(draws, 0x5a, sizeof(draws));
            const uint32_t nd = fx_build_scene(&gameplay, &scripted, &ambient, 1, 0, 0, 0, &cam, &view, vertices,
                                               limits[limit][0], draws, limits[limit][1], &count, NULL);
            assert(count <= limits[limit][0] && nd <= limits[limit][1]);
            FxVertex vertex_guard;
            FxDraw draw_guard;
            memset(&vertex_guard, 0x5a, sizeof(vertex_guard));
            memset(&draw_guard, 0x5a, sizeof(draw_guard));
            assert(memcmp(&vertices[limits[limit][0]], &vertex_guard, sizeof(vertex_guard)) == 0);
            assert(memcmp(&draws[limits[limit][1]], &draw_guard, sizeof(draw_guard)) == 0);
            if (!limits[limit][0] || !limits[limit][1]) {
                assert(!count && !nd);
                continue;
            }
            assert(count >= expected_vertices);
            assert(memcmp(vertices, reference, expected_vertices * sizeof(*vertices)) == 0);
            uint32_t matched = 0;
            int saw_gameplay = 0;
            for (uint32_t draw = 0; draw < nd; draw++) {
                if (draws[draw].first >= expected_vertices) {
                    if (matched) saw_gameplay = 1;
                    continue;
                }
                assert(!saw_gameplay && matched < standalone_draws);
                assert(draws[draw].first == reference_draws[matched].first);
                assert(draws[draw].count == reference_draws[matched].count);
                assert(draws[draw].material == reference_draws[matched].material);
                assert(draws[draw].texture == reference_draws[matched].texture);
                matched++;
            }
            assert(matched == standalone_draws);
        }
    }
    fx_world_init(&gameplay, library);
    fx_world_init(&scripted, library);
    fx_world_init(&ambient, library);
    EffectWorld *worlds[] = {&gameplay, &scripted, &ambient};
    FxDraw layers[3][256];
    uint32_t layer_vertices[3], layer_draws[3];
    for (unsigned world = 0; world < 3; world++) {
        assert(fx_spawn(worlds[world], jet, origin) >= 0);
        for (int frame = 0; frame < 60; frame++) fx_update(worlds[world], 1.0f / 60.0f);
        layer_draws[world] = fx_build(worlds[world], camera, right, up, reference, 32768, layers[world], 256,
                                      &layer_vertices[world]);
        assert(layer_draws[world] && layer_vertices[world]);
    }
    for (int prioritize = 0; prioritize < 2; prioritize++) {
        uint32_t count = 0;
        const uint32_t nd = fx_build_scene(&gameplay, &scripted, &ambient, prioritize, 0, 0, 0, &cam, &view, vertices,
                                           32768, draws, 256, &count, NULL);
        assert(count == layer_vertices[0] + layer_vertices[1] + layer_vertices[2]);
        assert(nd == layer_draws[0] + layer_draws[1] + layer_draws[2]);
        const uint32_t offsets[] = {prioritize ? layer_vertices[1] : 0, prioritize ? 0 : layer_vertices[0],
                                    layer_vertices[0] + layer_vertices[1]};
        uint32_t draw = 0;
        for (int world = 2; world >= 0; world--)
            for (uint32_t batch = 0; batch < layer_draws[world]; batch++, draw++) {
                assert(draws[draw].first == offsets[world] + layers[world][batch].first);
                assert(draws[draw].count == layers[world][batch].count);
                assert(draws[draw].material == layers[world][batch].material);
                assert(draws[draw].texture == layers[world][batch].texture);
            }
    }
    puts("boss finisher: complete early/late tunnel survives saturated gameplay and ambient budgets");
}

static uint32_t build_observed[3];
static void observe_build(const EffectWorld *world, int slot, uint32_t written, uint32_t vertex_limited,
                          uint32_t draw_limited) {
    assert(world->inst[slot].alive);
    build_observed[0] += written;
    build_observed[1] += vertex_limited;
    build_observed[2] += draw_limited;
}

static void turbine_scale_test(const EffectLibrary *library) {
    const int system = effects_find(library, "eff_InstantDeath_circle");
    assert(system >= 0);
    static EffectWorld world;
    static FxVertex vertices[2][32768];
    FxDraw draws[2][128];
    uint32_t counts[2], draw_counts[2];
    const float origin[3] = {0, 0, 0}, camera[3] = {-2100, 0, 0};
    const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    for (int pass = 0; pass < 2; pass++) {
        fx_world_init(&world, library);
        const int handle = fx_spawn(&world, system, origin);
        assert(handle >= 0);
        fx_set_scale(&world, handle, pass ? 2.0f : 1.0f);
        fx_set_orientation(&world, handle, -1.570796327f, 0, 0);
        for (int frame = 0; frame < 5; frame++) fx_update(&world, 1.0f / 60.0f);
        draw_counts[pass] = fx_build(&world, camera, right, up, vertices[pass], 32768, draws[pass], 128, &counts[pass]);
    }
    assert(draw_counts[0] == draw_counts[1] && counts[0] == counts[1]);
    int checked = 0;
    for (uint32_t draw = 0; draw < draw_counts[0]; draw++) {
        if (draws[0][draw].material != FX_MAT_ELECTRIC) continue;
        for (uint32_t vertex = draws[0][draw].first; vertex < draws[0][draw].first + draws[0][draw].count; vertex++) {
            for (int axis = 0; axis < 3; axis++)
                assert(fabsf(vertices[1][vertex].pos[axis] - 2.0f * vertices[0][vertex].pos[axis]) < 0.01f);
            checked++;
        }
    }
    assert(checked > 0);
    puts("turbine lightning: local mesh scale is applied once");
}

static void mesh_reuse_test(EffectLibrary *library) {
    uint32_t transformed = 0, expanded = 0;
    for (uint32_t mesh = 0; mesh < library->mesh_count; mesh++) {
        const FxMesh *entry = &library->meshes[mesh];
        expanded += entry->index_count;
        for (uint32_t index = 0; index < entry->index_count; index++) {
            if (!entry->reuse) {
                transformed++;
                continue;
            }
            assert(entry->reuse[index] <= index);
            assert(entry->indices[index] == entry->indices[entry->reuse[index]]);
            transformed += entry->reuse[index] == index;
        }
    }
    assert(transformed < expanded);
    static EffectWorld world;
    const float origin[3] = {10, 41000, 448};
    for (uint32_t system = 0; system < library->system_count; system++) {
        fx_world_init(&world, library);
        const int handle = fx_spawn(&world, (int)system, origin);
        assert(handle >= 0);
        fx_set_rotation(&world, handle, 0.3f, 0.8f);
        fx_set_scale(&world, handle, 1.7f);
        fx_set_tint(&world, handle, 0.2f, 0.8f, 1.3f);
        for (int frame = 0; frame < 120; frame++) {
            fx_update(&world, 1.0f / 60.0f);
            if (frame == 0 || frame == 29 || frame == 119) compare_mesh_reuse(library, &world);
        }
    }
    printf("particle mesh reuse: %u transforms instead of %u per mesh census; %u systems byte-identical\n",
           transformed, expanded, library->system_count);
}

/* Loaded mips are 2x2 averages; premultiplied textures (colour <= alpha at level 0) stay premultiplied in every mip.
   FLAME textures instead carry their cut-out value tex.r^2.2 in alpha. */
static void mip_test(const EffectLibrary *library) {
    unsigned premultiplied = 0, levels = 0, flames = 0;
    for (uint32_t index = 0; index < library->texture_count; index++) {
        const LevelTexture *texture = &library->textures[index];
        if (texture->format != TEX_RGBA8) continue;
        int flame = 0;
        for (uint32_t k = 0; k < library->emitter_count; k++)
            flame |= library->emitters[k].texture == (int32_t)index && library->emitters[k].material == FX_MAT_FLAME;
        flames += flame;
        const uint8_t *level = texture->data;
        uint32_t w = texture->width, h = texture->height;
        int premul = !flame;
        for (size_t texel = 0; texel < (size_t)w * h; texel++)
            for (int k = 0; k < 3; k++) premul &= level[texel * 4 + k] <= level[texel * 4 + 3];
        premultiplied += premul;
        for (uint32_t mip = 0; flame && mip < texture->mips; mip++) {
            const uint32_t mw = w >> mip ? w >> mip : 1, mh = h >> mip ? h >> mip : 1;
            const uint8_t *p = texture->data;
            for (uint32_t m = 0; m < mip; m++) p += (size_t)(w >> m ? w >> m : 1) * (h >> m ? h >> m : 1) * 4;
            for (size_t texel = 0; texel < (size_t)mw * mh; texel++)
                assert(p[texel * 4 + 3] == (uint8_t)(powf(p[texel * 4] / 255.0f, 2.2f) * 255.0f + 0.5f));
        }
        for (uint32_t mip = 1; mip < texture->mips; mip++) {
            const uint32_t nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
            const uint8_t *next = level + (size_t)w * h * 4;
            for (uint32_t y = 0; y < nh; y++)
                for (uint32_t x = 0; x < nw; x++)
                    for (int k = 0; k < 4; k++) {
                        const unsigned sum = level[((size_t)(2 * y) * w + 2 * x) * 4 + k] +
                                             level[((size_t)(2 * y) * w + 2 * x + 1) * 4 + k] +
                                             level[((size_t)(2 * y + 1) * w + 2 * x) * 4 + k] +
                                             level[((size_t)(2 * y + 1) * w + 2 * x + 1) * 4 + k];
                        const uint8_t value = next[((size_t)y * nw + x) * 4 + k];
                        if (flame && k == 3) continue;
                        assert(value == (sum + 2) / 4);
                        if (premul && k < 3) assert(value <= next[((size_t)y * nw + x) * 4 + 3]);
                    }
            level = next;
            w = nw;
            h = nh;
            levels++;
        }
    }
    assert(flames > 0);
    printf("particle mips: %u textures (%u premultiplied, %u flame), %u rebuilt levels\n", library->texture_count,
           premultiplied, flames, levels);
}

/* shot_vanish / weak debris: one square per cube, same clouds and draws, a sixth of the mesh vertices. */
static void speck_test(EffectLibrary *library) {
    const int vanish = effects_find(library, "shot_vanish");
    assert(vanish >= 0);
    const FxEmitter *debris = &library->emitters[library->systems[vanish].first + 2];
    assert(debris->mesh >= 0);
    FxMesh *mesh = &library->meshes[debris->mesh];
    assert(mesh->specks && mesh->speck_count * 36 == mesh->index_count && mesh->speck_half > 0);
    unsigned speck_meshes = 0;
    for (uint32_t index = 0; index < library->mesh_count; index++) speck_meshes += library->meshes[index].specks != NULL;
    static FxVertex vertices[32768];
    FxDraw draws[64];
    const float camera[3] = {-1000, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1}, origin[3] = {0, 0, 0};
    uint32_t counts[2], draw_counts[2];
    for (int full = 0; full < 2; full++) {
        static EffectWorld world;
        fx_world_init(&world, library);
        world.rng = 7;
        assert(fx_spawn(&world, vanish, origin) >= 0);
        for (int frame = 0; frame < 9; frame++) fx_update(&world, 1.0f / 60.0f);
        float (*specks)[3] = mesh->specks;
        if (full) mesh->specks = NULL;
        draw_counts[full] = fx_build(&world, camera, right, up, vertices, 32768, draws, 64, &counts[full]);
        mesh->specks = specks;
    }
    assert(draw_counts[0] == draw_counts[1] && counts[0] * 5 < counts[1]);
    printf("particle specks: %u cube meshes; shot_vanish %u vertices instead of %u\n", speck_meshes, counts[0], counts[1]);
}

/* Fire and smoke sprites with round textures draw as octagons (the airship crash and mid-boss plumes); no texel with
   visible alpha lies outside the octagon. */
static void round_test(const EffectLibrary *library) {
    const char *const systems[] = {"gm31_crash", "bs15_smoke"};
    for (unsigned s = 0; s < 2; s++) {
        const int index = effects_find(library, systems[s]);
        assert(index >= 0);
        for (uint32_t k = 0; k < library->systems[index].count; k++)
            assert(library->emitters[library->systems[index].first + k].flags & FXF_ROUND);
    }
    unsigned round = 0;
    for (uint32_t k = 0; k < library->emitter_count; k++) {
        const FxEmitter *e = &library->emitters[k];
        if (!(e->flags & FXF_ROUND) || e->mesh >= 0) continue;
        round++;
        const LevelTexture *t = &library->textures[e->texture];
        for (uint32_t y = 0; t->format == TEX_RGBA8 && y < t->height; y++)
            for (uint32_t x = 0; x < t->width; x++) {
                const float px = (x + 0.5f) / t->width * 2 - 1, py = 1 - (y + 0.5f) / t->height * 2;
                int outside = 0;
                for (int n = 0; n < 8; n++)
                    outside |= px * cosf(0.3926991f + 0.7853982f * n) + py * sinf(0.3926991f + 0.7853982f * n) > 0.8398f;
                if (!outside) continue;
                const uint8_t *p = t->data + ((size_t)y * t->width + x) * 4;
                assert(e->material == FX_MAT_FLAME ? p[0] * p[3] / 255 <= 21 : p[3] <= 10);
            }
    }
    printf("particle round sprites: %u octagon emitters\n", round);
    assert(round > 150);
}

/* The verniers' streak sphere keeps 36 outward-facing triangles over its own vertices; the silhouette across the
   meridians is a hexagon (83% of the circle), and the texture's v range is unchanged. */
static float outward(const float *v, const uint16_t *t) {
    const float *a = v + t[0] * 5, *b = v + t[1] * 5, *c = v + t[2] * 5;
    const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    return n[0] * (a[0] + b[0] + c[0]) + n[1] * (a[1] + b[1] + c[1]) + n[2] * (a[2] + b[2] + c[2]);
}

static void sphere_test(EffectLibrary *library) {
    const int vernier = effects_find(library, "gm01_vernier");
    assert(vernier >= 0);
    FxMesh *mesh = &library->meshes[library->emitters[library->systems[vernier].first].mesh];
    assert(mesh->lod && mesh->lod_count == 108 && mesh->index_count == 504 && mesh->radius > 0.79f);
    const int facing = outward(mesh->vertices, mesh->indices) > 0;
    float area = 0, v_lo = 1, v_hi = 0, r = 0;
    for (uint32_t i = 0; i < mesh->lod_count; i += 3) {
        const uint16_t *t = mesh->lod + i;
        assert((outward(mesh->vertices, t) > 0) == facing);
        const float *a = mesh->vertices + t[0] * 5, *b = mesh->vertices + t[1] * 5, *c = mesh->vertices + t[2] * 5;
        const float ny = (c[0] - a[0]) * (b[2] - a[2]) - (b[0] - a[0]) * (c[2] - a[2]);
        if (ny * (facing ? 1 : -1) > 0) area += fabsf(ny) * 0.5f;
        for (int k = 0; k < 3; k++) {
            const float *p = mesh->vertices + t[k] * 5;
            v_lo = fminf(v_lo, p[4]);
            v_hi = fmaxf(v_hi, p[4]);
            r = fmaxf(r, sqrtf(p[0] * p[0] + p[2] * p[2]));
        }
    }
    assert(area > 0.82f * 3.14159265f * r * r && v_lo < 0.08f && v_hi > 0.92f);
    unsigned spheres = 0;
    for (uint32_t k = 0; k < library->mesh_count; k++) spheres += library->meshes[k].lod != NULL;
    /* An airship's flying jets: the same streaks (the thin ones on the sphere LOD) at about a quarter of the vertices. */
    static FxVertex vertices[65536];
    FxDraw draws[64];
    const float camera[3] = {-1500, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1}, origin[3] = {0, 0, 0};
    uint32_t counts[2], draw_counts[2];
    for (int full = 0; full < 2; full++) {
        static EffectWorld world;
        fx_world_init(&world, library);
        world.rng = 7;
        assert(fx_spawn(&world, vernier, origin) >= 0);
        for (int frame = 0; frame < 120; frame++) fx_update(&world, 1.0f / 60.0f);
        uint16_t *lod = mesh->lod;
        if (full) mesh->lod = NULL;
        draw_counts[full] = fx_build(&world, camera, right, up, vertices, 65536, draws, 64, &counts[full]);
        mesh->lod = lod;
    }
    assert(draw_counts[0] == draw_counts[1] && counts[0] * 3 < counts[1]);
    printf("particle spheres: %u meshes; gm01_vernier %u vertices instead of %u\n", spheres, counts[0], counts[1]);
}

/* Smoke: sprites cut to the smoke texture's content; packed textures decode (squared) to the old pow(x, 2.2). Last:
   effects_pack_smoke rewrites the textures. */
static void smoke_pack_test(EffectLibrary *library) {
    static uint8_t smoke[2][128 * 128 * 4], noise[2][128 * 128 * 4], edge[2][128 * 128 * 4];
    int32_t ids[2][3];
    unsigned count = 0;
    for (uint32_t k = 0; k < library->emitter_count && count < 2; k++) {
        const FxEmitter *e = &library->emitters[k];
        if (e->material != FX_MAT_SMOKE) continue;
        assert(e->flags & FXF_TRIM_U);
        ids[count][0] = e->texture, ids[count][1] = e->tex2, ids[count][2] = e->tex3;
        uint8_t *copies[3] = {smoke[count], noise[count], edge[count]};
        for (int s = 0; s < 3; s++) {
            const LevelTexture *t = &library->textures[ids[count][s]];
            assert(t->format == TEX_RGBA8 && t->width == 128 && t->height == 128);
            memcpy(copies[s], t->data, sizeof(smoke[0]));
        }
        count++;
    }
    assert(count == 2);
    effects_pack_smoke(library);
    for (unsigned c = 0; c < count; c++) {
        const LevelTexture *a = &library->textures[ids[c][0]], *b = &library->textures[ids[c][1]],
                           *d = &library->textures[ids[c][2]];
        assert(a->format == TEX_RGBA8 && b->format == TEX_L8 && d->format == TEX_L8);
        for (size_t i = 0; i < 128 * 128; i++) {
            const float want[3] = {powf(smoke[c][i * 4] / 255.0f, 2.2f), powf(noise[c][i * 4] / 255.0f, 2.2f),
                                   powf(edge[c][i * 4] / 255.0f, 2.2f)};
            const float got[4] = {a->data[i * 4] / 255.0f, a->data[i * 4 + 1] / 255.0f, b->data[i] / 255.0f,
                                  d->data[i] / 255.0f};
            assert(fabsf(got[0] * got[0] - want[0]) < 0.006f && fabsf(got[1] * got[1] - want[1]) < 0.006f);
            assert(fabsf(got[2] * got[2] - want[1]) < 0.006f && fabsf(got[3] * got[3] - want[2]) < 0.006f);
        }
    }
    unsigned still = 0;
    for (uint32_t k = 0; k < library->emitter_count; k++) still += library->emitters[k].material == FX_MAT_SMOKE;
    assert(still == count);
    puts("smoke: trimmed sprites, packed textures decode as before");
}

static void electric_hdr_test(EffectLibrary *library) {
    float pool[] = {7, 5, 6, 4, 1};
    FxSystem system = {.name = "electric_hdr", .count = 1};
    FxEmitter emitter = {.texture = 0, .mesh = -1, .blend = FX_BLEND_ADDITIVE,
        .duration = 1, .loops = 1, .burst_count = 1, .burst_particles = {1}, .material = FX_MAT_ELECTRIC};
    emitter.dists[FXD_START_COLOR] = (FxDist){.count = 1, .dims = 3};
    emitter.dists[FXD_START_ALPHA] = (FxDist){.offset = 3, .count = 1, .dims = 1};
    emitter.dists[FXD_LIFETIME] = (FxDist){.offset = 4, .count = 1, .dims = 1};
    const float mesh_vertices[] = {0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1};
    const uint16_t indices[] = {0, 1, 2};
    FxMesh mesh = {.vertex_count = 3, .index_count = 3, .vertices = mesh_vertices, .indices = indices};
    EffectLibrary fixture = {.texture_count = 1, .textures = library->textures,
        .mesh_count = 1, .meshes = &mesh, .system_count = 1, .systems = &system,
        .emitter_count = 1, .emitters = &emitter, .pool = pool};
    const float camera[3] = {-1000, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1}, origin[3] = {0};
    for (int geometry = 0; geometry < 3; geometry++) {
        emitter.mesh = geometry == 1 ? 0 : -1;
        emitter.flags = geometry == 2 ? FXF_RIBBON : 0;
        for (int flash = 0; flash < 2; flash++) {
            pool[3] = flash ? 4.0f : 0.25f;
            static EffectWorld world;
            FxVertex vertices[6];
            FxDraw draws[1];
            uint32_t count;
            fx_world_init(&world, &fixture);
            assert(fx_spawn(&world, 0, origin) >= 0);
            fx_update(&world, 1.0f / 60.0f);
            assert(fx_build(&world, camera, right, up, vertices, 6, draws, 1, &count) == 1);
            assert(count == (geometry == 1 ? 3u : 6u));
            for (uint32_t vertex = 0; vertex < count; vertex++) {
                assert(vertices[vertex].color[3] == 255);
                for (int channel = 0; channel < 3; channel++) {
                    const float packed = vertices[vertex].color[channel] / 255.0f;
                    const float decoded = packed * packed * 32.0f;
                    assert(fabsf(decoded - pool[channel] * pool[3]) < 0.15f);
                }
            }
        }
    }
}

static void electric_source_test(const EffectLibrary *library) {
    const int intro = effects_find(library, "bs03_intro");
    assert(intro >= 0);
    const FxSystem *system = &library->systems[intro];
    unsigned electric = 0, broad = 0;
    for (uint32_t index = 0; index < system->count; index++) {
        const FxEmitter *emitter = &library->emitters[system->first + index];
        if (emitter->material != FX_MAT_ELECTRIC) continue;
        electric++;
        assert(emitter->texture >= 0 && emitter->blend == FX_BLEND_ADDITIVE);
        const LevelTexture *texture = &library->textures[emitter->texture];
        assert(texture->format == TEX_RGBA8 && texture->width == 256);
        if (texture->height == 256) continue;
        broad++;
        assert(texture->height == 1024 && emitter->mesh >= 0);
        const size_t tile_bytes = (size_t)texture->width * 256 * 4;
        for (unsigned tile = 1; tile < 4; tile++)
            assert(memcmp(texture->data, texture->data + tile * tile_bytes, tile_bytes) == 0);
        const FxMesh *mesh = &library->meshes[emitter->mesh];
        assert(mesh->vertex_count == 44 && mesh->index_count == 126);
        unsigned center = 0, edge = 0;
        for (unsigned row = 0; row < texture->height; row++) {
            center += texture->data[((size_t)row * texture->width + texture->width / 2) * 4];
            edge += texture->data[(size_t)row * texture->width * 4];
        }
        assert(center > edge);
    }
    assert(electric == 4 && broad == 1);
}

static void boss_absorb_silhouette(const EffectLibrary *lib) {
    const int system = effects_find(lib, "boss_absorb");
    assert(system >= 0);
    int checked = 0;
    const FxSystem *s = &lib->systems[system];
    for (unsigned i = 0; i < s->count; i++) {
        const FxEmitter *e = &lib->emitters[s->first + i];
        if (e->material != FX_MAT_CUTOUT) continue;
        const LevelTexture *t = &lib->textures[e->texture];
        const unsigned pixels = t->width * t->height;
        const FxDist *alpha = &e->dists[FXD_ALPHA];
        assert(alpha->count > 1 && alpha->dims == 1);
        const float late_alpha = lib->pool[alpha->offset + alpha->count - 1];
        unsigned visible = 0, faded = 0, border = 0, empty_border = 0;
        for (unsigned y = 0; y < t->height; y++)
            for (unsigned x = 0; x < t->width; x++) {
                const int solid = t->data[(y * t->width + x) * 4] >= 26;
                visible += solid;
                faded += t->data[(y * t->width + x) * 4] * late_alpha >= 25.5f;
                if (!x || !y || x + 1 == t->width || y + 1 == t->height)
                    border++, empty_border += !solid;
            }
        printf("Boss absorb splash coverage: %.1f%%, empty border %.1f%%\n",
               100.0f * visible / pixels, 100.0f * empty_border / border);
        assert(visible > pixels / 100 && visible < pixels * 3 / 4);
        assert(empty_border > border * 9 / 10);
        assert(faded > 0 && faded < visible);
        checked++;
    }
    assert(checked == 1);
}

static void aviator_wind_test(const EffectLibrary *lib, int thrown) {
    static EffectWorld world;
    fx_world_init(&world, lib);
    const int system = effects_find(lib, thrown ? "spw06_propeller" : "spw06_spin");
    const float origin[3] = {0, 0, 0};
    const int handle = fx_spawn_projectile(&world, system, origin);
    assert(handle >= 0);
    fx_update(&world, 1.0f / 60.0f);
    const FxInstance *shot = &world.inst[0];
    int ring = -1, blades[2], blade_count = 0;
    for (unsigned i = 0; i < lib->systems[system].count; i++) {
        const FxEmitter *e = &lib->emitters[lib->systems[system].first + i];
        if (!shot->em[i].count) continue;
        if (e->flags & FXF_AVIATOR_WIND) ring = (int)i;
        else {
            assert(blade_count < 2);
            blades[blade_count++] = (int)i;
        }
    }
    assert(ring >= 0 && blade_count == (thrown ? 2 : 0));
    const float *color = shot->em[ring].p[0].color;
    assert(color[1] > color[2] && color[2] > color[0] && color[1] > 0.99f);
    const FxEmitter *wind = &lib->emitters[lib->systems[system].first + ring];
    assert(wind->mesh >= 0 && (wind->flags & FXF_LOCAL));
    const float camera[3] = {-600,0,10}, right[3] = {0,1,0}, up[3] = {0,0,1};
    static FxVertex vertices[32768];
    FxDraw draws[8];
    uint32_t count;
    const uint32_t draw_count = fx_build(&world, camera, right, up, vertices, 32768, draws, 8, &count);
    int checked = 0;
    for (uint32_t i = 0; i < draw_count; i++)
        if (draws[i].texture == wind->texture) {
            checked = (int)draws[i].first + 1;
        }
    assert(checked > 0);
    const float expected_u = vertices[checked - 1].uv[0];
    const float expected_v = vertices[checked - 1].uv[1] + 4.0f * 0.125f;
    world.inst[0].age += 0.125f;
    assert(fx_build(&world, camera, right, up, vertices, 32768, draws, 8, &count) == draw_count);
    assert(fabsf(vertices[checked - 1].uv[0] - expected_u) < 0.001f);
    assert(fabsf(vertices[checked - 1].uv[1] - expected_v) < 0.001f);
    if (thrown) {
        fx_stop_emitters(&world, handle, FXF_AVIATOR_WIND);
        assert(shot->em[ring].count == 0 && shot->em[ring].finished);
        assert(fx_build(&world, camera, right, up, vertices, 32768, draws, 8, &count) == 2);
        const FxEmitter *body = &lib->emitters[lib->systems[system].first + blades[0]];
        const FxEmitter *glass = &lib->emitters[lib->systems[system].first + blades[1]];
        assert(body->mesh != glass->mesh && body->texture != glass->texture);
        assert(draws[0].texture == body->texture && draws[1].texture == glass->texture);
        const LevelTexture *t = &lib->textures[glass->texture];
        unsigned blue_glass = 0;
        for (size_t i = 0; i < (size_t)t->width * t->height * 4; i += 4)
            blue_glass += t->data[i + 3] > 0 && t->data[i + 3] < 255 &&
                          t->data[i + 2] > t->data[i + 1] && t->data[i + 2] > t->data[i];
        assert(blue_glass > 0);
    } else {
        fx_deactivate(&world, handle);
        for (int frame = 0; frame < 13; frame++) fx_update(&world, 1.0f / 60.0f);
        assert(!fx_alive(&world, handle));
    }
}

static void battalion_rocket_test(const EffectLibrary *lib) {
    const int flight = effects_find(lib, "spw05_shell"), hit = effects_find(lib, "spw05_stuck");
    assert(flight >= 0 && hit >= 0);
    const FxSystem *impact = &lib->systems[hit];
    assert(impact->count > 0);
    for (uint32_t i = 0; i < impact->count; i++) {
        const FxEmitter *e = &lib->emitters[impact->first + i];
        assert(e->mesh < 0 || e->texture >= 0);
    }
    static EffectWorld world;
    const float at[3] = {0, 0, 0}, eye[3] = {-300, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    static FxVertex vertices[32768];
    FxDraw draws[16];
    uint32_t count;
    fx_world_init(&world, lib);
    int rocket = fx_spawn_projectile(&world, flight, at);
    assert(rocket >= 0);
    uint32_t peak_smoke = 0;
    int visible_trail = 0;
    for (int frame = 1; frame <= 46; frame++) {
        const float rocket_y = frame * 30.0f;
        fx_move(&world, rocket, (float[3]){0, rocket_y, 0});
        fx_update(&world, 1.0f / 60.0f);
        const uint32_t n = fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count);
        for (uint32_t j = 0; j < n; j++) {
            const FxDraw *d = &draws[j];
            if (d->blend != FX_BLEND_ADDITIVE) continue;
            if (d->count > peak_smoke) peak_smoke = d->count;
            for (uint32_t v = d->first; v < d->first + d->count; v++)
                visible_trail |= vertices[v].pos[1] < rocket_y - 100.0f && vertices[v].color[3] > 24;
        }
    }
    assert(visible_trail);
    assert(peak_smoke > 108 && peak_smoke <= 2000);
    printf("Battalion smoke: peak %u triangles over one flight\n", peak_smoke / 3);
    fx_stop_worldspace_emission(&world, rocket);
    fx_update(&world, 1.0f / 60.0f);
    assert(fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count) == 3);
    for (int frame = 0; frame < 120; frame++) fx_update(&world, 1.0f / 60.0f);
    assert(fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count) == 2);
    assert(draws[0].blend == FX_BLEND_OPAQUE && draws[1].blend == FX_BLEND_OPAQUE);
    assert(count > 0);
    fx_set_hidden(&world, rocket, 1);
    fx_move(&world, rocket, (float[3]){0, 1380, 300});
    fx_update(&world, 1.0f / 60.0f);
    assert(fx_alive(&world, rocket) && fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count) == 0);
    fx_set_hidden(&world, rocket, 0);
    assert(fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count) == 2);
    fx_kill(&world, rocket);
    rocket = fx_spawn_projectile(&world, flight, at);
    fx_stop_worldspace_emission(&world, rocket);  /* point-blank contact before the first FX update */
    fx_update(&world, 1.0f / 60.0f);
    assert(fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count) == 2);
}

static void factory_missile_exhaust_rate(const EffectLibrary *room) {
    const int smoke = effects_find(room, "bs12_smoke");
    const float origin[3] = {0, 0, 0};
    assert(smoke >= 0);
    static EffectWorld full, thin;
    fx_world_init(&full, room);
    fx_world_init(&thin, room);
    const int full_handle = fx_spawn(&full, smoke, origin), thin_handle = fx_spawn(&thin, smoke, origin);
    assert(full_handle >= 0 && thin_handle >= 0);
    fx_set_continuous_rate(&thin, thin_handle, 0.5f);
    unsigned full_frames = 0, thin_frames = 0;
    for (int tick = 0; tick < 90; tick++) {
        const float pos[3] = {0, 0, -20.0f * tick};
        fx_move(&full, full_handle, pos);
        fx_move(&thin, thin_handle, pos);
        fx_update(&full, 1.0f / 60.0f);
        fx_update(&thin, 1.0f / 60.0f);
        for (uint32_t e = 0; e < room->systems[smoke].count; e++) {
            full_frames += full.inst[0].em[e].count;
            thin_frames += thin.inst[0].em[e].count;
        }
    }
    assert(thin_frames > 0 && thin_frames < full_frames);
}

static void factory_frozen_shot_test(const EffectLibrary *game, const EffectLibrary *room) {
    const int shot = effects_find(room, "bs02_factory_shell");
    assert(shot >= 0);
    const FxSystem *system = &room->systems[shot];
    unsigned meshes = 0;
    for (uint32_t i = 0; i < system->count; i++) {
        const FxEmitter *emitter = &room->emitters[system->first + i];
        if (emitter->mesh < 0) continue;
        assert(emitter->blend == FX_BLEND_TRANSLUCENT && emitter->texture >= 0);
        assert(emitter->flags & FXF_KILL_ON_DEACTIVATE);
        const FxDist *tint = &emitter->dists[FXD_START_COLOR], *opacity = &emitter->dists[FXD_START_ALPHA];
        assert(tint->count > 0 && tint->dims == 3 && opacity->count > 0);
        const float *rgb = room->pool + tint->offset;
        assert(rgb[0] >= 0.3f * rgb[2] && rgb[1] >= 0.65f * rgb[2] && rgb[2] > rgb[1] && rgb[1] > rgb[0]);
        assert(room->pool[opacity->offset] > 0.0f && room->pool[opacity->offset] < 1.0f);
        meshes++;
    }
    assert(meshes == 1 && system->count > meshes);
    const int hit = effects_find(game, "spw02_hit");
    assert(hit >= 0);
    const FxSystem *impact = &game->systems[hit];
    int shards = 0;
    for (uint32_t i = 0; i < impact->count; i++)
        shards += game->emitters[impact->first + i].mesh >= 0;
    assert(shards && impact->count > 1);
}

static void factory_panel_budget_test(const EffectLibrary *game, const char *path) {
    EffectLibrary room;
    char error[256];
    assert(effects_load(&room, path, error, sizeof(error)) == 0);
    factory_frozen_shot_test(game, &room);
    const int panel = effects_find(&room, "bs12_BackMonitor"), jet = effects_find(game, "Gm15_vernier");
    assert(panel >= 0 && jet >= 0);
    static EffectWorld ambient, gameplay, scripted;
    fx_world_init(&ambient, &room);
    fx_world_init(&gameplay, game);
    fx_world_init(&scripted, &room);
    const Camera cam = {.pos = {-760, 0, 150}};
    View view;
    camera_view(&cam, &view);
    for (int i = 0; i < 3; i++)
        assert(fx_spawn(&ambient, panel, (float[3]){0, i * 100.0f, 0}) >= 0);
    for (int i = 0; i < FX_MAX_INSTANCES; i++)
        assert(fx_spawn(&gameplay, jet, (float[3]){0, 0, 0}) >= 0);
    fx_update(&ambient, 1.0f / 60.0f);
    for (int i = 0; i < 120; i++) fx_update(&gameplay, 1.0f / 60.0f);
    static FxVertex vertices[32768];
    FxDraw draws[257];
    uint32_t nv;
    uint32_t combat_draws;
    assert(fx_build_scene(&gameplay, NULL, &ambient, 0, 0, 0, 0, &cam, &view,
                          vertices, 32768, draws, 3, &nv, &combat_draws) == 3 && combat_draws == 3);
    for (int i = 0; i < 3; i++) assert(draws[i].source_system == (uint32_t)jet + 1);
    for (uint32_t cap = 3; cap <= 256; cap += 253) {
        draws[cap].count = UINT32_MAX;
        const uint32_t nd = fx_build_scene(&gameplay, NULL, &ambient, 0, panel + 1, 0, 0, &cam, &view,
                                           vertices, 32768, draws, cap, &nv, &combat_draws);
        assert(nd >= 3 && nd <= cap && (cap == 3 || nd > 3) && nd - combat_draws == 3);
        assert(draws[cap].count == UINT32_MAX);
        for (uint32_t i = 0; i < nd; i++) {
            assert(draws[i].count > 0 && draws[i].first + draws[i].count <= nv);
            assert(draws[i].source_system == (uint32_t)(i < 3 ? panel : jet) + 1);
        }
        const int smoke = effects_find(&room, "bs12_smoke");
        assert(smoke >= 0);
        for (int thin = 0; thin < 2; thin++) {
            fx_world_init(&scripted, &room);
            const int exhaust = fx_spawn_projectile(&scripted, smoke, (float[3]){0, 0, 600});
            assert(exhaust >= 0);
            if (thin) fx_set_continuous_rate(&scripted, exhaust, 0.5f);
            for (int tick = 0; tick < 30; tick++) {
                fx_move(&scripted, exhaust, (float[3]){0, 0, 600 - 15.0f * tick});
                fx_update(&scripted, 1.0f / 60.0f);
            }
            uint32_t expected;
            assert(fx_build(&scripted, cam.pos, view.right, view.up, vertices, 32768, draws, 256, &expected) == 1 && expected > 0);
            const uint32_t count = fx_build_scene(&gameplay, &scripted, &ambient, 0, panel + 1, smoke + 1, 0, &cam, &view,
                                                  vertices, 32768, draws, 8, &nv, &combat_draws);
            assert(count == 8 && combat_draws == 4 && nv <= 32768);
            for (uint32_t i = 0; i < 3; i++) assert(draws[i].source_system == (uint32_t)panel + 1);
            assert(draws[3].source_system == (uint32_t)smoke + 1 && draws[3].count == expected);
            assert(draws[3].first == draws[2].first + draws[2].count);
            for (uint32_t i = 4; i < count; i++) assert(draws[i].source_system == (uint32_t)jet + 1);
            const uint32_t capacity = draws[3].first + expected;
            assert(fx_build_scene(&gameplay, &scripted, &ambient, 0, panel + 1, smoke + 1, 0, &cam, &view,
                                  vertices, capacity, draws, 256, &nv, &combat_draws) == 4);
            assert(nv == capacity && combat_draws == 0);
            assert(draws[3].source_system == (uint32_t)smoke + 1 && draws[3].count == expected);
        }
    }
    const int pillar = effects_find(&room, "bs12_pillar_damage");
    assert(pillar >= 0);
    fx_world_init(&scripted, &room);
    const float tower[3] = {0, 0, 0};
    assert(fx_spawn(&scripted, pillar, tower) >= 0);
    fx_update(&scripted, 1.0f / 60.0f);
    const uint32_t nd = fx_build_scene(&gameplay, &scripted, NULL, 0, 0, pillar + 1, 0, &cam, &view,
                                       vertices, 32768, draws, 3, &nv, &combat_draws);
    int sparks = 0;
    for (uint32_t i = 0; i < nd; i++)
        sparks |= draws[i].source_system == (uint32_t)pillar + 1 && draws[i].material == FX_MAT_ELECTRIC;
    assert(sparks && combat_draws > 0);
    factory_missile_exhaust_rate(&room);
    effects_free(&room);
}

/* Run against either freshly exported Ray stage bank: effects_test --ray-stage path/to/effects.bin. */
static void ray_stage_wave_bank(const char *path) {
    EffectLibrary lib;
    char error[256];
    const int loaded = effects_load(&lib, path, error, sizeof(error));
    if (loaded) fprintf(stderr, "%s\n", error);
    assert(loaded == 0);
    const int wave = effects_find(&lib, "bs20_shockwave"), impact = effects_find(&lib, "bs20_laser_hit");
    assert(wave >= 0 && impact >= 0);
    const FxEmitter *first = &lib.emitters[lib.systems[wave].first];
    const FxEmitter *second = &lib.emitters[lib.systems[impact].first];
    assert(first->mesh == second->mesh && first->texture == second->texture && first->tex2 == second->tex2);
    assert(first->burst_particles[0] == 10 && second->burst_particles[0] == 2);
    for (int i = 0; i < 2; i++) {
        const FxSystem *s = &lib.systems[i ? impact : wave];
        const FxEmitter *e = &lib.emitters[s->first];
        assert(s->count == 2 && e->material == FX_MAT_RAY_WAVE && e->blend == FX_BLEND_TRANSLUCENT);
        assert(e->tex2 >= 0 && e->texture >= 0 && e->texture != e->tex2 && e->mesh >= 0);
        assert(e[1].material == FX_MAT_DEFAULT && e[1].mesh < 0 && e[1].burst_particles[0] == (i ? 1u : 2u));
        const FxMesh *m = &lib.meshes[e->mesh];
        assert(m->basis && m->vertex_count == 64 && m->index_count == 216);
        const FxDist *g = &e->dists[FXD_DYNAMIC];
        assert(g->count == 21 && g->dims == 1 && g->scale == 20.0f && e->scroll == 0.5f);
        assert(lib.pool[g->offset] == 1.0f && fabsf(lib.pool[g->offset + 20] - 0.2f) < 0.001f);
    }
    effects_free(&lib);
}

static void ray_wave_shell_test(const FxEmitter *wave, FxMesh *mesh, const float *pool) {
    FxEmitter emitters[] = {*wave, *wave, *wave};
    for (int i = 0; i < 3; i++) emitters[i].burst_particles[0] = 2;
    emitters[0].dists[FXD_SIZE] = (FxDist){.offset = 3, .count = 1, .dims = 1};
    emitters[1].dists[FXD_LIFETIME] = (FxDist){.offset = 3, .count = 1, .dims = 1};
    emitters[2].mesh = -1;
    emitters[2].material = FX_MAT_DEFAULT;
    FxSystem systems[] = {{.name = "wave", .count = 3}, {.name = "impact", .count = 1}};
    const EffectLibrary lib = {.system_count = 2, .systems = systems, .emitter_count = 3, .emitters = emitters,
                               .mesh_count = 1, .meshes = mesh, .pool = pool};
    static EffectWorld w;
    const float camera[] = {0, 0, 100}, right[] = {1, 0, 0}, up[] = {0, 1, 0};
    fx_world_init(&w, &lib);
    assert(fx_spawn(&w, 0, (float[]){0, 0, 0}) >= 0);
    fx_update(&w, 0.125f);
    assert(fx_spawn(&w, 0, (float[]){20, 0, 0}) >= 0);
    assert(fx_spawn(&w, 1, (float[]){40, 0, 0}) >= 0);
    fx_update(&w, 0.125f);

    FxVertex full[64], reduced[64];
    FxDraw full_draws[8], reduced_draws[8];
    uint32_t nv;
    assert(fx_build(&w, camera, right, up, full, 64, full_draws, 8, &nv) == 7 && nv == 54);
    w.ray_wave_shell_source = 1;
    assert(fx_build(&w, camera, right, up, reduced, 64, reduced_draws, 8, &nv) == 5 && nv == 36);
    /* The longest-lived mesh wins even though it is smaller; both sprites and the impact stay intact. */
    const unsigned kept[] = {1, 2, 4, 5, 6}, counts[] = {3, 12, 3, 12, 6};
    for (unsigned j = 0; j < 5; j++) {
        const FxDraw *d = &reduced_draws[j], *ref = &full_draws[kept[j]];
        assert(d->source_system == ref->source_system && d->count == counts[j]);
        assert(!memcmp(reduced + d->first, full + ref->first, d->count * sizeof(*reduced)));
    }
#if defined(MN9_PORT) && defined(__APPLE__)
    w.ray_probe_source = 1;
    w.ray_probe = RAY_PROBE_SHELL;
    assert(fx_build(&w, camera, right, up, full, 64, full_draws, 8, &nv) == 5 && nv == 36);
    assert(!memcmp(full, reduced, nv * sizeof(*full)));
#endif
}

static void ray_wave_vertex_test(void) {
    const float points[] = {0, 0, 0, 0.2f, 0.3f, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const uint16_t indices[] = {0, 1, 2};
    const uint8_t tangent[] = {255, 128, 128, 0, 128, 128, 255, 255};
    uint8_t basis[3][8];
    for (int j = 0; j < 3; j++) memcpy(basis[j], tangent, sizeof(tangent));
    FxMesh mesh = {.vertex_count = 3, .index_count = 3, .vertices = points, .indices = indices,
                   .basis = (const uint8_t (*)[8])basis, .radius = 1};
    const float pool[] = {1, 1, 1, 7, 1, 0.5f, 0.8f, 0.75f};
    FxEmitter e = {.texture = 0, .tex2 = 1, .mesh = 0, .material = FX_MAT_RAY_WAVE, .scroll = 0.5f,
                   .duration = 1, .loops = 1, .burst_count = 1, .burst_particles = {1},
                   .dists = {[FXD_SIZE] = {.count = 1, .dims = 3}, [FXD_COLOR] = {.offset = 3, .count = 1, .dims = 3},
                             [FXD_ALPHA] = {.offset = 6, .count = 1, .dims = 1},
                             [FXD_DYNAMIC] = {.offset = 7, .count = 1, .dims = 1}}};
    FxSystem sys = {.name = "wave", .count = 1};
    const EffectLibrary lib = {.system_count = 1, .systems = &sys, .emitter_count = 1, .emitters = &e,
                                .mesh_count = 1, .meshes = &mesh, .pool = pool};
    static EffectWorld w;
    fx_world_init(&w, &lib);
    const float origin[3] = {0}, right[] = {1, 0, 0}, up[] = {0, 1, 0};
    fx_update(&w, 0.25f);
    assert(fx_spawn(&w, 0, origin) >= 0);
    fx_update(&w, 0.125f);
    assert(fx_spawn(&w, 0, origin) >= 0);
    fx_update(&w, 0.125f);
    FxDraw draws[2];
    FxVertex above[6], below[6], baseline[6];
    uint32_t nv;
    assert(fx_build(&w, (float[]){0, 0, 100}, right, up, above, 6, draws, 2, &nv) == 2 && nv == 6);
    assert(draws[0].material == FX_MAT_RAY_WAVE && draws[0].texture == 0 && draws[0].tex2 == 1);
    assert(draws[0].scroll == 0.25f && draws[1].scroll == draws[0].scroll);
    assert(above[0].color[0] == 223 && above[0].color[3] == 204 && above[0].color2[3] == 191);
    assert(fx_build(&w, (float[]){0, 0, -100}, right, up, below, 6, draws, 2, &nv) == 2 && nv == 6);
    assert(above[0].color2[2] > 245 && below[0].color2[2] < 10);
    e.material = FX_MAT_DEFAULT;
    assert(fx_build(&w, (float[]){0, 0, 100}, right, up, baseline, 6, draws, 2, &nv) == 2 && nv == 6);
    for (uint32_t j = 0; j < nv; j++) {
        assert(!memcmp(above[j].pos, baseline[j].pos, sizeof(above[j].pos)));
        assert(!memcmp(above[j].uv, baseline[j].uv, sizeof(above[j].uv)));
    }
    e.material = FX_MAT_RAY_WAVE;
    ray_wave_shell_test(&e, &mesh, pool);
}

static void orbit_geometry(void) {
    static EffectWorld w;
    const float tau = 6.28318530718f;
    const float pool[] = {0, 50, 0, 0, 0, 0, 0, 0, tau, 10, 0, 0, 0, 0, 0, 1, 1, 1};
    const float vertices[] = {0, 1, 0, 0, 0, 0, -1, 0, 1, 0, 0, 0, 2, 0, 1};
    const uint16_t indices[] = {0, 1, 2};
    FxMesh mesh = {.vertex_count = 3, .index_count = 3, .vertices = vertices, .indices = indices, .radius = 2};
    FxSystem s = {.count = 2};
    FxEmitter e[2] = {{.texture = -1, .mesh = -1, .flags = FXF_LOCAL | FXF_LOWRES,
                       .duration = 1, .burst_count = 1, .burst_particles = {1}, .sub_h = 1, .sub_v = 1,
                       .dists = {[FXD_VELOCITY] = {9, 1, 3, 0, 0, 0}},
                       .orbit = {{0, 1, 3, 0, 0, 0}, {3, 1, 3, 0, 0, 0}, {6, 1, 3, 0, 0, 0}}}};
    e[1] = e[0];
    e[1].mesh = 0;
    e[1].flags |= FXF_VELOCITY_ALIGN;
    EffectLibrary lib = {.system_count = 1, .emitter_count = 2, .mesh_count = 1, .pool = pool,
                         .systems = &s, .emitters = e, .meshes = &mesh};
    const float at[] = {100, 200, 300}, basis[] = {0, 1, 0, -1, 0, 0, 0, 0, 1};
    const float cam[] = {-100, 0, 0}, right[] = {0, 1, 0}, up[] = {0, 0, 1};
    fx_world_init(&w, &lib);
    const int h = fx_spawn(&w, 0, at);
    assert(h >= 0);
    fx_set_basis(&w, h, basis);
    fx_update(&w, .125f);
    const FxEmitterState *a = w.inst[h & 255].em;
    assert(a[0].count == 1 && a[1].count == 1 && fabsf(a[0].p[0].orbit_phase[2] - tau / 8) < 1e-5f);
    fx_deactivate(&w, h);
    fx_update(&w, .125f);
    assert(fx_alive(&w, h) && !fx_active(&w, h));
    for (int i = 0; i < 2; i++) {
        assert(a[i].count == 1 && a[i].p[0].pos[0] == 1.25f && a[i].p[0].vel[0] == 10);
        assert(a[i].p[0].pos[1] == 0 && a[i].p[0].vel[1] == 0);
    }
    FxVertex actual[9], base[9];
    FxDraw draws[2], base_draws[2];
    uint32_t nv;
    assert(fx_build(&w, cam, right, up, actual, 9, draws, 2, &nv) == 2 && nv == 9);
    e[0].orbit[FXO_OFFSET].count = e[1].orbit[FXO_OFFSET].count = 0;
    assert(fx_build(&w, cam, right, up, base, 9, base_draws, 2, &nv) == 2 && nv == 9);
    /* +1/4 yaw rotates the local +Y offset to -X, then the component sends -X to world -Y. */
    for (uint32_t j = 0; j < nv; j++) {
        assert(fabsf(actual[j].pos[0] - base[j].pos[0]) < 1e-4f);
        assert(fabsf(actual[j].pos[1] - base[j].pos[1] + 50) < 1e-4f);
        assert(actual[j].pos[2] == base[j].pos[2]);
    }
    for (int i = 0; i < 2; i++) assert(fabsf(draws[i].lo[1] - base_draws[i].lo[1] + 50) < 1e-4f);

    e[0].orbit[FXO_OFFSET].count = 1;
    e[0].orbit[FXO_PHASE] = (FxDist){12, 1, 3, 1, 0, 0};
    fx_world_init(&w, &lib);
    assert(fx_spawn(&w, 0, at) >= 0);
    fx_update(&w, 0);
    const float *phase = w.inst[0].em[0].p[0].orbit_phase;
    assert(phase[0] != phase[1] && phase[1] != phase[2] && phase[0] != phase[2]);
}

static void bs16_puck_surface(const EffectLibrary *lib) {
    enum { CAPACITY = 4096 };
    static EffectWorld world;
    static FxVertex vertices[CAPACITY];
    const int puck = effects_find(lib, "bs16_puck");
    assert(puck >= 0 && lib->systems[puck].count == 1);
    const uint32_t body = lib->systems[puck].first;
    const FxEmitter *e = &lib->emitters[body];
    for (uint32_t i = 0; i < lib->emitter_count; i++)
        assert((lib->emitters[i].material == FX_MAT_BS16_PUCK) == (i == body));
    assert(e->blend == FX_BLEND_MASKED && e->texture >= 0 && e->tex2 >= 0 && e->texture != e->tex2);
    assert(e->mesh >= 0 && lib->meshes[e->mesh].basis && lib->meshes[e->mesh].index_count == 3924);
    assert(lib->textures[e->tex2].format == TEX_RGBA8);

    const float origin[] = {0, 0, 0}, cam[] = {-2200, 0, 230}, right[] = {0, 1, 0}, up[] = {0, 0, 1};
    fx_world_init(&world, lib);
    assert(fx_spawn(&world, puck, origin) >= 0);
    fx_update(&world, 1.0f / 60);
    FxDraw draw;
    uint32_t nv;
    assert(fx_build(&world, cam, right, up, vertices, CAPACITY, &draw, 1, &nv) == 1);
    assert(draw.material == FX_MAT_BS16_PUCK && draw.blend == FX_BLEND_MASKED);
    assert(draw.texture == e->texture && draw.tex2 == e->tex2);
    assert(nv == lib->meshes[e->mesh].index_count);
    uint32_t i = 1;
    while (i < nv && !memcmp(vertices[0].color2, vertices[i].color2, 3)) i++;
    assert(i < nv);
    puts("Bs16 puck: dedicated normal map and packed tangent-space eye verified");
}

static void bs16_smash_trail(const EffectLibrary *lib) {
    enum { CAPACITY = 32768 };
    static EffectWorld world;
    static FxVertex vertices[CAPACITY];
    const int trail = effects_find(lib, "bs16_smash"), puck = effects_find(lib, "bs16_puck");
    assert(trail >= 0 && puck >= 0 && lib->systems[trail].count == 1);
    const FxEmitter *e = &lib->emitters[lib->systems[trail].first];
    const FxEmitter *body = &lib->emitters[lib->systems[puck].first];
    assert(e->mesh >= 0 && e->texture < 0 && !(e->flags & FXF_LOCAL));
    assert(body->mesh >= 0 && body->texture >= 0 && body->mesh != e->mesh);
    const uint32_t per = lib->meshes[e->mesh].index_count;
    assert(per > 0 && per * 30 <= CAPACITY / 8 && lib->meshes[body->mesh].index_count == 3924);

    const float cam[] = {-2200, 0, 230}, right[] = {0, 1, 0}, up[] = {0, 0, 1};
    float origin[3] = {0};
    FxDraw draw;
    fx_world_init(&world, lib);
    const int handle = fx_spawn(&world, trail, origin);
    assert(handle >= 0);
    uint32_t peak = 0, amber = 0;
    for (int i = 0; i < 90; i++) {
        origin[1] += 30;
        fx_move(&world, handle, origin);
        fx_update(&world, 1.0f / 60);
        const uint32_t live = world.inst[0].em[0].count;
        uint32_t nv;
        assert(fx_build(&world, cam, right, up, vertices, CAPACITY, &draw, 1, &nv) == (live > 0));
        assert(nv == live * per);
        if (peak < live) peak = live;
        for (uint32_t j = 0; j < nv; j += per) {
            const uint8_t *color = vertices[j].color;
            amber += color[3] && color[0] > color[1] && color[1] > color[2];
        }
    }
    assert(peak >= 24 && amber >= peak);
    fx_deactivate(&world, handle);
    for (int i = 0; i < 90; i++) fx_update(&world, 1.0f / 60);
    assert(!fx_active(&world, handle));
    printf("Bs16 charged trail: all %u afterimages submitted at peak (%u vertices)\n", peak, peak * per);
}

static void bs02_spray_masks(const EffectLibrary *lib) {
    const char *names[] = {"bs02_arena_barrage", "bs02_arena_freezing", "bs02_arena_waterjet", "bs02_breath"};
    int mask = -1;
    for (unsigned k = 0; k < sizeof(names) / sizeof(*names); k++) {
        const int id = effects_find(lib, names[k]);
        assert(id >= 0);
        const FxSystem *s = &lib->systems[id];
        if (k < 2) assert(s->count == 3);
        for (uint32_t j = 0; j < s->count; j++) {
            const FxEmitter *e = &lib->emitters[s->first + j];
            if (k < 2 && j < 2) {
                assert(e->mesh < 0 && e->blend == FX_BLEND_TRANSLUCENT && e->material == FX_MAT_DEFAULT);
                assert(e->texture >= 0);
                if (mask < 0) mask = e->texture;
                assert(e->texture == mask);
            } else {
                if (k < 2) assert(e->mesh >= 0);
                assert(e->texture != mask);
            }
        }
    }
    const LevelTexture *t = &lib->textures[mask];
    assert(t->format == TEX_RGBA8 && t->width == 128 && t->height == 128);
    for (uint32_t i = 0; i < t->size; i += 4) {
        const uint8_t *p = t->data + i;
        assert(p[0] == p[3] && p[1] == p[3] && p[2] == p[3]);
    }
    /* Original DXT1 red samples after sRGB decode, including a soft midtone and the outer falloff. */
    assert(t->data[3] == 0);
    assert(abs(t->data[4 * (60 * 128 + 20) + 3] - 6) <= 1);
    assert(abs(t->data[4 * (64 * 128 + 64) + 3] - 48) <= 1);
    assert(abs(t->data[4 * (40 * 128 + 64) + 3] - 69) <= 1);
    puts("Cryosphere spray: both smoke layers use linear opacity without tinting the mask");
}

static void check_cryo_orbit(const EffectLibrary *lib, uint32_t first_system, uint32_t first_emitter) {
    const float tau = 6.28318530718f;
    unsigned seen = 0;
    for (uint32_t i = first_system; i < lib->system_count; i++) {
        const FxSystem *s = &lib->systems[i];
        const int barrage = !strcmp(s->name, "bs02_arena_barrage"), freezing = !strcmp(s->name, "bs02_arena_freezing");
        if (barrage || freezing) assert(s->count == 3);
        for (uint32_t j = 0; (barrage || freezing) && j < s->count; j++) {
            const FxEmitter *e = &lib->emitters[s->first + j];
            if (j == 2 && barrage) {
                assert(e->mesh >= 0 && !(e->flags & FXF_LOCAL) && !e->orbit[FXO_OFFSET].count);
                continue;
            }
            assert((e->mesh >= 0) == (j == 2));
            assert((e->flags & (FXF_LOCAL | FXF_KILL_ON_DEACTIVATE | FXF_VELOCITY_ALIGN)) ==
                   (unsigned)(FXF_LOCAL | (j == 2 ? FXF_VELOCITY_ALIGN : 0)));
            const float phase = j == 2 ? tau : .2f * tau, rate = j == 2 ? tau : .1f * tau;
            const float max[FXO_COUNT][3] = {{0, 50, 0}, {phase, phase, j == 2 ? 0 : phase}, {rate, rate, rate}};
            for (int k = 0; k < FXO_COUNT; k++) {
                const FxDist *d = &e->orbit[k];
                assert(d->count == 2 && d->dims == 3 && d->random == 1 && d->scale == 0 && d->start == 0);
                const float *v = lib->pool + d->offset;
                for (int n = 0; n < 12; n++) assert(fabsf(v[n] - (n % 6 < 3 ? 0 : max[k][n % 3])) < 1e-6f);
            }
            seen++;
        }
    }
    assert(seen == 5);
    seen = 0;
    for (uint32_t i = 0; i < lib->emitter_count; i++) {
        if (i < first_emitter) assert(!lib->emitters[i].orbit[FXO_OFFSET].count);
        seen += lib->emitters[i].orbit[FXO_OFFSET].count != 0;
    }
    assert(seen == 5);  /* Includes the separate arena breath, story freezing, and grounding as negative controls. */
}

static void cryo_orbit_banks(const char *fresh, const char *older) {
    EffectLibrary lib;
    char error[256];
    assert(effects_load(&lib, fresh, error, sizeof(error)) == 0);
    assert(lib.blob[4] == 5);
    check_cryo_orbit(&lib, 0, 0);
    effects_free(&lib);
    assert(effects_load(&lib, older, error, sizeof(error)) == 0);
    assert(lib.blob[4] == 3 || lib.blob[4] == 4);
    const uint32_t systems = lib.system_count, emitters = lib.emitter_count;
    assert(effects_append(&lib, fresh, error, sizeof(error)) == 0);
    check_cryo_orbit(&lib, systems, emitters);
    effects_free(&lib);
    puts("Cryosphere Orbit: five cooked modules and mixed-version pool offsets verified");
}

/* Each instanced draw, expanded from its records, must be the vertices the CPU would have written. */
static void mesh_instances(const EffectLibrary *lib) {
    enum { VERTICES = 32768, DRAWS = 256, RECORDS = 2048 };
    static EffectWorld w;
    static FxVertex stock[VERTICES], mixed[VERTICES];
    static FxDraw a[DRAWS], b[DRAWS];
    static FxMeshRecord records[RECORDS];
    static uint8_t ready[1024];
    const float cam[3] = {-2600, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1}, at[3] = {0, 100, 50};
    unsigned instanced = 0, systems = 0;
    assert(lib->mesh_count <= sizeof(ready));
    memset(ready, 1, sizeof(ready));
    for (uint32_t s = 0; s < lib->system_count; s++) {
        int plain = 0;
        for (uint32_t k = 0; k < lib->systems[s].count; k++) plain |= fx_mesh_plain(lib, &lib->emitters[lib->systems[s].first + k]);
        if (!plain) continue;
        fx_world_init(&w, lib);
        assert(fx_spawn(&w, (int)s, at) >= 0);
        systems++;
        for (int t = 0; t < 40; t++) {
            fx_update(&w, 1 / 60.0f);
            if (t % 6) continue;
            uint32_t va = 0, vb = 0;
            FxMeshBatch batch = {records, ready, 0, RECORDS};
            const uint32_t na = fx_build(&w, cam, right, up, stock, VERTICES, a, DRAWS, &va);
            w.mesh_batch = &batch;
            const uint32_t nb = fx_build(&w, cam, right, up, mixed, VERTICES, b, DRAWS, &vb);
            w.mesh_batch = NULL;
            assert(na == nb && va == vb);
            for (uint32_t i = 0; i < na; i++) {
                assert(a[i].first == b[i].first && a[i].count == b[i].count && a[i].texture == b[i].texture && a[i].blend == b[i].blend);
                const FxEmitter *e = &lib->emitters[lib->systems[s].first + b[i].source_emitter];
                assert(!a[i].instance_count && !b[i].instance_count == !(fx_mesh_plain(lib, e) && !b[i].lowres));
                const FxMesh *m = &lib->meshes[e->mesh < 0 ? 0 : e->mesh];
                for (uint32_t q = 0; b[i].instance_count && q < b[i].count; q++) {
                    const FxMeshRecord *r = &records[b[i].instance_first + q / m->index_count];
                    const float *v = m->vertices + 5 * m->indices[q % m->index_count];
                    const FxVertex *want = &stock[a[i].first + q];
                    for (int j = 0; j < 3; j++) {
                        const float p = r->row[j][0] * v[0] + r->row[j][1] * v[1] + r->row[j][2] * v[2] + r->row[j][3];
                        assert(fabsf(p - want->pos[j]) <= 1e-3f + 1e-5f * fabsf(p));
                    }
                    for (int j = 0; j < 2; j++) assert(fabsf(v[3 + j] * r->uv[j] + r->uv[2 + j] - want->uv[j]) < 1e-4f);
                    assert(!memcmp(r->color, want->color, 4));
                }
                instanced += b[i].instance_count;
            }
        }
    }
    printf("Instanced effect meshes match the expanded ones: %u systems, %u instances\n", systems, instanced);
    assert(systems > 20 && instanced > 1000);
}

/* Ray brings her own bank, so her stages load three: every stage system must survive the second append unchanged. */
static void ray_stage_banks(const char *base, const char *ray, const char *stage) {
    EffectLibrary lib, alone;
    char error[256] = "";
    assert(!effects_load(&lib, base, error, sizeof(error)) && !effects_append(&lib, ray, error, sizeof(error)));
    assert(!effects_append(&lib, stage, error, sizeof(error)));
    assert(!effects_load(&alone, stage, error, sizeof(error)));
    for (uint32_t i = 0; i < alone.system_count; i++) {
        const FxSystem *want = &alone.systems[i], *got = &lib.systems[lib.system_count - alone.system_count + i];
        assert(!strcmp(want->name, got->name) && want->count == got->count && effects_find(&lib, want->name) >= 0);
        for (uint32_t k = 0; k < want->count; k++) {
            const FxEmitter *x = &alone.emitters[want->first + k], *y = &lib.emitters[got->first + k];
            assert(x->material == y->material && x->flags == y->flags && (x->mesh < 0) == (y->mesh < 0) &&
                   (x->texture < 0) == (y->texture < 0));
            if (x->mesh >= 0) {
                const FxMesh *m = &alone.meshes[x->mesh], *n = &lib.meshes[y->mesh];
                assert(m->vertex_count == n->vertex_count && m->index_count == n->index_count &&
                       !memcmp(m->vertices, n->vertices, m->vertex_count * 5 * sizeof(float)));
            }
            if (x->texture >= 0) {
                const LevelTexture *t = &alone.textures[x->texture], *u = &lib.textures[y->texture];
                assert(t->size == u->size && !memcmp(t->data, u->data, t->size));
            }
            for (int d = 0; d < FXD_COUNT; d++) {
                const FxDist *p = &x->dists[d], *q = &y->dists[d];
                assert(p->count == q->count && p->dims == q->dims && p->random == q->random);
                if (p->count)
                    assert(!memcmp(alone.pool + p->offset, lib.pool + q->offset,
                                   (size_t)p->count * p->dims * (p->random ? 2 : 1) * sizeof(float)));
            }
        }
    }
    assert(effects_append(&lib, stage, error, sizeof(error)) != 0 && strstr(error, "too many"));
    mesh_instances(&lib);
    effects_free(&alone);
    effects_free(&lib);
    puts("Ray's and the stage's effect banks load together");
}

static unsigned shot_change(const LevelTexture *t, unsigned a, unsigned b) {
    const unsigned tile = t->width / BS13_SHOT_COLUMNS;
    unsigned sum = 0;
    for (unsigned i = 0; i < tile * tile * 4; i++) {
        const unsigned x = i % (tile * 4), row = i / (tile * 4);
        const uint8_t *p[2];
        for (int k = 0; k < 2; k++) {
            const unsigned f = k ? b : a;
            p[k] = t->data + 4 * tile * (f / BS13_SHOT_COLUMNS * t->width + f % BS13_SHOT_COLUMNS) + 4 * row * t->width + x;
        }
        sum += (unsigned)abs(*p[0] - *p[1]);
    }
    return sum;
}

/* Trinity's shots from their atlas: dense and violet to pink, looping without a jump, one quad per shot beside the live
   halo and trail, and gone with the shot. */
static void trinity_shot_test(const char *path) {
    static EffectLibrary library;
    char error[256];
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    LevelTexture atlas;
    uint8_t *pixels = bs13_shot_atlas(&library, &atlas, 0);
    assert(pixels);
    /* The importer's compiler may round a few edge pixels differently. */
    const int stored = bs13_shot_stored(&library, 0);
    assert(stored >= 0 && bs13_shot_stored(&library, 1) < 0);
    unsigned differing = 0;
    for (uint32_t i = 0; i < atlas.width * atlas.height; i++)
        differing += memcmp(pixels + 4 * i, library.textures[stored].data + 4 * i, 4) != 0;
    printf("Stored shot atlas: %u of %u pixels differ from a fresh bake\n", differing, atlas.width * atlas.height);
    assert(differing < atlas.width * atlas.height / 100);
    const unsigned tile = atlas.width / BS13_SHOT_COLUMNS;
    unsigned largest = 0;
    for (unsigned f = 0; f < BS13_SHOT_FRAMES; f++) {
        const uint8_t *image = pixels + 4 * tile * (f / BS13_SHOT_COLUMNS * atlas.width + f % BS13_SHOT_COLUMNS);
        unsigned core = 0, covered = 0, rgb[3] = {0};
        for (unsigned y = 0; y < tile; y++)
            for (unsigned x = 0; x < tile; x++) {
                const uint8_t *p = image + 4 * (y * atlas.width + x);
                if (x == 0 || y == 0 || x == tile - 1 || y == tile - 1) assert(!p[3]);
                const float dx = (float)x + .5f - tile * .5f, dy = (float)y + .5f - tile * .5f;
                if (dx * dx + dy * dy < tile * tile * .04f) core++, covered += p[3];
                for (int k = 0; k < 3; k++) rgb[k] += p[k];
            }
        assert(covered > core * 255 * 6 / 10 && rgb[0] > 3 * rgb[1] && rgb[2] > 3 * rgb[1]);
        if (f >= BS13_SHOT_LAUNCH) assert(covered > core * 255 * 9 / 10);
        if (f > BS13_SHOT_LAUNCH) {
            const unsigned change = shot_change(&atlas, f - 1, f);
            largest = change > largest ? change : largest;
        }
    }
    assert(shot_change(&atlas, BS13_SHOT_FRAMES - 1, BS13_SHOT_LAUNCH) <= largest);
    free(pixels);

    static EffectWorld world;
    static FxVertex vertices[32768];
    FxDraw draws[256];
    fx_world_init(&world, &library);
    const int id = effects_find(&library, "bs13_piece");
    world.shot_sprite.source = (unsigned)id + 1;
    world.shot_sprite.texture = (int)library.texture_count;
    int shots[22];
    for (int i = 0; i < 22; i++) shots[i] = fx_spawn_projectile(&world, id, (float[3]){0, i * 200.0f, 0});
    const float camera[3] = {-1000, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    unsigned sprites = 0;
    for (int frame = 0; frame < 240; frame++) {
        fx_update(&world, 1.0f / 60.0f);
        if (frame == 100) for (int i = 0; i < 22; i++) fx_deactivate(&world, shots[i]);
        uint32_t count;
        const uint32_t n = fx_build(&world, camera, right, up, vertices, 32768, draws, 256, &count);
        sprites = 0;
        for (uint32_t d = 0; d < n; d++) {
            if (draws[d].texture != world.shot_sprite.texture) {
                assert(draws[d].source_emitter < BS13_SHOT_FIRST);
                continue;
            }
            sprites++;
            for (int k = 0; k < 6; k++) {
                const float *uv = vertices[draws[d].first + k].uv;
                assert(uv[0] >= -1e-4f && uv[0] <= 1.0001f && uv[1] >= -1e-4f && uv[1] <= 1.0001f);
            }
        }
        if (frame < 100) assert(sprites == 22);
    }
    assert(!sprites);
    effects_free(&library);
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--trinity-shot")) {
        trinity_shot_test(argv[2]);
        return 0;
    }
    orbit_geometry();
    pool_report();
    if (argc == 5 && !strcmp(argv[1], "--ray-banks")) {
        ray_stage_banks(argv[2], argv[3], argv[4]);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "--cryo-orbit")) {
        cryo_orbit_banks(argv[2], argv[3]);
        return 0;
    }
    assert(argc == 2 || argc == 3);
    ray_wave_vertex_test();
    if (argc == 3 && !strcmp(argv[1], "--ray-stage")) {
        ray_stage_wave_bank(argv[2]);
        return 0;
    }
    EffectLibrary lib;
    char error[256];
    const int water_works = argc == 3 && !strcmp(argv[1], "--water-works");
    const int bs16_surface = argc == 3 && !strcmp(argv[1], "--bs16-puck");
    assert(effects_load(&lib, water_works || bs16_surface ? argv[2] : argv[1], error, sizeof(error)) == 0);
    if (bs16_surface) {
        bs16_puck_surface(&lib);
        bs16_smash_trail(&lib);
        effects_free(&lib);
        return 0;
    }
    bs16_smash_trail(&lib);
    bs02_spray_masks(&lib);
    if (water_works) {
        effects_free(&lib);
        return 0;
    }
    if (argc == 3) factory_panel_budget_test(&lib, argv[2]);
    battalion_rocket_test(&lib);
    aviator_wind_test(&lib, 0);
    aviator_wind_test(&lib, 1);
    turbine_scale_test(&lib);
    electric_hdr_test(&lib);
    electric_source_test(&lib);
    mip_test(&lib);
    speck_test(&lib);
    round_test(&lib);
    sphere_test(&lib);
    boss_absorb_silhouette(&lib);
    entrance_fx_under_load(&lib);
    finisher_budget_test(&lib);
    const int transform = effects_find(&lib, "beck_transform");
    assert(transform >= 0);
    const FxSystem *change = &lib.systems[transform];
    const int death_index = effects_find(&lib, "beck_death");
    assert(death_index >= 0 && lib.systems[death_index].count > 2);
    const FxEmitter *death_blocks = &lib.emitters[lib.systems[death_index].first + 2];
    unsigned colored_blocks = 0;
    for (uint32_t index = 0; index < change->count; index++) {
        const FxEmitter *emitter = &lib.emitters[change->first + index];
        if (emitter->mesh < 0) continue;
        assert(emitter->texture >= 0 && emitter->texture == death_blocks->texture);
        assert(emitter->blend == death_blocks->blend);
        const LevelTexture *texture = &lib.textures[emitter->texture];
        assert(texture->format == TEX_RGBA8);
        unsigned translucent = 0, opaque = 0;
        for (size_t texel = 0; texel < (size_t)texture->width * texture->height; texel++)
            if (texture->data[texel * 4 + 3] == 255) opaque++;
            else if (texture->data[texel * 4 + 3] > 0) translucent++;
        assert(translucent && opaque);
        const int slots[] = {FXD_START_ALPHA, FXD_ALPHA};
        for (unsigned slot = 0; slot < sizeof(slots) / sizeof(slots[0]); slot++)
            assert(memcmp(&emitter->dists[slots[slot]], &death_blocks->dists[slots[slot]], sizeof(FxDist)) == 0);
        const FxDist *color = &emitter->dists[FXD_COLOR];
        assert(color->count == 1 && color->dims == 3 && !color->random);
        assert(memcmp(color, &emitter->dists[FXD_START_COLOR], sizeof(FxDist)) == 0);
        assert(lib.pool[color->offset] == 0.0f);
        assert(fabsf(lib.pool[color->offset + 1] - 200.0f / 255.0f) < 1e-5f);
        assert(lib.pool[color->offset + 2] == 1.0f);
        const FxDist *alpha = &emitter->dists[FXD_ALPHA];
        assert(alpha->count == 21 && alpha->dims == 1);
        assert(lib.pool[alpha->offset] == 1.0f);
        assert(lib.pool[alpha->offset + alpha->count - 1] == 0.0f);
        colored_blocks++;
    }
    assert(colored_blocks == 3);
    {
        static EffectWorld fire_world;
        static FxVertex first_frame[32768], reordered_frame[32768];
        FxDraw fire_draws[256];
        const float origin[3] = {0, 0, 0}, camera[3] = {-960, 0, 250};
        const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
        fx_world_init(&fire_world, &lib);
        const int fire = effects_find(&lib, "gm31_crash");
        assert(fire >= 0);
        const int handle = fx_spawn(&fire_world, fire, origin);
        fx_warm(&fire_world, handle, 3);
        FxInstance *instance = &fire_world.inst[handle & 255];
        const FxSystem *system = &lib.systems[fire];
        for (uint32_t emitter = 0; emitter < system->count; emitter++)
            if (lib.emitters[system->first + emitter].material != FX_MAT_FLAME) instance->em[emitter].count = 0;
        uint32_t first_count = 0, reordered_count = 0;
        fx_build(&fire_world, camera, right, up, first_frame, 32768, fire_draws, 256, &first_count);
        assert(first_count > 0);
        for (uint32_t emitter = 0; emitter < system->count; emitter++) {
            FxEmitterState *state = &instance->em[emitter];
            for (uint32_t left = 0, end = state->count; left + 1 < end; left++) {
                const FxParticle swap = state->p[left];
                state->p[left] = state->p[--end];
                state->p[end] = swap;
            }
        }
        fx_build(&fire_world, camera, right, up, reordered_frame, 32768, fire_draws, 256, &reordered_count);
        assert(first_count == reordered_count);
        assert(!memcmp(first_frame, reordered_frame, first_count * sizeof(FxVertex)));
        fx_update(&fire_world, 0.1f);
        fx_build(&fire_world, camera, right, up, reordered_frame, 32768, fire_draws, 256, &reordered_count);
        assert(reordered_count > 0);
        assert(first_count != reordered_count || memcmp(first_frame, reordered_frame, first_count * sizeof(FxVertex)));
        puts("carrier fire: stable compositing across storage swaps, animation advances");
    }
    {
        static EffectWorld world;
        static FxVertex vertices[32768];
        FxDraw draws[256];
        const float origin[3] = {0, 0, 64}, camera[3] = {-760, 0, 200};
        const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
        fx_world_init(&world, &lib);
        const int handle = fx_spawn_impact(&world, transform, origin);
        for (int frame = 0; frame < 9; frame++) fx_update(&world, 1.0f / 60.0f);
        uint32_t vertex_count = 0;
        const uint32_t draw_count = fx_build(&world, camera, right, up, vertices, 32768, draws, 256, &vertex_count);
        printf("transformation: %u emitters, %u draws, %u vertices\n", change->count, draw_count, vertex_count);
        static EffectWorld shifted;
        static FxVertex shifted_vertices[32768];
        FxDraw shifted_draws[256];
        const float offset[3] = {-6000, 4000, 30000};
        float shifted_origin[3], shifted_camera[3];
        for (int axis = 0; axis < 3; axis++) {
            shifted_origin[axis] = origin[axis] + offset[axis];
            shifted_camera[axis] = camera[axis] + offset[axis];
        }
        fx_world_init(&shifted, &lib);
        fx_spawn_impact(&shifted, transform, shifted_origin);
        for (int frame = 0; frame < 9; frame++) fx_update(&shifted, 1.0f / 60.0f);
        uint32_t shifted_count = 0;
        assert(fx_build(&shifted, shifted_camera, right, up, shifted_vertices, 32768, shifted_draws, 256,
                        &shifted_count) == draw_count);
        assert(shifted_count == vertex_count);
        for (uint32_t vertex = 0; vertex < vertex_count; vertex++)
            for (int axis = 0; axis < 3; axis++)
                assert(fabsf(shifted_vertices[vertex].pos[axis] - offset[axis] - vertices[vertex].pos[axis]) < 0.03f);
        unsigned streaks = 0;
        for (uint32_t index = 0; index < change->count; index++) {
            const FxEmitter *emitter = &lib.emitters[change->first + index];
            const FxEmitterState *state = &world.inst[handle & 255].em[index];
            if (emitter->mesh >= 0) continue;
            assert(emitter->flags & FXF_VELOCITY_ALIGN);
            assert(!(emitter->flags & FXF_COLOR_FADE));
            const FxDist *alpha = &emitter->dists[FXD_ALPHA];
            assert(alpha->count == 1 && lib.pool[alpha->offset] == 1.0f);
            streaks += state->count;
            for (uint32_t particle = 0; particle < state->count; particle++) {
                const FxParticle *entry = &state->p[particle];
                const float speed = sqrtf(entry->vel[0] * entry->vel[0] + entry->vel[1] * entry->vel[1] +
                                          entry->vel[2] * entry->vel[2]);
                assert(fabsf(speed - 2800.0f) < 0.01f);
                assert(entry->camera_offset == 300.0f);
            }
        }
        assert(draw_count == change->count);
        assert(streaks == 80 && draws[0].count == streaks * 6);
        assert(fx_build(&world, camera, right, up, vertices, 4096, draws, 256, &vertex_count) > 0);
        assert(vertex_count <= 4096 && draws[0].count == streaks * 6);
        float reach = 0.0f;
        for (uint32_t vertex = 0; vertex < draws[0].count; vertex++) {
            assert(vertices[vertex].color[3] > 0);
            const float depth = vertices[vertex].pos[0] - camera[0];
            if (depth > 1.0f)
                reach = fmaxf(reach, fabsf(vertices[vertex].pos[1]) * -camera[0] / depth);
        }
        assert(reach > 350.0f);
        for (uint32_t index = 0; index < change->count; index++) {
            const FxEmitter *emitter = &lib.emitters[change->first + index];
            if (emitter->mesh >= 0) {
                world.inst[handle & 255].em[index].count = 0;
                continue;
            }
            FxEmitterState *state = &world.inst[handle & 255].em[index];
            state->count = 1;
            state->p[0].pos[0] = camera[0] + 310;
            state->p[0].pos[1] = camera[1];
            state->p[0].pos[2] = camera[2];
        }
        fx_build(&world, camera, right, up, vertices, 32768, draws, 256, &vertex_count);
        assert(vertex_count == 0);
    }
    const int whirl = effects_find(&lib, "bs07_whirl_air");
    if (whirl >= 0) {
        const FxEmitter *emitter = &lib.emitters[lib.systems[whirl].first];
        assert(emitter->texture >= 0);
        const LevelTexture *texture = &lib.textures[emitter->texture];
        assert(texture->format == TEX_RGBA8);
        unsigned transparent = 0, visible = 0;
        for (size_t texel = 0; texel < (size_t)texture->width * texture->height; texel++) {
            const uint8_t *pixel = texture->data + texel * 4;
            assert(pixel[0] == pixel[3] && pixel[1] == pixel[3] && pixel[2] == pixel[3]);
            transparent += pixel[3] == 0;
            visible += pixel[3] > 0;
        }
        assert(transparent > 0 && visible > 0);
    }
    const int brandish_slash = effects_find(&lib, "spw07_slash");
    if (brandish_slash >= 0) {
        /* eff_slash_m: the arc mesh's UVs sit in the opacity texture's black part until the dynamic-parameter V
           offset wipes the band across it. */
        const FxEmitter *arc = &lib.emitters[lib.systems[brandish_slash].first];
        assert((arc->flags & FXF_UV_SCROLL_V) && arc->dists[FXD_DYNAMIC].count > 1 && arc->mesh >= 0);
        const FxMesh *mesh = &lib.meshes[arc->mesh];
        const LevelTexture *texture = &lib.textures[arc->texture];
        const FxDist *dyn = &arc->dists[FXD_DYNAMIC];
        unsigned static_hits = 0, swept_hits = 0;
        for (uint32_t sample = 0; sample < dyn->count; sample++) {
            const float offset = arc->scroll * lib.pool[dyn->offset + sample * dyn->dims];
            for (uint32_t v = 0; v < mesh->vertex_count; v++) {
                const float *uv = mesh->vertices + v * 5 + 3;
                for (int scrolled = 0; scrolled < 2; scrolled++) {
                    float tv = uv[1] + (scrolled ? offset : 0.0f);
                    tv -= floorf(tv);
                    const uint32_t x = (uint32_t)(fminf(fmaxf(uv[0], 0.0f), 0.999f) * texture->width);
                    const uint32_t y = (uint32_t)(tv * texture->height) % texture->height;
                    const unsigned hit = texture->data[(y * texture->width + x) * 4 + 3] > 128;
                    if (scrolled) swept_hits += hit;
                    else static_hits += hit;
                }
            }
        }
        assert(static_hits == 0 && swept_hits > 0);
    }
    {
        /* The dash 'Dust' sparks (velocity-aligned sprites, AlphaOverLife from 1, colour 4) load at 40% opacity. */
        const FxSystem *dash = &lib.systems[effects_find(&lib, "dash")];
        const FxEmitter *dust = &lib.emitters[dash->first + 3];
        assert((dust->flags & FXF_VELOCITY_ALIGN) && dust->mesh < 0 && dust->dists[FXD_ALPHA].count > 0);
        assert(fabsf(lib.pool[dust->dists[FXD_ALPHA].offset] - 0.4f) < 1e-4f);
        assert(fabsf(lib.pool[dust->dists[FXD_COLOR].offset] - 4.0f) < 1e-4f);
        /* Zk04 detergent droplets: the small sprite emitter (size 5), alpha 1 -> 0.4. */
        const int detergent = effects_find(&lib, "zk04_detergent");
        if (detergent >= 0) {
            const FxEmitter *drops = &lib.emitters[lib.systems[detergent].first];
            assert(drops->mesh < 0 && drops->dists[FXD_ALPHA].count > 0 && drops->dists[FXD_SIZE].count > 0);
            assert(fabsf(lib.pool[drops->dists[FXD_SIZE].offset] - 5.0f) < 1e-4f);
            assert(fabsf(lib.pool[drops->dists[FXD_ALPHA].offset] - 0.4f) < 1e-4f);
        }
    }
    mesh_reuse_test(&lib);
    static EffectWorld world;
    static FxVertex verts[32768];
    FxDraw draws[128];
    {
        const int wall = effects_find(&lib, "bs01_crash");
        assert(wall >= 0);
        unsigned wall_emitters = 0;
        for (uint32_t emitter = 0; emitter < lib.systems[wall].count; emitter++) {
            const FxEmitter *material = &lib.emitters[lib.systems[wall].first + emitter];
            if (material->material != FX_MAT_PYRO_WALL) continue;
            assert(material->texture >= 0 && material->tex2 >= 0);
            assert(material->blend == FX_BLEND_ADDITIVE && (material->flags & FXF_FIRE));
            assert(fx_pattern_mode(material->material) == 8.0f);
            wall_emitters++;
        }
        assert(wall_emitters > 0);
    }
    {
        const char *const finishes[] = {"ray_finish_space", "ray_finish_flame", "ray_finish_laser",
                                        "ray_finish_final", "ray_finish_vanish", "ray_finish_start", "ray_finish_end"};
        for (unsigned effect = 0; effect < sizeof(finishes) / sizeof(finishes[0]); effect++) {
            const int system = effects_find(&lib, finishes[effect]);
            assert(system >= 0 && lib.systems[system].count > 0);
        }
        const FxEmitter *space = &lib.emitters[lib.systems[effects_find(&lib, finishes[0])].first];
        assert(space->material == FX_MAT_RAY_SPACE && space->texture >= 0 && space->tex2 >= 0 && space->scroll == 1);
        for (int k = 2; k <= 3; k++) {  /* the lasers keep their rim colour; Ray's boss fight keeps its own look */
            const FxEmitter *beam = &lib.emitters[lib.systems[effects_find(&lib, finishes[k])].first];
            assert(beam->material == FX_MAT_RAY_BEAM && beam->blend == FX_BLEND_OPAQUE && beam->dists[FXD_COLOR].count);
            assert(lib.meshes[beam->mesh].basis);
        }
        /* The teleport's glow turns from black to violet: its dynamic parameter dims the particle colour's red. */
        const FxEmitter *glow = &lib.emitters[lib.systems[effects_find(&lib, finishes[4])].first + 1];
        float light[3] = {0};
        const FxDist *color = &glow->dists[FXD_COLOR];
        for (int k = 0; k < color->count * 3; k++) light[k % 3] += lib.pool[color->offset + k];
        assert(light[2] > 2 * light[0] && light[0] > 0 && light[1] == 0);
        /* The final laser's electric rings all fit into the game's vertex budget. */
        const float origin[3] = {0}, eye[3] = {-300, 300, 40}, right[3] = {0.7f, 0.7f, 0}, up[3] = {0, 0, 1};
        fx_world_init(&world, &lib);
        assert(fx_spawn_projectile(&world, effects_find(&lib, finishes[3]), origin) >= 0);
        for (int frame = 0; frame < 55; frame++) fx_update(&world, 1 / 60.0f);
        uint32_t used = 0, rings = 0;
        const uint32_t count = fx_build(&world, eye, right, up, verts, 32768, draws, 128, &used);
        for (uint32_t k = 0; k < count; k++)
            if (draws[k].material == FX_MAT_ELECTRIC) rings += draws[k].count / 1080;
        assert(rings >= 12 && used <= 32768);
    }
    {
        /* Fire/explosion emitters are tagged and their draws marked for the flame-opacity shaders; the Battalion
           blast's ring/hole emitters are not fire. */
        const char *const fires[] = {"explode", "explode_large", "spw05_explosion", "bs05_explosion", "spw01_blast"};
        for (int f = 0; f < 5; f++) {
            const int system = effects_find(&lib, fires[f]);
            assert(system >= 0);
            unsigned tagged = 0;
            for (uint32_t k = 0; k < lib.systems[system].count; k++)
                tagged += (lib.emitters[lib.systems[system].first + k].flags & FXF_FIRE) != 0;
            assert(tagged > 0);
        }
        const float at[3] = {0, 0, 80}, eye[3] = {-760, 0, 150}, side[3] = {0, 1, 0}, top[3] = {0, 0, 1};
        fx_world_init(&world, &lib);
        assert(fx_spawn(&world, effects_find(&lib, "spw05_explosion"), at) >= 0);
        for (int frame = 0; frame < 6; frame++) fx_update(&world, 1.0f / 60.0f);
        uint32_t count = 0;
        const uint32_t nd = fx_build(&world, eye, side, top, verts, 32768, draws, 128, &count);
        unsigned fire = 0, other = 0;
        for (uint32_t i = 0; i < nd; i++) {
            fire += draws[i].fire && draws[i].material == FX_MAT_DEFAULT;
            other += !draws[i].fire;
        }
        assert(fire > 0 && other > 0);
        printf("fire coverage: %u fire and %u other spw05_explosion draws\n", fire, other);
    }
    const char *names[]={"shot","dash"};
    const float origin[3]={0,0,80}, camera[3]={-760,0,150}, right[3]={0,1,0}, up[3]={0,0,1};
    {
        const int death = effects_find(&lib, "beck_death");
        assert(death >= 0 && lib.systems[death].count > 0);
        fx_world_init(&world, &lib);
        const int cosmetic = effects_find(&lib, "dash");
        for (int instance = 0; instance < FX_MAX_INSTANCES; instance++)
            assert(fx_spawn(&world, cosmetic, origin) >= 0);
        const int handle = fx_spawn_projectile(&world, death, origin);
        assert(handle >= 0 && fx_alive(&world, handle));
        fx_world_init(&world, &lib);
        const int isolated = fx_spawn_projectile(&world, death, origin);
        for (int frame = 0; frame < 222; frame++) {
            fx_update(&world, 1.0f / 60.0f);
            if (frame != 5 && frame != 29 && frame != 89) continue;
            uint32_t count = 0;
            assert(fx_build(&world, camera, right, up, verts, 32768, draws, 128, &count) > 0);
            unsigned blue = 0;
            for (uint32_t vertex = 0; vertex < count; vertex++)
                blue += verts[vertex].color[3] > 0 && verts[vertex].color[2] > verts[vertex].color[0];
            assert(blue > 0);
        }
        fx_kill(&world, isolated);
        assert(!fx_alive(&world, isolated));
        puts("Beck death: prioritized burst/core/trailing pixels, explicit cleanup at checkpoint return");
    }
    for (int n=0;n<2;n++) {
        fx_world_init(&world,&lib);
        const int sys=effects_find(&lib,names[n]);
        assert(sys>=0);
        assert(fx_spawn(&world,sys,origin)>=0);
        unsigned visible_frames=0;
        for (int i=0;i<10;i++) {
            fx_update(&world,1.0f/60);
            uint32_t nv=0;
            uint32_t nd=fx_build(&world,camera,right,up,verts,16384,draws,128,&nv);
            unsigned coloured=0;
            for (uint32_t v=0;v<nv;v++)
                if(verts[v].color[3] && (verts[v].color[0]||verts[v].color[1]||verts[v].color[2]))coloured++;
            if(nd && coloured)visible_frames++;
        }
        assert(visible_frames>0);
        printf("%s: visible geometry in %u/10 frames\n",names[n],visible_frames);
    }
    const char *beams[] = {"zk09_barrier", "zk09_barrier_detail", "zk09_laser"};
    const int weak_system = effects_find(&lib, "weak");
    assert(weak_system >= 0 && lib.systems[weak_system].count == 3);
    const float weak_colors[][3] = {{0, 0.518f, 1}, {1, 0, 0}, {1, 0.786f, 0}, {0, 1, 0.518f}, {0.973f, 0, 1}};
    const FxEmitter *weak_burst = &lib.emitters[lib.systems[weak_system].first + 1];
    assert(weak_burst->loops == 1 && weak_burst->burst_count == 1 && weak_burst->burst_particles[0] == 20);
    assert(weak_burst->material == FX_MAT_WEAK_BURST && weak_burst->texture >= 0);
    const FxEmitter *weak_lattice = &lib.emitters[lib.systems[weak_system].first + 2];
    assert(weak_lattice->material == FX_MAT_WEAK_LATTICE && weak_lattice->texture >= 0);
    assert(fx_pattern_mode(weak_burst->material) == 5.0f && fx_pattern_mode(weak_lattice->material) == 4.0f);
    /* Brandish's whirl arcs: masked eff_slash_m strands, drawn additively as light */
    const int spin = effects_find(&lib, "spw07_whirl");
    assert(spin >= 0 && lib.systems[spin].count == 3);
    for (uint32_t k = 0; k < 2; k++) {
        const FxEmitter *arc = &lib.emitters[lib.systems[spin].first + k];
        assert(arc->material == FX_MAT_STRAND && arc->blend == FX_BLEND_ADDITIVE && arc->texture >= 0);
    }
    assert(fx_pattern_mode(FX_MAT_STRAND) == 6.0f);
    for (int color = 0; color < 5; color++) {
        fx_world_init(&world, &lib);
        const int handle = fx_spawn(&world, weak_system, origin);
        assert(handle >= 0);
        fx_set_tint(&world, handle, weak_colors[color][0], weak_colors[color][1], weak_colors[color][2]);
        fx_set_scale(&world, handle, color == 4 ? 2.0f : 1.0f);
        for (int frame = 0; frame < 180; frame++) {
            fx_update(&world, 1.0f / 60.0f);
            const FxInstance *instance = &world.inst[handle & 255];
            assert(fx_alive(&world, handle));
            if (frame == 0) {
                assert(instance->em[1].bursts_done == 1);
                assert(instance->em[1].count >= weak_burst->burst_particles[0]);
            }
            if (frame >= 30) assert(instance->em[1].count == 0 && instance->em[1].finished);
            if (frame != 10 && frame != 179) continue;
            uint32_t count = 0;
            const uint32_t draw_count = fx_build(&world, camera, right, up, verts, 32768, draws, 128, &count);
            assert(draw_count > 0 && count > 0);
            if (color == 0 && frame == 179) {
                uint32_t measured = 0;
                world.build_observer = observe_build;
                assert(fx_build(&world, camera, right, up, verts, 32768, draws, 128, &measured) == draw_count);
                assert(measured == count && build_observed[0] == count && !build_observed[1] && !build_observed[2]);
                memset(build_observed, 0, sizeof(build_observed));
                assert(!fx_build(&world, camera, right, up, verts, 0, draws, 128, &measured));
                assert(!measured && !build_observed[0] && build_observed[1] && !build_observed[2]);
                memset(build_observed, 0, sizeof(build_observed));
                assert(!fx_build(&world, camera, right, up, verts, 32768, draws, 0, &measured));
                assert(!measured && !build_observed[0] && !build_observed[1] && build_observed[2]);
                world.build_observer = NULL;
                assert(fx_build(&world, camera, right, up, verts, 32768, draws, 128, &measured) == draw_count);
            }
            int animated = 0;
            for (uint32_t draw = 0; draw < draw_count; draw++) {
                if (draws[draw].material < FX_MAT_WEAK_LATTICE) continue;
                assert(draws[draw].blend == FX_BLEND_TRANSLUCENT && draws[draw].scroll > 0.0f);
                animated++;
            }
            assert(animated > 0);
            for (uint32_t vertex = 0; vertex < count; vertex++) {
                for (int axis = 0; axis < 3; axis++)
                    if (weak_colors[color][axis] == 0.0f) assert(verts[vertex].color[axis] == 0);
            }
        }
        fx_deactivate(&world, handle);
        for (int frame = 0; frame < 60; frame++) fx_update(&world, 1.0f / 60.0f);
        assert(!fx_alive(&world, handle));
    }
    puts("weak: all five colors retain the 20-block onset, persistent loop and clean shutdown");
    for (int beam = 0; beam < 3; beam++) {
        const int system = effects_find(&lib, beams[beam]);
        if (system < 0) continue;
        fx_world_init(&world, &lib);
        const int handle = fx_spawn_projectile(&world, system, origin);
        assert(handle >= 0);
        const float end[3] = {0, 0, 280};
        fx_set_beam(&world, handle, origin, end, 384.0f);
        const FxInstance *instance = &world.inst[handle & 255];
        assert(fabsf(instance->rot[0]) < 0.001f && fabsf(instance->rot[1]) < 0.001f);
        assert(fabsf(instance->rot[2] * 384.0f - 200.0f) < 0.001f);
        assert(fabsf(instance->rot[4]) < 0.001f);
        for (int frame = 0; frame < 180; frame++) fx_update(&world, 1.0f / 60.0f);
        uint32_t count = 0;
        const uint32_t draw_count = fx_build(&world, camera, right, up, verts, 16384, draws, 128, &count);
        assert(draw_count > 0);
        assert(count > 0);
        int animated = 0;
        for (uint32_t draw = 0; draw < draw_count; draw++) {
            if (draws[draw].material != FX_MAT_BEAM) continue;
            animated++;
            assert(draws[draw].texture >= 0 && draws[draw].scroll > 0);
            if (beam == 2) assert(draws[draw].tex2 >= 0);
        }
        if (beam > 0) assert(animated > 0);
        fx_kill(&world, handle);
        assert(!world.inst[handle & 255].alive);
        assert(!fx_alive(&world, handle));
        printf("%s: persistent beam geometry and transform ok\n", beams[beam]);
    }
    const int barrier = effects_find(&lib, "zk09_barrier");
    const int core = effects_find(&lib, "zk09_barrier_detail");
    if (barrier >= 0 && core >= 0) {
        fx_world_init(&world, &lib);
        assert(fx_spawn(&world, barrier, origin) >= 0);
        const int hazard = fx_spawn_projectile(&world, core, origin);
        assert(hazard >= 0);
        for (int frame = 0; frame < 180; frame++) fx_update(&world, 1.0f / 60.0f);
        uint32_t count = 0;
        assert(fx_build(&world, camera, right, up, verts, 16384, draws, 128, &count) > 0);
        assert(draws[0].texture == lib.emitters[lib.systems[core].first].texture);
        assert(fx_alive(&world, hazard));
        const int pit = effects_find(&lib, "eff_InstantDeath");
        assert(pit >= 0);
        fx_world_init(&world, &lib);
        const int trap = fx_spawn(&world, pit, origin);
        for (int frame = 0; frame < 300; frame++) fx_update(&world, 1.0f / 60.0f);
        const uint32_t draw_count = fx_build(&world, camera, right, up, verts, 16384, draws, 128, &count);
        assert(fx_alive(&world, trap) && draw_count > 0 && count > 0);
        assert(draws[0].material == FX_MAT_ELECTRIC && draws[0].scroll > 0);
        const float scroll = draws[0].scroll;
        fx_update(&world, 1.0f / 60.0f);
        assert(fx_build(&world, camera, right, up, verts, 16384, draws, 128, &count) > 0);
        assert(draws[0].scroll != scroll);
        puts("pit traps: persistent electric mesh and animated material ok");
    }
    const char *boss_effects[] = {"bs10_cutter", "bs10_spray", "bs10_debris", "boss_space", "boss_xell"};
    for (int effect = 0; effect < 5; effect++) {
        const int system = effects_find(&lib, boss_effects[effect]);
        if (system < 0) continue;
        fx_world_init(&world, &lib);
        const int handle = fx_spawn_projectile(&world, system, origin);
        assert(handle >= 0);
        int visible = 0, tunnel = 0;
        for (int frame = 0; frame < 240; frame++) {
            fx_update(&world, 1.0f / 60.0f);
            uint32_t count = 0;
            const uint32_t draw_count = fx_build(&world, camera, right, up, verts, 16384, draws, 128, &count);
            visible |= draw_count > 0 && count > 0;
            for (uint32_t draw = 0; draw < draw_count; draw++)
                tunnel |= draws[draw].material == FX_MAT_XELL_SPACE && draws[draw].texture >= 0 && draws[draw].scroll > 0;
        }
        assert(visible);
        if (effect == 3) assert(tunnel);
        fx_kill(&world, handle);
        assert(!fx_alive(&world, handle));
    }
    /* ItemEffect: additive rainbow cones, visible (not the source's 0.01 alpha) and changing colour over life. */
    const int glow = effects_find(&lib, "item_glow");
    assert(glow >= 0);
    {
        fx_world_init(&world, &lib);
        const int handle = fx_spawn(&world, glow, origin);
        assert(handle >= 0);
        fx_warm(&world, handle, 1.0f);
        for (int frame = 0; frame < 90; frame++) fx_update(&world, 1.0f / 60.0f);
        uint32_t count = 0;
        const uint32_t draw_count = fx_build(&world, camera, right, up, verts, 32768, draws, 128, &count);
        assert(draw_count > 0 && count > 0);
        float peak = 0, red = 0, green = 0;
        for (uint32_t draw = 0; draw < draw_count; draw++)
            assert(draws[draw].blend == FX_BLEND_ADDITIVE && draws[draw].texture >= 0);
        for (uint32_t vertex = 0; vertex < count; vertex++) {
            peak = fmaxf(peak, verts[vertex].color[3] / 255.0f);
            red = fmaxf(red, (float)verts[vertex].color[0] - verts[vertex].color[1]);
            green = fmaxf(green, (float)verts[vertex].color[1] - verts[vertex].color[0]);
        }
        assert(peak > .3f && red > 10 && green > 10);
        fx_kill(&world, handle);
    }
    const int space = effects_find(&lib, "boss_space"), release = effects_find(&lib, "boss_xell");
    if (space >= 0 && release >= 0) {
        fx_world_init(&world, &lib);
        assert(fx_spawn(&world, space, origin) >= 0);
        assert(fx_spawn_projectile(&world, release, origin) >= 0);
        for (int frame = 0; frame < 240; frame++) fx_update(&world, 1.0f / 60.0f);
        uint32_t count = 0;
        const uint32_t draw_count = fx_build(&world, camera, right, up, verts, 32768, draws, 128, &count);
        int release_meshes = 0, tunnel = 0;
        for (uint32_t draw = 0; draw < draw_count; draw++) {
            release_meshes += draws[draw].texture == -1 && draws[draw].count >= 1944;
            tunnel |= draws[draw].material == FX_MAT_XELL_SPACE;
        }
        assert(release_meshes == 2 && tunnel);
        puts("boss finisher: release meshes and tunnel share the runtime vertex budget");
    }
    /* Its glints live 0..1 s: one drawn just above 0 must not count as an endless particle. */
    const int appear = effects_find(&lib, "enemy_appear");
    if (appear >= 0) {
        fx_world_init(&world, &lib);
        for (int run = 0; run < 5000; run++) {
            const int handle = fx_spawn(&world, appear, origin);
            for (int frame = 0; frame < 150 && fx_alive(&world, handle); frame++) fx_update(&world, 1.0f / 60.0f);
            assert(!fx_alive(&world, handle));
        }
    }
    smoke_pack_test(&lib);
    effects_free(&lib);
    return 0;
}