/* The first forced battle (src/tutorial_battle.h) against Main_Sequence / TutorialForceBattle. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_battle.h"
#include "viewer.h"

static const float dt = 1.0f / 60.0f;
static Character dummy;

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static void setup(TutorialBattle *b, Enemies *s, Crates *c, Player *p, int scripted) {
    tutorial_battle_init(b, NULL, scripted);
    memset(s, 0, sizeof(*s));
    s->models[ENEMY_ZK08] = &dummy;
    memset(c, 0, sizeof(*c));
    memset(p, 0, sizeof(*p));
    crates_attach(c, &p->grid);
}

static void step(TutorialBattle *b, Enemies *s, Crates *c, Player *p) {
    tutorial_battle_update(b, NULL, p, s, c, &p->grid, 1, dt);
    s->event_count = 0;
    p->event_count = 0;
}

static void push(Enemies *s, int type, int enemy) {
    s->events[s->event_count++] = (EnemyEvent){.type = type, .enemy = enemy, .bullet = -1};
}

int main(void) {
    TutorialBattle b;
    Enemies s;
    Crates c;
    Player p;

    /* MN9CameraLimits_40 is zone 29. */
    const CameraZone *q = &tutorial_camera_zones[BATTLE_CAMERA_ZONE];
    assert(q->box[0] == 15462 && q->box[1] == 192 && q->box[2] == 17162 && q->box[3] == 1512 && (q->flags & 3) == 3);

    /* StageStart: dash ignored, attack allowed; nothing for --pos / --demo runs. */
    setup(&b, &s, &c, &p, 1);
    PlayerInput in = {.move = 1, .dash_pressed = 1, .dash_held = 1, .shoot_pressed = 1, .shoot_held = 1};
    tutorial_battle_input(&b, &in);
    assert(!in.dash_pressed && !in.dash_held && in.shoot_pressed && in.move == 1);
    TutorialBattle free_run;
    tutorial_battle_init(&free_run, NULL, 0);
    assert(!free_run.ignore_dash);

    /* MN9HostPlayerTrigger_2: not before Beck reaches the cylinder, not while another script holds him. */
    p.y = 15700.0f;
    p.z = 384.0f;
    step(&b, &s, &c, &p);
    assert(b.state == BATTLE_IDLE);
    p.y = 15760.0f;
    tutorial_battle_update(&b, NULL, &p, &s, &c, &p.grid, 0, dt);
    assert(b.state == BATTLE_IDLE);
    step(&b, &s, &c, &p);
    assert(b.state == BATTLE_INTRO && tutorial_battle_locks_input(&b) && tutorial_battle_hud_hidden(&b));
    /* The walls close Beck in: Note_63 / Note_64 +- 250, through the whole height. */
    assert(c.wall_count == 2 && p.grid.box_count == 2);
    assert(p.grid.boxes[0][2] < p.y - 34.0f && p.grid.boxes[1][0] > BATTLE_ZK08_Y + 34.0f);
    assert(p.grid.boxes[0][1] < 0.0f && p.grid.boxes[0][3] > 1500.0f);
    in = (PlayerInput){.move = 1, .jump_pressed = 1};
    tutorial_battle_input(&b, &in);
    assert(in.move == 0 && !in.jump_pressed);
    assert(!tutorial_battle_can_skip(&b));

    float t = dt, spawned = -1, ms0007 = -1, released = -1;
    for (int f = 0; f < 60 * 60 && b.state == BATTLE_INTRO; f++) {
        step(&b, &s, &c, &p);
        t += dt;
        if (spawned < 0 && b.enemy >= 0) {
            spawned = t;
            const Enemy *e = &s.e[b.enemy];
            assert(e->spawned && e->hold && e->alive && e->appear == ENEMY_APPEAR_TIME && e->announce);
            assert(e->type == ENEMY_ZK08 && e->y == BATTLE_ZK08_Y && e->spawn_z == BATTLE_ZK08_Z && e->facing == -1);
            assert(tutorial_battle_can_skip(&b));
        }
        if (ms0007 < 0 && b.msg.page == 0) ms0007 = t;
        if (b.state == BATTLE_FIGHT) released = t;
    }
    printf("spawn %.2f s, MS0007 %.2f s, control %.2f s\n", spawned, ms0007, released);
    assert(near(spawned, BATTLE_SPAWN_TIME, 1.5f * dt));
    assert(near(ms0007, BATTLE_SPAWN_TIME + BATTLE_DELAY_MESSAGE, 1.5f * dt));
    /* Four pages without voices (2.8 s each) plus the windows opening and closing. */
    assert(released > ms0007 + 4 * MSG_NO_VOICE_TIME && released < ms0007 + 4 * MSG_NO_VOICE_TIME + 3.0f);
    assert(b.message == BATTLE_MS0009 && !s.e[b.enemy].hold && !tutorial_battle_hud_hidden(&b));

    /* Fight: the buster first, the dash is still ignored. */
    in = (PlayerInput){.dash_pressed = 1, .shoot_pressed = 1};
    tutorial_battle_input(&b, &in);
    assert(!in.dash_pressed && in.shoot_pressed);
    /* Weakened (StartResorption): ForceBattleDashMode. Other enemies' events don't count. */
    push(&s, EEV_WEAKEN, b.enemy + 1);
    tutorial_battle_events(&b, &p, &s, &c, &p.grid);
    assert(!b.resorption);
    push(&s, EEV_WEAKEN, b.enemy);
    tutorial_battle_events(&b, &p, &s, &c, &p.grid);
    in = (PlayerInput){.dash_pressed = 1, .shoot_pressed = 1};
    tutorial_battle_input(&b, &in);
    assert(b.resorption && in.dash_pressed && !in.shoot_pressed);
    assert(tutorial_battle_unlimited(&b) == 0);
    /* Absorbed: walls gone, camera free, everything allowed, MS0011 after one second. */
    push(&s, EEV_ABSORB, b.enemy);
    tutorial_battle_events(&b, &p, &s, &c, &p.grid);
    assert(b.state == BATTLE_DONE && c.wall_count == 0 && p.grid.box_count == 0);
    assert(tutorial_battle_unlimited(&b) == 1ull << BATTLE_CAMERA_ZONE && !b.ignore_dash && !b.ignore_attack);
    in = (PlayerInput){.dash_pressed = 1, .shoot_pressed = 1};
    tutorial_battle_input(&b, &in);
    assert(in.dash_pressed && in.shoot_pressed);
    float after = 0;
    while (!tutorial_battle_message(&b) && after < 3.0f) {
        step(&b, &s, &c, &p);
        after += dt;
    }
    assert(near(after, BATTLE_DELAY_AFTER, 1.5f * dt) && b.message == BATTLE_MS0011);
    assert(!tutorial_battle_locks_input(&b));
    /* The camera zone's left/right clamp is off once the battle is over. */
    Camera cam = {{-2100.0f, 16312.0f, 774.0f}, 0, PLAY_CAMERA_PITCH, 0, 1, 0, 0, 0};
    camera_follow(&cam, 0.0f, 16900.0f, 384.0f, 1, 10.0f);
    assert(near(cam.pos[1], 16312.0f, 1.0f));
    cam.unlimited = tutorial_battle_unlimited(&b);
    camera_follow(&cam, 0.0f, 16900.0f, 384.0f, 1, 10.0f);
    assert(cam.pos[1] > 16900.0f);

    /* Kismet skip: fade 0.3 s out, 1 s in, then control; no MS0007..MS0009. */
    setup(&b, &s, &c, &p, 1);
    p.y = 15760.0f;
    p.z = 384.0f;
    step(&b, &s, &c, &p);
    t = 0;
    while (t < BATTLE_SPAWN_TIME + 0.5f) {
        step(&b, &s, &c, &p);
        t += dt;
    }
    tutorial_battle_skip(&b, NULL);
    assert(b.skip && tutorial_battle_fade(&b) == 0.0f);
    float skip_t = 0, peak = 0;
    while (b.state == BATTLE_INTRO && skip_t < 5.0f) {
        step(&b, &s, &c, &p);
        skip_t += dt;
        peak = fmaxf(peak, tutorial_battle_fade(&b));
        assert(!tutorial_battle_message(&b));
    }
    assert(near(skip_t, BATTLE_SKIP_FADE_OUT + BATTLE_SKIP_FADE_IN, 1.5f * dt) && peak > 0.95f);
    assert(b.state == BATTLE_FIGHT && !s.e[b.enemy].hold);

    /* A restart before the Zk08 dies sets everything up again; the spawned Zk08 is gone and its slot reused. */
    const int first = b.enemy;
    p.events[p.event_count++] = (PlayerEvent){PEV_RESPAWN, -1, {0}};
    enemies_reset(&s);
    tutorial_battle_events(&b, &p, &s, &c, &p.grid);
    assert(b.state == BATTLE_IDLE && b.enemy < 0 && b.ignore_dash && c.wall_count == 0 && !s.e[first].alive);
    p.event_count = 0;
    step(&b, &s, &c, &p);
    assert(b.state == BATTLE_INTRO);
    t = 0;
    while (b.enemy < 0 && t < 2.0f) {
        step(&b, &s, &c, &p);
        t += dt;
    }
    assert(b.enemy == first && s.count == 1);
    puts("tutorial battle ok");
    return 0;
}
