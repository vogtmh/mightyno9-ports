#include <assert.h>
#include <stdio.h>

#include "colo_wurm_cinema.h"

static void close_to(float got, float expected) {
    assert(fabsf(got - expected) < .001f);
}

static void u32(uint8_t **p, uint32_t v) {
    for (unsigned i = 0; i < 4; i++) *(*p)++ = (uint8_t)(v >> (8 * i));
}

static void f32(uint8_t **p, float v) {
    uint32_t bits;
    memcpy(&bits, &v, sizeof(bits));
    u32(p, bits);
}

static void key(uint8_t **p, float t, float x, float y, float z) {
    f32(p, t); f32(p, x); f32(p, y); f32(p, z);
    for (int i = 0; i < 6; i++) f32(p, 0);
    u32(p, 1);
}

static void camera_data(void) {
    uint8_t bytes[12 + 44 * (2 + 9)] = "MNWC";
    uint8_t *p = bytes + 4;
    u32(&p, 1); u32(&p, 2);
    for (int shot = 0; shot < 2; shot++) {
        f32(&p, 100); f32(&p, 200); f32(&p, 300);
        f32(&p, 0); f32(&p, 0); f32(&p, 0); f32(&p, 45); f32(&p, 2);
        u32(&p, 2); u32(&p, 2); u32(&p, shot == 1);
        key(&p, 0, 40, 0, 0); key(&p, 2, 60, 0, 0);
        key(&p, 0, 0, 0, 90); key(&p, 2, 0, 0, 180);
        if (shot) key(&p, 0, 42, 0, 0);
    }
    assert(p == bytes + sizeof(bytes));
    ColoWurmCinemaData d = {0};
    assert(!colo_wurm_cinema_parse(&d, bytes, sizeof(bytes)));
    StoryView v = colo_wurm_cinema_shot(&d, 0, 0);
    close_to(v.pos[0], 100); close_to(v.pos[1], 200); close_to(v.rot[1], 0);
    v = colo_wurm_cinema_shot(&d, 0, 1);
    close_to(v.pos[0], 100); close_to(v.pos[1], 190); close_to(v.rot[1], 45 * COLO_WURM_DEG);
    v = colo_wurm_cinema_shot(&d, 1, 30);
    close_to(v.pos[1], 180); close_to(v.rot[1], 90 * COLO_WURM_DEG); close_to(v.fov, 42);
    assert(colo_wurm_cinema_parse(&d, bytes, sizeof(bytes) - 1) == -1 && !d.loaded);
    close_to(colo_wurm_cinema_shot(&d, 0, 0).pos[0], -2431);
}

static unsigned tick(ColoWurmCinema *c, float dt) {
    return colo_wurm_cinema_advance(c, dt, 0, -1, 0, 0);
}

static void campaign(void) {
    ColoWurmCinema c;
    int rgb[3];
    colo_wurm_cinema_begin(&c, 0);
    assert(tick(&c, .5f) == COLO_WURM_CINE_OPEN);
    close_to(colo_wurm_cinema_fade(&c, rgb), 1);
    assert(rgb[0] == 187 && !rgb[1] && rgb[2] == 192);
    assert(!tick(&c, 1) && c.step == COLO_WURM_CINE_CORE);
    assert(colo_wurm_cinema_advance(&c, 0, 1, -1, 0, 0) == COLO_WURM_CINE_SPAWN);
    assert(!colo_wurm_cinema_can_skip(&c));
    assert(!tick(&c, .85f) && c.shot == 0);
    assert(colo_wurm_cinema_can_skip(&c));
    close_to(c.blend_open, .5f);
    Camera cam = {.pos = {-2000, 52100, -700}};
    colo_wurm_cinema_camera(&c, NULL, &cam, VIEW_SX);
    close_to(cam.pos[0], -2215.5f);
    cam.pos[0] = -2500;
    colo_wurm_cinema_camera(&c, NULL, &cam, VIEW_SX);
    close_to(cam.pos[0], -2215.5f); /* lock outgoing view */
    assert(tick(&c, 1.25f + .491071f) == COLO_WURM_CINE_APPEAR);
    assert(!tick(&c, 30) && c.notify == COLO_WURM_START_APPEARING);
    colo_wurm_cinema_notify(&c, COLO_WURM_END_APPEARING);
    assert(!tick(&c, .99f));
    assert(tick(&c, .01f) == (COLO_WURM_CINE_MS14 | COLO_WURM_CINE_ROAR_ON));
    assert(!colo_wurm_cinema_advance(&c, 2, 0, -1, 1, 0));
    assert(colo_wurm_cinema_advance(&c, 0, 0, 14, 0, 1) == COLO_WURM_CINE_ROAR_OFF);
    assert(!colo_wurm_cinema_advance(&c, 2, 0, -1, 0, 1));
    assert(colo_wurm_cinema_advance(&c, 0, 0, 15, 0, 0) == COLO_WURM_CINE_POSE);
    assert(!tick(&c, 2) && c.shot == 0 && c.notify == COLO_WURM_START_POSE);
    colo_wurm_cinema_notify(&c, COLO_WURM_END_POSE);
    assert(tick(&c, .1f) == COLO_WURM_CINE_BGM && c.shot == 1);
    assert(tick(&c, 5) == COLO_WURM_CINE_WHITE);
    assert(!tick(&c, 1) && c.step == COLO_WURM_CINE_RETURN);
    close_to(colo_wurm_cinema_fade(&c, rgb), 1);
    assert(rgb[0] == 255 && rgb[1] == 255 && rgb[2] == 255);
    assert(tick(&c, .1f) == COLO_WURM_CINE_WARP && c.notify == COLO_WURM_READY);
    assert(!tick(&c, .99f) && colo_wurm_cinema_active(&c));
    assert(tick(&c, .01f) == COLO_WURM_CINE_FIGHT && c.notify == COLO_WURM_START_BATTLE);
    assert(!colo_wurm_cinema_active(&c) && !tick(&c, 1));
}

static void dialogue_chain(void) {
    MessagePage pages[2] = {{.window = MSG_WINDOW_CONNECTION}, {.window = MSG_WINDOW_CONNECTION}};
    StageDialogue data = {.pages = pages, .page_count = 2, .message_count = 2, .messages = {
        {.id = 14, .count = 1, .kind = DIALOGUE_TOUCH, .flags = DIALOGUE_CONDITIONAL, .delay = 3.1f},
        {.id = 15, .first = 1, .count = 1, .kind = DIALOGUE_AFTER, .after = 14},
    }};
    StageDialogueRun run;
    ColoWurmCinema c;
    const Player p = {0};
    colo_wurm_cinema_dialogue_prepare(&data);
    stage_dialogue_reset(&run, &data, NULL, NULL);
    colo_wurm_cinema_begin(&c, 0);
    assert(colo_wurm_cinema_update(&c, 4, 1, &run, NULL) & COLO_WURM_CINE_APPEAR);
    colo_wurm_cinema_notify(&c, COLO_WURM_END_APPEARING);
    assert(colo_wurm_cinema_update(&c, 1, 0, &run, NULL) == (COLO_WURM_CINE_MS14 | COLO_WURM_CINE_ROAR_ON));
    assert(stage_dialogue_busy(&run, 14) && run.wait[0] == 0);
    stage_dialogue_update(&run, NULL, &p, 0, 4);
    assert(run.ended_id == 14 && stage_dialogue_busy(&run, 15));
    assert(colo_wurm_cinema_update(&c, 4, 0, &run, NULL) == COLO_WURM_CINE_ROAR_OFF);
    stage_dialogue_update(&run, NULL, &p, 0, 4);
    assert(run.ended_id == 15);
    assert(colo_wurm_cinema_update(&c, 4, 0, &run, NULL) == COLO_WURM_CINE_POSE);

    colo_wurm_cinema_begin(&c, 0);
    colo_wurm_cinema_update(&c, 4, 1, &run, NULL);
    colo_wurm_cinema_notify(&c, COLO_WURM_END_APPEARING);
    colo_wurm_cinema_update(&c, 1, 0, &run, NULL);
    stage_dialogue_update(&run, NULL, &p, 0, .1f);
    assert(run.current == 0 && colo_wurm_cinema_skip(&c, &run, NULL));
    assert(run.current < 0 && !stage_dialogue_busy(&run, 14) && !stage_dialogue_busy(&run, 15));
    assert(tick(&c, 2.1f) == (COLO_WURM_CINE_WHITE | COLO_WURM_CINE_WARP | COLO_WURM_CINE_FIGHT |
                             COLO_WURM_CINE_BGM_LP | COLO_WURM_CINE_ROAR_OFF));
}

static void alternate_routes(void) {
    ColoWurmCinema c;
    colo_wurm_cinema_begin(&c, COLO_WURM_RUSH);
    assert(colo_wurm_cinema_advance(&c, 3.1f, 1, -1, 0, 0) == (COLO_WURM_CINE_OPEN | COLO_WURM_CINE_SPAWN));
    assert(colo_wurm_cinema_rush_holds(&c) && !colo_wurm_cinema_can_skip(&c));
    assert(tick(&c, 4.31f) == COLO_WURM_CINE_APPEAR);
    assert(tick(&c, .01f) == COLO_WURM_CINE_WHITE);
    close_to(c.track_t, 4.32f);
    assert(tick(&c, 2.1f) == (COLO_WURM_CINE_WARP | COLO_WURM_CINE_FIGHT));
    assert(!colo_wurm_cinema_rush_holds(&c));

    colo_wurm_cinema_begin(&c, COLO_WURM_RAY);
    assert(colo_wurm_cinema_advance(&c, 4, 1, -1, 0, 0) & COLO_WURM_CINE_APPEAR);
    assert(c.shot == -1 && !tick(&c, 10));
    colo_wurm_cinema_notify(&c, COLO_WURM_END_APPEARING);
    assert(tick(&c, 1) == COLO_WURM_CINE_WHITE);
    assert(tick(&c, 2.1f) == (COLO_WURM_CINE_WARP | COLO_WURM_CINE_FIGHT | COLO_WURM_CINE_BGM_LP));

    colo_wurm_cinema_begin(&c, COLO_WURM_COOP);
    assert(colo_wurm_cinema_advance(&c, 3.1f, 1, -1, 0, 0) ==
           (COLO_WURM_CINE_OPEN | COLO_WURM_CINE_SPAWN | COLO_WURM_CINE_WHITE));
    assert(c.shot == -1 && c.notify == COLO_WURM_WAIT);
    assert(tick(&c, 1.1f) == COLO_WURM_CINE_WARP);
    assert(tick(&c, 1) == (COLO_WURM_CINE_FIGHT | COLO_WURM_CINE_BGM_LP));

    colo_wurm_cinema_begin(&c, 0);
    assert(!colo_wurm_cinema_can_skip(&c));
    colo_wurm_cinema_advance(&c, 3.2f, 1, -1, 0, 0);
    assert(colo_wurm_cinema_can_skip(&c));
    colo_wurm_cinema_white(&c, 1);
    assert(tick(&c, 2.1f) ==
           (COLO_WURM_CINE_WHITE | COLO_WURM_CINE_WARP | COLO_WURM_CINE_FIGHT | COLO_WURM_CINE_BGM_LP));
}

int main(int argc, char **argv) {
    if (argc > 1) {
        ColoWurmCinemaData d;
        assert(!colo_wurm_cinema_load(&d, argv[1]));
        assert(d.shot[0].count[0] == 34 && d.shot[0].count[1] == 34 && d.shot[0].length == 30);
        assert(d.shot[1].count[2] == 5 && d.shot[1].length == 5);
        StoryView v = colo_wurm_cinema_shot(&d, 0, 0);
        close_to(v.pos[0], -2431); close_to(v.pos[1], 53002); close_to(v.rot[1], 0);
        v = colo_wurm_cinema_shot(&d, 0, 4.320611f);
        assert(v.pos[0] > -1700 && v.rot[1] > .7f);
        v = colo_wurm_cinema_shot(&d, 1, .040737f);
        close_to(v.fov, 42);
    }
    camera_data();
    campaign();
    dialogue_chain();
    alternate_routes();
    puts("Colosseum Wurm cinema tests passed");
    return 0;
}
