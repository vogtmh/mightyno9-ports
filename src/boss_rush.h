#ifndef MN9_BOSS_RUSH_H
#define MN9_BOSS_RUSH_H
/* EX Mode Boss Rush (BossRush_Persistent00, MN9GameInfo_BossRush): the twelve bosses in a row, timed. The original
   streams each stage's boss room package (<Stage>_BsRoom: the story boss room at its story coordinates) and starts
   Beck on the PlayerStart whose ExtraCost is the battle's StartSpot; the port loads that stage and starts there.
   Per battle (MN9GameInfo_BossRush states): ReadyBattle / StartBattle (BootStartEff: the stage's Ready / GO) ->
   PlayBattle (bActiveTimer: ProgressTime runs; the room's IsBossRush branch spawns the boss and SetBossReady at once,
   no BossBattleStartScene) -> the kill room (BossRush_TimeStop) -> NextBattle (RestartPlayerByBossRush: Health kept
   as its rate of HealthMax, Beck's health stocks kept, weapon energy refilled) or, after the last, GameSet (the time
   recorded). The Prison battle plays as Call (CharaType 1: MN9Pl02Controller, no health stocks). Dying ends the run
   (SubSequencePlayerDie: no RestNum in the port's rules, so GameOver): retry from the first boss or quit. */
#include <math.h>
#include <string.h>

#include "challenge.h"
#include "level.h"
#include "player.h"
#include "stage_select.h"

#define BOSS_RUSH_BOSSES 12

typedef struct {
    int stage, character;
    float start[2];  /* the PlayerStart (cylinder centre y, z) */
} BossRushBattle;

/* Default__MN9GameInfo_BossRush.BBD (BossNo 10, 1..8, 11, 12, 13) and BossRush_Persistent00's PlayerStart_N. */
static const BossRushBattle boss_rush_battles[BOSS_RUSH_BOSSES] = {
    {STAGE_CITY, PLAYER_BECK, {63486.2188f, 512}},
    {STAGE_OIL_PLATFORM, PLAYER_BECK, {78618.0547f, 835}},
    {STAGE_WATER_WORKS, PLAYER_BECK, {55242.2188f, -3261}},
    {STAGE_POWER_PLANT, PLAYER_BECK, {87298.2188f, 5852}},
    {STAGE_XEL_MINE, PLAYER_BECK, {43266.2188f, 626}},
    {STAGE_MILITARY_BASE, PLAYER_BECK, {96082.2188f, 54}},
    {STAGE_RADIO_TOWER, PLAYER_BECK, {3650.2192f, 68003}},
    {STAGE_HIGHWAY, PLAYER_BECK, {79826.2188f, 194}},
    {STAGE_CAPITOL, PLAYER_BECK, {84226.2188f, 1731}},
    {STAGE_PRISON, PLAYER_CALL, {34781.2188f, -4010}},
    {STAGE_ROBOT_FACTORY, PLAYER_BECK, {56470.2188f, 772}},
    {STAGE_COLOSSEUM, PLAYER_BECK, {52350.2188f, -1021}},
};

/* off; Ready / GO; the fight (clock running); the kill room; all twelve beaten; Beck fell. */
enum { BOSS_RUSH_OFF, BOSS_RUSH_READY, BOSS_RUSH_FIGHT, BOSS_RUSH_FINISH, BOSS_RUSH_CLEARED, BOSS_RUSH_FAILED };
/* What the result asks for (CHALLENGE_EV_* values). */
#define BOSS_RUSH_MAX_TIME 99999.0f  /* MaxTime */

typedef struct {
    int active, index, state, choice, new_record;
    float time, state_time;
    /* RestartPlayerByBossRush: what the next battle keeps (carry = a battle has been fought). */
    int carry, health;
} BossRush;

static inline const BossRushBattle *boss_rush_battle(const BossRush *r) {
    return &boss_rush_battles[r->index >= 0 && r->index < BOSS_RUSH_BOSSES ? r->index : 0];
}

/* InitGame: ProgressTime 0, the first battle; SetHalthStock fills both stocks (port: full overcharge, set in
   boss_rush_place where the character is known). */
static inline void boss_rush_begin(BossRush *r) {
    memset(r, 0, sizeof(*r));
    r->active = 1;
    r->state = BOSS_RUSH_READY;
}

static inline void boss_rush_end(BossRush *r) { memset(r, 0, sizeof(*r)); }

/* The battle's stage loaded and reset: Beck on its PlayerStart with what he keeps (Call had no stocks: 100%). */
static inline void boss_rush_place(BossRush *r, Player *p, const Level *level) {
    const BossRushBattle *b = boss_rush_battle(r);
    p->y = p->previous_y = b->start[0];
    p->z = p->previous_z = b->start[1] - 64.0f;  /* PlayerStart marks the cylinder centre */
    p->vy = p->vz = 0;
    p->facing = 1;
    player_settle(p, level);
    p->checkpoint[0] = p->y;
    p->checkpoint[1] = p->z;
    if (!r->carry) r->health = p->character == PLAYER_CALL ? PLAYER_MAX_HEALTH : PLAYER_BOOST_HEALTH;
    p->health = r->health > 0 && r->health <= PLAYER_BOOST_HEALTH ? r->health : PLAYER_MAX_HEALTH;
    r->state = BOSS_RUSH_READY;
    r->state_time = 0;
}

/* The boss is held (SetBossReady, no AI) until the GO. */
static inline int boss_rush_holding(const BossRush *r) { return r->active && r->state == BOSS_RUSH_READY; }

/* One frame. running: Beck is controllable (the stage's GO is over); defeated: the boss is beaten (its kill room or
   end scene started). Returns 1 the frame the fight starts (the caller lets the boss act and starts BGM_BOSS). */
static inline int boss_rush_update(BossRush *r, const Player *p, int running, int defeated, float dt) {
    if (!r->active) return 0;
    r->state_time += dt;
    if (r->state == BOSS_RUSH_READY && running) {
        r->state = BOSS_RUSH_FIGHT;
        r->state_time = 0;
        return 1;
    }
    if (r->state != BOSS_RUSH_FIGHT) return 0;
    if (p->dead_time > 0 && !p->unlimited_life) {
        r->state = BOSS_RUSH_FAILED;
        r->state_time = 0;
        r->choice = 0;
        return 0;
    }
    if (defeated) {
        r->state = BOSS_RUSH_FINISH;
        r->state_time = 0;
        return 0;
    }
    r->time = fminf(BOSS_RUSH_MAX_TIME, r->time + dt);
    return 0;
}

/* Keeps a fallen Beck gone behind the result (no respawn at the checkpoint). */
static inline void boss_rush_hold_player(const BossRush *r, Player *p) {
    if (r->active && r->state == BOSS_RUSH_FAILED && p->dead_time > 0.0f && p->dead_time < 2.0f) p->dead_time = 2.0f;
}

/* The battle's kill room is over: NextBattle. Returns 1 when another battle follows (the caller loads its stage),
   0 after the last (GameSet: CLEARED). */
static inline int boss_rush_next(BossRush *r, const Player *p) {
    /* HealthRate of HealthMax, never above the health he had */
    r->health = p->health > 0 ? p->health : 1;
    r->carry = 1;
    if (++r->index < BOSS_RUSH_BOSSES) {
        r->state = BOSS_RUSH_READY;
        r->state_time = 0;
        return 1;
    }
    r->index = BOSS_RUSH_BOSSES - 1;
    r->state = BOSS_RUSH_CLEARED;
    r->state_time = 0;
    return 0;
}

/* GameSet: BossRushSetElapsedTime; 1 for a new best time. */
static inline int boss_rush_record(ChallengeRecords *records, float time) {
    if (time < 0.01f) time = 0.01f;
    if (records->boss_rush_best > 0 && records->boss_rush_best <= time) return 0;
    records->boss_rush_best = time;
    return 1;
}

/* The result: a clear continues once read; a failure chooses Retry (from the first boss) / Quit. */
static inline int boss_rush_result_update(BossRush *r, int move, int confirm, int cancel) {
    if (r->state == BOSS_RUSH_CLEARED)
        return (confirm && r->state_time > 1.5f) || r->state_time > 8.0f ? CHALLENGE_EV_QUIT : CHALLENGE_EV_NONE;
    if (r->state != BOSS_RUSH_FAILED || r->state_time < 1.0f) return CHALLENGE_EV_NONE;
    if (move) r->choice = !r->choice;
    if (cancel) return CHALLENGE_EV_QUIT;
    if (confirm) return r->choice ? CHALLENGE_EV_QUIT : CHALLENGE_EV_RETRY;
    return CHALLENGE_EV_NONE;
}

#endif
