/* The two Bs16 forced battles with the exported Water Works collision and paddle animations. */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "enemy_fx.h"
#include "water_works.h"

#define DT (1.0f / 60.0f)

static Level level;
static Character parent, child, cryo;
static Enemies enemies;
static Player beck;
static Crates crates;
static WaterWorks w;

static int events(int type) {
    int count = 0;
    for (int k = 0; k < enemies.event_count; k++) count += enemies.events[k].type == type;
    return count;
}

static void move_beck(float y, float center_z) {
    beck.y = beck.previous_y = y;
    beck.z = beck.previous_z = center_z - 64.0f;
}

static void tick(void) {
    enemies_update(&enemies, &beck, &level, &beck.grid, DT);
    water_works_update(&w, &beck, &level, &enemies, &crates, &beck.grid, 1, NULL, DT);
}

static EnemyBullet *puck(void) {
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++)
        if (enemies.bullets[i].active && enemies.bullets[i].fx_kind == BULLET_FX_BS16 && !enemies.bullets[i].delay)
            return &enemies.bullets[i];
    return NULL;
}

static void gauge(int hp, int recovering, int weak) {
    int h, r, a, max;
    assert(water_works_gauge(&w, &enemies, &h, &r, &a, &max));
    assert(h == hp && r == recovering && a == weak && max == 80);
}

static void start_room(int room) {
    const Character *models[ENEMY_TYPES] = {[ENEMY_BS16P] = &parent, [ENEMY_BS16C] = &child};
    enemies_init_stage(&enemies, &level, models, NULL, 0);
    player_init(&beck, &level, NULL, 0);
    beck.invincible = 1.0f;
    move_beck(wwb_fights[room].trigger[0], wwb_fights[room].trigger[1]);
    memset(&crates, 0, sizeof(crates));
    water_works_reset(&w, 0, -1, -1);
    tick();
    const float spawn_at = room == 0 ? 5.0f : 4.5f;
    int entrance_flashes = 0;
    while (w.time + DT < spawn_at - 1e-4f) {
        tick();
        assert(!w.spawned);
        if (events(EEV_BS16_APPEAR)) {
            assert(events(EEV_BS16_APPEAR) == 2 && fabsf(w.time - (spawn_at - 1.5f)) <= DT + 1e-4f);
            entrance_flashes += 2;
        }
    }
    assert(entrance_flashes == 2);
    float generated_at = -1;
    unsigned saw_fall = 0, saw_rise = 0;
    for (int frame = 0; frame < 600 && !puck(); frame++) {
        tick();
        for (int k = 0; k < 2; k++) {
            if (w.slots[k] < 0) continue;
            const Enemy *e = &enemies.e[w.slots[k]];
            if (e->state == EST_FALL) {
                assert(enemy_bs16_jet_mask(e) == 0);
                saw_fall |= 1u << k;
            } else if (e->state == EST_APPEAR_UP) {
                assert(enemy_bs16_jet_mask(e) == BS16_JET_CENTER);
                saw_rise |= 1u << k;
            } else if (e->state == EST_APPEAR_END) {
                assert(enemy_bs16_jet_mask(e) == BS16_JET_CENTER);
            }
        }
        if (events(EEV_BS16_GENERATE)) {
            assert(generated_at < 0 && !puck() && enemies.e[w.slots[0]].state == EST_APPEAR_UP);
            generated_at = w.time;
        }
    }
    EnemyBullet *b = puck();
    assert(w.active == room && w.spawned == 2 && b);
    assert(saw_fall == 3 && saw_rise == 3);
    assert(!w.doors[room][0].open && !w.doors[room][1].open);
    assert(b->vy == 1000.0f && b->vz == 0.0f && b->damage == 1 && !b->bs16_charge_reflections);
    assert(b->ceiling == wwb_fights[room].puck_ceil && b->radius == 25.0f);
    assert(b->pos[2] == wwb_fights[room].parent[1]);
    assert(b->pos[1] == (wwb_fights[room].parent[0] + wwb_fights[room].child[0]) * .5f);
    assert(generated_at > 0 && fabsf(w.time - generated_at - 1.3f) <= DT + 1e-4f);
    assert(enemies.e[w.slots[0]].spawn_y == wwb_fights[room].parent[0]);
    assert(enemies.e[w.slots[1]].spawn_y == wwb_fights[room].child[0]);
    assert(w.slots[1] < w.slots[0]);  /* Child factory completion starts Parent. */
    gauge(80, 80, 0);
}

static void claw_ready_and_hover_jets(int room, int charged) {
    start_room(room);
    EnemyBullet *b = puck();
    b->vy = b->vz = 0.0f;  /* Hold the puck at midcourt, outside both smash boxes. */
    for (int k = 0; k < 2; k++) {
        Enemy *e = &enemies.e[w.slots[k]];
        e->phase = k ^ room;
        e->charge = charged ? 2.0f : 0.0f;
    }
    int neutral[2] = {0}, lead[2] = {0}, ready[2] = {0};
    for (int frame = 0; frame < 90; frame++) {
        tick();
        assert(!events(EEV_BS16_SWING));
        for (int k = 0; k < 2; k++) {
            const Enemy *e = &enemies.e[w.slots[k]];
            assert(enemy_bs16_jet_mask(e) == BS16_JET_CENTER);
            if (e->state != EST_MOVE || e->state_time == 0.0f) continue;
            const Character *model = enemies.models[e->type];
            const char *name = model->clips[e->to.clip].name;
            const char *side = e->phase ? "Lower" : "Upper";
            if (!strstr(name, "Stay_")) {
                assert(!lead[k] && !ready[k] && e->anim == EA_STAY && e->to.loop);
                neutral[k]++;
            } else if (strstr(name, "_Befo")) {
                assert(neutral[k] == 29 && !ready[k] && !e->to.loop && e->anim_rate == 1.0f);
                assert(strstr(name, side) && (strstr(name, "ChargeStay") != NULL) == charged);
                lead[k]++;
            } else {
                assert((lead[k] == 22 || lead[k] == 23) && e->to.loop);
                assert(strstr(name, side) && (strstr(name, "ChargeStay") != NULL) == charged);
                ready[k]++;
            }
        }
    }
    assert(ready[0] && ready[1]);

    /* A puck entering SearchBox can interrupt Before as well as neutral. */
    Enemy *e = &enemies.e[w.slots[0]];
    e->state_time = 0.5f;
    e->anim = EA_STAY;
    tick();
    assert(strstr(enemies.models[e->type]->clips[e->to.clip].name, "_Befo"));
    b->pos[1] = e->y + e->facing * 90.0f;
    b->pos[2] = e->z;
    b->vy = -e->facing * 1000.0f;
    tick();
    assert(e->state == EST_ATTACK && events(EEV_BS16_SWING) == 1 && events(EEV_BS16_SMASH) == 1);
    player_free(&beck);
}

static void dash_absorb(Enemy *e) {
    float old_y = beck.y, old_z = beck.z + 64.0f;
    move_beck(e->y, e->z);
    beck.dashing = 1;
    tick();
    assert(events(EEV_ABSORB) == 1 && !events(EEV_EXPLODE));
    beck.dashing = 0;
    move_beck(old_y, old_z);
}

static void finish_defeat(Enemy *e) {
    assert(e->alive && e->health == 0 && e->state == EST_BS16_DYING);
    assert(w.active >= 0 && !w.doors[w.active][1].open);
    for (int i = 1; i < 18; i++) {
        tick();
        assert(e->alive && !events(EEV_BS16_DIE));
        assert(enemy_bs16_jet_mask(e) == BS16_JET_CENTER);
    }
    tick();
    assert(!e->alive && events(EEV_BS16_DIE) == 1);
    assert(enemy_bs16_jet_mask(e) == 0);
}

static void absorbs_and_recovery(int room) {
    start_room(room);
    Enemy *e = &enemies.e[w.slots[0]];

    /* A real buster sweep uses the Bs16 damage rate, but doesn't touch committed HP. */
    beck.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1, .damage = 20,
        .previous_y = e->y - 100, .previous_z = e->z, .pos = {level.plane_x, e->y, e->z}};
    tick();
    assert(e->health == 80 && e->bs16_pending == 10 && !enemy_weakened(e));
    gauge(80, 70, 0);
    enemy_damage(&enemies, w.slots[0], 200, 1, 0);
    assert(e->health == 80 && e->bs16_pending == 40 && enemy_weakened(e) && e->state != EST_WEAK);

    for (int frame = 1; frame <= 420; frame++) {
        tick();
        const int expected = frame < 180 ? 40 : 32 - 8 * ((frame - 180) / 60);
        assert(e->bs16_pending == expected && e->health == 80);
        assert(enemy_weakened(e) == (expected > 0));
        assert(events(EEV_RECOVER) == (frame == 420));
    }
    gauge(80, 80, 0);

    for (int k = 0; k < 2; k++) {
        e = &enemies.e[w.slots[k]];
        assert(e->health == 80 && e->alive);
        enemy_damage(&enemies, w.slots[k], 200, 1, 0);
        enemy_damage(&enemies, w.slots[k], 200, 1, 0); /* no overkill, even while weakened */
        assert(e->health == 80 && e->bs16_pending == 40);
        gauge(80, 40, 1);
        dash_absorb(e);
        assert(e->alive && e->health == 40 && e->bs16_pending == 0 && !enemy_weakened(e) && e->state == EST_DAMAGE);
        assert(enemy_bs16_jet_mask(e) == BS16_JET_CENTER);
        gauge(40, 40, 0);
        assert(w.active == room && puck() && !w.doors[room][1].open);

        enemy_damage(&enemies, w.slots[k], 200, 1, 0);
        assert(e->alive && e->health == 40 && e->bs16_pending == 40);
        dash_absorb(e);
        finish_defeat(e);
        if (k == 0) gauge(80, 80, 0);
    }
    assert(!puck() && w.fight[room] == WWB_FIGHT_DONE && !w.doors[room][0].open && w.doors[room][1].open);
    player_free(&beck);
}

static void post_absorb_contact(int room) {
    for (int k = 0; k < 2; k++) {
        start_room(room);
        memset(enemies.bullets, 0, sizeof(enemies.bullets));
        if (w.cameo >= 0) enemies.e[w.cameo].alive = 0;
        w.cameo_done = 1;
        Enemy *e = &enemies.e[w.slots[k]];
        Enemy *partner = &enemies.e[w.slots[1 - k]];
        enemy_damage(&enemies, w.slots[k], 200, 1, 0);
        move_beck(e->y, e->z);
        beck.invincible = 0.0f;
        beck.dashing = 1;
        const int before = beck.health;
        tick();
        assert(events(EEV_ABSORB) == 1 && e->health == 40 && beck.health == before);
        move_beck(e->y, e->z);
        tick();
        assert(beck.health == before);
        /* The other boss can still hurt Beck during this one's grace period. */
        move_beck(partner->y, partner->z);
        beck.dashing = 0;
        tick();
        assert(beck.health == before - 2);
        beck.invincible = 0.0f;
        for (int i = 3; i < 90; i++) {
            move_beck(e->y, e->z);
            tick();
            assert(beck.health == before - 2);
        }
        move_beck(e->y, e->z);
        tick();
        assert(beck.health == before - 4);
        player_free(&beck);
    }
}

static void delayed_absorb(void) {
    start_room(1);
    const int slot = w.slots[1];
    Enemy *e = &enemies.e[slot];
    beck.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = -1, .damage = 80,
        .previous_y = e->y + 100, .previous_z = e->z, .pos = {level.plane_x, e->y, e->z}};
    tick();
    gauge(80, 40, 1);  /* A hit on Blue moves the HUD off Red. */
    for (int i = 0; i < 180; i++) tick();
    gauge(80, 48, 1);
    dash_absorb(e);
    assert(e->alive && e->health == 48);
    gauge(48, 48, 0);
    enemy_damage(&enemies, slot, 40, 1, 0);
    dash_absorb(e);
    assert(e->alive && e->health == 8);
    enemy_damage(&enemies, slot, 200, 1, 0);
    assert(e->bs16_pending == 8 && enemy_weakened(e));
    dash_absorb(e);
    finish_defeat(e);
    assert(w.active == 1);  /* its partner still holds the room */
    player_free(&beck);
}

static void swing(EnemyBullet *b, Enemy *e, float distance, float velocity, int charged, int lower) {
    e->state = EST_MOVE;
    e->state_time = 0.0f;
    e->bs16_allow_smash = 1;
    e->charge = charged ? 2.0f : 0.0f;
    e->allow_charge = 0;
    e->phase = lower;
    b->pos[1] = e->y + e->facing * distance;
    b->pos[2] = e->z;
    b->vy = -e->facing * velocity;
    b->vz = 0.0f;
}

static void timed_smash(Enemy *e) {
    tick();
    assert(e->state == EST_ATTACK && !events(EEV_BS16_SMASH) && events(EEV_BS16_SWING) == 1);
    assert(enemy_bs16_jet_mask(e) == (BS16_JET_CENTER | (e->phase ? BS16_JET_LOWER : BS16_JET_UPPER)));
    for (int i = 1; i < 12; i++) { tick(); assert(!events(EEV_BS16_SMASH)); }
    tick();
    assert(events(EEV_BS16_SMASH) == 1);
}

static void test_puck(void) {
    start_room(0);
    Enemy *e = &enemies.e[w.slots[0]];
    EnemyBullet *b = puck();
    const int facing = e->facing;
    /* ForceSmashStayTime, with the puck still outside the contact cylinder. Check all three slopes in both poses. */
    for (int lower = 0; lower < 2; lower++) {
        unsigned seen = 0;
        for (unsigned seed = 0; seed < 9; seed++) {
            enemies.rng = seed;
            swing(b, e, 220, 100, 0, lower);
            timed_smash(e);
            const float slope = b->vz / fabsf(b->vy);
            const int pick = (int)lroundf(fabsf(slope) * 2.0f);
            assert(b->damage == 1 && b->speed == 1000 && b->dir == facing);
            assert(pick >= 1 && pick <= 3 && fabsf(fabsf(slope) - pick * 0.5f) < 1e-4f);
            assert((slope < 0.0f) == lower);
            seen |= 1u << pick;
        }
        assert(seen == 0xe);
    }

    /* Contact in StateSmash reflects on entry, before the .2 s attempt. It doesn't reflect twice. */
    swing(b, e, 90, 1000, 0, 0);
    tick();
    assert(e->state == EST_ATTACK && events(EEV_BS16_SMASH) == 1 && !e->bs16_allow_smash && b->dir == facing);
    for (int i = 0; i < 12; i++) { tick(); assert(!events(EEV_BS16_SMASH)); }

    enemies.bs16_aimed_charge = 0;
    swing(b, e, 220, 100, 1, 1);
    move_beck(e->y + facing * 600, e->z + 70);
    timed_smash(e);
    assert(b->damage == 3 && b->speed == 1400 && b->vz < 0);
    enemies.bs16_aimed_charge = 1;
    swing(b, e, 220, 100, 0, 0);
    timed_smash(e);
    assert(b->damage == 1 && b->speed == 1000 && !b->bs16_charge_reflections);
    swing(b, e, 220, 100, 1, 1);
    timed_smash(e);
    assert(b->damage == 3 && b->speed == 1400 && b->bs16_charge_reflections == 10 && b->vz > 0);
    const float dy = beck.y - b->pos[1], dz = beck.z + 64.0f - b->pos[2];
    assert(fabsf(dz / dy - b->vz / b->vy) < 1e-3f); /* unrotated aim at Beck */

    /* The puck hurts Beck without vanishing. Test both damage values with the same collision. */
    const float middle = (wwb_fights[0].parent[0] + wwb_fights[0].child[0]) * 0.5f;
    const float z = b->ceiling - 240;
    for (int hit = 0; hit < 2; hit++) {
        if (hit == 1) {
            /* Put the live puck just below its authored ceiling for ten independent reflections. */
            for (int n = 1; n <= 10; n++) {
                b->pos[1] = middle;
                b->pos[2] = b->ceiling - 1;
                b->vy = 0;
                b->vz = b->speed;
                tick();
                assert(events(EEV_BS16_BOUNCE) == 1 && b->vz < 0);
                assert(b->bs16_charge_reflections == 10 - n);
                assert(b->damage == (n < 10 ? 3 : 1) && b->speed == (n < 10 ? 1400 : 1000));
            }
        }
        move_beck(middle, z);
        b->pos[1] = middle;
        b->pos[2] = z;
        b->vy = b->speed;
        b->vz = 0;
        const int hp = beck.health;
        beck.invincible = 0;
        tick();
        assert(b->active && hp - beck.health == (hit == 0 ? 3 : 1));
        beck.invincible = 1.0f;
    }
    player_free(&beck);
}

static void first_rally_hit(int room) {
    start_room(room);
    EnemyBullet *b = puck();
    int swing_count = 0, smash_count = 0, bounce_count = 0, since_hit = -1;
    for (int i = 0; i < 180 && since_hit < 13; i++) {
        tick();
        swing_count += events(EEV_BS16_SWING);
        smash_count += events(EEV_BS16_SMASH);
        bounce_count += events(EEV_BS16_BOUNCE);
        if (smash_count) since_hit++;
    }
    /* The initial wall and ceiling bounces are real. In room 2 the ceiling used to trap the puck in
       the claw's contact box, repeating the smash and ceiling bounce almost every frame. */
    assert(b->active && since_hit == 13 && swing_count == 1 && smash_count == 1 && bounce_count == 2);
    assert(b->vy < 0 && b->vz < 0 && b->pos[2] < b->ceiling);
    player_free(&beck);
}

static void charge_and_return(void) {
    start_room(0);
    Enemy *e = &enemies.e[w.slots[0]], *other = &enemies.e[w.slots[1]];
    EnemyBullet *b = puck();
    e->state = other->state = EST_MOVE;
    e->allow_charge = 1;
    tick();
    assert(e->state == EST_MOVE && e->charge == 5.0f && !events(EEV_BS16_SMASH));

    move_beck(b->pos[1] + 8.0f, b->pos[2]);
    b->charge_timer = 14.9f;
    tick();
    assert(b->charge_timer == 0.0f && b->active);
    move_beck(wwb_fights[0].trigger[0], wwb_fights[0].trigger[1]);
    e->charge = 0;
    e->cooldown = 25.0f - DT * .5f;
    tick();
    assert(e->charge == 5.0f);
    e->charge = 0;
    b->charge_timer = 15.0f - DT * .5f;
    tick();
    tick();
    assert(e->charge > 0 && other->charge > 0);

    e->state = EST_RETURN;
    e->z = e->area[0] + 30.0f;
    e->vz = 0;
    b->pos[2] = e->z + 70.0f;
    const float z = e->z;
    tick();
    assert(e->vz > 0 && e->z > z);
    assert(e->state == EST_RETURN);
    assert(enemy_bs16_jet_mask(e) == (BS16_JET_CENTER | (e->phase ? BS16_JET_UPPER : BS16_JET_LOWER)));
    player_free(&beck);
}

static void cryo_shot(int side) {
    const Character *models[ENEMY_TYPES] = {[ENEMY_BS16P] = &parent, [ENEMY_BS16C] = &child, [ENEMY_BS02] = &cryo};
    enemies_init_stage(&enemies, &level, models, NULL, 0);
    player_init(&beck, &level, NULL, 0);
    move_beck(wwb_fights[1].trigger[0], wwb_fights[1].trigger[1]);
    memset(&crates, 0, sizeof(crates));
    water_works_reset(&w, 0, -1, -1);

    int slot = -1, shots = 0, grounds = 0, saw_stay = 0;
    const int stay = character_clip(&cryo, "Bs02_StaySpecial");
    assert(stay >= 0);
    float fired_at = 0.0f;
    for (int frame = 0; frame < 1350 && grounds < 2; frame++) {
        beck.invincible = 1.0f;
        if (w.cameo >= 0) move_beck(WWB_CAMEO_Y + side * 450.0f, -3600.0f);
        tick();
        if (w.cameo >= 0 && !saw_stay) {
            Enemy *e = &enemies.e[w.cameo];
            if (e->state == EST_MOVE && e->to.clip == stay) {
                float right[128][12], left[128][12];
                assert(e->facing == side && e->to.loop);
                e->facing = 1;
                assert(enemy_body(e) == (CHAR_BODY_NORMAL | CHAR_FORM(1)));
                enemy_pose(&enemies, e, right);
                e->facing = -1;
                assert(enemy_body(e) == (CHAR_BODY_NORMAL | CHAR_FORM(2)));
                enemy_pose(&enemies, e, left);
                assert(memcmp(right, left, cryo.bone_count * sizeof(right[0])) != 0);
                character_mirror(&cryo, right);
                assert(memcmp(right, left, cryo.bone_count * sizeof(right[0])) == 0);
                e->facing = side;
                saw_stay = 1;
            }
        }
        for (int j = 0; j < enemies.event_count; j++) {
            const EnemyEvent *v = &enemies.events[j];
            if (v->type == EEV_FIRE && v->enemy == w.cameo && w.cameo >= 0) {
                slot = v->bullet;
                const EnemyBullet *b = &enemies.bullets[slot];
                assert(b->fx_kind == BULLET_FX_BS02 && b->damage == 2 && b->freeze > 0);
                assert(b->vy == side * 380.0f && b->vz == 0.0f);
                assert((shots == 0 && w.time > 7.6f && w.time < 7.9f) ||
                       (shots == 1 && w.time - fired_at > 11.6f && w.time - fired_at < 12.0f));
                fired_at = w.time;
                shots++;
            }
            if (v->type == EEV_BS02_ARENA_GROUND && v->bullet == slot) {
                const EnemyBullet *b = &enemies.bullets[slot];
                assert(b->active && b->bs02_grounded && b->life == 3.0f);
                if (b->pos[2] >= wwb_fights[1].puck_ceil)
                    fprintf(stderr, "Cryo shot %d (side %+d) landed on the canopy at Y%.2f/Z%.2f after %.3fs\n",
                            shots, side, b->pos[1], b->pos[2], w.time - fired_at);
                assert(b->pos[2] < wwb_fights[1].puck_ceil);
                grounds++;
            }
        }
    }
    assert(saw_stay && shots == 2 && grounds == 2);
    player_free(&beck);
}

static void charged_trail_budget(const char *path) {
    EffectLibrary lib;
    static EffectWorld world;
    static EnemyFx fx;
    static FxVertex vertices[8192];
    char error[256];
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    fx_world_init(&world, &lib);
    enemy_fx_init(&fx, &lib, &(const AudioBank){0});
    const int puck_slot = 5, body = fx.boss_bullet[BULLET_FX_BS16], trail = fx.sys_bs16_smash;
    assert(body >= 0 && trail >= 0 && fx.sys_bs16_jet >= 0);
    const float origin[3] = {0}, cam[] = {-2200, 0, 230}, right[] = {0, 1, 0}, up[] = {0, 0, 1};
    EnemyBullet *p = &enemies.bullets[puck_slot];
    *p = (EnemyBullet){.active = 1, .fx_kind = BULLET_FX_BS16};
    enemies.events[0] = (EnemyEvent){.type = EEV_FIRE, .enemy = -1, .bullet = puck_slot};
    enemies.event_count = 1;
    enemy_fx_update(&fx, &world, NULL, &enemies);
    enemies.event_count = 0;
    const int puck_fx = fx.bullets[puck_slot];
    assert(fx_active(&world, puck_fx) && fx.bs16_smash == -1);

    const int impact = fx_spawn_impact(&world, fx.sys_bs16_jet, origin);
    assert(impact >= 0);
    for (int i = 2; i < FX_MAX_INSTANCES; i++) assert(fx_spawn(&world, fx.sys_bs16_jet, origin) >= 0);
    p->bs16_charge_reflections = 10;
    enemy_fx_update(&fx, &world, NULL, &enemies);
    const int first = fx.bs16_smash;
    assert(fx_active(&world, first) && fx_active(&world, impact) && fx_active(&world, puck_fx));
    for (int i = 0; i < 30; i++) {
        p->pos[1] += 1400.0f * DT;
        enemy_fx_update(&fx, &world, NULL, &enemies);
        fx_update(&world, DT);
    }
    assert(fx.bs16_smash == first);
    const uint32_t body_vertices = lib.meshes[lib.emitters[lib.systems[body].first].mesh].index_count;
    const uint32_t per = lib.meshes[lib.emitters[lib.systems[trail].first].mesh].index_count;
    assert(body_vertices + 3 * per <= sizeof(vertices) / sizeof(*vertices));
    FxDraw draws[2];
    uint32_t used = 0;
    assert(fx_build(&world, cam, right, up, vertices, body_vertices + 3 * per, draws, 2, &used) == 2);
    assert(draws[0].source_system == (unsigned)body + 1 && draws[0].count == body_vertices);
    assert(draws[1].source_system == (unsigned)trail + 1 && draws[1].count == 3 * per);
    assert(used == body_vertices + 3 * per);

    /* Higher-priority projectiles may still reclaim the trail, but it retries without another smash. */
    int replacement = -1;
    for (int i = 1; i < FX_MAX_INSTANCES; i++) {
        replacement = fx_spawn_projectile(&world, body, origin);
        assert(replacement >= 0);
    }
    assert(!fx_alive(&world, first) && fx_active(&world, replacement) && fx_active(&world, puck_fx));
    enemy_fx_update(&fx, &world, NULL, &enemies);
    assert(fx.bs16_smash == -1);
    fx_kill(&world, replacement);
    enemy_fx_update(&fx, &world, NULL, &enemies);
    const int recovered = fx.bs16_smash;
    assert(recovered != first && fx_active(&world, recovered));
    assert(world.inst[recovered & 255].origin[1] == p->pos[1]);
    fx_update(&world, DT);

    p->bs16_charge_reflections = 0;
    enemy_fx_update(&fx, &world, NULL, &enemies);
    assert(fx.bs16_smash == -1 && fx_alive(&world, recovered) && !fx_active(&world, recovered));
    for (int i = 0; i < 32; i++) fx_update(&world, DT);
    assert(!fx_alive(&world, recovered));
    effects_free(&lib);
    puts("Water Works charged trail: reclaimed cosmetic slot, built ahead of debris, retried and faded");
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--trail")) {
        charged_trail_budget(argv[2]);
        return 0;
    }
    char error[256];
    assert(argc == 4 || argc == 5);
    assert(level_load(&level, argv[1], error, sizeof(error)) == 0);
    assert(character_load(&parent, argv[2], error, sizeof(error)) == 0);
    assert(character_load(&child, argv[3], error, sizeof(error)) == 0);
    if (argc == 5) {
        assert(character_load(&cryo, argv[4], error, sizeof(error)) == 0);
        cryo_shot(-1);
        cryo_shot(1);
        character_free(&cryo);
        puts("Water Works Cryosphere: ice clears the upper platform and grounds in the arena on both sides");
    } else {
        for (int room = 0; room < WWB_FIGHTS; room++) {
            first_rally_hit(room);
            claw_ready_and_hover_jets(room, 0);
            claw_ready_and_hover_jets(room, 1);
            absorbs_and_recovery(room);
            post_absorb_contact(room);
        }
        delayed_absorb();
        test_puck();
        charge_and_return();
        puts("Water Works Bs16: both rooms, hover jets, repeated resorption, recovery, and puck rally rules");
    }
    character_free(&parent);
    character_free(&child);
    level_free(&level);
    return 0;
}
