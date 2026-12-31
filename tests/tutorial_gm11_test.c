/* The road collapse (src/tutorial_gm11.h) against SubSeq_Gm11_Demo / SubSeq_Bs10_Break_Road_Missile_N. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_gm11.h"

static const float dt = 1.0f / 60.0f;

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

enum { MOVERS = 16 };
static LevelMover movers[MOVERS];
static LevelMoverState states[MOVERS];
static float segs[MOVERS][4];
static float live[MOVERS][4];

/* A road surface at z 384 under every road section (Undisp and bridge), nothing else collides. */
static void make_level(Level *lv) {
    static const char *const names[MOVERS] = {"Gm11_Undisp_0", "Gm11_Undisp_1", "Gm11_Undisp_2", "L_RoadParts_0",
                                              "L_RoadParts_1", "L_RoadParts_2", "R_RoadParts_0", "R_RoadParts_1",
                                              "R_RoadParts_2", "Gm11_0", "Gm11_1", "Gm11_2", "BlockingVolume_0",
                                              "BlockingVolume_1", "BlockingVolume_2", "Fall_RingWindow_2"};
    static const float road[3][2] = {{18800, 20000}, {29700, 30900}, {32200, 34000}};
    memset(lv, 0, sizeof(*lv));
    memset(movers, 0, sizeof(movers));
    for (int i = 0; i < MOVERS; i++) {
        snprintf(movers[i].name, sizeof(movers[i].name), "%s", names[i]);
        const int r = i < 3 ? i : (i >= 9 && i < 12) ? i - 9 : -1;
        if (r >= 0) {
            segs[i][0] = road[r][0];
            segs[i][1] = 384;
            segs[i][2] = road[r][1];
            segs[i][3] = 384;
            movers[i].segments = (const float (*)[4])segs[i];
            movers[i].segment_count = 1;
            movers[i].location[1] = (road[r][0] + road[r][1]) * 0.5f;
            movers[i].location[2] = 384;
        }
    }
    lv->mover_count = MOVERS;
    lv->movers = movers;
    lv->mover_state = states;
    lv->mover_segments = live;
}

static int count(const TutorialGm11 *g, int kind) {
    int n = 0;
    for (int i = 0; i < GM11_MISSILES; i++) n += g->missiles[i].kind == kind;
    return n;
}

int main(void) {
    Level lv;
    make_level(&lv);
    static TutorialGm11 g;
    static Player p;
    memset(&p, 0, sizeof(p));
    tutorial_gm11_init(&g, &lv, NULL, NULL);
    assert(g.active && g.bs10_alive && g.bs10_matinee == GM11_M_STAY);
    /* NotFlag: broken pieces hidden (SetHidden keeps collision), the intact road and volumes in place. */
    for (int r = 0; r < GM11_ROADS; r++) {
        assert(states[g.left[r]].hidden && states[g.right[r]].hidden && states[g.bridge[r]].hidden);
        assert(!states[g.undisp[r]].hidden && !states[g.undisp[r]].destroyed);
    }
    assert(lv.mover_segment_count == 6);

    /* Before the trigger nothing happens. */
    p.y = 17000;
    p.z = 300;
    for (int i = 0; i < 120; i++) tutorial_gm11_update(&g, dt, &p, NULL, NULL);
    assert(g.road[0] == GM11_ROAD_IDLE && g.bs10_matinee == GM11_M_STAY);

    /* MN9HostPlayerTrigger_3 starts road 0 and Bs10's missile Matinee. */
    p.y = 17334;
    float t = 0, broke = -1, fell = -1, run = -1, shook = -1;
    int rises = 0, downs = 0;
    tutorial_gm11_update(&g, dt, &p, NULL, NULL);
    assert(g.road[0] == GM11_ROAD_RUNNING && g.bs10_matinee == GM11_M_MISSILE0);
    p.y = 17000;  /* step off: a touch fires once */
    while (t < 12.0f) {
        const int was_broken = g.broken[0], was_fell = g.fell[0], matinee = g.bs10_matinee;
        tutorial_gm11_update(&g, dt, &p, NULL, NULL);
        t += dt;
        rises = fmax(rises, count(&g, GM11_RISE));
        downs = fmax(downs, count(&g, GM11_DOWN));
        if (!was_broken && g.broken[0]) broke = t;
        if (!was_fell && g.fell[0]) fell = t;
        if (matinee != GM11_M_RUN0 && g.bs10_matinee == GM11_M_RUN0) run = t;
        if (shook < 0 && g.shake_scale > 0) shook = t;
        if (near(t, 1.70f, dt * 0.6f)) assert(count(&g, GM11_RISE) == 12);  /* 4 MissileShots x 3 */
    }
    printf("road 0: shake %.2f s, break %.2f s, bridge down %.2f s, run %.2f s; peak %d rising / %d falling\n",
           shook, broke, fell, run, rises, downs);
    assert(rises == 12);
    assert(downs >= 6 && downs <= 12);  /* 6 per list; the first ones land before the last spawn */
    assert(near(shook, GM11_T_SHAKE, 2 * dt));
    assert(near(broke, GM11_T_BREAK, 2 * dt));
    assert(near(fell, GM11_T_BREAK + 0.9f, 3 * dt));
    assert(near(run, GM11_T_RUN, 3 * dt));
    /* The break: intact road and BlockingVolume_0 destroyed, pieces shown, Gm11_0 320 down. */
    assert(states[g.undisp[0]].destroyed && states[g.block[0]].destroyed);
    assert(!states[g.left[0]].hidden && !states[g.right[0]].hidden && !states[g.bridge[0]].hidden);
    assert(near(states[g.bridge[0]].offset[2], -320.0f, 0.01f));
    /* Every falling missile hit the road and exploded before it broke; rising ones were destroyed after 5 s. */
    assert(count(&g, GM11_DOWN) == 0 && count(&g, GM11_RISE) == 0);
    /* Collision: Gm11_0 (moved) and the other roads' surfaces remain. */
    assert(lv.mover_segment_count == 5);
    /* Bs10 ran to Note_44 (InterpData_52 offset turned by yaw 28672), turned back, now stays. */
    assert(g.bs10_matinee == GM11_M_STAY);
    assert(near(g.bs10_pos[0], 3391.0f, 5.0f) && near(g.bs10_pos[1], 30208.0f, 5.0f));
    assert(near(g.bs10_yaw, 157.98f, 0.1f));

    /* Trigger 5 before road 1: only the Bool. Road 1 then road 2 once Bs10 stands at Note_49 and the poll sees it. */
    p.y = 31086;
    tutorial_gm11_update(&g, dt, &p, NULL, NULL);
    assert(g.road2_bool && g.road[2] == GM11_ROAD_IDLE);
    p.y = 27661;
    tutorial_gm11_update(&g, dt, &p, NULL, NULL);
    assert(g.road[1] == GM11_ROAD_RUNNING && g.bs10_matinee == GM11_M_MISSILE1);
    t = 0;
    float road2 = -1;
    while (t < 20.0f && road2 < 0) {
        tutorial_gm11_update(&g, dt, &p, NULL, NULL);
        t += dt;
        if (g.road[2] != GM11_ROAD_IDLE) road2 = t;
    }
    /* Missile 2.748 + BsRunStartDelay 2 + run 2.65 + return 1.5, then the next 0.5 s poll. */
    printf("road 2 starts %.2f s after road 1\n", road2);
    assert(near(road2, GM11_T_RUN + 2.65f + 1.5f + GM11_POLL, 4 * dt));
    assert(near(g.bs10_pos[1], 33152.0f, 40.0f));
    for (int i = 0; i < 60 * 12; i++) tutorial_gm11_update(&g, dt, &p, NULL, NULL);
    /* After the last run Bs10 is destroyed; road 2's bridge fell 900 and the ring window turned. */
    assert(!g.bs10_alive && g.fell[2] && near(states[g.bridge[2]].offset[2], -892.0f, 0.01f));
    assert(near(states[g.ring].offset[2], 24.0f, 0.01f) && near(states[g.ring].roll, 33.75f * 0.017453293f, 1e-4f));
    puts("tutorial_gm11: ok");
    return 0;
}
