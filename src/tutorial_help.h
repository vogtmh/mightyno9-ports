#ifndef MN9_TUTORIAL_HELP_H
#define MN9_TUTORIAL_HELP_H
/* When the Tutorial opens its help pop-ups (Main_Sequence SubSeq_HelpInfoMessage):
   - HelpInfo_StageStart after SubSeq_TutStartDemo (the in-level intro) finishes;
   - Trigger_14 / Trigger_15 Touch (MaxTriggerCount 0): CollisionJumpThrough / DownDash on Range_In, info.Close on
     Range_Out;
   - Trigger_8 / Trigger_13 / Trigger_7: while Beck is inside, SeqAct_GetState (PlayerController) every
     SeqAct_Delay 0.01 s picks the 'On' entry while PlayerLedgeHanging / PlayerLadderHanging, else the 'Off' entry;
     FirstTouch opens one, later only a change opens the other (and closes the first); Range_Out closes both.
     HelpInfo_HoldCliff00 also closes both and stops polling once PlayerLedgeRolling;
   - TutorialForceBattle: Open_HelpInfo_ForcedBattle0000 when Beck gets control, Open_HelpInfo_ForcedBattle0001 at
     StartResorption, HelpInfo_ForcedBattle0002 when it ends. Their Close / info.Close actions have no movie
     variable linked, so they do nothing;
   - MN9PlayerController.PlayerDied -> EndAllCokInfo. */
#include <math.h>
#include <string.h>

#include "help_info.h"
#include "player.h"
#include "tutorial_battle.h"

typedef struct {
    float y, z, radius, half;
    int on, off;      /* entries; on < 0 = a plain Range_In / Range_Out pair */
    int state;        /* HELP_POLL_* the 'On' entry follows */
    int stop_rolling; /* HelpInfo_HoldCliff00: PlayerLedgeRolling closes both and stops */
} HelpTrigger;

enum { HELP_POLL_NONE, HELP_POLL_LEDGE, HELP_POLL_LADDER };
#define HELP_TRIGGERS 5
/* Trigger Location (y, z) and CylinderComponent (radius, half-height). */
static const HelpTrigger help_triggers[HELP_TRIGGERS] = {
    {7829.44f, 185.70f, 443.125f, 184.375f, HELP_HOLD_ON_CLIFF00, HELP_HOLD_OFF_CLIFF, HELP_POLL_LEDGE, 1},  /* Trigger_8 */
    {38449.41f, -412.36f, 229.0625f, 657.8125f, HELP_GRASP_ON_LADDER, HELP_GRASP_OFF_LADDER, HELP_POLL_LADDER, 0},  /* Trigger_7 */
    {47384.66f, 804.13f, 132.1875f, 315.625f, -1, HELP_DOWN_DASH, HELP_POLL_NONE, 0},                /* Trigger_15 */
    {52116.54f, 437.22f, 230.625f, 315.625f, -1, HELP_COLLISION_JUMP_THROUGH, HELP_POLL_NONE, 0},    /* Trigger_14 */
    {57201.04f, -182.23f, 230.625f, 359.375f, HELP_HOLD_ON_CLIFF01, HELP_HOLD_OFF_CLIFF, HELP_POLL_LEDGE, 0},  /* Trigger_13 */
};
#define HELP_PLAYER_RADIUS 34.0f
#define HELP_PLAYER_HALF 64.0f

typedef struct {
    HelpPopups popups;
    int inside[HELP_TRIGGERS], polling[HELP_TRIGGERS], first_touch[HELP_TRIGGERS], shown_on[HELP_TRIGGERS];
    int stage_start;
} TutorialHelp;

static inline void tutorial_help_init(TutorialHelp *t, const HelpAssets *a) {
    memset(t, 0, sizeof(*t));
    help_popups_init(&t->popups, a);
}

static inline int help_touching(const HelpTrigger *g, const Player *p) {
    return fabsf(p->y - g->y) < g->radius + HELP_PLAYER_RADIUS &&
           fabsf(p->z + HELP_PLAYER_HALF - g->z) < g->half + HELP_PLAYER_HALF;
}

/* One polling step of a state trigger (SeqAct_GetState -> SeqCond_CompareString -> CheckValue). */
static inline void help_poll(TutorialHelp *t, int i, const Player *p) {
    const HelpTrigger *g = &help_triggers[i];
    if (g->stop_rolling && (p->hang == HANG_CLIMB || p->hang == HANG_ROLL)) {
        help_close(&t->popups, g->on);
        help_close(&t->popups, g->off);
        t->polling[i] = 0;
        return;
    }
    const int check = g->state == HELP_POLL_LEDGE ? p->hang == HANG_HOLD : p->ladder >= 0;
    if (t->first_touch[i] && t->shown_on[i] == check) return;
    t->first_touch[i] = 1;
    help_open(&t->popups, check ? g->on : g->off);
    help_close(&t->popups, check ? g->off : g->on);
    t->shown_on[i] = check;
}

/* After the player, enemies and the battle have updated. allowed: the Tutorial's scripts run (not in the city). */
static inline void tutorial_help_update(TutorialHelp *t, const Player *p, int intro_done, int battle_events,
                                        int allowed, float dt) {
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_DEATH) help_close_all(&t->popups);
    if (allowed && intro_done && !t->stage_start) {
        t->stage_start = 1;
        help_open(&t->popups, HELP_STAGE_START);
    }
    if (battle_events & BATTLE_EV_CONTROL) help_open(&t->popups, HELP_FORCED_BATTLE0000);
    if (battle_events & BATTLE_EV_RESORPTION) help_open(&t->popups, HELP_FORCED_BATTLE0001);
    if (battle_events & BATTLE_EV_END) help_open(&t->popups, HELP_FORCED_BATTLE0002);
    for (int i = 0; i < HELP_TRIGGERS; i++) {
        const HelpTrigger *g = &help_triggers[i];
        const int touching = allowed && help_touching(g, p);
        if (touching && !t->inside[i]) {
            if (g->on < 0) help_open(&t->popups, g->off);
            else t->polling[i] = 1;
        } else if (!touching && t->inside[i]) {
            if (g->on >= 0) {
                t->first_touch[i] = t->polling[i] = 0;
                help_close(&t->popups, g->on);
            }
            help_close(&t->popups, g->off);
        }
        t->inside[i] = touching;
        if (t->polling[i]) help_poll(t, i, p);
    }
    help_update(&t->popups, dt);
}

#endif
