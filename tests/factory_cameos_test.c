/* The Robot Factory cameos (src/factory_cameos.h) without models: Demo_1's actors run their Matinee and actions and
   leave with Bs06's chain, Demo_4's Bs03 waits for MS0016's EndMessage, Dr. White stays placed. */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "factory_cameos.h"
#include "factory_boss_bg.h"

#define DT (1.0f / 60.0f)

static void run(FactoryCameos *c, Player *p, int ended, float seconds) {
    for (int i = 0; i < (int)(seconds * 60.0f); i++) factory_cameos_update(c, p, i == 0 ? ended : -1, DT);
}

static int queued(const FactoryCameos *c, const char *cue) {
    for (int i = 0; i < c->sound_count; i++)
        if (!strcmp(c->sounds[i], cue)) return 1;
    return 0;
}

static void white_dialogue(const char *path) {
    Character white;
    char error[256];
    if (character_load(&white, path, error, sizeof(error)) != 0) {
        fprintf(stderr, "%s\n", error);
        assert(0);
    }
    static FactoryCameos c;
    static Player p;
    factory_cameos_init(&c, NULL, NULL);
    c.white_model = &white;
    p.y = cameo_demos[0].trigger[0], p.z = cameo_demos[0].trigger[1] - 64.0f;
    int start = 0, talking = 0;
    for (int i = 0; i < 7 * 60; i++) {
        factory_cameos_update(&c, &p, -1, DT);
        int model, from_loop, loop;
        const char *from_clip, *clip;
        float from_time, time, blend, matrix[12];
        assert(factory_cameo_pose(&c, 0, 0, &model, &from_clip, &from_time, &from_loop, &clip, &time,
                                  &loop, &blend, matrix));
        if (character_clip(&white, clip) < 0) {
            fprintf(stderr, "Missing Factory dialogue clip: %s\n", clip);
            assert(0);
        }
        start |= !loop;
        talking |= loop && strcmp(clip, "Npc01_Stay") != 0;
    }
    assert(start && talking);
    character_free(&white);
}

static void dynatron_discharge(const Character *model, const EffectLibrary *assets) {
    static const float segments[][4] = {{52800, 1536, 52800, 2200}, {50800, 1536, 52800, 1536}};
    const Level level = {.segments = segments, .segment_count = 2};
    static Player player;
    static FactoryCameos c;
    static EffectWorld world;
    FxSystem system = {.name = "bs03_rays", .count = 1};
    FxEmitter emitter = {0};
    EffectLibrary lib = {.systems = &system, .system_count = 1, .emitters = &emitter, .emitter_count = 1};
    world.lib = assets ? assets : &lib;
    player_init(&player, &level, NULL, 0);
    factory_cameos_init(&c, NULL, &level);
    c.models[CAMEO_BS03] = model;
    CameoRun *run = &c.run[3][0];
    c.triggered[3] = run->started = run->visible = 1;
    run->action = 4;
    run->phase = 3;
    cameo_play(run, "Bs03_DischargeStart", 0, 0.0f);
    c.bit03[0] = (CameoBit){.state = CBIT_FLY, .pos = {-900, 51000, 1800},
                            .from = {-900, 51000, 1800}, .dir = {0, 1, 0}, .speed = 2000};
    c.bit03[1] = (CameoBit){.state = CBIT_FLY, .pos = {-900, 51000, 1800},
                            .from = {-900, 51000, 1800}, .dir = {0, 0, -1}, .speed = 2000};
    for (int i = 0; i < 60; i++) cameo_bs03_bits(&c, run, DT);
    assert(c.bit03[0].state == CBIT_FLY && c.bit03[0].pos[1] > 52800);
    assert(c.bit03[1].state == CBIT_FLY && c.bit03[1].pos[2] < 1536);
    for (int i = 2; i < CAMEO_BITS; i++) c.bit03[i] = c.bit03[0];
    factory_cameos_fx(&c, &world, NULL, run->pos[1] - 4000, &player, DT);
    for (int i = 0; i < CAMEO_BITS + (model ? 2 : 0); i++) assert(c.beam_fx[i] && fx_alive(&world, c.beam_fx[i] - 1));
    const int rays = effects_find(world.lib, "bs03_rays") + 1;
    assert(rays > 0 && factory_cameos_reserved_rays(&c, world.lib) == rays);
    if (assets) {
        static FxVertex vertices[32768];
        FxDraw draws[64];
        const Camera camera = {.pos = {run->pos[0] - 2000, run->pos[1], run->pos[2]}};
        View view;
        camera_view(&camera, &view);
        for (int i = 0; i < 12; i++) fx_update(&world, DT);
        uint32_t nv;
        const uint32_t count = fx_build_scene(NULL, &world, NULL, 0, 0, 0, rays, &camera, &view,
                                              vertices, 32768, draws, 64, &nv, NULL);
        int ray_draws = 0;
        for (uint32_t i = 0; i < count; i++) ray_draws += draws[i].source_system == (uint32_t)rays;
        assert(ray_draws >= CAMEO_BITS + 2);
    }
    run->phase = 5;
    factory_cameos_fx(&c, &world, NULL, run->pos[1] - 4000, &player, DT);
    assert(!factory_cameos_reserved_rays(&c, world.lib));
    for (int i = 0; i < 300; i++) cameo_bs03_bits(&c, run, DT);
    assert(c.bit03[0].state == CBIT_STOP && fabsf(c.bit03[0].pos[1] - 61000) < 0.1f);
    player_free(&player);
}

int main(int argc, char **argv) {
    if ((argc == 3 || argc == 4) && !strcmp(argv[1], "--dynatron")) {
        Character dynatron;
        EffectLibrary assets;
        char error[256];
        if (argc == 4 && effects_load(&assets, argv[3], error, sizeof(error)) != 0) {
            fprintf(stderr, "%s\n", error);
            return 1;
        }
        if (character_load(&dynatron, argv[2], error, sizeof(error)) != 0) {
            fprintf(stderr, "%s\n", error);
            if (argc == 4) effects_free(&assets);
            return 1;
        }
        dynatron_discharge(&dynatron, argc == 4 ? &assets : NULL);
        character_free(&dynatron);
        if (argc == 4) effects_free(&assets);
        return 0;
    }
    if (argc == 2) white_dialogue(argv[1]);
    dynatron_discharge(NULL, NULL);
    static FactoryCameos c;
    static Player p;
    factory_cameos_init(&c, NULL, NULL);
    assert(c.run[0][0].visible && !c.run[1][1].visible);  /* Dr. White placed, Bs06 hidden in BossIdling */
    float out[12];
    int m, fl, l, d, k;
    const char *fc, *cl;
    float ft, t, b;
    assert(factory_cameo_nearest(&c, CAMEO_BS03, 16500.0f, &d, &k) && d == 1 && k == 0);  /* the placed MAT_0 */

    /* Demo_1: Trigger_0. */
    p.y = cameo_demos[1].trigger[0], p.z = cameo_demos[1].trigger[1] - 64.0f;
    run(&c, &p, -1, 0.1f);
    assert(c.triggered[1] && c.run[1][1].visible && c.run[1][2].visible);
    assert(factory_cameo_pose(&c, 1, 1, &m, &fc, &ft, &fl, &cl, &t, &l, &b, out) && m == CAMEO_BS06);
    run(&c, &p, -1, 6.6f);  /* InterpData: +7984 by 6.51 s */
    assert(fabsf(c.run[1][1].pos[1] - (14000.0f + 7984.0f)) < 300.0f);
    run(&c, &p, -1, 10.0f);  /* both links (10 + 5 s) done: Bs06 and the booted Bs05 are destroyed */
    assert(c.run[1][1].gone && c.run[1][2].gone && !c.run[1][2].visible);
    assert(!c.run[1][0].gone);
    run(&c, &p, -1, 4.0f);  /* MAT_0's Interp (18.98 s) ends: destroyed */
    assert(c.run[1][0].gone);

    /* Demo_4: Bs05 / Bs01 boot with the trigger, Bs03 only after MS0016. */
    p.y = cameo_demos[3].trigger[0], p.z = cameo_demos[3].trigger[1] - 64.0f;
    run(&c, &p, -1, 2.0f);
    assert(c.run[3][1].visible && c.run[3][2].visible && !c.run[3][0].started);
    run(&c, &p, 16, 0.5f);
    assert(c.run[3][0].started && c.run[3][0].visible);
    int bits = 0, flown = 0, erased = 0;  /* Dynatron's bits: created, spread and flown, broken at FinishDischarge */
    for (int i = 0; i < 60 * 16; i++) {
        factory_cameos_update(&c, &p, -1, DT);
        int shown = 0;
        for (int j = 0; j < CAMEO_BITS; j++) {
            shown += factory_cameo_bit(&c, CAMEO_BS03BIT, j, out);
            if (c.bit03[j].state == CBIT_FLY || c.bit03[j].state == CBIT_STOP) {
                const float dy = c.bit03[j].pos[1] - c.bit03[j].from[1], dz = c.bit03[j].pos[2] - c.bit03[j].from[2];
                flown |= dy * dy + dz * dz > 300.0f * 300.0f;
            }
        }
        bits = shown > bits ? shown : bits;
        erased |= queued(&c, "bs03_bit_erase");
    }
    assert(bits == CAMEO_BITS && flown && erased && !factory_cameo_bit(&c, CAMEO_BS03BIT, 0, out));
    assert(c.run[3][0].gone && c.run[3][1].gone && c.run[3][2].gone);

    factory_cameos_reset(&c);
    assert(!c.triggered[1] && !c.run[1][1].gone && c.run[0][0].visible);

    /* Demo_3's support pawns follow factory.h's phases: Bs04 with Sequence_24, Bs02 / Bs08 with the battle,
       Bs02 hovers to Note_46 after Bs02_EndAngry, Bs07's special slash at the end, gone with the exit. */
    float t3 = 0.0f;
    for (int i = 0; i < 30; i++, t3 += DT) {
        factory_cameos_demo3(&c, D3P_WALK, t3, 0);
        factory_cameos_update(&c, &p, -1, DT);
        assert(!c.run[CAMEO_DEMO3][3].visible);
    }
    assert(c.run[CAMEO_DEMO3][2].visible && !c.run[CAMEO_DEMO3][0].visible);
    assert(c.run[CAMEO_DEMO3][4].visible && c.run[CAMEO_DEMO3][4].action == 0);  /* Npc08 stands until HitDamage */
    /* Sequence_24's scene: Interp_9's Bs07Start (1 s) and HitDamage (1.6 s), Bs02 / Bs08 shown after the zoom. */
    t3 = 0.0f;
    int sounds = 0;
    for (int i = 0; i < 102; i++, t3 += DT) {
        factory_cameos_demo3(&c, D3P_SCENE, t3, 0), factory_cameos_update(&c, &p, -1, DT);
        sounds |= queued(&c, "bs07_slash_land") << 4;
        if (t3 < 1.0f) assert(!c.run[CAMEO_DEMO3][3].visible);
        if (i == 65) assert(c.run[CAMEO_DEMO3][3].visible && c.run[CAMEO_DEMO3][4].action == 0);
    }
    assert(c.run[CAMEO_DEMO3][4].action == 1 && !c.run[CAMEO_DEMO3][0].visible);
    p.y = 44550.0f;  /* Beck is stopped at Note_32 during MS0009. */
    const CameoRun *brandish = &c.run[CAMEO_DEMO3][3];
    int faced_beck = 0;
    for (int i = 0; i < 10 * 60; i++, t3 += DT) {
        factory_cameos_demo3(&c, D3P_SCENE, t3, 0), factory_cameos_update(&c, &p, -1, DT);
        sounds |= queued(&c, "bs18_explo") | queued(&c, "bs04_drill_stick") << 1 | queued(&c, "bs07_slash_land") << 4;
        assert(brandish->visible && brandish->pos[1] > p.y && brandish->pos[0] == 0.0f);
        faced_beck |= brandish->side < 0 && !brandish->air && brandish->pos[1] < p.y + 400.0f &&
                      !strcmp(brandish->clip, "Bs07_DemoStay");
    }
    assert(faced_beck && brandish->side < 0);
    factory_cameos_demo3(&c, D3P_SCENE, t3, 1), factory_cameos_update(&c, &p, -1, DT);
    assert(c.run[CAMEO_DEMO3][0].visible && c.run[CAMEO_DEMO3][1].visible);
    CameoRun landed = c.run[CAMEO_DEMO3][0];
    landed.action = 4;
    landed.phase_t = 0.1f;
    cameo_play(&landed, "Bs02_JumpLanding", 0, 0.0f);
    factory_cameos_demo3(&c, D3P_BATTLE, 7.0f, 1);
    cameo_sup02(&c, &landed, DT);
    assert(!strcmp(landed.clip, "Bs02_JumpLanding"));
    cameo_sup02(&c, &landed, 3 * DT);
    assert(!strcmp(landed.clip, "Bs02_JumpStart") && landed.air && landed.vz > 0.0f);
    t3 = 0.0f;
    float drill = 0.0f;
    int aerial = 0, ice_fall = 0, tower_hits = 0;
    int last_cryo_action = -1, jump_heralds = 0, jumps = 0, freeze_steps = 0;
    float y_min = 1e9f, y_max = -1e9f;
    for (int i = 0; i < 60 * 24; i++, t3 += DT) {
        factory_cameos_demo3(&c, D3P_BATTLE, t3, 1), factory_cameos_update(&c, &p, -1, DT);
        const CameoRun *b7 = &c.run[CAMEO_DEMO3][3];
        if (b7->action == 5) {  /* AttackSystemLoop: aerial slashes, within SystemAttackMoveRange */
            aerial |= !strcmp(b7->clip, "Bs07_AirRollCutLoop") && b7->pos[2] > SUP_FLOOR + 300.0f;
            y_min = fminf(y_min, b7->pos[1]), y_max = fmaxf(y_max, b7->pos[1]);
        }
        sounds |= queued(&c, "bs18_explo") | queued(&c, "bs04_drill_stick") << 1 | queued(&c, "bs02_freeze") << 2 |
                  queued(&c, "bs08_shot") << 3 | queued(&c, "bs07_slash_land") << 4;
        tower_hits |= c.events;
        const CameoRun *b2 = &c.run[CAMEO_DEMO3][0];
        if (b2->action != last_cryo_action) {
            jump_heralds += !strcmp(b2->clip, "Bs02_JumpHerald");
            jumps += !strcmp(b2->clip, "Bs02_JumpStart");
            if (last_cryo_action == 11) assert(!strcmp(b2->clip, "Bs02_BehindStaySpecial"));
            last_cryo_action = b2->action;
        }
        if (b2->action == 6 || b2->action == 7 || b2->action == 11) {
            const char *system[CAMEO_ATTACH], *socket[CAMEO_ATTACH];
            int on[CAMEO_ATTACH], omen = 0, jet = 0, spray = 0, breath = 0;
            const int n = cameo_attachments(&c, CAMEO_DEMO3, 0, system, socket, on);
            for (int j = 0; j < n; j++) {
                if (!on[j]) continue;
                omen |= !strcmp(system[j], "bs02_jet_omen") && !strcmp(socket[j], "Fire_LIN");
                jet |= !strcmp(system[j], "bs02_waterjet") && !strcmp(socket[j], "Fire_LIN");
                spray |= !strcmp(system[j], "bs02_spray");
                breath |= !strcmp(system[j], "bs02_breath") && !strcmp(socket[j], "Fire_REX");
            }
            if (b2->action == 6) {
                assert(spray && !breath && omen == (b2->phase_t < 1.0f) && jet == !omen);
            } else if (b2->action == 7) {
                const int hovering = b2->phase_t < 0.5f, freezing = b2->phase_t >= 0.6f;
                assert(!strcmp(b2->clip, hovering ? "Bs02_WaterHoverRotation" : "Bs02_WaterFreeze"));
                assert(!omen && jet == hovering && spray == hovering && breath == freezing);
                assert(factory_cameo_ice(&c, 5, out) == freezing);
                freeze_steps |= hovering ? 1 : freezing ? 4 : 2;
            } else {
                assert(!strcmp(b2->clip, "Bs02_BehindJumpLanding"));
                assert(!omen && !jet && !spray && !breath);
            }
        }
        ice_fall |= b2->pos[2] < sup_note46[2] && b2->pos[2] > SUP_ICE_TOP && b2->vz < 0.0f;
        drill = fmaxf(drill, fmaxf(c.run[CAMEO_DEMO3][2].drill[0], c.run[CAMEO_DEMO3][2].drill[1]));
    }
    assert(sounds == 31 && fabsf(drill - SUP_DRILL_RANGE) < 0.01f);
    assert(jump_heralds == 1 && jumps >= 1 && freeze_steps == 7);
    assert(aerial && y_min >= c.bs07_system_y - 0.01f && y_max <= c.bs07_system_y + SUP_BS07_RANGE + 0.01f &&
           y_max > c.bs07_system_y + 400.0f && ice_fall);
    assert((tower_hits & (CAMEO_EV_TOWER_LEFT | CAMEO_EV_TOWER_RIGHT)) ==
           (CAMEO_EV_TOWER_LEFT | CAMEO_EV_TOWER_RIGHT));
    /* Countershade's bit out at its depth point (StateMove3). */
    assert(c.bit08.state == CBIT_STOP && factory_cameo_bit(&c, CAMEO_BS08BIT, 0, out));
    assert(fabsf(out[9] - (-1072.0f)) < 0.01f && fabsf(out[11] - 1356.0f) < 0.01f);
    assert(!c.run[CAMEO_DEMO3][4].visible && c.run[CAMEO_DEMO3][4].action == 3);  /* exploded, hidden */
    assert(c.run[CAMEO_DEMO3][0].visible && c.run[CAMEO_DEMO3][1].visible && c.run[CAMEO_DEMO3][3].visible);
    assert(fabsf(c.run[CAMEO_DEMO3][0].pos[1] - sup_note46[1]) < 1.0f);
    float ice[12];  /* standing on its ice pillar (CreateIceBlocks) */
    assert(factory_cameo_ice(&c, 5, ice) && !factory_cameo_ice(&c, 6, ice));
    assert(fabsf(c.run[CAMEO_DEMO3][0].pos[2] - (ice[11] + SUP_ICE_HEIGHT * 0.5f)) < 0.01f);
    /* Cryosphere's frozen shot flies at the enemy nearest Beck: 6 damage and the ice freeze. */
    static Enemies enemies;
    static EffectLibrary lib;
    static EffectWorld world;
    static Player listener;
    world.lib = &lib;
    const CameoRun *cryo = &c.run[CAMEO_DEMO3][0];
    listener.y = cryo->pos[1] - 200.0f;
    enemies.count = 1, enemies.plane_x = cryo->pos[0];
    enemies.e[0].alive = 1, enemies.e[0].type = ENEMY_ZK01, enemies.e[0].health = 100;
    enemies.e[0].y = listener.y, enemies.e[0].z = cryo->pos[2];
    FxSystem systems[] = {
        {.name = "bs02_factory_shell", .count = 2},
        {.name = "spw02_hit", .first = 2, .count = 1},
    };
    FxEmitter emitters[] = {{.flags = FXF_KILL_ON_DEACTIVATE}, {0}, {0}};
    lib.systems = systems;
    lib.system_count = 2;
    lib.emitter_count = 3;
    lib.emitters = emitters;
    c.sound_count = 0;
    memset(c.shots, 0, sizeof(c.shots));
    cameo_fire(&c, cryo, CSHOT_FROZEN, "Fire_REX");
    factory_cameos_fx(&c, &world, &enemies, cryo->pos[1], &listener, DT);
    assert(c.shots[0].kind == CSHOT_FROZEN && c.shots[0].target == 0 &&
           fabsf(c.shots[0].vel[1] + 200.0f * 200.0f / 350.0f) < 0.01f);
    assert(c.shots[0].vel[2] == 0.0f);
    for (int i = 0; i < 60 && c.shots[0].kind; i++)
        factory_cameos_fx(&c, &world, &enemies, cryo->pos[1], &listener, DT);
    assert(!c.shots[0].kind && enemies.e[0].health == 100 - SUP_FROZEN_DAMAGE && enemies.e[0].freeze > 0.0f);
    assert(world.inst[1].alive && world.inst[1].system == 1 && !queued(&c, "bs02_freeze"));

    const float ground = SUP_FLOOR + 60.0f;
    const float segments[][4] = {{-200, ground, 200, ground}, {20, ground, 20, 1200}};
    Level arena = {.segments = segments, .segment_count = 2, .spawn_count = 1};
    player_init(&listener, &arena, NULL, 0);
    c.level = &arena;
    enemies.plane_x = 0.0f;
    enemies.e[0].y = 100.0f;
    enemies.e[0].z = 900.0f;
    const CameoRun shooter = {.pos = {0, 0, 900}};
    assert(cameo_frozen_target(&c, &enemies, &shooter, &listener) == -1);
    enemies.e[0].y = -100.0f;
    assert(cameo_frozen_target(&c, &enemies, &shooter, &listener) == 0);

    /* A floor miss bursts too, but only landing plays StaySe; the mist may finish after the ball vanishes. */
    fx_world_init(&world, &lib);
    const int flight = fx_spawn_projectile(&world, 0, cryo->pos);
    assert(flight >= 0);
    world.inst[0].em[0].count = world.inst[0].em[1].count = 1;
    world.inst[0].em[1].p[0].inv_life = 10.0f;
    c.shots[0] = (CameoShot){.kind = CSHOT_FROZEN, .fx = flight + 1, .t = 0.2f,
                             .pos = {0, 0, ground + SUP_FROZEN_HALF + 1.0f}, .vel = {0, 200, -200}};
    factory_cameos_fx(&c, &world, NULL, 0.0f, &listener, DT);
    assert(!c.shots[0].kind && queued(&c, "bs02_freeze") && world.inst[1].alive && world.inst[1].system == 1);
    assert(fabsf(world.inst[1].origin[2] - (ground + SUP_FROZEN_HALF)) < 0.01f);
    assert(!world.inst[0].active && !world.inst[0].em[0].count && world.inst[0].em[1].count == 1);
    fx_update(&world, 0.2f);
    assert(!fx_alive(&world, flight));

    /* A wall stops horizontal movement but does not trigger a burst. */
    fx_world_init(&world, &lib);
    c.shots[0] = (CameoShot){.kind = CSHOT_FROZEN, .pos = {0, 10, 1000}, .vel = {0, 900, 0}};
    factory_cameos_fx(&c, &world, NULL, 0.0f, &listener, DT);
    assert(c.shots[0].kind && fabsf(c.shots[0].pos[1] - 20.0f) < 0.01f && c.shots[0].vel[1] == 0.0f);
    assert(!world.inst[0].alive);
    player_free(&listener);
    c.level = NULL;

    /* Ray's Pyro blast shatters it in midair, without the landing cue. */
    fx_world_init(&world, &lib);
    c.sound_count = 0;
    listener.character = PLAYER_RAY;
    listener.shots[0] = (Shot){.active = 1, .kind = SHOT_BLAST, .ray = PLAYER_WEAPON_PYRO,
                               .pos = {0, 0, 1000}, .extent = {192, 192}};
    c.shots[0] = (CameoShot){.kind = CSHOT_FROZEN, .pos = {0, 100, 1000}};
    factory_cameos_fx(&c, &world, NULL, 0.0f, &listener, DT);
    assert(!c.shots[0].kind && !queued(&c, "bs02_freeze") && world.inst[0].alive && world.inst[0].system == 1);

    fx_world_init(&world, &lib);
    for (int i = 0; i < FX_MAX_INSTANCES + 1; i++) {
        const int handle = fx_spawn_projectile(&world, 0, cryo->pos);
        assert(handle >= 0);
        world.inst[0].em[0].count = 1;  /* zero-lifetime flight particle */
        c.shots[0] = (CameoShot){.kind = CSHOT_BS08, .fx = handle + 1};
        c.shots[0].pos[2] = 1000.0f;
        factory_cameos_fx(&c, &world, NULL, 0.0f, &listener, DT);
        assert(!c.shots[0].kind && !fx_alive(&world, handle));
    }
    t3 = 0.0f;
    int slashed = 0, moved = 0, dive_frames = 0, passed_floor = 0, exited = 0;
    const float start_x = c.run[CAMEO_DEMO3][3].pos[0];
    float previous_dive_x = start_x;
    for (int i = 0; i < 60 * 3; i++, t3 += DT) {
        factory_cameos_demo3(&c, D3P_END, t3, 1);
        factory_cameos_update(&c, &p, -1, DT);
        const CameoRun *b7 = &c.run[CAMEO_DEMO3][3];
        if (i == 0) assert(b7->pos[0] == start_x);
        moved |= b7->pos[0] < start_x && b7->air;
        slashed += !!(c.events & CAMEO_EV_HELP_SLASH);
        if (slashed && b7->visible && b7->vz < 0.0f && !strcmp(b7->clip, "Bs07_DownCutLoop")) {
            assert(b7->pos[0] < previous_dive_x);
            previous_dive_x = b7->pos[0];
            dive_frames++;
            passed_floor |= b7->pos[2] < SUP_FLOOR && b7->pos[0] < sup_special[0];
        }
        if (b7->gone) {
            assert(slashed == 1 && !b7->visible && b7->pos[2] < SUP_FLOOR);
            exited = 1;
        }
    }
    assert(slashed == 1 && moved && dive_frames >= 10 && passed_floor && exited);
    factory_cameos_demo3(&c, D3P_DONE, 0.0f, 1), factory_cameos_update(&c, &p, -1, DT);
    assert(c.run[CAMEO_DEMO3][3].gone && c.run[CAMEO_DEMO3][2].visible);
    factory_cameos_demo3(&c, D3P_IDLE, 0.0f, 0), factory_cameos_update(&c, &p, -1, DT);
    assert(!c.triggered[CAMEO_DEMO3] && !c.run[CAMEO_DEMO3][3].gone);
    assert(c.bit08.state == CBIT_NONE);
    /* The skip: Bs07 teleported to Note_5 (StateSkipStayStage14_3, then AttackSystemLoop), Npc08 destroyed. */
    for (int i = 0; i < 10; i++) factory_cameos_demo3(&c, D3P_WALK, i * DT, 0), factory_cameos_update(&c, &p, -1, DT);
    factory_cameos_demo3(&c, D3P_SCENE, 0.0f, CAMEO_D3_SUPPORTS | CAMEO_D3_SKIPPED), factory_cameos_update(&c, &p, -1, DT);
    assert(c.run[CAMEO_DEMO3][3].visible && c.run[CAMEO_DEMO3][3].action == 6 && !c.run[CAMEO_DEMO3][4].visible);
    assert(fabsf(c.run[CAMEO_DEMO3][3].pos[1] - sup_bs07_system[1]) < 0.01f && c.run[CAMEO_DEMO3][0].visible);
    for (int i = 0; i < 66; i++) factory_cameos_demo3(&c, D3P_SCENE, 0.0f, 3), factory_cameos_update(&c, &p, -1, DT);
    assert(c.run[CAMEO_DEMO3][3].action == 5);
    puts("factory_cameos: ok");

    /* Bs12's room background: the assembly line carries the parts to Note_0 and back to Note_2; the arms hang still. */
    static FactoryBossBg bg;
    factory_boss_bg_reset(&bg);
    float m12[12];
    assert(factory_boss_bg_matrix(&bg, BOSS_BG_GM51, 4, m12) && !factory_boss_bg_matrix(&bg, BOSS_BG_GM51, 5, m12));
    assert(fabsf(m12[10] - 56192.0f) < 1.0f && fabsf(m12[2]) < 1e-4f);
    factory_boss_bg_update(&bg, 1.0f);
    assert(fabsf(bg.part_y[1] - (57696.0f - BOSS_BG_FLOW_SPEED)) < 0.01f);
    for (int i = 0; i < 60 * 8; i++) factory_boss_bg_update(&bg, DT);  /* the arm part passes Note_0 */
    assert(bg.part_y[0] > 60000.0f);
    assert(factory_boss_bg_matrix(&bg, BOSS_BG_HEAD, 0, m12) && fabsf(m12[11] - (BOSS_BG_BELT_Z + 120.0f)) < 0.01f);
    puts("factory_boss_bg: ok");
    return 0;
}
