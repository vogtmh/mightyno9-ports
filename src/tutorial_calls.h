#ifndef MN9_TUTORIAL_CALLS_H
#define MN9_TUTORIAL_CALLS_H
/* Dialogue played while Beck keeps control (sublevel Main_Sequences):
   - Map10_TUT04 Trigger_4 Touch -> PlayerType Beck -> CheckPassRestartId 3 No -> GameMode -> MS0012 (Event:0107,
     Dr. Sanda's call);
   - Map10_TUT05 Trigger_2 Touch -> PlayerType Beck -> CheckPassRestartId 5 No -> GameMode -> MS0013 (Event:0108).
   Both SeqEvent_Touch keep the default MaxTriggerCount 1: once per stage. */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "message_window.h"
#include "player.h"

#define CALLS 2
#define CALL_PAGES 7
#define CALL_PLAYER_RADIUS 34.0f
#define CALL_PLAYER_HALF 64.0f

/* TutorialStage.int MS0012 and MS0013; Dr. Sanda = ECharaType_NPC CharaNo 3. */
static const MessagePage call_pages[CALL_PAGES] = {
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White", "Dr. Sanda's calling...?\nSanda, what's the matter?",
     "me01_26"},
    {MSG_CHARA_NPC, 3, MSG_WINDOW_CONNECTION, "Dr. Sanda",
     "What's the matter?! What the bleedin' heck do\nyou THINK's the matter?! Are you okay, Will?", "me01_27"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White", "Oh, fine, fine, more or less. And yourself?", "me01_28"},
    {MSG_CHARA_NPC, 3, MSG_WINDOW_CONNECTION, "Dr. Sanda",
     "Less than fine... much less! These robots\ngone wild are tearin' the place apart!", "me01_29"},
    {MSG_CHARA_NPC, 3, MSG_WINDOW_CONNECTION, "Dr. Sanda",
     "I've sealed myself in the lab, but who knows\nhow long before they break through?!", "me01_30"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "Understood. We're already on our way. \nYou try to hold them off as best you can.", "me01_31"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "Beck, we've no time to waste.\nCalculate the fastest possible route to the lab.", "me01_32"}};

typedef struct {
    float y, z, radius, half;  /* Trigger Location (y, z), CylinderComponent radius / half-height */
    int first, count;          /* call_pages */
} CallTrigger;

static const CallTrigger call_triggers[CALLS] = {
    {34536.74f, -359.51f, 200.0f, 350.0f, 0, 6},  /* Map10_TUT04 Trigger_4, CylinderComponent_222 */
    {46514.87f, 771.70f, 200.0f, 250.0f, 6, 1},   /* Map10_TUT05 Trigger_2, CylinderComponent_2 */
};

typedef struct {
    int touched[CALLS];
    MessagePlayer msg;
} TutorialCalls;

static inline void tutorial_calls_init(TutorialCalls *c, const AudioBank *bank) {
    memset(c, 0, sizeof(*c));
    message_init(&c->msg, bank);
}

static inline int call_touching(const CallTrigger *g, const Player *p) {
    return fabsf(p->y - g->y) < g->radius + CALL_PLAYER_RADIUS &&
           fabsf(p->z + CALL_PLAYER_HALF - g->z) < g->half + CALL_PLAYER_HALF;
}

/* allowed: the Tutorial's scripts run and no cutscene holds Beck. */
static inline void tutorial_calls_update(TutorialCalls *c, AudioMixer *mixer, const Player *p, int allowed, float dt) {
    for (int i = 0; i < CALLS; i++) {
        const CallTrigger *g = &call_triggers[i];
        if (c->touched[i] || !allowed || p->dead_time > 0.0f || !call_touching(g, p)) continue;
        c->touched[i] = 1;
        message_open(&c->msg, mixer, call_pages, g->first, g->count);
    }
    message_update(&c->msg, mixer, dt);
}

static inline const MessagePlayer *tutorial_calls_message(const TutorialCalls *c) {
    return message_active(&c->msg) ? &c->msg : NULL;
}

#endif
