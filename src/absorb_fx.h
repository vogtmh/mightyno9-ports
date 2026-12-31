#ifndef MN9_ABSORB_FX_H
#define MN9_ABSORB_FX_H
/* Absorb overlays, combos and score (absorb.bin from the importer's absorb job, one movie per boot).
   MN9EnemyPawn.Resorption with TimerLevel (enemy_resorption_level):
   - BootResultEffect: the percent (10 - TimerLevel) * 10 at the enemy's 'Gauge' socket where it was absorbed
     (bosses: MN9BossPawn.BootResultEffect adds the score they give: BootAbsorbPercentAndScoreEff);
   - MN9PlayerPawn.AddCombo: TimerLevel 0 counts Combo up (max 999) and boots the count at Beck's 'Gauge' socket
     (the movie follows it), anything slower resets Combo to 0. Combo lives in the pawn: a respawn clears it.
   - The Absorb movie's InitCombo: 500 ms later BootComboBallEff spawns MN9ComboBallEffect (eff_Combo) at Beck's
     'Gauge': it waits 0.5 s (StateAppear), then flies on screen at 2000 px/s to (1050, 110) of the 1280x720 canvas
     and hands the count to the HUD (MN9HUD.SetCombo -> CokMain comboAll setCombo + MN9_SE_FX2_Cue).
   - MN9Pl01Pawn.AddScoreFromEnemy: EnemyBaseScores[BaseScore] * (dash kill: (2 - grade) / 2 + 1) * (air combo:
     (n - 1) / 2 + 1); a dash kill while falling counts AirComboNumber (reset by Landed, StartWalkAnim,
     StartLedgeClimb, StartLadderHang), from 2 on PlayAirComboUI boots GOOD / GREAT / EXCELLENT / WONDERFUL.
   - MN9UITechnicalPlayEff: the Technical movie at Beck's 'Root' - 60, voice VoiceArray[EffType] on start; types >= 4
     add their score when the movie ends (EndTechnicalPlayEff).
   PostRender re-projects every frame; SetPriority: technical 4 < percent / score 5 < combo 6.
   bDispAbsorbEff (save OtherFlag 4, the Options switch) hides percents, combos, balls and the HUD counter.
   Quads are drawn like src/message_window.h (premultiplied textures, ~texture = additive). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "enemy.h"
#include "file_io.h"
#include "level.h"
#include "message_window.h"
#include "particles.h"
#include "player.h"
#include "viewer.h"

/* ETechnicalPlayEffType */
enum { TECH_GOOD, TECH_GREAT, TECH_EXCELLENT, TECH_WONDERFUL, TECH_FAST_BEAT, TECH_NICE_BEAT, TECH_SPRINTER,
       TECH_AMAZING, TECH_FINE_PLAY, TECH_TYPES };

#define ABSORB_LEVELS 10
#define ABSORB_COMBO_MOVIE ABSORB_LEVELS
#define ABSORB_TECHNICAL_MOVIE (ABSORB_LEVELS + 1)
#define ABSORB_SCORE_MOVIE (ABSORB_TECHNICAL_MOVIE + TECH_TYPES)
#define ABSORB_HUD_MOVIE (ABSORB_SCORE_MOVIE + 1)
#define ABSORB_MOVIES (ABSORB_HUD_MOVIE + 1)
#define ABSORB_DIGIT_SETS 3        /* combo (static), boss score (30 frames), HUD counter (9 frames) */
#define ABSORB_MAX_SLOTS 6
#define ABSORB_SLOTS 3             /* combo digit0..2 */
#define ABSORB_COMBO_MAX 999
#define ABSORB_MAX_TEXTURES 80
#define ABSORB_MAX 10
#define ABSORB_BALLS 8
#define ABSORB_SOUNDS 8
#define ABSORB_MAX_QUADS 384
#define BECK_GAUGE_HEIGHT 170.0f  /* Spw09_Body1 socket 'Gauge': Global_SRT + (0,-170,0) = 170 above the mesh origin */

#define SCORE_ENEMY 100  /* EnemyBaseScores[BS_VeryLow]: no placed or spawned regular enemy overrides BaseScore */
#define SCORE_BOSS 500   /* EnemyBaseScores[BS_RaceMode]: MN9BossPawn.BaseScore */
#define SCORE_FORCED_BATTLE 5000  /* PlayForcedBattleTimeClear / PlayForcedBattleKillCount */
#define SCORE_FAST_ROUTE 2000     /* PlayFastRouteTimer */
#define SCORE_DIFFICULT_ROUTE 2000  /* PlayDifficultRoute */
#define SCORE_FINE_PLAY 3000      /* MN9BossPawn.SetFinePlayFlag */

/* CokMain comboAll labels (frames) and the frames that stop them. */
#define HUD_COMBO_OPEN 2
#define HUD_COMBO_OPEN_STOP 31
#define HUD_COMBO_FLASH 40
#define HUD_COMBO_FLASH_UPDATE 46  /* UpdateComboNum */
#define HUD_COMBO_FLASH_STOP 54
#define HUD_COMBO_CLOSE 90
#define HUD_COMBO_CLOSE_STOP 94

#define BALL_DELAY 0.5f   /* Absorb InitCombo setInterval(EndComboInterval, 500) */
#define BALL_APPEAR 0.5f  /* MN9ComboBallEffect.StateAppear Sleep(0.5) */
#define BALL_SPEED (2000.0f * VIEW_W / 1280.0f)  /* MoveSpeed in 1280x720 canvas pixels */
static const float absorb_ball_target[2] = {1050.0f * VIEW_W / 1280.0f, 110.0f * VIEW_W / 1280.0f};

typedef struct {
    int32_t texture;  /* ~index: additive */
    float w, h;      /* bitmap pixels */
    MessageXform xf; /* bitmap pixels -> parent */
} AbsorbQuad;

typedef struct {
    uint32_t frames, quad_count, slots, digit_set;
    const uint32_t *ranges;      /* per frame: first quad, count */
    const AbsorbQuad *quads;     /* relative to the projected socket (HUD: the screen), view pixels */
    const MessageXform *slot_xf; /* [frames][slots]: digit clip -> view pixels */
} AbsorbMovie;

typedef struct {
    uint32_t frames, quad_count;
    const uint32_t *ranges;   /* [digit][frame]: first quad, count */
    const AbsorbQuad *quads;  /* digit clip space */
} AbsorbDigits;

typedef struct {
    uint32_t texture_count, movie_count;
    float fps;
    LevelTexture textures[ABSORB_MAX_TEXTURES];
    AbsorbMovie movies[ABSORB_MOVIES];
    AbsorbDigits digits[ABSORB_DIGIT_SETS];
    uint8_t *blob;
} AbsorbAssets;

static inline void absorb_assets_free(AbsorbAssets *a) {
    free(a->blob);
    memset(a, 0, sizeof(*a));
}

static inline int absorb_quads_valid(const AbsorbAssets *a, const AbsorbQuad *q, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        const int32_t t = q[i].texture < 0 ? ~q[i].texture : q[i].texture;
        if ((uint32_t)t >= a->texture_count) return 0;
    }
    return 1;
}

static inline int absorb_ranges_valid(const uint32_t *ranges, uint32_t n, uint32_t quads) {
    for (uint32_t i = 0; i < n; i++)
        if (ranges[i * 2] > quads || ranges[i * 2 + 1] > quads - ranges[i * 2]) return 0;
    return 1;
}

/* MN9X v3: header, textures, digit sets (frames, quads, [10][frames] ranges, quads), movies (frames, quads, slots,
   digit set, ranges, quads, [frames][slots] slot transforms). */
static inline int absorb_assets_load(AbsorbAssets *a, const char *path) {
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? msg_take(d, size, &o, 24) : NULL;
    if (!h || memcmp(d, "MN9X", 4) || h[1] != 3 || !h[2] || h[2] > ABSORB_MAX_TEXTURES || h[3] != ABSORB_MOVIES ||
        h[5] != ABSORB_DIGIT_SETS)
        goto fail;
    a->blob = d;
    a->texture_count = h[2];
    a->movie_count = h[3];
    memcpy(&a->fps, &h[4], 4);
    if (!(a->fps > 0.0f)) goto fail;
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint16_t *wh = msg_take(d, size, &o, 4);
        if (!wh) goto fail;
        const uint32_t bytes = (uint32_t)wh[0] * wh[1] * 4;
        const uint8_t *px = msg_take(d, size, &o, bytes);
        if (!px) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, bytes, px, 0};
    }
    for (int k = 0; k < ABSORB_DIGIT_SETS; k++) {
        AbsorbDigits *g = &a->digits[k];
        const uint32_t *n = msg_take(d, size, &o, 8);
        if (!n || !n[0] || n[0] > 256) goto fail;
        g->frames = n[0], g->quad_count = n[1];
        if (!(g->ranges = msg_take(d, size, &o, (size_t)g->frames * 10 * 8)) ||
            !(g->quads = msg_take(d, size, &o, (size_t)g->quad_count * sizeof(AbsorbQuad))) ||
            !absorb_quads_valid(a, g->quads, g->quad_count) ||
            !absorb_ranges_valid(g->ranges, g->frames * 10, g->quad_count))
            goto fail;
    }
    for (uint32_t k = 0; k < a->movie_count; k++) {
        AbsorbMovie *m = &a->movies[k];
        const uint32_t *n = msg_take(d, size, &o, 16);
        if (!n || !n[0] || n[2] > ABSORB_MAX_SLOTS || n[3] >= ABSORB_DIGIT_SETS) goto fail;
        m->frames = n[0], m->quad_count = n[1], m->slots = n[2], m->digit_set = n[3];
        if (!(m->ranges = msg_take(d, size, &o, (size_t)m->frames * 8)) ||
            !(m->quads = msg_take(d, size, &o, (size_t)m->quad_count * sizeof(AbsorbQuad))) ||
            !(m->slot_xf = msg_take(d, size, &o, (size_t)m->frames * m->slots * sizeof(MessageXform))) ||
            !absorb_quads_valid(a, m->quads, m->quad_count) || !absorb_ranges_valid(m->ranges, m->frames, m->quad_count))
            goto fail;
    }
    if (a->movies[ABSORB_COMBO_MOVIE].slots != ABSORB_SLOTS || a->movies[ABSORB_SCORE_MOVIE].slots != 6 ||
        a->movies[ABSORB_HUD_MOVIE].slots != ABSORB_SLOTS ||
        a->movies[ABSORB_HUD_MOVIE].frames <= HUD_COMBO_CLOSE_STOP)
        goto fail;
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

/* ---- overlays ---- */

typedef struct {
    int movie, value;  /* value: the combo count / the score shown */
    float t, pos[3];   /* pos: the percent's world point (a combo follows Beck, a technical his 'Root') */
    int score;         /* technical reward added when the movie ends */
    int ball;          /* combo: BootComboBallEff done */
    int chain;         /* combo: the chain it belongs to */
} AbsorbOverlay;

typedef struct {
    int combo, chain;
    float t, pos[3], from[2];  /* t: since spawn; from: the screen point the flight starts at */
    int handle, started;       /* eff_Combo instance (-1 none) */
} AbsorbBall;

typedef struct {
    int combo_count, voice[TECH_TYPES];  /* main bank cues, -1 = missing */
} AbsorbSounds;

typedef struct {
    AbsorbOverlay o[ABSORB_MAX];
    int count, combo, air_combo;
    int chain;  /* bumped whenever Combo breaks: balls of an older chain never reach the counter */
    int show;  /* bDispAbsorbEff: percents, combos, balls and the HUD counter */
    AbsorbBall ball[ABSORB_BALLS];
    int ball_count;
    /* CokMain comboAll: PlCombo / comboNum, the digits on screen (comboNumCurrent), the playing frame and where it
       stops, a pending UpdateComboNum frame (-1 none), the digits' animation time. */
    int hud_value, hud_shown, hud_stop, hud_update, hud_chain;
    float hud_frame, hud_digit_t;
    int sounds[ABSORB_SOUNDS], sound_count;  /* -1: the HUD count, else a technical voice */
} AbsorbOverlays;

static inline void absorb_sounds_init(AbsorbSounds *s, const AudioBank *bank) {
    s->combo_count = bank ? audio_find_cue(bank, "combo_count") : -1;
    for (int k = 0; k < TECH_TYPES; k++) {
        char name[16];
        snprintf(name, sizeof(name), "sysv_na_%d", 4 + k);  /* MN9UITechnicalPlayEff VoiceArray: SYSV_NA_4..12 */
        s->voice[k] = bank ? audio_find_cue(bank, name) : -1;
    }
}

/* A new stage or load: everything but the option. */
static inline void absorb_overlays_reset(AbsorbOverlays *a) {
    const int show = a->show;
    memset(a, 0, sizeof(*a));
    a->show = show;
    a->hud_update = -1;
    a->hud_stop = 1;  /* comboNull */
}

static inline void absorb_sound(AbsorbOverlays *a, int sound) {
    if (a->sound_count < ABSORB_SOUNDS) a->sounds[a->sound_count++] = sound;
}

static inline void absorb_play_sounds(AbsorbOverlays *a, const AbsorbSounds *s, AudioMixer *m) {
    for (int i = 0; m && s && i < a->sound_count; i++) {
        const int cue = a->sounds[i] < 0 ? s->combo_count : s->voice[a->sounds[i]];
        if (cue >= 0) audio_play(m, cue, 1.0f);
    }
    a->sound_count = 0;
}

static inline void absorb_spawn(AbsorbOverlays *a, int movie, int value, const float pos[3]) {
    if (a->count == ABSORB_MAX) memmove(a->o, a->o + 1, sizeof(a->o[0]) * --a->count);
    AbsorbOverlay *o = &a->o[a->count++];
    *o = (AbsorbOverlay){movie, value, 0.0f, {0, 0, 0}, 0, 0, a->chain};
    if (pos) memcpy(o->pos, pos, sizeof(o->pos));
}

/* MN9PlayerController.BootTechnicalPlayEff: the movie and its voice; types >= 4 add score when it ends (at once
   without the movie). */
static inline void absorb_technical(AbsorbOverlays *a, const AbsorbAssets *assets, Enemies *s, int type, int score) {
    if (type < 0 || type >= TECH_TYPES) return;
    if (type < TECH_FAST_BEAT) score = 0;
    if (!assets) {
        s->score += (unsigned)score;
        return;
    }
    absorb_spawn(a, ABSORB_TECHNICAL_MOVIE + type, score, NULL);
    a->o[a->count - 1].score = score;
    absorb_sound(a, type);
}

/* MN9HUD.SetCombo -> MN9CokMain.ASComboSetCombo / comboAll setCombo(n, bPerfect). */
static inline void absorb_hud_set(AbsorbOverlays *a, int combo, int chain) {
    if (chain != a->chain || chain != a->hud_chain || combo <= a->hud_value) return;
    a->hud_value = combo;
    absorb_sound(a, -1);  /* MN9_SE_FX2_Cue */
    if (combo == 1) {
        a->hud_frame = HUD_COMBO_OPEN, a->hud_stop = HUD_COMBO_OPEN_STOP;
        a->hud_shown = combo, a->hud_digit_t = 0.0f, a->hud_update = -1;
    } else {
        a->hud_frame = HUD_COMBO_FLASH, a->hud_stop = HUD_COMBO_FLASH_STOP, a->hud_update = HUD_COMBO_FLASH_UPDATE;
    }
}

/* Combo back to 0; a new chain from here on. */
static inline void absorb_break_combo(AbsorbOverlays *a) {
    if (a->combo > 0) a->chain++;
    a->combo = 0;
}

/* AddCombo (assets may be NULL: Combo still counts). */
static inline void absorb_add_combo(AbsorbOverlays *a, const AbsorbAssets *assets, int level) {
    if (level == 0) {
        if (a->combo < ABSORB_COMBO_MAX) a->combo++;
        if (assets && a->show) absorb_spawn(a, ABSORB_COMBO_MOVIE, a->combo, NULL);
    } else {
        absorb_break_combo(a);
    }
}

static inline int absorb_airborne(const Player *p) { return !p->grounded && p->ladder < 0 && p->hang == HANG_NONE; }

/* MN9Pl01Pawn.AddScoreFromEnemy for a dash kill (Resorption) of an enemy worth `base`; adds and returns the score. */
static inline int absorb_score(AbsorbOverlays *a, const AbsorbAssets *assets, Enemies *s, const Player *p, int level,
                               int base) {
    float air = 1.0f;
    if (absorb_airborne(p)) {
        a->air_combo++;
        if (a->air_combo >= 2) {
            /* AirComboDatas: BorderCombo 5 / 4 / 3 / 2 -> Wonderful / Excellent / Great / Good. */
            const int border = a->air_combo > 5 ? 5 : a->air_combo;
            absorb_technical(a, assets, s, TECH_GOOD + border - 2, 0);
            air = (float)(a->air_combo - 1) / 2.0f + 1.0f;
        }
    }
    const float dash = (float)(2 - enemy_resorption_grade(level)) / 2.0f + 1.0f;
    const int score = (int)((float)base * dash * air);
    s->score += (unsigned)score;
    return score;
}

/* A boss's Resorption: its score, BootAbsorbPercentAndScoreEff at `at` and AddCombo. */
static inline void absorb_boss(AbsorbOverlays *a, const AbsorbAssets *assets, Enemies *s, const Player *p, int level,
                               const float at[3]) {
    const int score = absorb_score(a, assets, s, p, level, SCORE_BOSS);
    if (assets && a->show) {
        absorb_spawn(a, level, 0, at);
        absorb_spawn(a, ABSORB_SCORE_MOVIE, score, at);
    }
    absorb_add_combo(a, assets, level);
}

/* Resorption of a regular enemy: BootResultEffect at gauge (the percent) and AddCombo. */
static inline void absorb_boot(AbsorbOverlays *a, const AbsorbAssets *assets, int level, const float gauge[3]) {
    if (assets && a->show) absorb_spawn(a, level, 0, gauge);
    absorb_add_combo(a, assets, level);
}

/* After enemies_update: score, air combos, the movies (assets may be NULL: Combo and score still count), the HUD
   counter's timeline. */
static inline void absorb_overlays_update(AbsorbOverlays *a, const AbsorbAssets *assets, Enemies *s,
                                          const Player *p, float dt) {
    int n = 0;
    for (int i = 0; i < a->count; i++) {
        AbsorbOverlay o = a->o[i];
        o.t += dt;
        if (o.movie == ABSORB_COMBO_MOVIE && !o.ball && o.t >= BALL_DELAY) {
            o.ball = 1;
            if (a->ball_count < ABSORB_BALLS)
                a->ball[a->ball_count++] = (AbsorbBall){o.value, o.chain, 0.0f, {0, 0, 0}, {0, 0}, -1, 0};
        }
        if (assets && (uint32_t)(o.t * assets->fps) < assets->movies[o.movie].frames) a->o[n++] = o;
        else s->score += (unsigned)o.score;
    }
    a->count = n;
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_RESPAWN) {
            /* A new pawn: Combo 0, the movies gone (their rewards still count); balls keep flying. */
            for (int k = 0; k < a->count; k++) s->score += (unsigned)a->o[k].score;
            a->count = a->air_combo = 0;
            absorb_break_combo(a);
        }
    for (int i = 0; i < s->event_count; i++) {
        const EnemyEvent *e = &s->events[i];
        if (e->enemy < 0 || !enemy_counts(&s->e[e->enemy])) continue;
        if (e->type == EEV_EXPLODE) s->score += SCORE_ENEMY;
        if (e->type != EEV_ABSORB) continue;
        absorb_score(a, assets, s, p, e->level, SCORE_ENEMY);
        float gauge[3];
        enemy_gauge(s, &s->e[e->enemy], gauge);
        absorb_boot(a, assets, e->level, gauge);
    }
    if (!absorb_airborne(p)) a->air_combo = 0;
    /* MN9CokMain.UpdatePl: the pawn's Combo back to 0 closes the counter (ComboEnd), also when a new chain already
       started in the same frame. */
    if (a->hud_chain != a->chain || (a->combo == 0 && a->hud_value > 0)) {
        if (a->hud_value > 0)
            a->hud_frame = HUD_COMBO_CLOSE, a->hud_stop = HUD_COMBO_CLOSE_STOP, a->hud_update = -1;
        a->hud_value = 0;
        a->hud_chain = a->chain;
    }
    const float fps = assets ? assets->fps : 60.0f;
    a->hud_frame = fminf(a->hud_frame + dt * fps, (float)a->hud_stop);
    a->hud_digit_t += dt;
    if (a->hud_update >= 0 && a->hud_frame >= (float)a->hud_update) {
        a->hud_shown = a->hud_value, a->hud_digit_t = 0.0f, a->hud_update = -1;
    }
}

/* Canvas.Project: view pixels of a world point, 0 if behind the camera. */
static inline int absorb_project(const View *v, const Camera *c, const float p[3], float out[2]) {
    const float d[3] = {p[0] - c->pos[0], p[1] - c->pos[1], p[2] - c->pos[2]};
    const float x = d[0] * v->right[0] + d[1] * v->right[1] + d[2] * v->right[2];
    const float y = d[0] * v->up[0] + d[1] * v->up[1] + d[2] * v->up[2];
    const float z = d[0] * v->forward[0] + d[1] * v->forward[1] + d[2] * v->forward[2];
    if (z < VIEW_NEAR) return 0;
    out[0] = VIEW_W * 0.5f * (1.0f + x * v->sx / z);
    out[1] = VIEW_H * 0.5f * (1.0f - y * v->sy / z);
    return 1;
}

static inline int absorb_emit(const AbsorbQuad *q, const MessageXform *parent, MessageQuad *out) {
    MessageXform x;
    msg_xform_mul(parent, &q->xf, &x);
    if (x.mul[3] <= 0.0f) return 0;
    const float c[4][2] = {{0, 0}, {q->w, 0}, {q->w, q->h}, {0, q->h}};
    out->texture = q->texture;
    for (int k = 0; k < 4; k++) {
        out->corners[k][0] = x.m[0] * c[k][0] + x.m[2] * c[k][1] + x.m[4];
        out->corners[k][1] = x.m[1] * c[k][0] + x.m[3] * c[k][1] + x.m[5];
    }
    out->uv[0] = out->uv[1] = 0.0f;
    out->uv[2] = out->uv[3] = 1.0f;
    for (int k = 0; k < 4; k++) out->mul[k] = fminf(fmaxf(x.mul[k], 0.0f), 1.0f);
    for (int k = 0; k < 3; k++) out->add[k] = fminf(fmaxf(x.add[k], 0.0f), 1.0f);
    return 1;
}

/* One movie frame at anchor, its digit slots showing value: SetNum(.., false) / UpdateComboNum put the ones in slot 0
   and hide the higher digits once the number runs out; the digit clips play from their label (digit_frame). */
static inline int absorb_movie_quads(const AbsorbAssets *a, const AbsorbMovie *m, uint32_t frame,
                                     const MessageXform *anchor, uint32_t value, uint32_t digit_frame,
                                     MessageQuad *out, int max) {
    int n = 0;
    const uint32_t *r = &m->ranges[frame * 2];
    for (uint32_t q = 0; q < r[1] && n < max; q++) n += absorb_emit(&m->quads[r[0] + q], anchor, &out[n]);
    const AbsorbDigits *g = &a->digits[m->digit_set];
    const uint32_t df = digit_frame < g->frames ? digit_frame : g->frames - 1;
    for (uint32_t k = 0; k < m->slots; k++, value /= 10) {
        if (k > 0 && value == 0) break;
        MessageXform slot;
        msg_xform_mul(anchor, &m->slot_xf[frame * m->slots + k], &slot);
        const uint32_t *dr = &g->ranges[((value % 10) * g->frames + df) * 2];
        for (uint32_t q = 0; q < dr[1] && n < max; q++) n += absorb_emit(&g->quads[dr[0] + q], &slot, &out[n]);
    }
    return n;
}

/* The overlays' view quads; Beck's 'Gauge' follows his model. Returns the quad count. */
static inline int absorb_quads(const AbsorbAssets *a, const AbsorbOverlays *s, const View *v, const Camera *c,
                               const Player *p, const Level *lv, MessageQuad *out, int max) {
    float model[12], beck[3];
    player_model(p, lv, model);
    for (int k = 0; k < 3; k++) beck[k] = model[6 + k] * BECK_GAUGE_HEIGHT + model[9 + k];
    int n = 0;
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < s->count; i++) {
            const AbsorbOverlay *o = &s->o[i];
            const int technical = o->movie >= ABSORB_TECHNICAL_MOVIE && o->movie < ABSORB_SCORE_MOVIE;
            const int priority = technical ? 0 : o->movie == ABSORB_COMBO_MOVIE ? 2 : 1;
            if (priority != pass) continue;
            const AbsorbMovie *m = &a->movies[o->movie];
            const uint32_t frame = (uint32_t)(o->t * a->fps);
            float at[2];
            const float root[3] = {model[9], model[10], model[11] - 60};
            const float *point = pass == 0 ? root : pass == 2 ? beck : o->pos;
            if (frame >= m->frames || !absorb_project(v, c, point, at)) continue;
            const MessageXform anchor = {{1, 0, 0, 1, at[0], at[1]}, {1, 1, 1, 1}, {0, 0, 0}};
            n += absorb_movie_quads(a, m, frame, &anchor, (uint32_t)o->value, frame, out + n, max - n);
        }
    return n;
}

/* CokMain comboAll in the HUD (view pixels); nothing once closed or with the option off. */
static inline int absorb_hud_quads(const AbsorbAssets *a, const AbsorbOverlays *s, float dy, MessageQuad *out,
                                   int max) {
    if (!s->show || s->hud_frame < HUD_COMBO_OPEN) return 0;
    const AbsorbMovie *m = &a->movies[ABSORB_HUD_MOVIE];
    const uint32_t frame = (uint32_t)s->hud_frame < m->frames ? (uint32_t)s->hud_frame : m->frames - 1;
    const MessageXform anchor = {{1, 0, 0, 1, 0, dy}, {1, 1, 1, 1}, {0, 0, 0}};
    return absorb_movie_quads(a, m, frame, &anchor, (uint32_t)s->hud_shown, (uint32_t)(s->hud_digit_t * a->fps), out,
                              max);
}

/* Canvas.DeProject of a view pixel, onto the plane x = plane_x (MN9ComboBallEffect keeps its BaseLocation.X). */
static inline void absorb_deproject(const View *v, const Camera *c, const float px[2], float plane_x, float out[3]) {
    const float nx = px[0] / (VIEW_W * 0.5f) - 1.0f, ny = 1.0f - px[1] / (VIEW_H * 0.5f);
    float d[3];
    for (int k = 0; k < 3; k++) d[k] = v->forward[k] + v->right[k] * nx / v->sx + v->up[k] * ny / v->sy;
    const float t = fabsf(d[0]) > 1e-6f ? (plane_x - c->pos[0]) / d[0] : 0.0f;
    for (int k = 0; k < 3; k++) out[k] = c->pos[k] + d[k] * t;
}

/* MN9ComboBallEffect: spawn at Beck's 'Gauge', wait, fly to the HUD counter, hand it the count. fx may be NULL. */
static inline void absorb_balls_update(AbsorbOverlays *a, EffectWorld *fx, const View *v, const Camera *c,
                                       const Player *p, const Level *lv, float dt) {
    const int system = fx && fx->lib ? effects_find(fx->lib, "combo_ball") : -1;
    int n = 0;
    for (int i = 0; i < a->ball_count; i++) {
        AbsorbBall b = a->ball[i];
        if (!b.started) {
            float model[12];
            player_model(p, lv, model);
            for (int k = 0; k < 3; k++) b.pos[k] = model[6 + k] * BECK_GAUGE_HEIGHT + model[9 + k];
            b.handle = system >= 0 ? fx_spawn(fx, system, b.pos) : -1;
            b.started = 1;
        } else {
            b.t += dt;
        }
        int arrived = 0;
        if (b.t >= BALL_APPEAR) {
            if (b.started == 1) {
                b.started = 2;
                if (!absorb_project(v, c, b.pos, b.from)) arrived = 1;
            }
            const float dx = absorb_ball_target[0] - b.from[0], dy = absorb_ball_target[1] - b.from[1];
            const float length = sqrtf(dx * dx + dy * dy), moved = (b.t - BALL_APPEAR) * BALL_SPEED;
            if (length < moved) {
                arrived = 1;
            } else if (!arrived) {
                const float at[2] = {b.from[0] + dx / length * moved, b.from[1] + dy / length * moved};
                absorb_deproject(v, c, at, b.pos[0], b.pos);
                if (b.handle >= 0) fx_move(fx, b.handle, b.pos);
            }
        }
        if (!arrived) {
            a->ball[n++] = b;
            continue;
        }
        if (b.handle >= 0) fx_kill(fx, b.handle);
        if (a->show) absorb_hud_set(a, b.combo, b.chain);
    }
    a->ball_count = n;
}

#endif
