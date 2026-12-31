/* Bs12 (src/factory_bs12.h) without its models: the start scene's steps (no dialogue: MS0018 / MS0019 pass at
   once), the card's white fade into the fight, AttackTable's order (rocket punch, rocket punch, swing down), the
   head's weaken and resorption breaking the guardian down (the tower opens, the gauge turns to it), the tower's
   resorption, the recreated guardian's fall stop, the cluster missiles at half health and BossBeforeDying. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "factory_bs12.h"
#include "factory_boss_bg.h"
#include "material_fx.h"

#define DT (1.0f / 60.0f)
#define FLOOR 704.0f

static const float segs[][4] = {{55000, FLOOR, 59500, FLOOR}, {56075, FLOOR, 56075, FLOOR + 3000},
                                {55000, FLOOR + 2825, 59500, FLOOR + 2825}};

static void fixture(Player *p, Level *lv, FactoryBs12 *b) {
    *lv = (Level){0};
    lv->segments = segs;
    lv->segment_count = 3;
    lv->spawn_count = 1;
    lv->spawns[0][1] = BS12_BECK_Y;
    lv->spawns[0][2] = FLOOR;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
    p->unlimited_life = 1;
    factory_bs12_bind(b, NULL, NULL, NULL, NULL, &p->grid, lv);
    factory_bs12_reset(b, NULL);
}

static void step(FactoryBs12 *b, Player *p, Level *lv, int frames) {
    float walls[4][4];
    for (int i = 0; i < frames; i++) {
        p->event_count = 0;
        factory_bs12_update(b, p, lv, NULL, NULL, NULL, NULL, NULL, walls, 4, DT);
    }
}

static void nameless_counters(void) {
    static Player p;
    static Level lv;
    static FactoryBs12 b;
    fixture(&p, &lv, &b);
    factory_bs12_debug_fight(&b, &p, NULL);
    bs12_pose(&b);
    bs12_boxes(&b);
    p.weapon = PLAYER_WEAPON_MIC;
    p.facing = 1;
    bs12_state(&b.g, BS12G_RUSH);
    b.g.rush_left = 3;
    for (int attempt = 0; attempt < 3; attempt++) {
        assert(attempt == 0 || b.g.seq == 3);
        b.g.seq = 3;
        const float *target = attempt == 0 ? b.sockets[8] : b.sockets[0];
        p.y = p.previous_y = target[1] - 80.0f;
        p.z = p.previous_z = target[2] - 94.0f;
        p.attack.state = TACKLE_DRIVE;
        p.attack.front = 1;
        bs12_tackle_counter(&b, &p, NULL);
        assert(b.g.seq == 9 && b.g.rush_left == 2 - attempt);
        for (int frame = 0; frame < 180 && b.g.seq >= 9; frame++)
            bs12_guardian_update(&b, &p, NULL, DT);
        assert(b.g.seq == (attempt < 2 ? 3 : 6));
    }

    bs12_state(&b.g, BS12G_SWING);
    for (int a = 0; a < 2; a++) {
        bs12_arm_detach(&b, a);
        bs12_arm_phase(&b.g.arm[a], BS12A_ATTACK);
    }
    bs12_boxes(&b);
    p.y = p.previous_y = (b.arm_box[0][0] + b.arm_box[0][2]) * 0.5f - 80.0f;
    p.z = p.previous_z = (b.arm_box[0][1] + b.arm_box[0][3]) * 0.5f - 94.0f;
    p.attack.state = TACKLE_DRIVE;
    p.attack.front = 1;
    bs12_tackle_counter(&b, &p, NULL);
    assert(b.g.state == BS12G_ARM_RECOVER);
    assert(b.g.arm[0].phase == BS12A_BLOWN && b.g.arm[1].phase == BS12A_BLOWN);
    assert(factory_bs12_take_fine_play(&b) == 1 && factory_bs12_take_fine_play(&b) == 0);
    for (int frame = 0; frame < 600 && b.g.state == BS12G_ARM_RECOVER; frame++)
        bs12_guardian_update(&b, &p, NULL, DT);
    assert(b.g.state == BS12G_STAY && b.g.arm[0].phase == BS12A_ATTACHED && b.g.arm[1].phase == BS12A_ATTACHED);

    p.invincible = 1.0f;
    p.y = p.previous_y = b.g.y;
    p.z = p.previous_z = FLOOR;
    b.g.z = FLOOR + 160.0f;
    bs12_state(&b.g, BS12G_FALL);
    bs12_guardian_update(&b, &p, NULL, DT);
    assert(p.dead_time == 0.0f);
    b.g.vz = -3000.0f;
    bs12_guardian_update(&b, &p, NULL, DT);
    assert(p.dead_time > 0.0f);
}

static void delayed_impacts(void) {
    static Player p;
    static Level lv;
    static FactoryBs12 b;
    fixture(&p, &lv, &b);
    factory_bs12_debug_fight(&b, &p, NULL);
    p.unlimited_life = 0;
    p.y = p.previous_y = BS12_BECK_Y;
    p.z = p.previous_z = FLOOR;
    const int health = p.health;
    Bs12Missile *m = &b.missiles[0];
    *m = (Bs12Missile){.y = p.y, .z = p.z + 20.0f, .fx = -1};
    bs12_missile_blast(NULL, m);
    bs12_missiles_update(&b, &p, NULL, 0.19f);
    assert(p.health == health && m->kind == 3);
    bs12_missiles_update(&b, &p, NULL, 0.02f);
    assert(p.health == health - 2 && !m->kind);

    p.invincible = p.hurt_time = 0.0f;
    *m = (Bs12Missile){.y = p.y + 110.0f, .z = p.z - 90.0f, .fx = -1};
    bs12_missile_blast(NULL, m);
    bs12_missiles_update(&b, &p, NULL, 0.21f);
    assert(p.health == health - 2 && !m->kind);

    b.shockwave_y[0] = p.y + 200.0f;
    b.shockwave_time[0] = 0.6f;
    step(&b, &p, &lv, 10);
    assert(p.health == health - 2);
    step(&b, &p, &lv, 4);
    assert(p.health == health - 6);
}

static void weapon_window_hits(const Character *guardian) {
    static Player p;
    static Level lv;
    static FactoryBs12 b;
    static const struct {
        int character, weapon, tower, shielded, gap, damage;
    } cases[] = {
        {PLAYER_BECK, PLAYER_WEAPON_CRYO, 0, 0, 35, 6},
        {PLAYER_BECK, PLAYER_WEAPON_CRYO, 0, 1, 35, 0},
        {PLAYER_BECK, PLAYER_WEAPON_CRYO, 1, 0, 35, 14},
        {PLAYER_BECK, PLAYER_WEAPON_CRYO, 1, 1, 35, 0},
        {PLAYER_BECK, PLAYER_WEAPON_COUNTERSHADE, 1, 0, 170, 40},
        {PLAYER_BECK, PLAYER_WEAPON_BATTALION, 0, 0, 35, 20},
        {PLAYER_BECK, PLAYER_WEAPON_BATTALION, 1, 0, 35, 20},
        {PLAYER_BECK, PLAYER_WEAPON_PYRO, 1, 0, 35, 40},
        {PLAYER_RAY, PLAYER_WEAPON_CRYO, 1, 0, 35, 28},
        {PLAYER_RAY, PLAYER_WEAPON_DYNA, 0, 0, 35, 7},
        {PLAYER_RAY, PLAYER_WEAPON_DYNA, 1, 0, 35, 7},
        {PLAYER_RAY, PLAYER_WEAPON_PYRO, 0, 0, 35, 7},
        {PLAYER_RAY, PLAYER_WEAPON_PYRO, 1, 0, 35, 10},
        {PLAYER_RAY, PLAYER_WEAPON_BRANDISH, 1, 0, 35, 12},
        {PLAYER_RAY, PLAYER_WEAPON_MIC, 1, 0, 170, 7},
        {PLAYER_RAY, PLAYER_WEAPON_MIC, 1, 1, 170, 0},
        {PLAYER_RAY, PLAYER_WEAPON_COUNTERSHADE, 1, 0, 100, 6},
        {PLAYER_RAY, PLAYER_WEAPON_COUNTERSHADE, 1, 1, 100, 0},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        const int weapon = cases[i].weapon, ray = cases[i].character == PLAYER_RAY, tower = cases[i].tower;
        fixture(&p, &lv, &b);
        if (guardian) factory_bs12_bind(&b, NULL, guardian, NULL, NULL, &p.grid, &lv);
        factory_bs12_debug_fight(&b, &p, NULL);
        if (tower) {
            factory_bs12_debug_break(&b);
            for (int j = 0; j < 180 && !b.open; j++) step(&b, &p, &lv, 1);
            assert(b.open && b.g.state == BS12G_BROKEN);
            if (cases[i].shielded) b.open = 0;
        } else bs12_state(&b.g, cases[i].shielded ? BS12G_CLUSTER : BS12G_PUNCH);
        bs12_pose(&b);
        bs12_boxes(&b);
        const float h = tower ? BS12_Z : (b.head_box[1] + b.head_box[3]) * 0.5f;
        const float front = tower ? b.right : b.g.y - BS12G_RADIUS;
        /* The posed guardian's head reaches past its body: keep Beck out of its contact damage. */
        p.y = p.previous_y = (tower ? front : fminf(front, b.head_box[0] - 5.0f)) - (float)cases[i].gap;
        p.z = p.previous_z = h - 81.0f;
        player_set_character(&p, cases[i].character);
        p.facing = 1;
        p.weapon = weapon;
        float walls[4][4];
        const int n = factory_bs12_update(&b, &p, &lv, NULL, NULL, NULL, NULL, NULL, walls, 4, 0);
        p.grid.boxes = (const float (*)[4])walls;
        p.grid.box_count = n;
        if (weapon == PLAYER_WEAPON_PYRO && !ray) {
            p.attack.state = ATTACK_BLAST;
            p.attack.level = 4;
        } else if (weapon == PLAYER_WEAPON_BRANDISH) {
            p.combo = 40;
            p.attack.level = 1;
        }
        float actual = 0.0f;
        const int stealth = ray && weapon == PLAYER_WEAPON_COUNTERSHADE;
        for (int f = 0; f < 120; f++) {  /* Ray's Brandish bomb lands at 108 */
            const int fire = (f == 0 && weapon != PLAYER_WEAPON_BRANDISH && (ray || weapon != PLAYER_WEAPON_PYRO)) ||
                             (f == 10 && weapon == PLAYER_WEAPON_BATTALION);
            p.z = p.previous_z = h - 81.0f;
            p.vz = 0;
            player_update(&p, &lv, NULL, &(PlayerInput){
                .shoot_pressed = fire, .shoot_held = stealth || fire,
                .dash_pressed = stealth && f == 1, .dash_held = stealth && f >= 1,
                .climb = ray && weapon == PLAYER_WEAPON_MIC ? -1.0f : 0.0f,
            }, DT);
            b.invincible -= DT;
            b.g.invincible -= DT;
            bs12_shots(&b, &p, NULL);
            actual = tower ? b.weaken : b.g.weaken;
            if (!cases[i].shielded && actual >= cases[i].damage && weapon != PLAYER_WEAPON_BATTALION) break;
        }
        if (actual != (float)cases[i].damage)
            fprintf(stderr, "window case %u: got %.0f, expected %d\n", i, actual, cases[i].damage);
        assert(actual == (float)cases[i].damage);
        player_free(&p);
    }
}

static void boss_room_fx(FactoryBs12 *b, Player *p, Level *lv, const char *common, const char *room) {
    EffectLibrary lib;
    char error[256];
    assert(!effects_load(&lib, common, error, sizeof(error)));
    assert(!effects_append(&lib, room, error, sizeof(error)));
    const int debris = effects_find(&lib, "Gm15_vernier");
    const int blast = effects_find(&lib, "explode");
    const int smoke = effects_find(&lib, "bs12_smoke");
    assert(debris >= 0 && blast >= 0 && smoke >= 0);
    static EffectWorld scripted, gameplay;
    fx_world_init(&scripted, &lib);
    fx_world_init(&gameplay, &lib);
    factory_bs12_debug_fight(b, p, NULL);
    b->fx_id[BS12F_EXPLODE] = blast;
    b->fx_id[BS12F_SMOKE] = smoke;
    bs12_pose(b);
    p->hidden = 1;
    b->g.cluster_phase = 0;
    bs12_fall_missiles(b, &scripted, p);
    assert(b->missile_fx_allocated[BS12_FX_FALLING] == 6);
    const float at[3] = {0, b->left + 500, b->floor};
    for (int i = 0; i < FX_MAX_INSTANCES; i++) assert(fx_spawn(&gameplay, debris, at) >= 0);
    for (int i = 0; i < 60; i++) fx_update(&gameplay, DT);

    static FxVertex vertices[32768];
    FxDraw draws[16];
    const Camera camera = {.pos = {-1800, b->left + 1000, b->floor + 800}};
    View view;
    camera_view(&camera, &view);
    int saved_from_draw_budget = 0;
    for (int tick = 0; tick < 240; tick++) {
        for (int i = 0; i < FX_MAX_INSTANCES; i++)
            if (!scripted.inst[i].alive) assert(fx_spawn(&scripted, debris, at) >= 0);
        bs12_missiles_update(b, p, &scripted, DT);
        fx_update(&scripted, DT);
        uint32_t nv;
        const uint32_t count = fx_build_scene(&gameplay, &scripted, NULL, 0, 0, factory_bs12_reserved_loop(b),
                                               factory_bs12_reserved_blast(b), &camera, &view, vertices, 32768,
                                               draws, 16, &nv, NULL);
        int drawn = 0;
        for (uint32_t i = 0; i < count; i++) drawn |= draws[i].source_system == (uint32_t)blast + 1;
        if (drawn && !saved_from_draw_budget) {
            const uint32_t unreserved = fx_build_scene(&gameplay, &scripted, NULL, 0, 0, factory_bs12_reserved_loop(b),
                                                        0, &camera, &view, vertices, 32768, draws, 16, &nv, NULL);
            int drawn_unreserved = 0;
            for (uint32_t i = 0; i < unreserved; i++) drawn_unreserved |= draws[i].source_system == (uint32_t)blast + 1;
            saved_from_draw_budget = !drawn_unreserved;
        }
    }
    assert(b->missile_fx_attempts[BS12_FX_BLAST] == 6 && b->missile_fx_allocated[BS12_FX_BLAST] == 6);
    assert(saved_from_draw_budget);
    factory_bs12_reset(b, &scripted);

    fx_world_init(&scripted, &lib);
    factory_bs12_debug_fight(b, p, &scripted);
    const int stoppage = effects_find(&lib, "bs12_stoppage");
    assert(stoppage >= 0);
    b->fx_id[BS12F_STOPPAGE] = stoppage;
    bs12_pose(b);
    int debris_handle = -1;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        debris_handle = fx_spawn(&scripted, debris, at);
        assert(debris_handle >= 0);
    }
    bs12_break_down(b, &scripted);
    float walls[4][4];
    factory_bs12_update(b, p, lv, &scripted, NULL, NULL, NULL, NULL, walls, 4, DT);
    assert(b->g.fx_stoppage < 0);
    fx_kill(&scripted, debris_handle);
    factory_bs12_update(b, p, lv, &scripted, NULL, NULL, NULL, NULL, walls, 4, DT);
    const int wreck_sparks = b->g.fx_stoppage;
    assert(fx_alive(&scripted, wreck_sparks));
    fx_update(&scripted, DT);
    uint32_t nv;
    const uint32_t count = fx_build_scene(&gameplay, &scripted, NULL, 0, 0, factory_bs12_reserved_loop(b),
                                          factory_bs12_reserved_blast(b), &camera, &view, vertices, 32768,
                                          draws, 4, &nv, NULL);
    int drawn = 0;
    for (uint32_t i = 0; i < count; i++)
        drawn |= draws[i].source_system == (uint32_t)stoppage + 1 && draws[i].material == FX_MAT_ELECTRIC;
    assert(drawn);
    b->open_t = b->tower_len[1] + BS12_BREAKDOWN_TIME;
    factory_bs12_update(b, p, lv, &scripted, NULL, NULL, NULL, NULL, walls, 4, DT);
    assert(!b->g.alive && b->g.fx_stoppage < 0 && !fx_active(&scripted, wreck_sparks));
    factory_bs12_reset(b, &scripted);
    p->hidden = 0;
    effects_free(&lib);
}

static void damage_and_fine_plays(void) {
    static Player p;
    static Level lv;
    static FactoryBs12 b;
    fixture(&p, &lv, &b);
    factory_bs12_debug_fight(&b, &p, NULL);
    Shot ice = {.kind = SHOT_FREEZE}, shade = {.kind = SHOT_RICOCHET};
    assert(bs12_weaken_damage(&p, &ice, 1, 12) == 6 && bs12_weaken_damage(&p, &ice, 0, 12) == 14);
    assert(bs12_weaken_damage(&p, &shade, 1, 20) == 16 && bs12_weaken_damage(&p, &shade, 0, 20) == 40);
    assert(bs12_weaken_damage(&p, &ice, 1, 1) == 1);

    bs12_pose(&b);
    bs12_boxes(&b);
    bs12_state(&b.g, BS12G_RUSH);
    b.g.seq = 4;
    b.g.y -= 200.0f;
    b.g.weak_t = 3.1f;
    b.g.weaken = 128.0f;
    p.y = p.previous_y = b.head_box[0] - 170.0f;
    p.z = p.previous_z = b.head_box[1] - 64.0f;
    p.dashing = 1;
    step(&b, &p, &lv, 1);
    p.dashing = 0;
    assert(b.g.head_health == 32 && b.g.state == BS12G_DAMAGE && !b.open);
    assert(factory_bs12_take_fine_play(&b) == 1);
    for (int i = 0; i < 180 && b.g.state == BS12G_DAMAGE; i++) step(&b, &p, &lv, 1);
    assert(b.g.state == BS12G_RUSH && b.g.seq == 6 && !b.open);

    bs12_state(&b.g, BS12G_CLUSTER);
    for (int i = 1; i <= 17; i++) {
        const float y = b.right - 40.0f, z = FLOOR + 140.0f;
        b.missiles[0] = (Bs12Missile){.kind = 2, .y = y, .z = z, .collide_z = z + 50.0f, .terminal = 1000, .fx = -1};
        p.shots[0] = (Shot){.kind = SHOT_BUSTER, .active = 1, .pos = {0, y, z}, .previous_y = y, .previous_z = z};
        bs12_missiles_update(&b, &p, NULL, DT);
        assert(!b.missiles[0].kind);
        assert(factory_bs12_take_fine_play(&b) == (i == 16));
    }

    p.character = PLAYER_BECK;
    p.weapon = PLAYER_WEAPON_AVIATOR;
    p.attack.state = ATTACK_HOVER;
    p.hurt_time = 0;  /* from the guardian above; Beck can't attack during it */
    p.y = b.right - 300.0f;
    p.z = FLOOR;
    const Bs12Missile falling = {.kind = 2, .y = p.y, .z = p.z + 140.0f, .collide_z = p.z + 200.0f,
                                .terminal = 1000, .fx = -1};
    b.missiles[0] = falling;
    b.missiles[1] = falling;
    b.missiles[1].collide_z = p.z + 130.0f;
    bs12_missiles_update(&b, &p, NULL, DT);
    assert(!b.missiles[0].kind && b.missiles[1].kind == 2 && b.g.missiles_broken == 18);

    p.attack.state = 0;
    b.missiles[0] = falling;
    bs12_missiles_update(&b, &p, NULL, DT);
    assert(b.missiles[0].kind == 3 && b.g.missiles_broken == 18);
}

/* Runs until the guardian picks its next attack; returns the attack type. */
static int next_attack(FactoryBs12 *b, Player *p, Level *lv) {
    for (int i = 0; i < 60 * 60; i++) {
        const int before = b->g.state;
        step(b, p, lv, 1);
        if (before == BS12G_STAY && b->g.state != BS12G_STAY) return b->g.attack;
    }
    return -1;
}

static void belt_animation(void) {
    FactoryBs12 b = {.loaded = 1};
    const float rates[5] = {.25f, .375f, .5f, .875f, 0};
    for (int level = 0; level < 5; level++) for (int dir = -1; dir <= 1; dir += 2) {
        bs12_belt(&b, dir, level, 0);
        float uv[6];
        belt_uv(factory_bs12_belt_time(&b, .5f), BATCH_BELT | BATCH_BELT_QUARTER | BATCH_BELT_DRIVEN, uv);
        const float phase = -.5f * dir * rates[level];
        assert(fabsf(uv[4] - (phase - floorf(phase))) < 1e-6f && uv[5] == 0);
    }
}

static void wreck_firing_position(void) {
    static FactoryBs12 b;
    Player p;
    Level lv;
    fixture(&p, &lv, &b);
    factory_bs12_debug_fight(&b, &p, NULL);
    bs12_break_down(&b, NULL);
    p.y = p.previous_y = b.g.y - 185.0f;
    p.z = p.previous_z = b.floor + BS12G_PLATFORM;
    p.grounded = 1;
    float walls[4][4];
    for (int i = 0; i < 38; i++) {
        p.grid.box_count = factory_bs12_update(&b, &p, &lv, NULL, NULL, NULL, NULL, NULL, walls, 4, DT);
        p.grid.boxes = (const float (*)[4])walls;
        const PlayerInput input = {.move = p.y < b.g.y + 55.0f ? 1.0f : 0.0f};
        player_update(&p, &lv, NULL, &input, DT);
    }
    assert(p.grounded && p.y > b.g.y && fabsf(p.z - (b.floor + BS12G_RAIL_TOP)) < 1.0f);
    for (int i = 0; i < 25; i++) {
        const PlayerInput input = {.shoot_pressed = i == 0};
        player_update(&p, &lv, NULL, &input, DT);
        p.grid.box_count = factory_bs12_update(&b, &p, &lv, NULL, NULL, NULL, NULL, NULL, walls, 4, DT);
    }
    assert(b.weaken == 4.0f && b.health == BS12_HEALTH);
    b.open_t = b.tower_len[1] + BS12_BREAKDOWN_TIME;
    factory_bs12_update(&b, &p, &lv, NULL, NULL, NULL, NULL, NULL, walls, 4, DT);
    assert(!p.grid.walk_surface_count);
    player_free(&p);
}

static void warning_during_hit(void) {
    static EffectWorld fx;
    FxSystem systems[2] = {0};
    const EffectLibrary lib = {.system_count = 2, .systems = systems};
    FactoryBs12 b = {.open = 1, .step = BS12_FIGHT, .health = BS12_HEALTH,
                     .fx_window = -1, .fx_warning = -1, .fx_window_damage = -1};
    b.fx_id[BS12F_WARNING] = 0;
    b.fx_id[BS12F_WINDOW_DAMAGE] = 1;
    fx_world_init(&fx, &lib);
    bs12_window_effects(&b, &fx, 0, 1, 0);
    const int warning = b.fx_warning;
    assert(fx_active(&fx, warning));
    bs12_hit_tower(&b, &fx, 4.0f, 0);
    assert(fx_alive(&fx, warning) && !fx_active(&fx, warning));
    assert(fx_active(&fx, b.fx_window_damage));
}

static void missile_visual_test(const char *path) {
    Character c;
    char error[256];
    assert(character_load(&c, path, error, sizeof(error)) == 0);
    static FactoryBs12 b;
    for (int kind = 1; kind <= 2; kind++) {
        Bs12Missile *m = &b.missiles[0];
        *m = (Bs12Missile){.kind = kind, .y = 1200, .z = 900, .vz = kind == 1 ? 400 : -1000};
        const float direction = kind == 1 ? 1.0f : -1.0f;
        uint32_t body;
        float model[12], exhaust[3];
        assert(factory_bs12_missile(&b, 0, &body, model));
        bs12_missile_exhaust(m, exhaust);
        const float *nose = NULL;
        for (uint32_t i = 0; i < c.section_count; i++) {
            const CharSection *s = &c.sections[i];
            if (!character_section_visible(s, 1, body)) continue;
            for (uint32_t j = s->first; j < s->first + s->count; j++) {
                const float *p = c.vertices[c.indices[j]].pos;
                if (!nose || p[2] * direction > nose[2] * direction) nose = p;
            }
        }
        assert(nose);
        const float tip_z = nose[0] * model[2] + nose[1] * model[5] + nose[2] * model[8] + model[11];
        assert((tip_z - m->z) * direction > 0.0f);
        assert((exhaust[2] - m->z) * direction < 0.0f);
    }
    character_free(&c);
}

static void background_lod_sections(void) {
    CharSection original[] = {{.count = 12, .diffuse = 2}, {.first = 12, .count = 6, .diffuse = 3}};
    CharSection lod[FACTORY_BG_LOD_SECTIONS];
    Character c = {.sections = original, .section_count = 2, .index_count = 27};
    assert(!factory_boss_bg_lod(&c, lod));
    const uint8_t footer[] = {'M', 'N', '9', 'L', 6, 0, 0, 0, 3, 0, 0, 0};
    c.extra = footer;
    c.extra_size = sizeof(footer);
    assert(factory_boss_bg_lod(&c, lod));
    assert(lod[0].first == 18 && lod[0].count == 6 && lod[0].diffuse == 2 && original[0].count == 12);
    assert(lod[1].first == 24 && lod[1].count == 3 && lod[1].diffuse == 3);
    c.index_count = 26;
    assert(!factory_boss_bg_lod(&c, lod));
    c.index_count = 28;
    assert(!factory_boss_bg_lod(&c, lod));
}

static void tower_alignment_test(const char *path) {
    Character tower;
    char error[256];
    const int result = character_load(&tower, path, error, sizeof(error));
    if (result != 0) fprintf(stderr, "Cannot load Factory tower: %s\n", error);
    assert(result == 0);

    static FactoryBs12 b;
    b.loaded = 1;
    b.clip = 2;
    const char *clip;
    int loop;
    float time, model[12];
    assert(factory_bs12_pose(&b, &clip, &time, &loop, model));
    const AnimLayer open = {character_clip(&tower, clip), time, loop};
    assert(open.clip >= 0);
    float skin[tower.bone_count][12], eye[3];
    character_pose(&tower, NULL, &open, 1, NULL, 0, 0, skin);
    assert(character_socket(&tower, "Eye", (const float (*)[12])skin, model, eye));
    assert(fabsf(eye[1] - (BS12_Y - BS12_RADIUS)) < BS12_HALF);
    assert(fabsf(eye[2] - BS12_Z) < BS12_HALF);
    LevelVertex *verts = malloc(tower.vertex_count * sizeof(*verts));
    assert(verts);
    for (int clip_index = 0; clip_index <= 2; clip_index += 2) {
        b.clip = clip_index;
        assert(factory_bs12_pose(&b, &clip, &time, &loop, model));
        const AnimLayer layer = {character_clip(&tower, clip), time, loop};
        assert(layer.clip >= 0);
        character_pose(&tower, NULL, &layer, 1, NULL, 0, 0, skin);
        character_skin(&tower, (const float (*)[12])skin, model, NULL, verts);
        float bottom = INFINITY;
        for (uint32_t i = 0; i < tower.index_count; i++)
            bottom = fminf(bottom, verts[tower.indices[i]].pos[2]);
        assert(fabsf(bottom - FLOOR) < 1.0f);
    }
    free(verts);
    character_free(&tower);
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--tower")) {
        tower_alignment_test(argv[2]);
        return 0;
    }
    if (argc > 1) missile_visual_test(argv[1]);
    background_lod_sections();
    belt_animation();
    wreck_firing_position();
    warning_during_hit();
    nameless_counters();
    delayed_impacts();
    damage_and_fine_plays();
    static Player p;
    static Level lv;
    static FactoryBs12 b;
    fixture(&p, &lv, &b);
    assert(b.loaded && fabsf(b.floor - FLOOR) < 1.0f);
    assert(fabsf(b.left - 56075.0f) < 2.0f && fabsf(b.right - (BS12_Y - BS12_RADIUS)) < 1.0f);
    Character guardian;
    if (argc > 2) {
        char error[256];
        const int result = character_load(&guardian, argv[2], error, sizeof(error));
        if (result != 0) fprintf(stderr, "Cannot load Factory guardian: %s\n", error);
        assert(result == 0);
        factory_bs12_bind(&b, NULL, &guardian, NULL, NULL, &p.grid, &lv);
        factory_bs12_reset(&b, NULL);
        assert(b.model && b.arm_root[0] >= 0 && b.arm_root[1] >= 0);
    }
    if (argc > 4) boss_room_fx(&b, &p, &lv, argv[3], argv[4]);
    weapon_window_hits(argc > 2 ? &guardian : NULL);

    /* BossBattleDemo_Begin: the door, the walk, the black fade, the Interp (Boss_Boot at 3 s), the fall, the card. */
    factory_bs12_start(&b, NULL, NULL);
    assert(b.step == BS12_INTRO && b.door_open);
    PlayerInput in = {0};
    factory_bs12_input(&b, &p, &in);
    assert(factory_bs12_locks_input(&b));
    /* nobody walks Beck here: the walk times out after 4 s */
    step(&b, &p, &lv, 60 * 5 + 30);
    assert(b.scene >= BS12S_BLACK);
    step(&b, &p, &lv, 60);
    assert(b.scene == BS12S_SCENE && fabsf(p.y - BS12_WALK_Y) < 1.0f);
    step(&b, &p, &lv, (int)(60 * (BS12_INTRO_BOOT + 0.1f)));
    assert(b.notify == 1 && b.g.alive && b.g.state == BS12G_FALL);
    step(&b, &p, &lv, 60 * 3);
    assert(b.scene == BS12S_CARD && b.notify == 5);
    assert(fabsf(b.g.z - (FLOOR + BS12G_HALF)) < 1.0f);
    step(&b, &p, &lv, (int)(60 * (BS12_CARD_ZOOM + 1.0f)));
    assert(factory_bs12_card_frame(&b) >= 0);
    step(&b, &p, &lv, (int)(60 * (BS12_CARD_HOLD + 2 * BS12_CARD_FADE + 0.2f)));
    assert(b.step == BS12_FIGHT && b.notify == 7 && fabsf(p.y - BS12_BECK_Y) < 1.0f);
    int health, recovering, weak, max, tower;
    assert(factory_bs12_gauge(&b, &health, &recovering, &weak, &max, &tower) && !tower && max == BS12_HEAD_HEALTH);

    /* AttackTable 1 1 2 while the tower is above 75%. */
    p.y = p.previous_y = b.left + 40.0f;
    const int first = next_attack(&b, &p, &lv);
    if (first != 1) fprintf(stderr, "first attack %d (state %d seq %d arms %d %d pos %.0f %.0f / %.0f %.0f)\n", first,
                            b.g.state, b.g.seq, b.g.arm[0].phase, b.g.arm[1].phase, b.g.arm[0].pos[1],
                            b.g.arm[0].pos[2], b.g.arm[1].pos[1], b.g.arm[1].pos[2]);
    assert(first == 1);
    int sweeps = 0, drops = 0;
    for (int frame = 0; frame < 1800 && b.g.state == BS12G_PUNCH; frame++) {
        step(&b, &p, &lv, 1);
        if (!(b.events & BS12E_ARM_ATTACK)) continue;
        if (b.g.arm[0].phase == BS12A_ATTACK) {
            assert(sweeps == drops);
            sweeps++;
        } else {
            assert(b.g.arm[1].phase == BS12A_ATTACK && b.g.arm[1].dir[1] == 0.0f);
            assert(sweeps == drops + 1);
            drops++;
        }
    }
    assert(sweeps == 2 && drops == 2 && b.g.state == BS12G_AFTER);
    assert(next_attack(&b, &p, &lv) == 2);
    printf("attack table ok\n");

    /* The head: buster shots fill its weaken (damage * .5), at 160 it is weakened; a dash into it is its resorption. */
    while (b.g.state != BS12G_STAY) step(&b, &p, &lv, 1);
    for (int k = 0; k < 40; k++) bs12_hit_head(&b, NULL, 8, 0), b.g.invincible = 0.0f;
    assert(b.g.weak_t > 0.0f && b.g.can_rush && b.g.can_cluster);
    p.y = p.previous_y = 0.5f * (b.head_box[0] + b.head_box[2]);
    p.z = p.previous_z = b.head_box[1];
    p.dashing = 1;
    step(&b, &p, &lv, 1);
    p.dashing = 0;
    assert(b.absorb_level >= 0 || b.g.state == BS12G_DAMAGE);
    assert(b.g.state == BS12G_DAMAGE && b.g.head_health == 0);
    p.y = p.previous_y = b.left + 40.0f, p.z = p.previous_z = FLOOR;
    step(&b, &p, &lv, 60 * 2);
    assert(b.g.state == BS12G_BROKEN && b.g.parts == 0 && b.open);
    assert(b.rc.phase == BS12R_GROUND && b.rc.room_left);
    assert(fabsf(b.rc.spawn_y - (b.left - 800.0f)) < 1.0f);
    assert(factory_bs12_gauge(&b, &health, &recovering, &weak, &max, &tower) && tower && max == BS12_HEALTH);
    printf("breakdown ok\n");

    /* The tower: its weaken (100), then the resorption takes it off its health. */
    for (int k = 0; k < 25; k++) bs12_hit_tower(&b, NULL, 8, 0), b.invincible = 0.0f;
    assert(b.weak_t > 0.0f && fabsf(b.weaken - BS12_WEAKEN) < 0.01f);
    p.y = p.previous_y = b.right - 40.0f;
    p.z = p.previous_z = BS12_Z - 64.0f;
    p.dashing = 1;
    step(&b, &p, &lv, 1);
    p.dashing = 0;
    assert(b.health == BS12_HEALTH - 100);
    p.y = p.previous_y = b.left + 40.0f, p.z = p.previous_z = FLOOR;
    /* GuardianBreakDownTime later the ground work goes; the ReCreate program assembles the next one in the background
       (ground work, waist, its arms rise, body, up), then the new guardian stops at FallHeraldHeight. */
    int seen = 0, frames = 0, arms_seen = 0;
    float arm[12];
    int pose;
    float time;
    while (b.open && frames < 60 * 40) {
        step(&b, &p, &lv, 1);
        frames++;
        seen |= 1 << b.rc.phase;
        if (b.rc.phase == BS12R_WAIST && b.rc.sub == BS12R_PART_DOWN) {
            assert(fabsf(b.rc.part[0] - b.rc.target[0]) < 0.01f && fabsf(b.rc.waist_off[0]) < 0.01f);
            assert(factory_bs12_robot_arm(&b, 2, arm, &pose) && pose == BS12_ARM_CARRY);
            assert(!strcmp(factory_bs12_robot_arm_clip(&b, BS12_ARM_CARRY, &time), "Gm51_Catch"));
            assert(factory_bs12_robot_arm(&b, 0, arm, &pose) && pose == BS12_ARM_ROOM);  /* StateMoveLeft */
            assert(!strcmp(factory_bs12_robot_arm_clip(&b, BS12_ARM_ROOM, &time), "Gm51_CatchHerald"));
            arms_seen |= 1;
        }
        if (b.rc.phase == BS12R_WAIST && b.rc.arms_free == 1) {  /* StateMoveUp */
            assert(!strcmp(factory_bs12_robot_arm_clip(&b, BS12_ARM_CARRY, &time), "Gm51_CatchEnd"));
            arms_seen |= 4;
        }
        if (b.rc.phase == BS12R_BODY) {
            assert(b.rc.arms_free == 2 && !factory_bs12_robot_arm(&b, 2, arm, &pose));
            assert(factory_bs12_robot_arm(&b, 4, arm, &pose) && pose == BS12_ARM_CARRY);
            assert(!strcmp(factory_bs12_robot_arm_clip(&b, BS12_ARM_CARRY, &time), "Gm51_Catch"));
            arms_seen |= 2;
        }
        if (b.rc.phase == BS12R_UP) assert(b.rc.waist_off[1] == 0.0f && b.rc.body_off[1] == 0.0f);
    }
    if (!b.g.alive || arms_seen != 7)
        printf("recreate seen %x arms %d alive %d frames %d phase %d sub %d y %.0f z %.0f\n", seen, arms_seen,
               b.g.alive, frames, b.rc.phase, b.rc.sub, b.rc.y, b.rc.z);
    assert(b.g.alive && (seen & (1 << BS12R_GROUND)) && (seen & (1 << BS12R_WAIST)) && (seen & (1 << BS12R_BODY)) &&
           (seen & (1 << BS12R_UP)) && arms_seen == 7);
    assert(frames > 60 * (b.tower_len[1] + BS12_BREAKDOWN_TIME) && frames < 60 * 25);
    assert(b.rc.phase == BS12R_IDLE && b.rc.room_left && !factory_bs12_recreate(&b, arm));
    printf("recreate program %.1f s\n", frames / 60.0f);
    assert(!b.open && b.g.fall_stop);
    step(&b, &p, &lv, 60);
    assert(b.g.state == BS12G_FALL_STOP && fabsf(b.g.z - (BS12_Z + BS12_FALL_HERALD_DZ)) < 1.0f);
    step(&b, &p, &lv, 60 * 3);
    assert(b.g.state == BS12G_STAY || b.g.state == BS12G_LAND || b.g.state >= BS12G_RUSH);
    assert(!b.rc.room_left);  /* StateVSGuardian: Bs12's robot arms head back */
    assert(factory_bs12_robot_arm(&b, 1, arm, &pose) && pose == BS12_ARM_STAY);  /* StateMoveRight: Gm51_Stay */
    printf("recreate ok\n");

    /* At half health the forced cluster: CreateFallMissile drops missiles across the room. */
    b.health = BS12_HEALTH / 2;
    b.force_cluster = 1;
    b.force_cluster_done = 1;
    while (b.g.state != BS12G_STAY) step(&b, &p, &lv, 1);
    assert(next_attack(&b, &p, &lv) == 3);
    int dropped = 0, kinds[BS12_MISSILES] = {0};
    for (int i = 0; i < 60 * 35 && b.g.state != BS12G_STAY; i++) {
        step(&b, &p, &lv, 1);
        int rising = 0;
        for (int m = 0; m < BS12_MISSILES; m++) {
            rising += b.missiles[m].kind == 1;
            dropped += b.missiles[m].kind == 2 && kinds[m] != 2;
            kinds[m] = b.missiles[m].kind;
        }
        assert(!dropped || !rising);
    }
    assert(dropped == 68 && b.g.state == BS12G_STAY && b.g.cluster_recast > 24.9f);
    bs12_create_guardian(&b, NULL, 1);
    assert(b.g.cluster_recast == 0.0f);
    printf("cluster ok (%d dropped)\n", dropped);

    /* The last resorption: BossBeforeDying at game speed .2, then the finish. */
    b.g.alive = 1;
    factory_bs12_debug_break(&b);
    while (!b.open) step(&b, &p, &lv, 1);
    b.health = 50;
    for (int k = 0; k < 25; k++) bs12_hit_tower(&b, NULL, 8, 0), b.invincible = 0.0f;
    p.y = p.previous_y = b.right - 40.0f;
    p.z = p.previous_z = BS12_Z - 64.0f;
    p.dashing = 1;
    step(&b, &p, &lv, 1);
    assert(b.step == BS12_DYING && b.health == 0 && !b.g.alive);
    assert(factory_bs12_game_speed(&b) < 0.5f && factory_bs12_locks_input(&b));
    step(&b, &p, &lv, 40);
    assert(b.finish_due == 1);
    printf("dying ok\n");

    /* A respawn puts the room back to sleep. */
    player_add_event(&p, PEV_RESPAWN, p.y, p.z, 0);
    float walls[4][4];
    factory_bs12_update(&b, &p, &lv, NULL, NULL, NULL, NULL, NULL, walls, 4, DT);
    assert(b.step == BS12_IDLE && b.music == 2);
    if (argc > 2) character_free(&guardian);
    printf("factory_bs12_test: ok\n");
    return 0;
}
