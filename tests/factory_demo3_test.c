/* Demo_3 (src/factory.h) without models or enemies: MN9Gm38Pawn_0 open at load, Trigger_4 boots the towers and walks
   Beck, the door closes once he passes Note_32, Sequence_24's scene (Interp_9, MS0009, the zoom, MS0010, the return)
   runs, the 35 s BattleEvent raises the damage steps, EndDemo opens MN9Gm38Pawn_1 after Brandish's attack and
   Delay 3, Trigger_17 locks it, and a respawn mid-battle starts over. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "factory.h"
#include "enemy_fx.h"

#define DT (1.0f / 60.0f)
#define FLOOR 704.0f

static const float segs[][4] = {{43000, FLOOR, 49000, FLOOR}};
static int messages[8], message_count;

/* No dialogue: every message closes at once. */
static void step(Factory *f, Player *p, Level *lv, int frames) {
    float walls[4][4];
    for (int i = 0; i < frames; i++) {
        p->event_count = 0;
        f->events = 0;
        f->d3.talking = 0;
        factory_demo3_update(f, p, NULL, lv, NULL, walls, 4, DT);
        if ((f->events & FACTORY_EV_MESSAGE) && message_count < 8) messages[message_count++] = f->d3.message;
    }
}

static void zk12_bomb_landing(Player *p, const Level *lv) {
    FxSystem systems[] = {{.name = "zk12_bomb"}, {.name = "zk12_bomb_break"}, {.name = "zk12_pillar"}};
    const EffectLibrary lib = {.system_count = 3, .systems = systems};
    const AudioBank bank = {0};
    static Enemies enemies;
    static EffectWorld world;
    static EnemyFx effects;
    fx_world_init(&world, &lib);
    enemy_fx_init(&effects, &lib, &bank);
    const int slot = enemies_fire(&enemies, 45000.0f, FLOOR + 5.0f, 0.0f, -600.0f, 1.0f, 0.0f, 0.0f, 6);
    assert(slot >= 0);
    enemies.bullets[slot].fx_kind = BULLET_FX_ZK12_BOMB;
    enemies.bullets[slot].pillar = 1;
    enemy_fx_update(&effects, &world, NULL, &enemies);
    const int flight = effects.bullets[slot];
    assert(fx_alive(&world, flight));

    enemies_update(&enemies, p, lv, &p->grid, DT);
    assert(enemies.bullets[slot].active && enemies.bullets[slot].fx_kind == BULLET_FX_ZK12_PILLAR);
    enemy_fx_update(&effects, &world, NULL, &enemies);
    assert(!fx_alive(&world, flight));
    assert(fx_alive(&world, effects.bullets[slot]));
    int saw_break = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++)
        saw_break |= world.inst[i].alive && world.inst[i].system == effects.sys_zk12_bomb_break;
    assert(saw_break);
}

static void tower_damage_timing(Player *p, const Level *lv) {
    float bind[1][12] = {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    const float pose[7] = {0, 0, 0, 1, 0, 0, 0};
    CharClip clip = {.frames = 1, .data = pose};
    CharSocket socket = {.name = "screen"};
    const Character model = {.bone_count = 1, .inv_bind = bind, .clip_count = 1, .clips = &clip,
                             .socket_count = 1, .sockets = &socket};
    FxSystem system = {.name = "bs12_pillar_damage"};
    const EffectLibrary lib = {.system_count = 1, .systems = &system};
    static EffectWorld world;
    fx_world_init(&world, &lib);
    Factory f = {.pattern_count = 1, .fx_pillar = 0, .d3_tower_model = &model};
    factory_demo3_reset(&f, NULL, NULL);
    f.d3.step = D3_BATTLE;
    f.d3.t = 8.74f;
    float walls[4][4];

    factory_demo3_cameo_hits(&f, 1, 0, 0);
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, DT);
    assert(f.d3.damage_step == 1 && f.d3.pillar_fx[0][0] < 0 && f.d3.pillar_fx[1][0] < 0);
    int filler[FX_MAX_INSTANCES];
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        filler[i] = fx_spawn(&world, 0, (float[3]){0});
        assert(filler[i] >= 0);
    }
    factory_demo3_cameo_hits(&f, 1, 0, 0);
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, DT);
    assert(f.d3.pillar_fx[0][0] < 0);
    fx_kill(&world, filler[0]);
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, DT);
    const int first = f.d3.pillar_fx[0][0];
    assert(fx_alive(&world, first) && f.d3.pillar_fx[1][0] < 0);
    for (int i = 1; i < FX_MAX_INSTANCES; i++) fx_kill(&world, filler[i]);

    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, 18.0f);
    assert(f.d3.damage_step == 3 && f.d3.pillar_fx[0][1] < 0 && f.d3.pillar_fx[1][0] < 0);
    factory_demo3_cameo_hits(&f, 0, 1, 0);
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, DT);
    for (int k = 0; k < 3; k++) assert(fx_alive(&world, f.d3.pillar_fx[1][k]));
    assert(f.d3.pillar_fx[0][0] == first && f.d3.pillar_fx[0][1] < 0);

    const float y = p->y;
    p->y = d3_towers[1][0];
    f.d3.step = D3_END;
    factory_demo3_cameo_hits(&f, 0, 0, 1);
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, D3_DYING_DELAY);
    assert(f.d3.step == D3_DONE && f.d3.door_open[1]);
    assert(f.d3.pillar_fx[0][0] == first && fx_alive(&world, first));
    for (int k = 0; k < 3; k++) assert(fx_alive(&world, f.d3.pillar_fx[1][k]));
    assert(factory_demo3_reserved_pillar(&f) == 1);

    p->y += 5000.0f;
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, DT);
    assert(!fx_alive(&world, first) && !factory_demo3_reserved_pillar(&f));
    p->y = d3_towers[1][0];
    factory_demo3_update(&f, p, NULL, lv, &world, walls, 4, DT);
    for (int k = 0; k < 3; k++) assert(fx_alive(&world, f.d3.pillar_fx[1][k]));
    factory_demo3_reset(&f, NULL, &world);
    assert(!fx_alive(&world, first));
    for (int i = 0; i < FX_MAX_INSTANCES; i++) assert(!world.inst[i].alive);
    p->y = y;
}

int main(void) {
    static Player p;
    static Level lv;
    static Factory f;
    lv.segments = segs;
    lv.segment_count = 1;
    lv.spawn_count = 1;
    lv.spawns[0][1] = 43467.0f;
    lv.spawns[0][2] = FLOOR;
    player_init(&p, &lv, NULL, 0);
    p.respawn_pending = 0;
    p.unlimited_life = 1;
    zk12_bomb_landing(&p, &lv);
    tower_damage_timing(&p, &lv);
    memset(&f, 0, sizeof(f));
    f.gm38_len = 0.91667f;
    f.pattern_count = 1;
    f.fx_pillar = -1;
    f.d3.door_floor[0] = f.d3.door_floor[1] = FLOOR;
    factory_demo3_reset(&f, NULL, NULL);
    float offset[3];
    assert(f.d3.step == D3_IDLE && !factory_demo3_door_blocks(&f, 0) && factory_demo3_door_blocks(&f, 1));
    assert(!factory_demo3_towers(&f, offset));

    /* Trigger_4: the towers stand and Beck walks under the scene's camera; past Note_32 the entrance closes and the
       scene plays; the battle starts at Game Restart. */
    p.y = d3_trigger[0], p.z = d3_trigger[1] - 64.0f;
    step(&f, &p, &lv, 1);
    assert(f.d3.step == D3_WALK && factory_demo3_towers(&f, offset));
    assert(fabsf(offset[1] - (d3_towers[1][0] - d3_towers[0][0])) < 1.0f);
    {
        const char *clip;
        float time, model[12];
        int loop;
        assert(factory_bs19_pose(&f, p.y, &clip, &time, &loop, model));
        assert(strcmp(clip, "Bs12BG_Open") == 0 && loop);
        assert(fabsf(atan2f(model[1], model[0]) - 110.0f * .017453293f) < 1e-4f);
    }
    PlayerInput in = {0};
    factory_input(&f, &in);
    assert(factory_locks_input(&f) && factory_walking(&f) && in.move == 1.0f);
    step(&f, &p, &lv, 60);
    Camera cam = {.pos = {-2500.0f, d3_trigger[0], 1000.0f}, .pitch = -0.05f};
    assert(fabsf(factory_demo3_camera(&f, &cam) - 1.0f / tanf(22.5f * .017453293f)) < 1e-3f);
    assert(fabsf(cam.pos[0] + 1453.0f) < 1.0f && fabsf(cam.yaw - 3072.0f / 65536.0f * 6.2831853f) < 1e-4f);
    p.y = D3_NOTE32_Y + 10.0f, p.z = FLOOR;
    step(&f, &p, &lv, 1);
    assert(f.d3.step == D3_SCENE && !f.d3.door_open[0] && !factory_walking(&f) && factory_locks_input(&f));
    step(&f, &p, &lv, (int)(D3_INTERP_FINISH * 60.0f) + 2);
    assert(message_count == 1 && messages[0] == 9 && !f.d3.supports);
    step(&f, &p, &lv, (int)(D3_ZOOM_TIME * 60.0f) + 3);
    assert(message_count == 2 && messages[1] == 10 && f.d3.supports);
    cam = (Camera){.pos = {-2500.0f, D3_NOTE32_Y, 1000.0f}, .pitch = -0.05f};
    factory_demo3_camera(&f, &cam);
    assert(cam.pos[0] > -300.0f && cam.pos[1] > 45400.0f);  /* zoomed on Bs04 */
    step(&f, &p, &lv, (int)((D3_CAMERA_BLEND + D3_RESTART_DELAY) * 60.0f) + 3);
    assert(f.d3.step == D3_BATTLE && message_count == 3 && messages[2] == 11 && !factory_locks_input(&f));
    factory_demo3_cameo_hits(&f, 1, 0, 0);
    assert(factory_demo3_tower_body(&f, 0) & CHAR_MONITOR_DAMAGE);
    assert(!(factory_demo3_tower_body(&f, 1) & CHAR_MONITOR_DAMAGE));
    cam = (Camera){.pos = {-2500.0f, D3_NOTE32_Y, 1000.0f}, .pitch = -0.05f};
    assert(factory_demo3_camera(&f, &cam) == 0.0f && cam.pos[0] == -2500.0f);
    step(&f, &p, &lv, 60);
    assert(!(factory_demo3_tower_body(&f, 0) & CHAR_MONITOR_DAMAGE));
    assert(factory_demo3_door_blocks(&f, 0));
    step(&f, &p, &lv, (int)(9.0f * 60.0f));
    assert(f.d3.damage_step == 1);

    /* A respawn mid-battle: back to the start, the entrance open again. */
    p.events[0].type = PEV_RESPAWN;
    p.event_count = 1;
    float walls[4][4];
    factory_demo3_update(&f, &p, NULL, &lv, NULL, walls, 4, DT);
    assert(f.d3.step == D3_IDLE && f.d3.door_open[0] && f.d3.damage_step == 0);

    /* Again to the end: 35 s, the attack, Delay 3, the exit opens; Trigger_17 locks it. */
    p.y = d3_trigger[0], p.z = d3_trigger[1] - 64.0f;
    step(&f, &p, &lv, 1);
    p.y = D3_NOTE32_Y + 10.0f, p.z = FLOOR;
    step(&f, &p, &lv, 1);
    step(&f, &p, &lv, (int)((D3_INTERP_FINISH + D3_ZOOM_TIME + D3_CAMERA_BLEND + D3_RESTART_DELAY) * 60.0f) + 10);
    assert(f.d3.step == D3_BATTLE);
    step(&f, &p, &lv, (int)(D3_BATTLE_TIME * 60.0f) + 2);
    assert(f.d3.step == D3_END && f.d3.damage_step == 3);
    step(&f, &p, &lv, 120);
    assert(f.d3.step == D3_END && !f.d3.exploded && !f.d3.door_open[1]);
    factory_demo3_cameo_hits(&f, 0, 0, 1);
    step(&f, &p, &lv, 1);
    assert(f.d3.exploded && !f.d3.door_open[1]);
    step(&f, &p, &lv, (int)(D3_DYING_DELAY * 60.0f) + 1);
    assert(f.d3.step == D3_DONE && f.d3.door_open[1]);
    step(&f, &p, &lv, 60);
    assert(!factory_demo3_door_blocks(&f, 1));
    p.y = d3_lock_trigger[0], p.z = d3_lock_trigger[1] - 64.0f;
    step(&f, &p, &lv, 1);
    assert(f.d3.locked && !f.d3.door_open[1]);

    /* KismetSkip during the walk: the white fade, Skip Finish puts Beck at Note_32 behind the closed door with Bs02 /
       Bs08 shown, the fade in, Game Restart with MS0011. */
    factory_demo3_reset(&f, NULL, NULL);
    message_count = 0;
    p.y = d3_trigger[0], p.z = d3_trigger[1] - 64.0f;
    step(&f, &p, &lv, 1);
    assert(!factory_demo3_can_skip(&f));
    step(&f, &p, &lv, 10);
    assert(factory_demo3_skip(&f) && !factory_demo3_can_skip(&f));
    step(&f, &p, &lv, 15);
    assert(factory_demo3_white(&f) > 0.4f && f.d3.step == D3_WALK);
    int skip_events = 0;
    for (int i = 0; i < 20; i++) step(&f, &p, &lv, 1), skip_events |= f.events & FACTORY_EV_SKIP;
    assert(skip_events && f.d3.skipped && f.d3.supports && f.d3.step == D3_SCENE && f.d3.scene == D3S_SKIP);
    assert(p.y >= D3_NOTE32_Y && factory_demo3_door_blocks(&f, 0) && factory_demo3_white(&f) > 0.5f);
    step(&f, &p, &lv, (int)((D3_SKIP_FADE + D3_RESTART_DELAY) * 60.0f) + 2);
    assert(f.d3.step == D3_BATTLE && factory_demo3_white(&f) == 0.0f && message_count == 1 && messages[0] == 11);
    puts("factory_demo3: ok");
    return 0;
}
