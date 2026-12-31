/* The Power Plant's Zk16 swarm (MN9Gm22Pawn) and Brandish's cameo: the swarm waits, shrinks its boxes and follows
   Beck inside the field, the cameo needs the Highway, its triggers, Event0 putting the swarm out, the landing spot and
   the messages. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "power_plant_cameo.h"

#define DT (1.0f / 60.0f)

static PowerPlantCameo cameo;
static unsigned seen;

static void run(Player *p, float seconds, float speed, int ms3_busy) {
    for (float t = 0.0f; t < seconds; t += DT) {
        p->y += speed * DT;
        power_plant_cameo_update(&cameo, p, 0.0f, ms3_busy, DT);
        seen |= cameo.events;
        const Gm22Swarm *s = &cameo.swarm;
        for (int i = 0; i < GM22_CHILDREN; i++) {
            const Gm22Child *c = &s->c[i];
            if (c->gone || c->falling) continue;
            assert(c->y >= GM22_LEFT_Y - 0.01f && c->y <= GM22_RIGHT_Y + 0.01f);
            assert(c->z >= GM22_DOWN_Z - 0.01f && c->z <= GM22_UP_Z + 0.01f);
        }
        for (int k = 0; k < GM22_BOXES; k++) {
            const Gm22Box *b = &s->box[k];
            assert(b->z + b->size_z * 0.5f <= GM22_UP_Z + 0.5f && b->z - b->size_z * 0.5f >= GM22_DOWN_Z - 0.5f);
        }
    }
}

static int brand(float model[12]) {
    const char *from, *to;
    float ft, tt, blend;
    int fl, tl;
    return power_plant_cameo_brand(&cameo, model[10], &from, &ft, &fl, &to, &tt, &tl, &blend, model);
}

int main(void) {
    Player p;
    memset(&p, 0, sizeof(p));
    /* No Highway: no cameo, but the swarm still waits and follows. */
    power_plant_cameo_reset(&cameo, 0);
    {  /* CheckCollision: 50 ahead along the move against another child's 20-radius cylinder. */
        Gm22Swarm *s = &cameo.swarm;
        const Gm22Child a = s->c[0], b = s->c[1];
        s->c[0].y = s->c[0].z = 0.0f, s->c[0].vy = 100.0f, s->c[0].vz = 0.0f;
        s->c[1].y = 60.0f, s->c[1].z = 10.0f;
        assert(gm22_blocked(s, 0));
        s->c[1].y = 80.0f;
        assert(!gm22_blocked(s, 0));
        s->c[1].y = -30.0f;
        assert(!gm22_blocked(s, 0));
        s->c[1].y = 50.0f, s->c[1].z = 25.0f;
        assert(!gm22_blocked(s, 0));
        s->c[0] = a, s->c[1] = b;
    }
    p.y = 49000.0f, p.z = 832.0f;
    run(&p, 2.0f, 0.0f, 0);
    assert(cameo.swarm.state == 0 && cameo.swarm.alive == GM22_CHILDREN);
    p.y = 50300.0f;
    run(&p, 1.0f, 0.0f, 0);
    assert(cameo.swarm.state == 0);  /* LimitLeftY + StartRange = 50490 */
    p.y = 50600.0f;
    run(&p, 1.5f, 0.0f, 0);
    assert(cameo.swarm.state == 1 && cameo.swarm.resized);
    for (int k = 0; k < GM22_BOXES - 1; k++)
        assert(fabsf(cameo.swarm.box[k].size_y - cameo.swarm.box[k].after_y) < 0.01f);
    assert(fabsf(cameo.swarm.box[0].size_y - 300.0f) < 0.01f && fabsf(cameo.swarm.box[1].size_y - 750.0f) < 0.01f);
    run(&p, 6.0f, 550.0f, 0);  /* to about 54500 */
    run(&p, 4.0f, 0.0f, 0);
    printf("beck y %.0f, box 0 y %.0f z %.0f\n", p.y, cameo.swarm.box[0].y, cameo.swarm.box[0].z);
    assert(fabsf(cameo.swarm.box[0].y - p.y) < 200.0f);
    assert(!seen && cameo.swarm.alive == GM22_CHILDREN);
    float model[12] = {0};
    model[10] = 51464.0f;
    assert(!brand(model));

    /* Highway cleared: Trigger_0 runs Bs07_1 along the background; it is gone at the end. */
    power_plant_cameo_reset(&cameo, 1);
    seen = 0;
    model[10] = 37500.0f;
    assert(brand(model) && fabsf(model[9] - 2960.0f) < 1.0f && fabsf(model[11] - 3055.0f) < 1.0f);
    p.y = 37600.0f;
    run(&p, 0.5f, 0.0f, 0);
    assert(!(seen & PPB_EV_MS1));
    p.y = 37760.0f;
    run(&p, 2.5f, 0.0f, 0);
    assert((seen & PPB_EV_MS1) && cameo.run == 1);
    model[10] = 39000.0f;
    assert(brand(model) && model[9] < 2300.0f && model[9] > 2200.0f && fabsf(model[11] - 1023.0f) < 2.0f);
    run(&p, 3.2f, 0.0f, 0);
    assert(cameo.run == 2 && !brand(model));

    /* Trigger_1: MS0003, 0.6 s later Interp_17; Event0 puts the swarm out, it lands in front and leaves. */
    seen = 0;
    p.y = 50000.0f;
    run(&p, 1.0f, 0.0f, 0);
    p.y = 51340.0f;
    run(&p, DT, 0.0f, 1);
    assert(seen & PPB_EV_MS3);
    run(&p, 0.6f + 0.7f, 0.0f, 1);
    assert(!(seen & PPB_EV_PUT_OUT) && cameo.swarm.state != 2);
    run(&p, 0.1f, 0.0f, 1);
    assert((seen & PPB_EV_PUT_OUT) && cameo.swarm.state == 2);
    /* Event0: the shake and the fade to black; the glass breaks when the fade has finished, then it fades back. */
    assert(cameo.break_t >= 0.0f && cameo.break_t < 0.1f);
    float shake[3];
    run(&p, 0.15f, 0.0f, 1);
    power_plant_cameo_shake(&cameo, shake);
    assert(fabsf(shake[0]) + fabsf(shake[1]) + fabsf(shake[2]) > 0.0f);
    assert(fabsf(shake[0]) <= 150.0f * 6.2831853f / 65536.0f + 1e-6f);
    assert(power_plant_cameo_fade(&cameo) > 0.4f && power_plant_cameo_fade(&cameo) < 1.0f);
    assert(power_plant_cameo_glass_time(&cameo) < 0.0f);
    run(&p, 0.4f, 0.0f, 1);
    power_plant_cameo_shake(&cameo, shake);
    assert(!shake[0] && !shake[1] && !shake[2]);  /* stopped at the fade's end, blended out over 0.2 s */
    assert(power_plant_cameo_glass_time(&cameo) > 0.0f && power_plant_cameo_fade(&cameo) < 0.6f);
    run(&p, 0.75f, 0.0f, 1);
    assert(power_plant_cameo_fade(&cameo) == 0.0f);
    assert(cameo.slash == 3 && cameo.want_ms4 && !(seen & PPB_EV_MS4));
    model[10] = 53000.0f;
    assert(brand(model));
    printf("brand landed at %.0f %.0f %.0f\n", model[9], model[10], model[11]);
    assert(fabsf(model[9] + 992.0f) < 2.0f && fabsf(model[10] - 53552.0f) < 2.0f && fabsf(model[11] - 855.0f) < 2.0f);
    assert(model[3] < -0.99f);  /* facing the camera: model yaw 90, mesh +Y towards -X */
    run(&p, 0.5f, 0.0f, 0);
    assert(seen & PPB_EV_MS4);
    assert(cameo.swarm.alive == 0);
    run(&p, 3.0f, 0.0f, 0);
    assert(cameo.slash == 4 && !brand(model));
    puts("power plant cameo ok");
    return 0;
}
