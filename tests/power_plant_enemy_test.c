/* Power Plant enemies on the real stage: Zk17 / Zk18 placements, their MN9MapLightsVolume areas and how they answer
   a blackout. power_plant_enemy_test <stages/egp dir> <zk17.bin> <zk18.bin> */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "enemy.h"
#include "map_lights.h"
#include "stage_package.h"

#define DT (1.0f / 60.0f)

static int bullets(const Enemies *s, int kind) {
    int n = 0;
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) n += s->bullets[i].active && s->bullets[i].fx_kind == kind;
    return n;
}

static void run(Enemies *s, Player *p, const Level *lv, float seconds) {
    for (float t = 0.0f; t < seconds; t += DT) enemies_update(s, p, lv, &p->grid, DT);
}

int main(int argc, char **argv) {
    assert(argc >= 4);
    char path[1024], error[256];
    static Level level;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", argv[1]);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    static Character zk17, zk18;
    assert(character_load(&zk17, argv[2], error, sizeof(error)) == 0);
    assert(character_load(&zk18, argv[3], error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK17] = &zk17, [ENEMY_ZK18] = &zk18};
    static Enemies s;
    enemies_init_stage(&s, &level, models, placed, count);
    int n17 = 0, n18 = 0, k17 = -1, k18 = -1, areas[LEVEL_LIGHT_AREAS] = {0};
    for (int i = 0; i < s.count; i++) {
        const Enemy *e = &s.e[i];
        assert(e->light_area >= 0 && e->light_area < LEVEL_LIGHT_AREAS);
        areas[e->light_area]++;
        if (e->type == ENEMY_ZK17) {
            n17++;
            if (k17 < 0) k17 = i;
        } else {
            n18++;
            if (k18 < 0) k18 = i;
        }
    }
    printf("zk17 %d, zk18 %d; light areas %d %d %d %d %d\n", n17, n18, areas[0], areas[1], areas[2], areas[3], areas[4]);
    assert(n17 == 12 && n18 == 9);
    for (int a = 1; a < 4; a++) assert(areas[a] > 0);
    /* Zk17_ClockwiseDown: AdjustSet puts it Radius 200 below its placement, facing its sleeping eyes (pattern 7). */
    Enemy *drone = &s.e[k17];
    assert((drone->variant & 3) == 3 && fabsf(drone->base_angle - 270.0f) < 1e-3f);
    assert(fabsf(drone->y - drone->spawn_y) < 0.01f && fabsf(drone->z - (drone->spawn_z - 200.0f)) < 0.01f);
    assert(enemy_eye_pattern(drone) == 7);

    Player player;
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;

    /* Zk18: lit, it opens, grows its marble and discharges four sparks that crawl along the floor. */
    Enemy *gen = &s.e[k18];
    player.y = gen->spawn_y - 500.0f;
    player.z = gen->spawn_z - 100.0f;
    run(&s, &player, &level, 0.05f);
    assert(gen->settled && gen->state == EST_GENERATE);
    run(&s, &player, &level, 2.0f);
    assert(gen->shell_state != SHELL_NONE);
    int sparks = 0, crawling = 0;
    for (float t = 0.0f; t < 3.0f; t += DT) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        sparks = sparks > bullets(&s, BULLET_FX_ZK18) ? sparks : bullets(&s, BULLET_FX_ZK18);
        for (int i = 0; i < ENEMY_MAX_BULLETS; i++)
            crawling |= s.bullets[i].active && s.bullets[i].crawl && s.bullets[i].normal[1] > 0.5f;
    }
    printf("zk18: %d sparks at once, crawling on the floor %d\n", sparks, crawling);
    assert(sparks >= 4 && crawling);
    /* Its area goes dark: the marble goes, it closes and stays shut. */
    s.lights_off = 1u << gen->light_area;
    run(&s, &player, &level, 0.05f);
    assert(gen->state == EST_RETURN || gen->state == EST_IDLE);
    run(&s, &player, &level, 3.0f);
    assert(gen->state == EST_IDLE && gen->shell_state == SHELL_NONE);
    memset(s.bullets, 0, sizeof(s.bullets));
    run(&s, &player, &level, 2.0f);
    assert(bullets(&s, BULLET_FX_ZK18) == 0 && gen->state == EST_IDLE);
    s.lights_off = 0;
    /* One lit phase (Area01 on 6 s): it opens, charges half of StayReAttackTime (1 s), shoots, charges the full 2 s,
       shoots again; a third volley would come after the lights went out. */
    int volleys = 0;
    float shot[3] = {0};
    for (float t = 0.0f; t < 6.0f; t += DT) {
        enemies_update(&s, &player, &level, &player.grid, DT);
        for (int i = 0; i < s.event_count; i++)
            if (s.events[i].type == EEV_ZK18_DISCHARGE && volleys < 3) shot[volleys++] = t;
    }
    printf("zk18: %d volleys in a 6 s lit phase (%.2f s, %.2f s)\n", volleys, shot[0], shot[1]);
    assert(volleys == 2 && shot[1] - shot[0] > 2.0f);
    s.lights_off = 1u << gen->light_area;
    run(&s, &player, &level, 3.0f);
    memset(s.bullets, 0, sizeof(s.bullets));
    s.lights_off = 0;

    /* Zk17: asleep while lit; dark, it wakes, electrifies, circles and shoots at Beck. */
    player.y = drone->base_y - 300.0f;
    player.z = drone->base_z - 64.0f;
    run(&s, &player, &level, 1.0f);
    assert(drone->state == EST_IDLE && drone->shell_state == SHELL_NONE);
    s.lights_off = 1u << drone->light_area;
    int shots = 0;
    float travelled = 0.0f, last = drone->angle;
    for (float t = 0.0f; t < 6.0f; t += DT) {
        const int before = bullets(&s, BULLET_FX_ZK17);
        enemies_update(&s, &player, &level, &player.grid, DT);
        shots += bullets(&s, BULLET_FX_ZK17) > before;
        float d = fabsf(drone->angle - last);
        travelled += d > 180.0f ? 360.0f - d : d;
        last = drone->angle;
        const float r = hypotf(drone->y - drone->base_y, drone->z - drone->base_z);
        assert(fabsf(r - 200.0f) < 0.1f);
    }
    printf("zk17: %d shots, %.0f degrees round its circle\n", shots, travelled);
    assert(shots >= 2 && travelled > 720.0f && drone->shell_state != SHELL_NONE);
    /* Lights back: it brakes into BaseAngle and sleeps again. */
    s.lights_off = 0;
    run(&s, &player, &level, 3.0f);
    assert(drone->state == EST_IDLE && drone->shell_state == SHELL_NONE);
    assert(fabsf(drone->angle - drone->base_angle) < 1e-3f && fabsf(drone->z - (drone->base_z - 200.0f)) < 0.01f);
    /* A second blackout: bIsStop is still set, so it brakes at once (1000 / 2400 s) and snaps to BaseAngle. */
    assert(drone->braked);
    s.lights_off = 1u << drone->light_area;
    run(&s, &player, &level, 4.0f);
    assert(drone->state != EST_IDLE);
    s.lights_off = 0;
    run(&s, &player, &level, 0.5f);
    assert(drone->state == EST_IDLE && fabsf(drone->angle - drone->base_angle) < 1e-3f);
    /* Weakened it stays asleep through the dark. */
    enemy_weaken(&s, k17);
    run(&s, &player, &level, 2.0f);
    assert(drone->state == EST_IDLE && enemy_weakened(drone));
    s.lights_off = 1u << drone->light_area;
    run(&s, &player, &level, 2.0f);
    assert(drone->state == EST_IDLE && drone->shell_state == SHELL_NONE);

    /* Zk16: the 30 sleeping decor robots of the two forced battle rooms (9 on the ceiling), then a forced battle
       spawn dropping through room 1's player-only ceiling. */
    static Character zk16;
    assert(argc >= 5 && character_load(&zk16, argv[4], error, sizeof(error)) == 0);
    const Character *walkers[ENEMY_TYPES] = {[ENEMY_ZK16] = &zk16};
    static Enemies w;
    enemies_init_stage(&w, &level, walkers, placed, count);
    int ceiling = 0;
    float heights[ENEMY_MAX];
    for (int i = 0; i < w.count; i++) {
        assert(w.e[i].type == ENEMY_ZK16 && (w.e[i].variant & 2) && w.e[i].state == EST_GENERATE);
        ceiling += w.e[i].variant & 1;
    }
    assert(w.count == 30 && ceiling == 9);
    player.y = 45000.0f;
    player.z = 832.0f;
    for (int i = 0; i < w.count; i++) heights[i] = w.e[i].z;
    run(&w, &player, &level, 1.0f);
    for (int i = 0; i < w.count; i++) {
        const Enemy *e = &w.e[i];
        assert(e->state == EST_GENERATE && e->alive);
        if (fabsf(e->y - 45000.0f) < 1400.0f && fabsf(e->z - heights[i]) >= 12.0f)
            printf("decor %d (variant %d) at y %.0f: z %.1f -> %.1f\n", i, e->variant, e->y, heights[i], e->z);
        if (fabsf(e->y - 45000.0f) < 1400.0f) assert(fabsf(e->z - heights[i]) < 12.0f);
    }
    for (int i = 0; i < w.count; i++) enemy_wake(&w, i);
    run(&w, &player, &level, 0.1f);
    for (int i = 0; i < w.count; i++)
        if (w.e[i].active) assert(w.e[i].state != EST_GENERATE);
    for (int i = 0; i < w.count; i++) enemy_remove(&w, i);
    for (int i = 0; i < w.count; i++) assert(!w.e[i].alive);
    const int k16 = enemies_spawn_plain(&w, ENEMY_ZK16, 45873.14f, 1929.55f, -1, &player);
    assert(k16 >= 0);
    Enemy *walker = &w.e[k16];
    walker->drop_through = 1629.3f;
    int charged = 0;
    for (float t = 0.0f; t < 4.0f && !charged; t += DT) {
        enemies_update(&w, &player, &level, &player.grid, DT);
        charged = walker->state == EST_WILD && walker->vy < -500.0f;
    }
    printf("zk16: landed at z %.0f, charging %d (vy %.0f)\n", walker->z, charged, walker->vy);
    assert(charged && fabsf(walker->z - (832.0f + 26.0f)) < 4.0f);
    /* A buster shot flying at it: it back-jumps away and lands again. */
    w.e[k16].vy = 0.0f;
    player.shots[0].active = 1;
    player.shots[0].kind = SHOT_BUSTER;
    player.shots[0].dir = -1;
    player.shots[0].pos[1] = walker->y + 200.0f;
    player.shots[0].pos[2] = walker->z;
    enemies_update(&w, &player, &level, &player.grid, DT);
    player.shots[0].active = 0;
    assert(walker->state == EST_BACK);
    int landed = 0;
    for (float t = 0.0f; t < 4.0f && !landed; t += DT) {
        enemies_update(&w, &player, &level, &player.grid, DT);
        landed = walker->state == EST_DROP;
    }
    assert(landed);
    /* Room 2: back jumps under and beside its bridge (391 above the floor) end on the floor again, in Beck's reach. */
    for (int i = 0; i < w.count; i++) enemy_remove(&w, i);
    player.y = 0.0f;
    for (float y = 78900.0f; y < 80400.0f; y += 150.0f) {
        const int k = enemies_spawn_plain(&w, ENEMY_ZK16, y, 5850.0f, 1, &player);
        assert(k >= 0);
        Enemy *jumper = &w.e[k];
        run(&w, &player, &level, 0.5f);
        jumper->state = EST_BACK;
        jumper->phase = 0;
        jumper->state_time = 0.0f;
        run(&w, &player, &level, 2.0f);
        assert(jumper->grounded && jumper->z < 5817.0f + 26.0f + 30.0f);
        enemy_remove(&w, k);
    }
    character_free(&zk16);

    /* Zk25: the 8 hanging robots (5 HangGimmic placements stay where placed); the first hangs below its ceiling,
       turns its arm down to Beck and fires its 3-shot volleys; a hit plays its damage reaction. */
    static Character zk25;
    assert(argc >= 6 && character_load(&zk25, argv[5], error, sizeof(error)) == 0);
    assert(zk25.mirror && zk25.mirror_table);
    const Character *hangers[ENEMY_TYPES] = {[ENEMY_ZK25] = &zk25};
    static Enemies h;
    enemies_init_stage(&h, &level, hangers, placed, count);
    int gimmicks = 0;
    for (int i = 0; i < h.count; i++) gimmicks += h.e[i].type == ENEMY_ZK25 && (h.e[i].variant & 1);
    assert(h.count == 8 && gimmicks == 5);
    Enemy *hanger = &h.e[0];
    /* It hangs over a pit below a walkway; Beck on the ramp before it. */
    player.y = hanger->spawn_y + 340.0f * (float)hanger->facing;
    player.z = 451.0f;  /* the ramp's height there (Mac --stage 3 --pos 63500 700 lands at 451) */
    run(&h, &player, &level, 0.05f);
    const float ceiling25 = collide_up(&player.grid, &level, hanger->y, hanger->spawn_z - 150.0f,
                                       hanger->spawn_z + 350.0f);
    printf("zk25: placed z %.0f, ceiling %.0f, hangs at z %.0f, facing %d; Beck y %.0f z %.0f; state %d active %d\n",
           hanger->spawn_z, ceiling25, hanger->z, hanger->facing, player.y, player.z, hanger->state, hanger->active);
    assert(hanger->settled && fabsf(hanger->z - (ceiling25 - 195.0f + 40.0f)) < 0.5f);
    for (int side = 0; side < 2; side++) {
        if (side) {
            hanger->facing = -hanger->facing;
            hanger->yaw = hanger->facing > 0 ? 0 : 3.14159265f;
            hanger->state = EST_IDLE;
            hanger->state_time = hanger->aim = hanger->target_y = 0;
            hanger->from = hanger->to = (AnimLayer){character_clip(&zk25, "Zk25_Stay"), 0, 1};
            hanger->blend = 1;
            memset(h.bullets, 0, sizeof(h.bullets));
            player.y = hanger->y + 340 * hanger->facing;
        }
        Enemy arm_probe = *hanger;
        float lowered[3], raised[3];
        arm_probe.aim = 0;
        assert(enemy_socket(&h, &arm_probe, hanger->facing > 0 ? "FireR" : "FireL", lowered));
        for (int angle = -30; angle >= -90; angle -= 20) {
            float rows[9];
            arm_probe.aim = arm_probe.target_y = angle;
            assert(enemy_socket_frame(&h, &arm_probe, hanger->facing > 0 ? "FireR" : "FireL", 0, raised, rows));
            const float down = (90 + angle) * .017453293f;
            const float sign = hanger->facing > 0 ? -1 : 1;
            assert(sign * (rows[1] * hanger->facing * cosf(down) - rows[2] * sinf(down)) > .999f);
            assert(fabsf(rows[0]) < .001f);
            assert(fabsf(raised[1] - lowered[1]) + fabsf(raised[2] - lowered[2]) > 1);
        }
        float steepest = 0;
        int fired = 0;
        for (float time = 0; time < 4; time += DT) {
            enemies_update(&h, &player, &level, &player.grid, DT);
            for (int event = 0; event < h.event_count; event++) {
                const EnemyEvent *shot = &h.events[event];
                if (shot->type != EEV_FIRE || shot->enemy != 0) continue;
                float muzzle[3];
                assert(enemy_socket(&h, hanger, hanger->facing > 0 ? "FireR" : "FireL", muzzle));
                assert(fabsf(muzzle[0] - h.plane_x) > 40);
                assert(fabsf(shot->pos[0] - h.plane_x) > 40);
                assert(shot->pos[2] < hanger->z + 40);
                assert(fabsf(h.bullets[shot->bullet].pos[0] - shot->pos[0]) < .01f);
                fired++;
            }
            steepest = fminf(steepest, hanger->aim);
        }
        printf("zk25: facing %d, %d shots, arm at %.0f degrees\n", hanger->facing, fired, steepest);
        assert(fired >= 3 && steepest < -20);
    }
    memset(h.bullets, 0, sizeof(h.bullets));
    player.shots[0].active = 1;
    player.shots[0].kind = SHOT_BUSTER;
    player.shots[0].swept = 1;
    player.shots[0].dir = -hanger->facing;
    player.shots[0].previous_y = player.shots[0].pos[1] = hanger->y - 60.0f * (float)hanger->facing;
    player.shots[0].pos[2] = hanger->z;
    /* fired from the arm socket, 65 off the plane (more than radius 40 + 20): still hits */
    player.shots[0].pos[0] = player.plane_x + 65.0f;
    enemies_update(&h, &player, &level, &player.grid, DT);
    player.shots[0].active = 0;
    assert(hanger->state == EST_DAMAGE && hanger->health < 140);
    run(&h, &player, &level, 2.0f);
    assert(hanger->state != EST_DAMAGE);
    character_free(&zk25);

    player_free(&player);
    free(placed);
    level_free(&level);
    character_free(&zk17);
    character_free(&zk18);
    printf("power plant enemies ok\n");
    return 0;
}
