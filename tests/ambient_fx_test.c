/* Placed level effects: City fires, weather, the late spike glow, and the Capitol fountain. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ambient_fx.h"
#include "material_fx.h"

static void capitol_fountain(const char *level_path, const char *effects_path, const char *stage_effects_path) {
    static Level level;
    static EffectLibrary lib;
    char error[256];
    assert(level_load(&level, level_path, error, sizeof(error)) == 0);
    assert(effects_load(&lib, effects_path, error, sizeof(error)) == 0);
    assert(effects_find(&lib, "eff_fountain") < 0);
    assert(effects_append(&lib, stage_effects_path, error, sizeof(error)) == 0);
    const int system = effects_find(&lib, "eff_fountain");
    assert(system >= 0 && lib.systems[system].count == 10);
    const FxEmitter *emitters = lib.emitters + lib.systems[system].first;
    unsigned meshes = 0;
    for (unsigned i = 0; i < lib.systems[system].count; i++) {
        assert(emitters[i].texture >= 0 && emitters[i].loops == 0);
        meshes += emitters[i].mesh >= 0;
    }
    assert(meshes == 1);

    unsigned basin = 0, sheets = 0;
    for (uint32_t i = 0; i < level.batch_count; i++) {
        const LevelBatch *b = &level.batches[i];
        if ((b->flags & ~BATCH_TWO_SIDED) != (BATCH_ALPHA | BATCH_FOUNTAIN)) continue;
        assert(fabsf(b->center[1] - 82104) < 400 && fabsf(b->center[2] - 1632) < 250);
        assert(b->diffuse >= 0 && level.textures[b->diffuse].format == TEX_DXT5);
        assert(!(level.textures[b->diffuse].flags & LEVEL_TEXTURE_CLAMP));
        if (b->flags & BATCH_TWO_SIDED) sheets++;
        else basin++;
    }
    assert(basin == 1 && sheets > 0);
    float motion[4], wrapped[4];
    fountain_params(1.25f, 1, motion);
    fountain_params(21.25f, 1, wrapped);
    assert(motion[0] == 1.25f && motion[1] == 1 && !memcmp(motion, wrapped, sizeof(motion)));
    fountain_params(1.25f, 0, motion);
    assert(motion[0] == 1.25f && motion[1] == 0);

    AmbientFx a;
    ambient_fx_init(&a, &level, &lib);
    int placed = -1;
    for (uint32_t i = 0; i < a.count; i++) {
        if (a.system[i] != system) continue;
        assert(placed == -1);
        placed = (int)i;
    }
    assert(placed >= 0);
    const LevelEmitter *actor = &level.emitters[placed];
    assert(actor->pos[0] == 2264 && actor->pos[1] == 82104 && actor->pos[2] == 1872 && actor->scale == 1);
    Camera cam = {.pos = {-2400, 82048, 1632}};
    View view;
    camera_view(&cam, &view);
    static EffectWorld w;
    fx_world_init(&w, &lib);
    ambient_fx_update(&a, &w, &level, &view, &cam);
    const int handle = a.handle[placed];
    assert(a.running == 1 && fx_alive(&w, handle));
    for (unsigned i = 0; i < 180; i++) fx_update(&w, 1.0f / 60.0f);
    assert(fx_alive(&w, handle));
    unsigned particles = 0;
    for (unsigned i = 0; i < lib.systems[system].count; i++) {
        unsigned count = w.inst[handle & 0xff].em[i].count;
        assert(count > 0);
        particles += count;
    }
    assert(particles <= 86); /* sum of the retail PeakActiveParticles */
    static FxVertex verts[8192];
    FxDraw draws[128];
    uint32_t nv = 0;
    assert(fx_build(&w, cam.pos, view.right, view.up, verts, 8192, draws, 128, &nv) > 0);
    unsigned visible = 0;
    for (uint32_t i = 0; i < nv; i++) visible += verts[i].color[3] != 0;
    assert(visible > 0);
    printf("Capitol fountain: %u basin / %u sheet batches, %u particles, %u visible vertices\n",
           basin, sheets, particles, visible);
    cam.pos[1] -= 20000;
    camera_view(&cam, &view);
    ambient_fx_update(&a, &w, &level, &view, &cam);
    assert(!a.running && !fx_alive(&w, handle));
    effects_free(&lib);
    level_free(&level);
}

int main(int argc, char **argv) {
    if (argc == 5 && strcmp(argv[1], "--capitol") == 0) {
        capitol_fountain(argv[2], argv[3], argv[4]);
        return 0;
    }
    assert(argc == 3);
    static Level level;
    static EffectLibrary lib;
    char error[256];
    assert(level_load(&level, argv[1], error, sizeof(error)) == 0);
    assert(effects_load(&lib, argv[2], error, sizeof(error)) == 0);
    static AmbientFx a;
    ambient_fx_init(&a, &level, &lib);
    unsigned fires = 0, first = 0;
    for (uint32_t i = 0; i < a.count; i++)
        if (a.system[i] >= 0 && !strncmp(lib.systems[a.system[i]].name, "eff_blaze", 9) && !fires++) first = i;
    assert(fires == 75);
    static EffectWorld w;
    fx_world_init(&w, &lib);
    Camera cam = {0};
    const float *p = level.emitters[first].pos;
    cam.pos[0] = p[0] - 2500.0f;
    cam.pos[1] = p[1];
    cam.pos[2] = p[2] + 300.0f;
    View view;
    camera_view(&cam, &view);
    ambient_fx_update(&a, &w, &level, &view, &cam);
    assert(a.running > 0 && a.running < FX_MAX_INSTANCES);
    fx_update(&w, 1.0f / 60.0f);
    static FxVertex verts[32768];
    FxDraw draws[256];
    uint32_t nv = 0, flame = 0, smoke = 0;
    const uint32_t nd = fx_build(&w, cam.pos, view.right, view.up, verts, 32768, draws, 256, &nv);
    for (uint32_t i = 0; i < nd; i++) {
        flame += draws[i].material == FX_MAT_FLAME && draws[i].blend == FX_BLEND_MASKED;
        smoke += draws[i].material == FX_MAT_SMOKE && draws[i].tex2 >= 0 && draws[i].tex3 >= 0;
    }
    printf("%u fires placed, %u running, %u flame and %u smoke draws, %u vertices\n", fires, a.running, flame, smoke, nv);
    assert(flame > 0 && smoke > 0);
    const int previous = a.handle[first];
    assert(fx_alive(&w, previous));
    const int gameplay = fx_spawn_projectile(&w, effects_find(&lib, "shot"), p);
    assert(fx_alive(&w, gameplay));
    ambient_fx_stop(&a, &w);
    ambient_fx_stop(&a, &w);
    assert(!a.running && !fx_alive(&w, previous) && fx_alive(&w, gameplay));
    for (uint32_t emitter = 0; emitter < a.count; emitter++) assert(a.handle[emitter] == -1);
    ambient_fx_update(&a, &w, &level, &view, &cam);
    assert(a.running > 0 && fx_alive(&w, a.handle[first]) && a.handle[first] != previous);
    assert(w.inst[a.handle[first] & 0xff].age >= AMBIENT_WARM_SECONDS);
    assert(fx_alive(&w, gameplay));
    fx_kill(&w, gameplay);
    puts("ambient suspension: removes placed effects, preserves gameplay, resumes warmed effects");
    /* Far away again: everything stops. */
    cam.pos[1] += 200000.0f;
    camera_view(&cam, &view);
    ambient_fx_update(&a, &w, &level, &view, &cam);
    assert(a.running == 0);
    ambient_fx_init(&a, &level, NULL);
    assert(a.rain_system == -1 && a.rain_handle == -1);
    ambient_fx_weather(&a, &w, 1, 2035);
    assert(a.rain_handle == -1);
    ambient_fx_init(&a, &level, &lib);
    assert(a.rain_system >= 0);
    {
        ambient_fx_weather(&a, &w, 1, 2035);
        assert(a.rain_handle >= 0);
        const int handle = a.rain_handle;
        cam.pos[0] = -2400;
        cam.pos[1] = 2035;
        cam.pos[2] = 576;
        camera_view(&cam, &view);
        nv = 0;
        const unsigned rain_draws = fx_build(&w, cam.pos, view.right, view.up, verts, 32768, draws, 256, &nv);
        unsigned visible = 0;
        float maximum_u = 0;
        for (uint32_t vertex = 0; vertex < nv; vertex++) {
            visible += verts[vertex].color[3] > 0;
            maximum_u = fmaxf(maximum_u, verts[vertex].uv[0]);
        }
        printf("rain: %u draws, %u vertices, %u nontransparent vertices\n", rain_draws, nv, visible);
        assert(rain_draws > 0 && nv > 0 && visible > 0);
        assert(maximum_u == 12);
        unsigned particles = 0;
        for (unsigned emitter = 0; emitter < lib.systems[a.rain_system].count; emitter++)
            particles += w.inst[handle & 0xff].em[emitter].count;
        assert(particles >= 6 && particles <= 10);  /* half the original's ~16 sheets (particles.c effects_load) */
        ambient_fx_weather(&a, &w, 1, 2200);
        assert(a.rain_handle == handle && w.inst[handle & 0xff].origin[1] == 2200);
        ambient_fx_weather(&a, &w, 0, 33048);
        assert(a.rain_handle == -1 && !w.inst[handle & 0xff].alive);
        ambient_fx_weather(&a, &w, 1, 2035);
        ambient_fx_stop(&a, &w);
        assert(a.rain_handle == -1 && !a.running);
    }
    {
        const float rotation[1][3] = {{0, 0, 1.57079632679f}};
        Level rotated = {.emitters = &level.emitters[first], .emitter_count = 1, .emitter_rotation = rotation};
        ambient_fx_init(&a, &rotated, &lib);
        cam.pos[0] = p[0] - 2500;
        cam.pos[1] = p[1];
        cam.pos[2] = p[2];
        camera_view(&cam, &view);
        ambient_fx_update(&a, &w, &rotated, &view, &cam);
        assert(a.handle[0] >= 0);
        const FxInstance *instance = &w.inst[a.handle[0] & 0xff];
        assert(fabsf(instance->rot[4]) < .001f && fabsf(instance->rot[8]) < .001f);
        assert(fabsf(instance->rot[5] + rotated.emitters[0].scale) < .001f);
        assert(fabsf(instance->rot[7] - rotated.emitters[0].scale) < .001f);
        ambient_fx_stop(&a, &w);
    }
    {
        const LevelEmitter *spike = NULL;
        for (uint32_t i = 0; i < level.emitter_count; i++) {
            const LevelEmitter *emitter = &level.emitters[i];
            if (!strncmp(emitter->system, "eff_InstantDeath", sizeof(emitter->system)) &&
                fabsf(emitter->pos[1] - 58368.0f) < 1 && fabsf(emitter->pos[2] - 369.633f) < 1) {
                spike = emitter;
                break;
            }
        }
        assert(spike);
        Level fixture = {.emitters = spike, .emitter_count = 1};
        ambient_fx_init(&a, &fixture, &lib);
        cam.pos[0] = spike->pos[0] - 2500;
        cam.pos[1] = spike->pos[1];
        cam.pos[2] = spike->pos[2];
        camera_view(&cam, &view);
        ambient_fx_update(&a, &w, &fixture, &view, &cam);
        assert(fx_alive(&w, a.handle[0]));
        const FxInstance *instance = &w.inst[a.handle[0] & 0xff];
        assert(instance->tint[0] == 1 && instance->tint[1] == 1 && instance->tint[2] == 1);
        fx_update(&w, 1.0f / 60.0f);
        nv = 0;
        assert(fx_build(&w, cam.pos, view.right, view.up, verts, 32768, draws, 256, &nv) > 0);
        unsigned purple = 0;
        for (uint32_t i = 0; i < nv; i++) {
            const uint8_t *color = verts[i].color;
            purple += color[3] && color[0] > color[1] && color[2] > color[1];
        }
        assert(purple > 0);
        ambient_fx_stop(&a, &w);
    }
    effects_free(&lib);
    level_free(&level);
    return 0;
}
