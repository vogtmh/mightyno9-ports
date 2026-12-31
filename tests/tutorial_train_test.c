/* The train fall (src/tutorial_train.h) against MN9HostPlayerTrigger_6's Kismet chain. Optional argument: an
   effects.bin to count instance-pool overflows of the shared scripted-effects world. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_train.h"

static const float dt = 1.0f / 60.0f;

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static LevelMover movers[2];
static LevelMoverState states[2];
static float live[1][4];

static void make_level(Level *lv) {
    memset(lv, 0, sizeof(*lv));
    memset(movers, 0, sizeof(movers));
    memset(states, 0, sizeof(states));
    snprintf(movers[0].name, sizeof(movers[0].name), "InterpActor_2");
    snprintf(movers[1].name, sizeof(movers[1].name), "InterpActor_4");
    const float l0[3] = {1228, 38004.17f, -928}, l1[3] = {1216, 35360, -928};
    memcpy(movers[0].location, l0, sizeof(l0));
    memcpy(movers[1].location, l1, sizeof(l1));
    lv->mover_count = 2;
    lv->movers = movers;
    lv->mover_state = states;
    lv->mover_segments = live;
}

static int alive(const EffectWorld *w) {
    int n = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) n += w->inst[i].alive;
    return n;
}

int main(int argc, char **argv) {
    Level lv;
    make_level(&lv);
    static TutorialTrain g;
    static Player p;
    memset(&p, 0, sizeof(p));
    tutorial_train_init(&g, &lv, NULL, NULL);
    assert(g.active && g.train == 0 && g.rocker == 1);

    /* Curves pass through their keys. */
    for (int k = 0; k < GM11_N(train_fall_y); k++) {
        assert(near(gm11_curve(train_fall_y, GM11_N(train_fall_y), train_fall_y[k].t), train_fall_y[k].v, 1e-3f));
        assert(near(gm11_curve(train_fall_z, GM11_N(train_fall_z), train_fall_z[k].t), train_fall_z[k].v, 1e-3f));
    }

    /* Beside the trigger nothing happens. */
    p.y = 38200;
    p.z = -600;
    for (int i = 0; i < 60; i++) tutorial_train_update(&g, dt, &p, NULL, NULL);
    assert(!g.touched && g.explosions == 0);

    /* Touch: first explosion at once, then every 0.3 s; the fall starts 0.25 s after the third. */
    p.y = TRAIN_TRIGGER_Y;
    tutorial_train_update(&g, dt, &p, NULL, NULL);
    assert(g.touched && g.explosions == 1 && !g.falling);
    float t = 0, start = -1, gone = -1, rock_min = 0, rock_max = 0, roll_max = 0, z_min = 0, y_max = 0;
    int third = -1, step = 0;
    while (!g.done && t < 5.0f) {
        tutorial_train_update(&g, dt, &p, NULL, NULL);
        t += dt;
        step++;
        if (third < 0 && g.explosions == 3) third = step;
        if (start < 0 && g.falling) start = t;
        if (g.done) gone = t;
        rock_min = fminf(rock_min, states[1].pitch);
        rock_max = fmaxf(rock_max, states[1].pitch);
        roll_max = fmaxf(roll_max, states[0].roll);
        if (!g.done) {
            z_min = fminf(z_min, states[0].offset[2]);
            y_max = fmaxf(y_max, states[0].offset[1]);
        }
    }
    assert(near(third * dt, 0.6f, dt));
    assert(near(start, TRAIN_T_FALL, dt));
    assert(near(gone, TRAIN_T_FALL + TRAIN_FALL_LEN, dt));
    assert(states[0].destroyed && lv.mover_segment_count == 0);
    assert(g.smokes == (int)(TRAIN_SMOKE_END / TRAIN_SMOKE_DELAY) && g.rock_events == 2);
    /* 60 Hz samples land up to half a frame (~0.45 degrees) beside the linear peaks. */
    assert(near(rock_min, -5.999f * 0.017453293f, 0.01f) && near(rock_max, 5.999f * 0.017453293f, 0.01f));
    assert(near(states[1].pitch, 0.0f, 1e-6f));
    /* The last cubic segment leaves 85.188 with 120.66 deg/s and comes back: ~91 degrees at its top. */
    assert(roll_max > 85.0f * 0.017453293f && roll_max < 92.0f * 0.017453293f);
    printf("train: fall %.3f..%.3f s, %d smoke puffs, lowest z %.0f, furthest y %.0f, roll %.1f\n", start, gone,
           g.smokes, z_min, y_max, roll_max / 0.017453293f);
    assert(z_min < -3000.0f && y_max > 984.84f - 87.98f && y_max < 960.0f);  /* same overshoot in Y */

    /* Without restoring a checkpoint, walking back to the trigger doesn't replay the train. */
    p.y = 30000;
    tutorial_train_update(&g, dt, &p, NULL, NULL);
    p.y = TRAIN_TRIGGER_Y;
    tutorial_train_update(&g, dt, &p, NULL, NULL);
    assert(g.done && states[0].destroyed);

    if (argc > 1) {  /* how many spawns the shared 24-instance world drops */
        static EffectLibrary lib;
        char err[256];
        if (effects_load(&lib, argv[1], err, sizeof(err)) != 0) {
            fprintf(stderr, "%s\n", err);
            return 1;
        }
        static EffectWorld w;
        fx_world_init(&w, &lib);
        make_level(&lv);
        tutorial_train_init(&g, &lv, NULL, &lib);
        int peak = 0;
        for (t = 0; t < 4.0f; t += dt) {
            tutorial_train_update(&g, dt, &p, NULL, &w);
            fx_update(&w, dt);
            const int n = alive(&w);
            if (n > peak) peak = n;
        }
        printf("train fx: peak %d of %d instances\n", peak, FX_MAX_INSTANCES);
        effects_free(&lib);
    }
    puts("tutorial_train_test ok");
    return 0;
}
