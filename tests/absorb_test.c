/* Absorb overlays (src/absorb_fx.h): TimerLevel, grades, Combo, score and air combos, technical rewards, the combo
   ball and the HUD counter, and the exported movies. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "absorb_fx.h"
#include "stage_routes.h"

/* SeqAct_FastRouteTimer: start (re)starts, finish under SecondsToClear is SPRINTER, MaxTriggerCount limits. */
static void routes(void) {
    static StageRoutes s;
    memset(&s, 0, sizeof(s));
    s.count = 1;
    s.r[0] = (StageRoute){7, 2.5f, {{1000, 0, 1064, 500}, {2000, 0, 2064, 500}}, {1, 1}};
    static Player p;
    p.z = 100;
    p.y = 900;
    stage_routes_update(&s, &p, 0.1f);
    assert(!s.active[0]);
    p.y = 1000;
    stage_routes_update(&s, &p, 0.1f);
    assert(s.active[0] && s.fired[0][0] == 1);
    for (int k = 0; k < 20; k++) {
        p.y += 50;
        stage_routes_update(&s, &p, 0.1f);
    }
    assert(!s.active[0] && stage_routes_take_sprinter(&s) == 1 && !stage_routes_take_sprinter(&s));
    /* Both touches are spent: going back changes nothing. */
    p.y = 1030;
    stage_routes_update(&s, &p, 0.1f);
    assert(!s.active[0] && s.fired[0][0] == 1);
    /* Too slow: no reward. */
    stage_routes_reset(&s);
    stage_routes_update(&s, &p, 0.1f);
    for (int k = 0; k < 30; k++) stage_routes_update(&s, &p, 0.1f);
    p.y = 2030;
    stage_routes_update(&s, &p, 0.1f);
    assert(!s.active[0] && !s.sprinter && s.fired[0][1] == 1);
    /* A dead Beck touches nothing. */
    stage_routes_reset(&s);
    p.y = 1030;
    p.dead_time = 1.0f;
    stage_routes_update(&s, &p, 0.1f);
    assert(!s.fired[0][0]);
    p.dead_time = 0.0f;
    /* SeqAct_DifficultRoute: start, finish = AMAZING; a course out while active spoils it for good. */
    memset(&s, 0, sizeof(s));
    s.difficult_count = 1;
    s.d[0] = (StageDifficultRoute){3, 1, {{1000, 0, 1064, 500}, {2000, 0, 2064, 500}, {1500, -500, 1564, -100}},
                                   {0, 0, 0}};
    p.y = 1030, p.z = 100;
    stage_routes_update(&s, &p, 0.1f);
    assert(s.d_active[0]);
    p.y = 2030;
    stage_routes_update(&s, &p, 0.1f);
    assert(stage_routes_take_amazing(&s) == 1 && !s.d_active[0]);
    p.y = 1030;
    stage_routes_update(&s, &p, 0.1f);
    p.y = 1530, p.z = -300;
    stage_routes_update(&s, &p, 0.1f);
    assert(s.d_course_out[0] && !s.d_active[0]);
    p.y = 1030, p.z = 100;
    stage_routes_update(&s, &p, 0.1f);
    p.y = 2030;
    stage_routes_update(&s, &p, 0.1f);
    assert(!stage_routes_take_amazing(&s));
}

static void absorb(Enemies *s, int level) {
    s->events[s->event_count++] = (EnemyEvent){.type = EEV_ABSORB, .bullet = -1, .level = level};
}

static void step(AbsorbOverlays *o, const AbsorbAssets *a, Enemies *s, const Player *p, float dt) {
    absorb_overlays_update(o, a, s, p, dt);
    s->event_count = 0;
}

/* Scores and combos without any movie (AddScoreFromEnemy, AddCombo, PlayAirComboUI). */
static void scoring(Enemies *s, Player *p) {
    static AbsorbOverlays o;
    absorb_overlays_reset(&o);
    o.show = 1;
    s->score = 0;
    p->grounded = 1;
    /* Grounded dash kills: grade 0 doubles, grade 1 (TimerLevel 1..3) x1.5, slower x1; a shot kill the base. */
    absorb(s, 0);
    step(&o, NULL, s, p, 0.0f);
    assert(s->score == 200 && o.combo == 1 && o.air_combo == 0);
    absorb(s, 2);
    step(&o, NULL, s, p, 0.0f);
    assert(s->score == 350 && o.combo == 0);
    absorb(s, 6);
    step(&o, NULL, s, p, 0.0f);
    assert(s->score == 450);
    s->events[s->event_count++] = (EnemyEvent){.type = EEV_EXPLODE, .bullet = -1};
    step(&o, NULL, s, p, 0.0f);
    assert(s->score == 550);
    /* The container doesn't count. */
    s->e[0].type = ENEMY_BOX;
    absorb(s, 0);
    step(&o, NULL, s, p, 0.0f);
    assert(s->score == 550);
    s->e[0].type = ENEMY_ZK08;

    /* In the air: AirComboNumber 2.. multiply (n - 1) / 2 + 1 (x1.5 .. x3, then x3.5); landing resets it. */
    p->grounded = 0;
    s->score = 0;
    static const unsigned air[6] = {200, 300, 400, 500, 600, 700};
    unsigned total = 0;
    for (int k = 0; k < 6; k++) {
        absorb(s, 0);
        step(&o, NULL, s, p, 0.0f);
        total += air[k];
        assert(s->score == total && o.air_combo == k + 1);
    }
    p->ladder = 0;
    step(&o, NULL, s, p, 0.0f);
    assert(o.air_combo == 0);
    p->ladder = -1;
    p->grounded = 1;
    absorb(s, 0);
    step(&o, NULL, s, p, 0.0f);
    assert(o.air_combo == 0);

    /* A boss: EnemyBaseScores[BS_RaceMode] 500 with the dash multiplier. */
    s->score = 0;
    const float at[3] = {0, 0, 0};
    absorb_boss(&o, NULL, s, p, 0, at);
    assert(s->score == 1000);
    absorb_boss(&o, NULL, s, p, 3, at);
    assert(s->score == 1750);

    /* Rewards without the movie count at once; air combo technicals add nothing themselves. */
    s->score = 0;
    absorb_technical(&o, NULL, s, TECH_SPRINTER, SCORE_FAST_ROUTE);
    absorb_technical(&o, NULL, s, TECH_GOOD, 500);
    assert(s->score == 2000 && o.count == 0);
}

/* The ball's flight to the HUD and the counter's timeline (MN9ComboBallEffect, comboAll). */
static void ball_and_counter(const AbsorbAssets *a, Enemies *s, Player *p, const Level *lv) {
    static AbsorbOverlays o;
    absorb_overlays_reset(&o);
    o.show = 1;
    p->grounded = 1;
    Camera cam = {.pos = {-2100.0f, 1000.0f, 400.0f}};
    View view;
    camera_view(&cam, &view);
    absorb(s, 0);
    step(&o, a, s, p, 0.0f);
    assert(o.combo == 1 && o.ball_count == 0);
    step(&o, a, s, p, BALL_DELAY - 0.01f);
    assert(o.ball_count == 0);
    step(&o, a, s, p, 0.02f);
    assert(o.ball_count == 1 && o.ball[0].combo == 1);
    absorb_balls_update(&o, NULL, &view, &cam, p, lv, 0.0f);
    assert(o.ball[0].started == 1 && fabsf(o.ball[0].pos[2] - (p->z + BECK_GAUGE_HEIGHT)) < 1.0f);
    /* StateAppear waits; then at most |target - start| / speed to the counter. */
    absorb_balls_update(&o, NULL, &view, &cam, p, lv, BALL_APPEAR - 0.01f);
    assert(o.ball_count == 1 && o.hud_value == 0);
    float t = 0.0f;
    while (o.ball_count && t < 2.0f) {
        absorb_balls_update(&o, NULL, &view, &cam, p, lv, 1.0f / 60.0f);
        t += 1.0f / 60.0f;
        if (o.ball_count) assert(o.ball[0].pos[0] == 0.0f);  /* it stays on Beck's plane */
    }
    printf("absorb: the ball flies %.2f s\n", t);
    assert(!o.ball_count && t > 0.1f && t < 0.8f);
    /* The first count opens the counter showing 1, with MN9_SE_FX2_Cue. */
    assert(o.hud_value == 1 && o.hud_shown == 1 && (int)o.hud_frame == HUD_COMBO_OPEN);
    assert(o.sound_count == 1 && o.sounds[0] == -1);
    absorb_play_sounds(&o, NULL, NULL);
    assert(o.sound_count == 0);
    static MessageQuad q[ABSORB_MAX_QUADS];
    step(&o, a, s, p, 0.2f);
    const int open = absorb_hud_quads(a, &o, 0.0f, q, ABSORB_MAX_QUADS);
    assert(open > 0);
    /* Its digit sits right under the score window (CokScore scoreAll at stage (1504, 64)). */
    printf("absorb: HUD counter quad at (%.1f, %.1f)\n", q[open - 1].corners[0][0], q[open - 1].corners[0][1]);
    assert(q[open - 1].corners[0][0] > 600.0f && q[open - 1].corners[0][1] > 30.0f && q[open - 1].corners[0][1] < 150.0f);
    /* A higher count flashes and updates the digits at frame 46; a lower one is ignored. */
    absorb_hud_set(&o, 3, o.chain);
    assert((int)o.hud_frame == HUD_COMBO_FLASH && o.hud_shown == 1);
    step(&o, a, s, p, (HUD_COMBO_FLASH_UPDATE - HUD_COMBO_FLASH + 0.5f) / a->fps);
    assert(o.hud_shown == 3);
    absorb_hud_set(&o, 2, o.chain);
    assert(o.hud_value == 3);
    /* The pawn's combo reset closes it; nothing is drawn with the option off. */
    absorb(s, 5);
    step(&o, a, s, p, 0.0f);
    assert(o.combo == 0 && o.hud_value == 0 && (int)o.hud_frame == HUD_COMBO_CLOSE);
    step(&o, a, s, p, 1.0f);
    assert((int)o.hud_frame == HUD_COMBO_CLOSE_STOP);
    assert(absorb_hud_quads(a, &o, 0.0f, q, ABSORB_MAX_QUADS) == 0);
    o.show = 0;
    assert(absorb_hud_quads(a, &o, 0.0f, q, ABSORB_MAX_QUADS) == 0);
    absorb(s, 0);
    step(&o, a, s, p, 0.0f);
    assert(o.combo == 1 && o.count == 0);
    step(&o, a, s, p, 1.0f);
    assert(o.ball_count == 0);
    o.show = 1;
}

/* Runs the overlays and balls until every ball has landed. */
static void settle(AbsorbOverlays *o, const AbsorbAssets *a, Enemies *s, const Player *p, const Level *lv,
                   const View *view, const Camera *cam) {
    for (int f = 0; f < 240; f++) {
        step(o, a, s, p, 1.0f / 60.0f);
        absorb_balls_update(o, NULL, view, cam, p, lv, 1.0f / 60.0f);
    }
    o->sound_count = 0;
}

/* A chain broken and restarted in one dash (or a late ball of the broken chain) must not leave the old count
   showing: the counter closes and the new chain counts from 1 again. */
static void chain_restart(const AbsorbAssets *a, Enemies *s, Player *p, const Level *lv) {
    static AbsorbOverlays o;
    absorb_overlays_reset(&o);
    o.show = 1;
    p->grounded = 1;
    Camera cam = {.pos = {-2100.0f, 1000.0f, 400.0f}};
    View view;
    camera_view(&cam, &view);
    for (int k = 0; k < 4; k++) {
        absorb(s, 0);
        settle(&o, a, s, p, lv, &view, &cam);
    }
    assert(o.combo == 4 && o.hud_shown == 4);
    /* One late and one perfect absorb in the same frame. */
    absorb(s, 3);
    absorb(s, 0);
    step(&o, a, s, p, 0.0f);
    assert(o.combo == 1 && o.hud_value == 0 && (int)o.hud_frame == HUD_COMBO_CLOSE);
    settle(&o, a, s, p, lv, &view, &cam);
    assert(o.hud_shown == 1 && o.hud_value == 1 && (int)o.hud_frame == HUD_COMBO_OPEN_STOP);
    absorb(s, 0);
    settle(&o, a, s, p, lv, &view, &cam);
    assert(o.hud_shown == 2);
    /* A ball still flying when its chain breaks doesn't reopen the counter. */
    absorb(s, 0);
    for (int f = 0; f < 40; f++) step(&o, a, s, p, 1.0f / 60.0f);
    assert(o.ball_count == 1);
    absorb(s, 5);
    settle(&o, a, s, p, lv, &view, &cam);
    static MessageQuad q[ABSORB_MAX_QUADS];
    assert(o.combo == 0 && o.hud_value == 0 && absorb_hud_quads(a, &o, 0.0f, q, ABSORB_MAX_QUADS) == 0);
    absorb(s, 0);
    settle(&o, a, s, p, lv, &view, &cam);
    assert(o.hud_shown == 1 && absorb_hud_quads(a, &o, 0.0f, q, ABSORB_MAX_QUADS) > 0);
}

int main(int argc, char **argv) {
    /* GetResorptionTimerLevel / CalcResorptionBonus. */
    assert(enemy_resorption_level(0.0f) == 0 && enemy_resorption_level(0.74f) == 0);
    assert(enemy_resorption_level(0.76f) == 1 && enemy_resorption_level(2.49f) == 7);
    assert(enemy_resorption_level(2.6f) == 8 && enemy_resorption_level(2.76f) == 9 && enemy_resorption_level(30) == 9);
    assert(enemy_resorption_grade(0) == 0 && enemy_resorption_grade(1) == 1 && enemy_resorption_grade(3) == 1);
    assert(enemy_resorption_grade(4) == 2 && enemy_resorption_grade(9) == 2);

    static Enemies s;
    static Player p;
    static Level lv;
    static AbsorbOverlays o;
    s.plane_x = lv.plane_x = 0.0f;
    s.e[0] = (Enemy){.type = ENEMY_ZK08, .y = 1000.0f, .z = 170.0f};
    s.count = 1;
    p.y = 900.0f;
    p.facing = 1;
    p.ladder = -1;

    /* Without the movie Combo still follows AddCombo: TimerLevel 0 counts, anything else resets. */
    o.show = 1;
    absorb(&s, 0);
    absorb(&s, 0);
    absorb_overlays_update(&o, NULL, &s, &p, 0.0f);
    assert(o.combo == 2 && o.count == 0);
    s.event_count = 0;
    absorb(&s, 1);
    absorb_overlays_update(&o, NULL, &s, &p, 0.0f);
    assert(o.combo == 0);
    s.event_count = 0;
    float gauge[3];
    enemy_gauge(&s, &s.e[0], gauge);
    assert(fabsf(gauge[2] - (170.0f - 70.0f + 200.0f)) < 1e-3f && gauge[1] == 1000.0f);
    scoring(&s, &p);

    if (argc < 2) {
        printf("absorb: logic ok (no absorb.bin given)\n");
        return 0;
    }
    static AbsorbAssets a;
    if (absorb_assets_load(&a, argv[1]) != 0) {
        fprintf(stderr, "cannot load %s\n", argv[1]);
        return 1;
    }
    /* The percent clips: 4 opening frames, hold, stretch out; EndPercent on frame 36. EndCombo on frame 35. EndScore
       on 120; the Technical movie calls EndTechnicalPlayEff on 69; comboAll runs to closeCombo's stop. */
    for (int k = 0; k < ABSORB_LEVELS; k++) assert(a.movies[k].frames == 36);
    assert(a.movies[ABSORB_COMBO_MOVIE].frames == 35 && a.fps == 60.0f);
    for (int k = 0; k < TECH_TYPES; k++) assert(a.movies[ABSORB_TECHNICAL_MOVIE + k].frames == 69);
    assert(a.movies[ABSORB_SCORE_MOVIE].frames == 120 && a.movies[ABSORB_HUD_MOVIE].frames == HUD_COMBO_CLOSE_STOP + 1);
    assert(a.digits[0].frames == 1 && a.digits[1].frames == 30 && a.digits[2].frames == 9);

    Camera cam = {.pos={-2100.0f, 1000.0f, 400.0f}};
    View view;
    camera_view(&cam, &view);
    float at[2];
    const float centre[3] = {0.0f, 1000.0f, 400.0f};
    assert(absorb_project(&view, &cam, centre, at) && fabsf(at[0] - VIEW_W / 2) < 1e-3f && fabsf(at[1] - VIEW_H / 2) < 1e-3f);
    float back[3];
    absorb_deproject(&view, &cam, at, 0.0f, back);
    assert(fabsf(back[1] - 1000.0f) < 1e-2f && fabsf(back[2] - 400.0f) < 1e-2f && fabsf(back[0]) < 1e-3f);

    /* 20% (TimerLevel 8): "2", "0", "%" with their glows, risen 100 stage px = 50 view px above the socket. */
    p.grounded = 1;
    absorb(&s, 8);
    absorb_overlays_update(&o, &a, &s, &p, 0.0f);
    s.event_count = 0;
    assert(o.count == 1 && o.combo == 0);
    absorb_overlays_update(&o, &a, &s, &p, 10.0f / 60.0f + 1e-4f);
    static MessageQuad q[ABSORB_MAX_QUADS];
    int n = absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS);
    assert(n == 6);
    float top = 1e30f, bottom = -1e30f, left = 1e30f, right = -1e30f;
    absorb_project(&view, &cam, o.o[0].pos, at);
    for (int i = 0; i < n; i++)
        for (int c = 0; c < 4; c++) {
            top = fminf(top, q[i].corners[c][1]), bottom = fmaxf(bottom, q[i].corners[c][1]);
            left = fminf(left, q[i].corners[c][0]), right = fmaxf(right, q[i].corners[c][0]);
        }
    printf("absorb: 20%% at frame 10 spans x %.1f..%.1f y %.1f..%.1f around the socket (%.1f, %.1f)\n", left, right,
           top, bottom, at[0], at[1]);
    assert((top + bottom) * 0.5f < at[1] - 45.0f && (top + bottom) * 0.5f > at[1] - 55.0f);
    /* Blue: glow mul (0, .5, 1, .5), digits (0, .8, 1, 1). */
    assert(q[0].mul[0] == 0.0f && q[0].mul[2] == 1.0f && q[0].mul[3] == 0.5f && q[5].mul[3] == 1.0f);
    absorb_overlays_update(&o, &a, &s, &p, 1.0f);
    assert(o.count == 0);

    /* 100% twice: two percents and the counts 1 and 2 ("1 Combo!", "2 Combo!"); combos draw last, following Beck. */
    absorb(&s, 0);
    absorb_overlays_update(&o, &a, &s, &p, 0.0f);
    s.event_count = 0;
    absorb_overlays_update(&o, &a, &s, &p, 0.5f);
    absorb(&s, 0);
    absorb_overlays_update(&o, &a, &s, &p, 0.0f);
    s.event_count = 0;
    assert(o.count == 4 && o.combo == 2 && o.o[1].movie == ABSORB_COMBO_MOVIE && o.o[3].value == 2);
    n = absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS);
    /* Combo digit glyphs are yellow (1, 1, 0). */
    assert(n > 0 && q[n - 1].mul[0] == 1.0f && q[n - 1].mul[1] == 1.0f && q[n - 1].mul[2] == 0.0f);
    o.o[3].value = 105;
    const int with_three = absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS);
    const uint32_t *digit = a.digits[0].ranges;
    assert(with_three == n + (int)(digit[0 * 2 + 1] + digit[1 * 2 + 1]));

    /* Restart at a checkpoint: a new pawn, Combo 0, movies gone. */
    p.events[p.event_count++] = (PlayerEvent){PEV_RESPAWN, -1, {0}};
    absorb_overlays_update(&o, &a, &s, &p, 0.0f);
    assert(o.count == 0 && o.combo == 0);
    p.event_count = 0;
    o.ball_count = 0;

    /* QUICK CLEAR: the movie and its voice; the +5000 counts when it ends (EndTechnicalPlayEff). */
    s.score = 0;
    absorb_technical(&o, &a, &s, TECH_FAST_BEAT, SCORE_FORCED_BATTLE);
    assert(o.count == 1 && o.o[0].value == 5000 && o.sound_count == 1 && o.sounds[0] == TECH_FAST_BEAT && !s.score);
    o.sound_count = 0;
    absorb_overlays_update(&o, &a, &s, &p, .5f);
    const int rewards = absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS);
    assert(rewards > 0);
    const float reward_x = q[0].corners[0][0];
    p.y += 100;
    assert(absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS) == rewards);
    assert(q[0].corners[0][0] > reward_x);
    p.y -= 100;
    absorb_overlays_update(&o, &a, &s, &p, 1);
    assert(o.count == 0 && s.score == 5000);
    /* A respawn during the movie still pays it. */
    absorb_technical(&o, &a, &s, TECH_SPRINTER, SCORE_FAST_ROUTE);
    p.events[p.event_count++] = (PlayerEvent){PEV_RESPAWN, -1, {0}};
    absorb_overlays_update(&o, &a, &s, &p, 0.0f);
    p.event_count = 0;
    assert(o.count == 0 && s.score == 7000);
    o.sound_count = 0;

    /* Air combos: from the second airborne dash kill GOOD (x1.5) / GREAT (x2.0) with their voices, no score of
       their own; all seven technical movies draw. */
    p.grounded = 0;
    s.score = 0;
    for (int k = 0; k < 3; k++) {
        absorb(&s, 0);
        absorb_overlays_update(&o, &a, &s, &p, 0.0f);
        s.event_count = 0;
    }
    assert(s.score == 200 + 300 + 400 && o.sound_count == 2 && o.sounds[0] == TECH_GOOD && o.sounds[1] == TECH_GREAT);
    int good = -1;
    for (int i = 0; i < o.count; i++)
        if (o.o[i].movie == ABSORB_TECHNICAL_MOVIE + TECH_GOOD) good = i;
    assert(good >= 0 && o.o[good].score == 0);
    p.grounded = 1;
    absorb_overlays_update(&o, &a, &s, &p, 2.0f);
    assert(o.count == 0 && s.score == 900 && o.air_combo == 0);
    o.sound_count = 0;
    o.ball_count = 0;
    for (int k = 0; k < TECH_TYPES; k++) {
        absorb_technical(&o, &a, &s, k, 0);
        absorb_overlays_update(&o, &a, &s, &p, 30.0f / 60.0f);
        const int count = absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS);
        printf("absorb: technical %d draws %d quads at frame 30\n", k, count);
        assert(count > 0);
        absorb_overlays_update(&o, &a, &s, &p, 1.0f);
    }
    o.sound_count = 0;

    /* A boss's absorb: percent plus its score (1000 at 100%), six digit slots playing their 30-frame labels. */
    s.score = 0;
    const float boss_at[3] = {0, 1000, 400};
    absorb_boss(&o, &a, &s, &p, 0, boss_at);
    assert(s.score == 1000 && o.count == 3 && o.o[1].movie == ABSORB_SCORE_MOVIE && o.o[1].value == 1000);
    absorb_overlays_update(&o, &a, &s, &p, 20.0f / 60.0f);
    assert(absorb_quads(&a, &o, &view, &cam, &p, &lv, q, ABSORB_MAX_QUADS) > 0);
    absorb_overlays_update(&o, &a, &s, &p, 3.0f);
    assert(o.count == 0);
    o.ball_count = 0;

    ball_and_counter(&a, &s, &p, &lv);
    chain_restart(&a, &s, &p, &lv);
    absorb_assets_free(&a);

    /* The Tutorial's three fast routes, next to absorb.bin. */
    char path[512];
    snprintf(path, sizeof(path), "%s", argv[1]);
    char *slash = strrchr(path, '/');
    snprintf(slash ? slash + 1 : path, sizeof(path) - (size_t)(slash ? slash + 1 - path : 0), "routes.bin");
    static StageRoutes r;
    if (stage_routes_load(&r, path) == 0) {
        assert(r.count == 3 && r.r[0].seconds == 2.5f && r.r[1].seconds == 14.0f && r.r[2].seconds == 8.0f);
        printf("absorb: tutorial route 0 start y %.0f..%.0f finish y %.0f..%.0f\n", r.r[0].box[0][0], r.r[0].box[0][2],
               r.r[0].box[1][0], r.r[0].box[1][2]);
    }
    routes();
    printf("absorb: ok\n");
    return 0;
}
