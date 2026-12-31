#ifndef MN9_CHALLENGE_HUD_H
#define MN9_CHALLENGE_HUD_H
/* The challenge clock, its goal counter and the result (src/challenge.h), drawn with the HUD's vita2d calls (the
   desktop's shim in hud_desktop.h). Port layout: the original's Flash HUD timer and GameOver menu are not exported. */
#include "boss_rush.h"
#include "challenge.h"
#include "language.h"

/* Draws (emit 1) or measures one line in the game's menu font with its baseline at y, translating whole catalogue
   keys; each build sets it once menu.bin is up. Without it the HUD keeps its PGF / pixel font, in English. */
typedef float (*ChallengeText)(float x, float baseline, unsigned color, float scale, const char *text, int emit);
static ChallengeText challenge_text_hook;

/* A label of a composed line, translated only where the menu font can draw it. */
static inline const char *challenge_label(const char *english) {
    return challenge_text_hook ? language_text(english) : english;
}

/* Text advance (px) for centring: the PGF's own on the Vita, the desktop's 5x7 menu font (6 * 2.6 px per glyph). */
static inline float challenge_text_width(vita2d_pgf *font, const char *text, float scale) {
#ifdef __vita__
    return (float)vita2d_pgf_text_width(font, scale, text);
#else
    (void)font;
    return (float)strlen(text) * 15.6f * scale;
#endif
}

static void challenge_text_centered(vita2d_pgf *font, float x, float y, unsigned color, float scale, const char *text) {
    if (challenge_text_hook) {
        const float width = challenge_text_hook(0, 0, color, scale, text, 0);
        challenge_text_hook(x - width * .5f, y, color, scale, text, 1);
        return;
    }
    vita2d_pgf_draw_text(font, x - challenge_text_width(font, text, scale) * .5f, y, color, scale, text);
}

static void challenge_hud_draw(const Challenge *c, vita2d_pgf *font) {
    if (!c->number) return;
    const ChallengeRules *r = &c->rules;
    char time[24], line[192];
    const int countdown = r->fail == CHALLENGE_FAIL_TIME || r->clear == CHALLENGE_CLEAR_TIME;
    challenge_format_time(time, sizeof(time), countdown ? challenge_time_left(c) : c->time);
    const int hurry = countdown && challenge_time_left(c) < 10.0f && c->state == CHALLENGE_PLAY;
    vita2d_draw_rectangle(400, 10, 160, 38, RGBA8(0, 40, 60, 200));
    vita2d_draw_rectangle(400, 46, 160, 2, RGBA8(0, 200, 255, 230));
    challenge_text_centered(font, 480, 38, hurry ? RGBA8(255, 90, 60, 255) : RGBA8(255, 255, 255, 255), 1.0f, time);
    if (r->clear == CHALLENGE_CLEAR_KILL_ALL || r->clear == CHALLENGE_CLEAR_KILL_20) {
        const int goal = r->clear == CHALLENGE_CLEAR_KILL_20 ? CHALLENGE_KILL_GOAL : r->total_enemies;
        snprintf(line, sizeof(line), "%s %d / %d", challenge_label("Kills"), c->kills < goal ? c->kills : goal, goal);
        challenge_text_centered(font, 480, 70, RGBA8(140, 230, 255, 255), .7f, line);
    }
    if (r->max_bullets > 0) {
        snprintf(line, sizeof(line), "%s %d / %d", challenge_label("Bullets"), c->bullets_left, r->max_bullets);
        challenge_text_centered(font, 480, 94, RGBA8(255, 220, 140, 255), .7f, line);
    }
    if (c->state == CHALLENGE_CLEARED) {
        const float a = fminf(1, c->state_time / .3f);
        vita2d_draw_rectangle(0, 200, 960, 130, RGBA8(0, 30, 50, (unsigned)(200 * a)));
        challenge_text_centered(font, 480, 252, RGBA8(255, 200, 40, (unsigned)(255 * a)), 1.6f, "CHALLENGE CLEAR!");
        challenge_format_time(time, sizeof(time), c->time);
        const char *score = challenge_label("Score"), *clock = challenge_label("Time");
        const char *record = c->new_record ? challenge_label("New record!") : "";
        const char *gap = c->new_record ? "   " : "";
        if (r->result_type == CHALLENGE_RESULT_SCORE)
            snprintf(line, sizeof(line), "%s %d%s%s", score, c->score, gap, record);
        else if (r->result_type == CHALLENGE_RESULT_BOTH)
            snprintf(line, sizeof(line), "%s %d   %s %s%s%s", score, c->score, clock, time, gap, record);
        else
            snprintf(line, sizeof(line), "%s %s%s%s", clock, time, gap, record);
        challenge_text_centered(font, 480, 300, RGBA8(255, 255, 255, (unsigned)(255 * a)), 1.0f, line);
    } else if (c->state == CHALLENGE_FAILED && c->state_time >= .5f) {
        const float a = fminf(1, (c->state_time - .5f) / .3f);
        vita2d_draw_rectangle(0, 180, 960, 180, RGBA8(0, 0, 0, (unsigned)(210 * a)));
        challenge_text_centered(font, 480, 236, RGBA8(255, 80, 60, (unsigned)(255 * a)), 1.6f, "FAILED");
        challenge_text_centered(font, 480, 276, RGBA8(220, 220, 220, (unsigned)(255 * a)), .9f,
                                c->lost == CHALLENGE_LOST_TIME    ? "Time is up." :
                                c->lost == CHALLENGE_LOST_BULLETS ? "Out of bullets." :
                                                                    "Beck was defeated.");
        if (c->state_time >= 1.0f) {
            const unsigned on = RGBA8(255, 200, 40, 255), off = RGBA8(170, 170, 170, 255);
            challenge_text_centered(font, 400, 330, c->choice ? off : on, 1.0f, "Retry");
            challenge_text_centered(font, 560, 330, c->choice ? on : off, 1.0f, "Give Up");
        }
    }
}

/* Boss Rush (src/boss_rush.h): its clock (CokMain UpdateBossRush), the battle number and the result. */
static void boss_rush_hud_draw(const BossRush *r, vita2d_pgf *font) {
    if (!r->active) return;
    char time[24], line[192];
    challenge_format_time(time, sizeof(time), r->time);
    vita2d_draw_rectangle(400, 10, 160, 38, RGBA8(0, 40, 60, 200));
    vita2d_draw_rectangle(400, 46, 160, 2, RGBA8(0, 200, 255, 230));
    challenge_text_centered(font, 480, 38, RGBA8(255, 255, 255, 255), 1.0f, time);
    snprintf(line, sizeof(line), "%s %d / %d", challenge_label("Boss"), r->index + 1, BOSS_RUSH_BOSSES);
    challenge_text_centered(font, 480, 70, RGBA8(140, 230, 255, 255), .7f, line);
    if (r->state == BOSS_RUSH_CLEARED) {
        const float a = fminf(1, r->state_time / .3f);
        vita2d_draw_rectangle(0, 200, 960, 130, RGBA8(0, 30, 50, (unsigned)(200 * a)));
        challenge_text_centered(font, 480, 252, RGBA8(255, 200, 40, (unsigned)(255 * a)), 1.6f, "BOSS RUSH CLEAR!");
        snprintf(line, sizeof(line), "%s %s%s%s", challenge_label("Time"), time, r->new_record ? "   " : "",
                 r->new_record ? challenge_label("New record!") : "");
        challenge_text_centered(font, 480, 300, RGBA8(255, 255, 255, (unsigned)(255 * a)), 1.0f, line);
    } else if (r->state == BOSS_RUSH_FAILED && r->state_time >= .5f) {
        const float a = fminf(1, (r->state_time - .5f) / .3f);
        vita2d_draw_rectangle(0, 180, 960, 180, RGBA8(0, 0, 0, (unsigned)(210 * a)));
        challenge_text_centered(font, 480, 236, RGBA8(255, 80, 60, (unsigned)(255 * a)), 1.6f, "GAME OVER");
        challenge_text_centered(font, 480, 276, RGBA8(220, 220, 220, (unsigned)(255 * a)), .9f,
                                "Retry starts over from the first boss.");
        if (r->state_time >= 1.0f) {
            const unsigned on = RGBA8(255, 200, 40, 255), off = RGBA8(170, 170, 170, 255);
            challenge_text_centered(font, 400, 330, r->choice ? off : on, 1.0f, "Retry");
            challenge_text_centered(font, 560, 330, r->choice ? on : off, 1.0f, "Give Up");
        }
    }
}

#endif
