#ifndef MN9_TIME_ATTACK_H
#define MN9_TIME_ATTACK_H
/* EX Mode solo challenges 24-36 (ChallengeSingleCD024..036: bIsStoryMap, docs/ex-challenge-research.md): the story
   stages under MN9GameInfo_Challenge. MN9UIEX.FadeOutEndStartExMode maps ChallengeID 23..34 to StageID 1..12
   (StageLevelNameArray: City, Oil .. Capitol, Prison as Call (IsCallLevel), Factory, Colosseum: Boss Rush's order);
   36 starts at StageID 1 and MN9UIResult.ResultEnd switches to the next stage after each result.
   Rules: GetPlayerDefaultLives 1 (PlayerDied -> GameFailed), the clock counting up from SetStarted (bIsCountDown
   false, capped at 99999), every form usable (the default UsableSpecialWeapon list, SPW_No9 first), no supply robots
   (MN9Spt01Pawn_Place / _Retry destroy themselves in GameMode 1). The boss room's end scene branches on
   GameMode_ChallengeSingle after EffectClear: 24-35 ClearedChallenge (the time recorded, back to EX, no stage
   result); 36 shows the stage result (story thresholds), sums ChallengeTotalScore / ChallengeTotalTime and records
   both after the Colosseum. */
#include <string.h>

#include "boss_rush.h"
#include "challenge.h"

#define TIME_ATTACK_FIRST 24
#define TIME_ATTACK_CHAIN 36  /* "Clear the level without losing a life": every stage */
#define TIME_ATTACK_STAGES BOSS_RUSH_BOSSES

typedef struct {
    int active, number, index;  /* 24..36; the stage (boss_rush_battles order) */
    float time;                 /* 36: ChallengeTotalTime of the stages before */
    int score;                  /* 36: ChallengeTotalScore */
} TimeAttack;

static inline int time_attack_number(int number) { return number >= TIME_ATTACK_FIRST && number <= TIME_ATTACK_CHAIN; }

static inline void time_attack_begin(TimeAttack *t, int number) {
    memset(t, 0, sizeof(*t));
    if (!time_attack_number(number)) return;
    t->active = 1;
    t->number = number;
    t->index = number == TIME_ATTACK_CHAIN ? 0 : number - TIME_ATTACK_FIRST;
}

static inline void time_attack_end(TimeAttack *t) { memset(t, 0, sizeof(*t)); }

static inline const BossRushBattle *time_attack_stage(const TimeAttack *t) {
    return &boss_rush_battles[t->index >= 0 && t->index < TIME_ATTACK_STAGES ? t->index : 0];
}

/* The story map's rules (no MN9MapInfo_Challenge: default health, abilities and health stock). */
static inline void time_attack_rules(ChallengeRules *r, int number) {
    memset(r, 0, sizeof(*r));
    r->limit_time = 99999.0f;
    r->starting_health = PLAYER_MAX_HEALTH;
    r->lives = 1;
    r->flags = CHALLENGE_CAN_SHOOT | CHALLENGE_CAN_WALK | CHALLENGE_CAN_ROTATE | CHALLENGE_CAN_DASH | CHALLENGE_CAN_JUMP |
               CHALLENGE_CAN_JUMP_DOWN | CHALLENGE_HEALTH_STOCK;
    r->clear = CHALLENGE_CLEAR_STAGE;
    r->fail = CHALLENGE_FAIL_NONE;
    r->forms = 0x1ffu;  /* SPW_No9 and SPW_No1..8 */
    r->result_type = number == TIME_ATTACK_CHAIN ? CHALLENGE_RESULT_BOTH : CHALLENGE_RESULT_TIME;
}

/* The stage starts (or restarts): the challenge with its rules, 36's clock carried over. */
static inline void time_attack_start(const TimeAttack *t, Challenge *c) {
    memset(c, 0, sizeof(*c));
    time_attack_rules(&c->rules, t->number);
    challenge_begin(c, t->number);
    c->time = t->time;
}

/* The stage is cleared (24-35: ClearedChallenge after EffectClear; 36: its result closed). stage_score: the
   result's score. Returns 1 when 36 goes on to its next stage (the caller loads it), 0 when the challenge is
   cleared (the caller records it). */
static inline int time_attack_stage_clear(TimeAttack *t, Challenge *c, int stage_score) {
    t->time = c->time;
    if (t->number == TIME_ATTACK_CHAIN) {
        t->score += stage_score > 0 ? stage_score : 0;
        if (++t->index < TIME_ATTACK_STAGES) return 1;
        t->index = TIME_ATTACK_STAGES - 1;
        c->score = t->score;
    }
    challenge_finish(c, CHALLENGE_CLEARED, 0);
    return 0;
}

#endif
