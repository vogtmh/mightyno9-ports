#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "beck_fx.h"

static void ray_lock_test(const char *path) {
    EffectLibrary lib;
    char error[256];
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    static EffectWorld w;
    fx_world_init(&w, &lib);
    BeckFx fx;
    beck_fx_init(&fx, &lib);
    Player p = {.character = PLAYER_RAY, .weapon = PLAYER_WEAPON_AVIATOR, .target = 1, .ladder = -1,
                .event_count = 1, .events = {{PEV_LOCK_ON, 0, {0, 100, 120}}}};
    const Character c = {0};
    const float skin[1][12] = {{1, 0, 0, 0, 1, 0, 0, 0, 1}}, *model = skin[0];
    beck_fx_update(&fx, &w, &p, &c, skin, model);
    const int marker = fx.ray_lock;
    assert(marker >= 0 && fx_alive(&w, marker));
    p.event_count = 0;
    p.target_marker[1] = 150;
    beck_fx_update(&fx, &w, &p, &c, skin, model);
    fx_update(&w, 0.1f);
    const FxInstance *inst = &w.inst[marker & 255];
    assert(inst->origin[1] == 150 && inst->em[0].count > 0);
    p.target = 0;
    beck_fx_update(&fx, &w, &p, &c, skin, model);
    assert(fx.ray_lock == -1 && !fx_alive(&w, marker));
    effects_free(&lib);
}

static void ray_cloak_flash_test(const char *path) {
    EffectLibrary lib;
    char error[256];
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    const int fade = effects_find(&lib, "ray_w08_fade");
    assert(fade >= 0 && lib.systems[fade].count == 3);
    const FxEmitter *layers = &lib.emitters[lib.systems[fade].first];
    assert(layers[0].mesh >= 0 && layers[0].mesh == layers[1].mesh);
    assert(layers[2].mesh >= 0 && layers[2].mesh != layers[0].mesh);
    assert(layers[0].texture >= 0 && layers[0].texture == layers[1].texture);
    assert(layers[2].texture >= 0 && layers[2].texture != layers[0].texture);
    assert(layers[0].material == FX_MAT_RAY_CLOAK_FLASH && layers[1].material == FX_MAT_RAY_CLOAK_FLASH);
    assert(layers[2].material != FX_MAT_RAY_CLOAK_FLASH);
    assert(layers[0].tex2 >= 0 && layers[0].tex2 == layers[1].tex2 && layers[0].tex2 != layers[0].texture);
    assert(layers[0].loops == 1 && layers[0].delay == 0.0f);
    assert(layers[1].loops == 2 && fabsf(layers[1].delay - 0.02f) < 1e-5f);
    for (unsigned i = 0; i < 3; i++) {
        const FxDist *alpha = &layers[i].dists[FXD_ALPHA];
        assert(alpha->count == 21 && alpha->dims == 1 && !alpha->random);
        assert(alpha->scale == 20.0f && alpha->start == 0.0f);
        const float *samples = lib.pool + alpha->offset;
        assert(fabsf(samples[0] - (i < 2 ? 0.35f : 4.0f)) < 1e-5f);
        assert(fabsf(samples[10] - (i < 2 ? 0.175f : 2.0f)) < 1e-5f);
        assert(samples[20] == 0.0f);
    }
    const LevelTexture *mask = &lib.textures[layers[0].texture];
    const LevelTexture *linear = &lib.textures[layers[0].tex2];
    assert(mask->format == TEX_RGBA8 && linear->format == TEX_RGBA8);
    assert(mask->width == linear->width && mask->height == linear->height);
    unsigned clear = 0, soft = 0, solid = 0;
    for (uint32_t i = 0; i < (uint32_t)mask->width * mask->height; i++) {
        const uint8_t *p = mask->data + i * 4;
        const uint8_t *raw = linear->data + i * 4;
        assert(p[0] == p[3] && p[1] == p[3] && p[2] == p[3]);
        assert(raw[3] == 255 && abs((int)p[3] - (int)lroundf(raw[0] * raw[0] / 255.0f)) <= 1);
        clear += p[3] == 0;
        soft += p[3] > 0 && p[3] < 255;
        solid += p[3] == 255;
    }
    assert(clear && soft && solid);

    /* Sample the runtime packing at fixed ages without depending on the burst scheduler. */
    static EffectWorld w;
    fx_world_init(&w, &lib);
    const int handle = fx_spawn(&w, fade, (float[3]){0, 0, 0});
    assert(handle >= 0);
    FxInstance *inst = &w.inst[handle & 255];
    FxVertex vertices[1024];
    FxDraw draws[3];
    for (unsigned step = 0; step < 2; step++) {
        w.time = 1.25f * step;
        inst->age = 0.1f * step;
        const float expected[4] = {-0.375f, 0.125f, 0.125f, -0.25f};
        for (unsigned i = 0; i < 3; i++) {
            inst->em[i].count = 1;
            inst->em[i].p[0] = (FxParticle){.size = {1, 1, 1}, .rel = 0.5f * step};
        }
        uint32_t count;
        assert(fx_build(&w, (float[3]){-300, 0, 0}, (float[3]){0, 1, 0}, (float[3]){0, 0, 1},
                        vertices, 1024, draws, 3, &count) == 3);
        for (unsigned i = 0; i < 3; i++) {
            assert(draws[i].texture == layers[i].texture && draws[i].count > 0 && draws[i].first < count);
            assert(vertices[draws[i].first].color[3] == (i < 2 ? (step ? 45 : 89) : 255));
            if (i < 2) {
                assert(draws[i].material == FX_MAT_RAY_CLOAK_FLASH && draws[i].tex2 == layers[i].tex2);
                assert(draws[i].scroll == w.time);
                float offsets[4];
                fx_ray_cloak_flash_offsets(draws[i].scroll, offsets);
                for (int k = 0; k < 4; k++) assert(fabsf(offsets[k] - step * expected[k]) < 1e-6f);
            }
        }
    }
    effects_free(&lib);
}

static void ray_cryo_rim_test(const char *path) {
    EffectLibrary lib;
    char error[256];
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    const int flight = effects_find(&lib, "ray_w02_shell");
    assert(flight >= 0 && lib.systems[flight].count == 2);
    const FxSystem *s = &lib.systems[flight];
    FxEmitter *ice = NULL;
    for (uint32_t i = 0; i < lib.emitter_count; i++) {
        FxEmitter *e = &lib.emitters[i];
        if (e->material != FX_MAT_RAY_ICE) continue;
        assert(!ice && i >= s->first && i < s->first + s->count);
        ice = e;
    }
    assert(ice && ice->texture >= 0 && ice->mesh >= 0 && ice->blend == FX_BLEND_TRANSLUCENT);
    assert((ice->flags & FXF_LOCAL) && !lib.meshes[ice->mesh].specks);
    const uint32_t slot = (uint32_t)(ice - lib.emitters) - s->first;
    const FxEmitter *smoke = &lib.emitters[s->first + (1 - slot)];
    assert(smoke->mesh < 0 && smoke->texture >= 0 && smoke->texture != ice->texture);
    const FxMesh *mesh = &lib.meshes[ice->mesh];
    assert(mesh->basis && mesh->vertex_count == 95 && mesh->index_count == 504);
    const LevelTexture *tex = &lib.textures[ice->texture];
    assert(tex->format == TEX_RGBA8 && tex->width == 128 && tex->height == 128 && tex->size >= 128 * 128 * 4);
    unsigned min_alpha = 255, max_alpha = 0;
    for (uint32_t i = 0; i < 128 * 128; i++) {
        const uint8_t *p = tex->data + i * 4;
        assert(p[0] <= p[3] && p[1] <= p[3] && p[2] <= p[3]);
        if (p[3] < min_alpha) min_alpha = p[3];
        if (p[3] > max_alpha) max_alpha = p[3];
    }
    assert(min_alpha == 4 && max_alpha == 255);

    /* Sample the same local-space particle from two angles, then check the default shader's vertex inputs. */
    static EffectWorld w;
    fx_world_init(&w, &lib);
    const int handle = fx_spawn(&w, flight, (float[3]){10, 20, 30});
    assert(handle >= 0);
    fx_set_yaw(&w, handle, 0.6f);
    FxEmitterState *em = &w.inst[handle & 255].em[slot];
    em->count = 1;
    em->p[0] = (FxParticle){.size = {1, 1, 1}, .color = {1, 0.8f, 0.6f, 0.5f}};
    ice->dists[FXD_COLOR].count = ice->dists[FXD_ALPHA].count = 0;
    const float cameras[3][3] = {{-300, 20, 30}, {10, -300, 30}, {-300, 20, 30}};
    FxVertex vertices[3][504];
    FxDraw d;
    uint32_t count, first_count = 0;
    for (unsigned i = 0; i < 3; i++) {
        if (i == 2) ice->material = FX_MAT_DEFAULT;
        assert(fx_build(&w, cameras[i], (float[3]){0, 1, 0}, (float[3]){0, 0, 1},
                        vertices[i], 504, &d, 1, &count) == 1);
        assert(count && count == d.count && d.material == ice->material && d.texture == ice->texture);
        if (!i) first_count = count;
        assert(count == first_count);
    }
    int facing_changed = 0;
    for (uint32_t i = 0; i < count; i++) {
        const FxVertex *v = &vertices[0][i];
        assert(v->color[3] == 128 && v->color[0] == 32);
        for (unsigned j = 1; j < 3; j++) {
            assert(!memcmp(v->pos, vertices[j][i].pos, sizeof(v->pos)));
            assert(!memcmp(v->uv, vertices[j][i].uv, sizeof(v->uv)));
            assert(!memcmp(v->color, vertices[j][i].color, sizeof(v->color)));
        }
        facing_changed |= v->color2[2] != vertices[1][i].color2[2];
    }
    assert(facing_changed);
    effects_free(&lib);
}

static void ray_drill_spin_test(void) {
    CharSocket sockets[] = {
        {"FireL04", 0, {0, 0, 0}}, {"FireL04_Aim", 0, {0, 0, 100}}, {"FireL04_Up", 0, {0, 100, 0}},
        {"FireR04", 0, {0, 0, 0}}, {"FireR04_Aim", 0, {0, 100, 0}}, {"FireR04_Up", 0, {0, 0, 100}},
    };
    const Character c = {.sockets = sockets, .socket_count = 6};
    const float skin[1][12] = {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    float model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, at[3], basis[9];
    for (int mirror = 0; mirror < 2; mirror++) {
        model[0] = mirror ? -1.0f : 1.0f;
        for (int arm = 0; arm < 2; arm++) {
            assert(beck_fx_ray_drill_frame(&c, arm, skin, model, at, basis));
            assert(basis[3] == (arm ? -model[0] : model[0]) && basis[4] == 0 && basis[5] == 0);
            assert(beck_fx_basis_det(basis) == model[0]);
        }
    }
    model[0] = 1.0f;

    /* Synthetic bank: the check can run before any Standard/HQ re-export. */
    const float mesh_vertices[] = {0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
    const uint16_t indices[] = {0, 1, 2};
    FxMesh mesh = {.vertex_count = 3, .index_count = 3, .vertices = mesh_vertices, .indices = indices};
    FxSystem system = {.name = "ray_w04_drill", .count = 1};
    FxEmitter emitter = {.texture = -1, .mesh = 0, .duration = 0.2f, .burst_count = 1, .burst_particles = {1},
                         .flags = FXF_LOCAL | FXF_UV_SPIN | FXF_UV_WORLD_TIME, .blend = FX_BLEND_TRANSLUCENT,
                         .dists = {[FXD_LIFETIME] = {.count = 1, .dims = 1}}};
    const float life = 0.25f;
    EffectLibrary lib = {.systems = &system, .system_count = 1, .emitters = &emitter, .emitter_count = 1,
                         .pool = &life, .meshes = &mesh, .mesh_count = 1};
    static EffectWorld w;
    fx_world_init(&w, &lib);
    BeckFx fx;
    beck_fx_init(&fx, &lib);
    Player p = {.character = PLAYER_RAY, .weapon = PLAYER_WEAPON_MIC, .health = 1, .facing = 1, .ladder = -1,
                .shot_anim = {.clip = -1}, .shot_timer = 0.5f};
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(fx.ray_drill[1] == -1);  /* A return pose without a preceding drill doesn't spawn it. */
    p.shot_timer = 0.0f;
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_DRILL, .ray = PLAYER_WEAPON_MIC};
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    const int handle = fx.ray_drill[1];
    assert(fx_active(&w, handle) && fx.ray_drill[0] == -1);
    fx_update(&w, 0.01f);
    FxInstance *inst = &w.inst[handle & 255];
    assert(inst->em[0].count == 1 && inst->rot[3] == -1.0f);

    inst->em[0].p[0] = (FxParticle){.size = {1, 1, 1}, .color = {2, 2, 2, 0.7f}, .inv_life = 4};
    FxVertex vertices[128];
    FxDraw draw;
    uint32_t count;
    for (int i = 0; i < 2; i++) {
        inst->age = 0.04f * i;
        w.time = 1.125f;
        assert(fx_build(&w, (float[3]){-300, 0, 0}, (float[3]){0, 1, 0}, (float[3]){0, 0, 1},
                        vertices, 128, &draw, 1, &count) == 1);
        assert(count == 3 && draw.blend == FX_BLEND_TRANSLUCENT);
        assert(vertices[0].uv[0] == 0.25f && vertices[0].uv[1] == 0.75f && vertices[2].uv[1] == 2.75f);
        assert(vertices[0].color[0] == 89 && vertices[0].color[3] == 179);
    }
    emitter.flags &= ~FXF_UV_WORLD_TIME;
    inst->age = 0.0625f;
    assert(fx_build(&w, (float[3]){-300, 0, 0}, (float[3]){0, 1, 0}, (float[3]){0, 0, 1},
                    vertices, 128, &draw, 1, &count) == 1);
    assert(vertices[0].uv[0] == 0.125f && vertices[0].uv[1] == 0.375f);
    emitter.flags |= FXF_UV_WORLD_TIME;

    p.shots[0].active = 0;
    p.shot_timer = 0.59f;
    model[10] = 10.0f;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(fx.ray_drill[1] == handle && fx_active(&w, handle) && inst->origin[1] == 10.0f);
    p.shot_timer = 0.60f;
    model[10] = 20.0f;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(fx.ray_drill[1] == -1 && fx.ray_drill_tail[1] == handle);
    assert(fx_alive(&w, handle) && !fx_active(&w, handle) && inst->origin[1] == 20.0f);
    model[10] = 30.0f;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(inst->origin[1] == 30.0f);
    p.weapon = PLAYER_WEAPON_BUSTER;
    model[10] = 40.0f;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(fx_alive(&w, handle) && inst->origin[1] == 30.0f && fx.ray_drill_tail[1] == -1);
    fx_update(&w, 0.3f);
    assert(!fx_alive(&w, handle));

    p.weapon = PLAYER_WEAPON_MIC;
    p.shots[0].active = 1;
    p.shot_timer = 0.0f;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    const int interrupted = fx.ray_drill[1];
    assert(fx_active(&w, interrupted));
    p.shots[0].active = 0;
    p.shot_timer = 0.5f;
    p.dashing = 1;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(!fx_active(&w, interrupted) && fx.ray_drill[1] == -1);
    p.dashing = 0;
    beck_fx_ray_drill_update(&fx, &w, &p, &c, skin, model);
    assert(fx.ray_drill[1] == -1);
}

static void ray_drill_bank_test(const char *path) {
    EffectLibrary lib;
    char error[256];
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    const int spin = effects_find(&lib, "ray_w04_drill");
    assert(spin >= 0 && lib.systems[spin].count == 1);
    const FxEmitter *e = &lib.emitters[lib.systems[spin].first];
    const unsigned flags = FXF_LOCAL | FXF_UV_SPIN | FXF_UV_WORLD_TIME;
    assert((e->flags & flags) == flags && e->blend == FX_BLEND_TRANSLUCENT);
    assert(e->mesh >= 0 && e->texture >= 0 && e->material == FX_MAT_DEFAULT);
    assert(lib.meshes[e->mesh].vertex_count == 95 && lib.meshes[e->mesh].index_count == 504);
    assert(fabsf(e->duration - 0.2f) < 1e-5f && e->burst_count == 1 && e->burst_particles[0] == 1);
    const FxDist *rgb = &e->dists[FXD_COLOR], *alpha = &e->dists[FXD_ALPHA];
    assert(rgb->dims == 3 && rgb->count > 1 && !rgb->random);
    assert(alpha->dims == 1 && alpha->count > 1 && !alpha->random);
    const float *first = lib.pool + rgb->offset, *last = first + 3 * (rgb->count - 1);
    for (int j = 0; j < 3; j++) {
        assert(fabsf(first[j] - 2.0f) < 1e-5f);
        assert(fabsf(last[j] - (j == 2 ? 2.0f : 1.0f)) < 1e-5f);
    }
    assert(fabsf(lib.pool[alpha->offset] - 0.7f) < 1e-5f);
    assert(fabsf(lib.pool[alpha->offset + alpha->count - 1]) < 1e-5f);
    const LevelTexture *mask = &lib.textures[e->texture];
    assert(mask->format == TEX_RGBA8);
    unsigned min = 255, max = 0;
    for (uint32_t i = 0; i < (uint32_t)mask->width * mask->height; i++) {
        const uint8_t *p = mask->data + 4 * i;
        assert(p[0] == p[3] && p[1] == p[3] && p[2] == p[3]);
        if (p[3] < min) min = p[3];
        if (p[3] > max) max = p[3];
    }
    assert(min < max);
    effects_free(&lib);
}

/* Beck's blast and held wind appear in a full pool and are built before the effects that filled it. */
static void full_pool_test(const Character *c, const EffectLibrary *lib) {
    static EffectWorld w;
    static float skin[128][12];
    static FxVertex vertices[32766];
    for (int held = 0; held < 2; held++) {
        fx_world_init(&w, lib);
        BeckFx fx;
        beck_fx_init(&fx, lib);
        Player p;
        const Level level = {0};
        player_init(&p, &level, c, 0);
        p.weapon = held ? PLAYER_WEAPON_AVIATOR : PLAYER_WEAPON_PYRO;
        p.attack.state = held ? ATTACK_HOVER : ATTACK_BLAST;
        float model[12];
        player_model(&p, &level, model);
        character_pose(c, &p.from, &p.to, p.blend, NULL, 0, 0, skin);
        for (int k = 0; k < FX_MAX_INSTANCES; k++)
            assert((held ? fx_spawn_projectile : fx_spawn_impact)(&w, effects_find(lib, "weak"), model + 9) >= 0);
        p.event_count = 1;
        p.events[0] = (PlayerEvent){.type = held ? PEV_HOVER : PEV_BLAST, .shot = 2};
        beck_fx_update(&fx, &w, &p, c, (const float (*)[12])skin, model);
        const int system = held ? fx.sys_spin : fx.sys_blast;
        for (int k = 0; k < 10; k++) fx_update(&w, 1.0f / 60);
        static EffectWorld alone;
        alone = w;
        int found = 0;
        for (int k = 0; k < FX_MAX_INSTANCES; k++) {
            if (w.inst[k].alive && w.inst[k].system == system) found++;
            else alone.inst[k].alive = 0;
        }
        assert(found == 1);
        const float eye[3] = {-1200, model[10], model[11]}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
        FxDraw draws[128], own[128];
        uint32_t used = 0, needed = 0;
        const uint32_t capacity = 15000;
        const uint32_t count = fx_build(&alone, eye, right, up, vertices, capacity, own, 128, &needed);
        assert(count && needed);
        assert(fx_build(&w, eye, right, up, vertices, capacity, draws, 128, &used) > count);
        assert(used > capacity * 9 / 10);  /* the crowd runs into the limit */
        for (uint32_t k = 0; k < count; k++) assert(draws[k].first == own[k].first && draws[k].count == own[k].count);
        player_free(&p);
    }
}

int main(int argc,char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--ray-drill-bank")) {
        ray_drill_bank_test(argv[2]);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--ray-drill-spin")) {
        ray_drill_spin_test();
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-cryo-rim")) {
        ray_cryo_rim_test(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-cloak-flash")) {
        ray_cloak_flash_test(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-lock")) {
        ray_lock_test(argv[2]);
        return 0;
    }
    assert(argc==3);
    Character c;EffectLibrary lib;char error[256];
    assert(character_load(&c,argv[1],error,sizeof(error))==0);
    assert(effects_load(&lib,argv[2],error,sizeof(error))==0);
    full_pool_test(&c, &lib);
    static EffectWorld w;fx_world_init(&w,&lib);
    BeckFx fx;beck_fx_init(&fx,&lib);
    const FxSystem *sys=&lib.systems[effects_find(&lib,"shot")];
    for(unsigned i=0;i<sys->count;i++) {
        const FxEmitter *e=&lib.emitters[sys->first+i];
        printf("shot emitter flags %u delay %.3f duration %.3f loops %d mesh %d\n",e->flags,e->delay,e->duration,e->loops,e->mesh);
    }
    const float ground[][4]={{-10000,0,10000,0}};
    Level lv={.spawn_count=1,.segments=ground,.segment_count=1};lv.spawns[0][2]=64;
    Player p;player_init(&p,&lv,&c,0);p.respawn_pending=0;
    float skin[128][12],model[12];
    int fired=0;
    for(int f=0;f<600;f++) {
        PlayerInput in={.shoot_pressed=f%6==0,.shoot_held=f%6==0};
        player_update(&p,&lv,&c,&in,1.0f/60);
        player_model(&p,&lv,model);
        character_pose(&c,&p.from,&p.to,p.blend,&p.shot_anim,player_shot_weight(&p),BONE_SHOT,skin);
        beck_fx_update(&fx,&w,&p,&c,(const float (*)[12])skin,model);
        fx_update(&w,1.0f/60);
        for(int i=0;i<p.event_count;i++)if(p.events[i].type==PEV_SHOT_FIRED) {
            const int s=p.events[i].shot,h=fx.shots[s];
            unsigned alive=0;for(int k=0;k<FX_MAX_INSTANCES;k++)alive+=w.inst[k].alive;
            if(fired<12||h<0)printf("frame %d fired slot %d handle %d pool %u\n",f,s,h,alive);
            assert(h>=0);
            const FxInstance *inst=&w.inst[h&255];
            assert(inst->em[0].count>0);
            for(int k=0;k<3;k++)assert(fabsf(p.shots[s].pos[k]-p.muzzle[k])<0.01f);
            fired++;
        }
    }
    printf("%d rapid-fire spawns passed\n",fired);
     /* Rapid hits/expiries leave mesh-heavy bursts alive. A later flight effect
         must still fit in the real frontend's 16K-vertex rendering budget. */
     fx_world_init(&w,&lib);
     const float clutter[3]={0,0,0}, bullet[3]={0,100000,80};
     for(int i=0;i<20;i++)fx_spawn(&w,effects_find(&lib,"shot_vanish"),clutter);
     PlayerEvent ev={PEV_SHOT_FIRED,0,{0,100000,80}};
     p.event_count=1;p.events[0]=ev;p.shots[0].active=1;
     for(int k=0;k<3;k++)p.shots[0].pos[k]=bullet[k];
     beck_fx_init(&fx,&lib);
     beck_fx_update(&fx,&w,&p,&c,(const float (*)[12])skin,model);
     fx_update(&w,1.0f/60);
     static FxVertex vertices[16384];FxDraw draws[128];uint32_t nv=0;
     const float cam[3]={-2600,100000,480},right[3]={0,1,0},up[3]={0,0,1};
     fx_build(&w,cam,right,up,vertices,16384,draws,128,&nv);
     unsigned visible=0;
     for(unsigned v=0;v<nv;v++)if(fabsf(vertices[v].pos[1]-bullet[1])<500)visible++;
     printf("crowded FX: %u vertices, %u bullet vertices\n",nv,visible);fflush(stdout);
     assert(visible>0);
    /* Exhaust the instance pool and verify generation-safe cosmetic reclamation. */
    fx_world_init(&w,&lib);
    int handles[FX_MAX_INSTANCES];
    for(int i=0;i<FX_MAX_INSTANCES;i++) {
        handles[i]=fx_spawn(&w,effects_find(&lib,"shot_vanish"),clutter);
        assert(handles[i]>=0);
    }
    const int protected=fx_spawn_projectile(&w,effects_find(&lib,"shot"),bullet);
    assert(protected>=0 && protected!=handles[protected&255]);
    fx_kill(&w,handles[protected&255]); /* stale cosmetic owner cannot kill the replacement */
    assert(w.inst[protected&255].alive && w.inst[protected&255].priority);
    const int second=fx_spawn_projectile(&w,effects_find(&lib,"shot"),bullet);
    assert(second>=0 && second!=protected && w.inst[protected&255].alive);
    /* Small draw budgets must also start with projectile geometry. */
    fx_update(&w,1.0f/60);
    fx_build(&w,cam,right,up,vertices,1024,draws,1,&nv);
    visible=0;
    for(unsigned v=0;v<nv;v++)if(fabsf(vertices[v].pos[1]-bullet[1])<500)visible++;
    assert(visible>0);
    puts("projectile pool reservation and draw priority passed");
    {
        static EffectWorld ambient;
        fx_world_init(&ambient, &lib);
        fx_world_init(&w, &lib);
        const int platform = effects_find(&lib, "Gm15_vernier");
        assert(platform >= 0);
        for (int instance = 0; instance < FX_MAX_INSTANCES; instance++)
            assert(fx_spawn(&ambient, platform, clutter) >= 0);
        for (int frame = 0; frame < 120; frame++) fx_update(&ambient, 1.0f / 60);
        assert(fx_spawn_projectile(&w, effects_find(&lib, "shot"), bullet) >= 0);
        fx_update(&w, 1.0f / 60);
        const Camera camera = {.pos = {cam[0], cam[1], cam[2]}};
        View view;
        camera_view(&camera, &view);
        fx_build_scene(&w, NULL, &ambient, 0, 0, 0, 0, &camera, &view, vertices, 16384, draws, 128, &nv, NULL);
        visible = 0;
        for (unsigned vertex = 0; vertex < nv; vertex++)
            if (fabsf(vertices[vertex].pos[1] - bullet[1]) < 500) visible++;
        assert(visible > 0);
        puts("platform jets cannot exhaust the projectile rendering budget");
    }
    /* shot_vanish's debris meshes are capped per emitter: four bursts no longer fill the buffer and hide the shots. */
    fx_world_init(&w,&lib);
    for(int i=0;i<4;i++) fx_spawn(&w,effects_find(&lib,"shot_vanish"),clutter);
    fx_spawn_projectile(&w,effects_find(&lib,"shot"),bullet);
    for(int f=0;f<9;f++) fx_update(&w,1.0f/60);
    {
        static FxVertex all[32768];
        FxDraw many[256];
        uint32_t total=0;
        fx_build(&w,cam,right,up,all,32768,many,256,&total);
        assert(total>0 && total<32768/2);
        puts("shot_vanish debris stays within its share of the particle buffer");
    }
    fx_world_init(&w, &lib);
    beck_fx_init(&fx, &lib);
    p.event_count = 1;
    p.events[0] = (PlayerEvent){PEV_TRANSFORM, 0, {0, 0, 64}};
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    const int outgoing = fx.transform;
    assert(fx_alive(&w, outgoing));
    assert(w.inst[outgoing & 255].priority == 1);
    fx_update(&w, 1.0f / 60.0f);
    p.events[0].shot = 1;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(!fx_alive(&w, outgoing) && fx_alive(&w, fx.transform));
    unsigned transformations = 0;
    for (int index = 0; index < FX_MAX_INSTANCES; index++)
        transformations += w.inst[index].alive && w.inst[index].system == fx.sys_transform;
    assert(transformations == 1);
    p.event_count = 0;
    model[10] += 100.0f;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(w.inst[fx.transform & 255].origin[1] == model[10]);
    const int incoming = fx.transform;
    p.event_count = 1;
    p.events[0].type = PEV_RESPAWN;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.transform == -1 && !fx_alive(&w, incoming));
    puts("transformation: one owned burst, follows Beck, removed on respawn");
    fx_world_init(&w, &lib);
    beck_fx_init(&fx, &lib);
    p.event_count = 0;
    p.character = PLAYER_BECK;
    p.weapon = PLAYER_WEAPON_PYRO;
    p.health = PLAYER_MAX_HEALTH;
    p.hidden = p.dashing = p.swoop = 0;
    float head[3];
    assert(character_socket(&c, "FireHead", (const float (*)[12])skin, model, head));
    assert(fx.sys_headfire >= 0);
    for (int frame = 0; frame < 120; frame++) {
        beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
        fx_update(&w, 1.0f / 60.0f);
        assert(fx_alive(&w, fx.headfire));
        for (int axis = 0; axis < 3; axis++)
            assert(fabsf(w.inst[fx.headfire & 255].origin[axis] - head[axis]) < 0.001f);
    }
    const int flame = fx.headfire;
    p.health = 0;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.headfire == -1 && !fx_alive(&w, flame));
    p.health = PLAYER_MAX_HEALTH;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx_alive(&w, fx.headfire));
    p.weapon = PLAYER_WEAPON_BUSTER;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.headfire == -1);
    puts("Pyro helmet: persistent FireHead attachment, removed on death and form change");
    fx_world_init(&w, &lib);
    beck_fx_init(&fx, &lib);
    memset(p.shots, 0, sizeof(p.shots));
    p.weapon = PLAYER_WEAPON_DYNA;
    assert(character_socket(&c, "FireH", (const float (*)[12])skin, model, head));
    assert(fx.sys_dyna_rays >= 0);
    const FxSystem *rays = &lib.systems[fx.sys_dyna_rays];
    for (uint32_t emitter = 0; emitter < rays->count; emitter++) {
        const FxEmitter *ray_emitter = &lib.emitters[rays->first + emitter];
        assert(ray_emitter->material == FX_MAT_ELECTRIC && ray_emitter->blend == FX_BLEND_ADDITIVE);
        assert(ray_emitter->scroll > 0.0f);
    }
    const FxSystem *origin_glow = &lib.systems[fx.sys_kind[SHOT_BIT][0]];
    int glow_masks = 0;
    for (uint32_t emitter = 0; emitter < origin_glow->count; emitter++) {
        const FxEmitter *glow = &lib.emitters[origin_glow->first + emitter];
        if (glow->mesh >= 0) continue;
        assert(glow->blend == FX_BLEND_ADDITIVE && glow->texture >= 0);
        const LevelTexture *texture = &lib.textures[glow->texture];
        assert(texture->format == TEX_RGBA8);
        int soft = 0, bright = 0;
        for (uint32_t texel = 0; texel < (uint32_t)texture->width * texture->height; texel++) {
            const uint8_t *pixel = &texture->data[texel * 4];
            assert(pixel[0] == pixel[3] && pixel[1] == pixel[3] && pixel[2] == pixel[3]);
            soft += pixel[3] > 0 && pixel[3] < 255;
            bright += pixel[3] > 200;
        }
        assert(soft > 0 && bright > 0);
        glow_masks++;
    }
    assert(glow_masks > 0);
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_BIT, .stuck = 1,
                       .pos = {head[0], p.y + 400.0f, head[2]}};
    for (int frame = 0; frame < 60; frame++) {
        beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
        fx_update(&w, 1.0f / 60.0f);
        assert(fx_alive(&w, fx.dyna_rays[0]) && fx_alive(&w, fx.dyna_origin));
    }
    const FxInstance *ray = &w.inst[fx.dyna_rays[0] & 255];
    const FxInstance *head_origin = &w.inst[fx.dyna_origin & 255];
    assert(head_origin->system == fx.sys_dyna_origin);
    assert(w.inst[fx.shots[0] & 255].system == fx.sys_dyna_origin);
    for (uint32_t emitter = 0; emitter < origin_glow->count; emitter++) {
        const FxEmitter *glow = &lib.emitters[origin_glow->first + emitter];
        const FxEmitterState *state = &head_origin->em[emitter];
        if (glow->mesh >= 0) continue;
        printf("Dynatron head glow: %u live particles, first size %g, alpha %g\n", state->count,
               state->count ? state->p[0].size[0] : 0.0f, state->count ? state->p[0].color[3] : 0.0f);
        assert(state->count > 0);
    }
    const FxEmitterState *halo = &head_origin->em[origin_glow->count];
    assert(halo->count == 1 && fabsf(halo->p[0].size[0] - 130.0f) < 0.01f);
    const FxEmitterState *sparkles = &head_origin->em[origin_glow->count + 1];
    assert(sparkles->count >= 2 && sparkles->count <= 16);
    FxParticle previous_spark = sparkles->p[0];
    for (int frame = 0; frame < 8; frame++) fx_update(&w, 1.0f / 60.0f);
    assert(sparkles->count >= 2 && sparkles->count <= 16);
    assert(memcmp(previous_spark.pos, sparkles->p[0].pos, sizeof(previous_spark.pos)) != 0);
    for (uint32_t particle = 0; particle < sparkles->count; particle++) {
        assert(sparkles->p[particle].inv_life > 9.0f && sparkles->p[particle].inv_life < 23.0f);
        assert(sparkles->p[particle].size[0] >= 18.0f && sparkles->p[particle].size[0] <= 38.0f);
    }
    for (int axis = 0; axis < 3; axis++) {
        assert(fabsf(ray->origin[axis] - p.shots[0].pos[axis]) < 0.001f);
        assert(fabsf(ray->origin[axis] + ray->rot[6 + axis] * 800.0f - head[axis]) < 0.01f);
    }
    assert(fx_build(&w, cam, right, up, vertices, 16384, draws, 128, &nv) > 0 && nv > 0);
    const int connection = fx.dyna_rays[0];
    p.shots[0].pos[1] = p.y + 1300.0f;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.dyna_rays[0] == -1 && fx.dyna_origin == -1 && !fx_alive(&w, connection));
    /* out of range the bit is only its Spw03_Item1 mesh: spw03_bit's particles are bAutoActivate false */
    assert(fx.shots[0] == -1);
    puts("Dynatron: persistent authored rays connect bits to FireH and stop out of range");
    fx_world_init(&w, &lib);
    const float beam_start[3] = {0, 400, 0}, beam_end[3] = {0, 0, 0};
    const int beam = fx_spawn_projectile(&w, fx.sys_dyna_rays, beam_start);
    fx_set_beam_z(&w, beam, beam_start, beam_end, 800.0f);
    fx_update(&w, 1.0f / 60.0f);
    assert(fx_build(&w, cam, right, up, vertices, 16384, draws, 128, &nv) > 0 && nv > 0);
    float bounds_min[3] = {1e9f, 1e9f, 1e9f}, bounds_max[3] = {-1e9f, -1e9f, -1e9f};
    for (uint32_t vertex = 0; vertex < nv; vertex++) {
        for (int axis = 0; axis < 3; axis++) {
            bounds_min[axis] = fminf(bounds_min[axis], vertices[vertex].pos[axis]);
            bounds_max[axis] = fmaxf(bounds_max[axis], vertices[vertex].pos[axis]);
        }
    }
    printf("Dynatron beam bounds: (%g,%g,%g) to (%g,%g,%g)\n", bounds_min[0], bounds_min[1], bounds_min[2],
           bounds_max[0], bounds_max[1], bounds_max[2]);
    fflush(stdout);
    assert(bounds_min[1] < 20 && bounds_max[1] > 380);
    assert(bounds_max[2] - bounds_min[2] < 200);
    fx_world_init(&w, &lib);
    beck_fx_init(&fx, &lib);
    p.shots[0].active = 0;
    p.weapon = PLAYER_WEAPON_MIC;
    p.attack.state = TACKLE_DRIVE;
    p.attack.time = 0.4f;
    assert(fx.sys_mic_armor >= 0);
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.mic_armor == -1);
    p.attack.time = PLAYER_TACKLE_TOP_SPEED_TIME;
    for (int frame = 0; frame < 60; frame++) {
        beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
        fx_update(&w, 1.0f / 60.0f);
        assert(fx_alive(&w, fx.mic_armor));
    }
    assert(fx_build(&w, cam, right, up, vertices, 16384, draws, 128, &nv) > 0 && nv > 0);
    const int armor = fx.mic_armor;
    for (int facing = -1; facing <= 1; facing += 2) {
        p.facing = facing;
        beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
        const FxInstance *shield = &w.inst[armor & 255];
        const float shield_camera[3] = {shield->origin[0] - 2600.0f, shield->origin[1], shield->origin[2]};
        assert(fx_build(&w, shield_camera, right, up, vertices, 16384, draws, 128, &nv) > 0 && nv > 0);
        float forward = 0.0f, height = 0.0f;
        for (uint32_t vertex = 0; vertex < nv; vertex++) {
            forward += (vertices[vertex].pos[1] - shield->origin[1]) * facing;
            height += vertices[vertex].pos[2] - shield->origin[2];
        }
        forward /= nv;
        height /= nv;
        printf("Seismic facing %d: shield forward %g, height %g\n", facing, forward, height);
        fflush(stdout);
        assert(forward > 30.0f && fabsf(height) < 60.0f);
    }
    p.attack.state = 0;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.mic_armor == -1 && !fx_alive(&w, armor));
    puts("Seismic: authored shield appears at top speed and ends with the tackle");
    player_free(&p);character_free(&c);effects_free(&lib);
}