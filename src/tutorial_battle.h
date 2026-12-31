#ifndef MN9_TUTORIAL_BATTLE_H
#define MN9_TUTORIAL_BATTLE_H
/* The Tutorial's first forced battle (Map10_Tutorial_Persistent00 Main_Sequence, MN9HostPlayerTrigger_2 Host Player
   Touch, sequence TutorialForceBattle) and the dash lock around it:
   - StageStart (PlayerControl_Flag unset): bIgnoreDash 1. MN9PlayerController.IsEnableDash and
     MN9Pl01Controller.IsEnableSwoop test bIgnoreDash; ImplCheckAttack and IsEnableBackJump test bIgnoreAttack.
   - Touch: DynamicBlockingVolume_3 / _2 teleported to Note_64 / Note_63, Player no-op + PlayerDemo + HUD Out;
     SeqAct_Delay_5 (0.5 s) -> TutorialForceBattle: SeqAct_Delay_1 (0.5 s) -> Zk08_SendStartResorption at Note_88
     (MN9SeqAct_ActorFactoryForceBattle: StateForceBattle appear, bStartAction False); ActorAdded -> KismetSkip on,
     SeqAct_Delay_3 (2 s) -> MS0007 -> MS0008 -> MS0009 -> Zk08 op (bStartAction 1), Player op, PlayerWaiting, HUD In.
   - MN9Zk08Pawn.StartWeaken (SetType AT_SendStartResorption) -> MN9SeqEventStartResorption: ForceBattleDashMode
     (bIgnoreAttack 1, bIgnoreDash 0).
   - Its death -> TutorialForceBattle Out: MN9CameraLimits_40 bLimitLeft/Right 0, the walls destroyed,
     ForceBattle_Flag_0 + PlayerControl_Flag, bIgnoreAttack/bIgnoreDash 0, SeqAct_Delay_3 (1 s default) -> MS0011.
   The HelpInfo pop-ups follow its events (src/tutorial_help.h). */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "crate.h"
#include "enemy.h"
#include "message_window.h"
#include "player.h"

/* MN9HostPlayerTrigger_2: Location (0, 15879.89, 1158.69), CylinderComponent radius 111.875, half-height 1006.25. */
#define BATTLE_TRIGGER_Y 15879.89f
#define BATTLE_TRIGGER_Z 1158.69f
#define BATTLE_TRIGGER_RADIUS 111.875f
#define BATTLE_TRIGGER_HALF 1006.25f
#define BATTLE_PLAYER_RADIUS 34.0f
#define BATTLE_PLAYER_HALF 64.0f
#define BATTLE_DELAY_START 0.5f      /* SeqAct_Delay_5 */
#define BATTLE_DELAY_SPAWN 0.5f      /* TutorialForceBattle SeqAct_Delay_1 */
#define BATTLE_DELAY_MESSAGE 2.0f    /* TutorialForceBattle SeqAct_Delay_3 */
#define BATTLE_DELAY_AFTER 1.0f      /* Main_Sequence SeqAct_Delay_3 (Default__SeqAct_Delay.Duration) */
#define BATTLE_SKIP_FADE_OUT 0.3f    /* SubSeq_Skip_TutorialForceBattle SeqAct_NotifyStartFade_11 */
#define BATTLE_SKIP_FADE_IN 1.0f     /* SeqAct_NotifyStartFade_12 (Default__SeqAct_NotifyStartFade.FadeTime) */
#define BATTLE_SPAWN_TIME (BATTLE_DELAY_START + BATTLE_DELAY_SPAWN)
/* Note_88; Zk08 faces -Y (Default__MN9Zk08Pawn.MoveDirection -1). */
#define BATTLE_ZK08_Y 16828.0f
#define BATTLE_ZK08_Z 452.0f
/* tutorial_camera_zones[29] = MN9CameraLimits_40 (Location (512, 16312, 852), brush extent (1024, 850, 660)). */
#define BATTLE_CAMERA_ZONE 29
/* DynamicBlockingVolume_2 at Note_63 (y 15182) and _3 at Note_64 (y 17444): brush extent (1000, 250, 2500), z 640. */
static const float battle_walls[2][4] = {{14932.0f, -1860.0f, 15432.0f, 3140.0f}, {17194.0f, -1860.0f, 17694.0f, 3140.0f}};

enum { BATTLE_MS0007, BATTLE_MS0008, BATTLE_MS0009, BATTLE_MS0011, BATTLE_MESSAGES };
#define BATTLE_PAGES 7
/* TutorialStage.int MS0007..MS0009 (Event:0104) and MS0011 (Event:0106). */
static const MessagePage battle_pages[BATTLE_PAGES] = {
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "Uh oh...", "me01_18"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White", "A security bot...and it's out of control\nlike all the others.",
     "me01_19"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "Beck, there's no other way -- you'll need to fight your\nway through. You can handle this -- I know you can!",
     "me01_20"},
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "Professor, I... I'll do it!", "me01_21"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White", "...?!", "me01_23"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "Beck, did you just absorb the Xels of a weakened\nrobot and...my goodness...assimilate them?!", "me01_24"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "...Of course, I designed him with that capability,\nbut I hadn't thought it functional yet. Why now...?", "me01_25"}};
/* First page and page count of MS0007, MS0008, MS0009, MS0011. */
static const int battle_messages[BATTLE_MESSAGES][2] = {{0, 1}, {1, 2}, {3, 1}, {4, 3}};

enum { BATTLE_IDLE, BATTLE_INTRO, BATTLE_FIGHT, BATTLE_DONE };
/* This frame's moments (the HelpInfo remote events): control returned, StartResorption, TutorialForceBattle Out. */
enum { BATTLE_EV_CONTROL = 1, BATTLE_EV_RESORPTION = 2, BATTLE_EV_END = 4 };

typedef struct {
    int scripted;                    /* a normal run: StageStart's dash lock applies */
    int ignore_dash, ignore_attack;  /* MN9PlayerController bIgnoreDash / bIgnoreAttack */
    int state;
    float t;                         /* since the trigger was touched */
    int enemy;                       /* the spawned Zk08, -1 = none */
    int resorption;                  /* MN9SeqEventStartResorption seen */
    int skip;                        /* TutorialForceBattle_Skiip */
    float skip_t;
    float after_t;                   /* SeqAct_Delay before MS0011, < 0 = not running */
    int message;                     /* BATTLE_MS000x shown last, -1 = none */
    int events;                      /* BATTLE_EV_*, set by tutorial_battle_update / _events */
    MessagePlayer msg;
} TutorialBattle;

static inline void tutorial_battle_init(TutorialBattle *b, const AudioBank *bank, int scripted) {
    memset(b, 0, sizeof(*b));
    b->scripted = scripted;
    b->ignore_dash = scripted;
    b->enemy = b->message = -1;
    b->after_t = -1.0f;
    message_init(&b->msg, bank);
}

static inline int tutorial_battle_locks_input(const TutorialBattle *b) { return b->state == BATTLE_INTRO; }

/* KismetSkip is enabled by ActorAdded and disabled after MS0009. */
static inline int tutorial_battle_can_skip(const TutorialBattle *b) {
    return b->state == BATTLE_INTRO && !b->skip && b->t >= BATTLE_SPAWN_TIME;
}

static inline void tutorial_battle_skip(TutorialBattle *b, AudioMixer *mixer) {
    if (!tutorial_battle_can_skip(b)) return;
    b->skip = 1;
    b->skip_t = 0.0f;
    message_stop(&b->msg);
    if (mixer) audio_stop_sfx(mixer);
}

static inline int battle_touching(const Player *p) {
    const float cz = p->z + BATTLE_PLAYER_HALF;
    return fabsf(p->y - BATTLE_TRIGGER_Y) < BATTLE_TRIGGER_RADIUS + BATTLE_PLAYER_RADIUS &&
           fabsf(cz - BATTLE_TRIGGER_Z) < BATTLE_TRIGGER_HALF + BATTLE_PLAYER_HALF;
}

static inline void battle_start_message(TutorialBattle *b, int k, AudioMixer *mixer) {
    b->message = k;
    message_open(&b->msg, mixer, battle_pages, battle_messages[k][0], battle_messages[k][1]);
}

/* Zk08 op, Player op -> PlayerWaiting, HUD In. */
static inline void battle_release(TutorialBattle *b, Enemies *s) {
    b->state = BATTLE_FIGHT;
    b->events |= BATTLE_EV_CONTROL;
    if (b->enemy >= 0 && s->e[b->enemy].alive) s->e[b->enemy].hold = 0;
}

/* Once per simulated frame before player_update; p is the player as of the previous frame. */
static inline void tutorial_battle_update(TutorialBattle *b, AudioMixer *mixer, const Player *p, Enemies *s,
                                          Crates *crates, CollisionGrid *grid, int allowed, float dt) {
    b->events = 0;
    if (b->state == BATTLE_IDLE && allowed && p->dead_time <= 0.0f && battle_touching(p)) {
        b->state = BATTLE_INTRO;
        b->t = 0.0f;
        crates_set_walls(crates, grid, battle_walls, 2);
    }
    message_update(&b->msg, mixer, dt);
    if (b->state == BATTLE_DONE && b->after_t >= 0.0f && (b->after_t += dt) >= BATTLE_DELAY_AFTER) {
        b->after_t = -1.0f;
        battle_start_message(b, BATTLE_MS0011, mixer);
    }
    if (b->state != BATTLE_INTRO) return;
    const float prev = b->t;
    b->t += dt;
    if (prev < BATTLE_SPAWN_TIME && b->t >= BATTLE_SPAWN_TIME)
        b->enemy = enemies_spawn(s, ENEMY_ZK08, BATTLE_ZK08_Y, BATTLE_ZK08_Z, -1, 1);
    if (b->skip) {
        if ((b->skip_t += dt) >= BATTLE_SKIP_FADE_OUT + BATTLE_SKIP_FADE_IN) battle_release(b, s);
        return;
    }
    if (prev < BATTLE_SPAWN_TIME + BATTLE_DELAY_MESSAGE && b->t >= BATTLE_SPAWN_TIME + BATTLE_DELAY_MESSAGE)
        battle_start_message(b, BATTLE_MS0007, mixer);
    if (!b->msg.ended) return;
    if (b->message == BATTLE_MS0007) battle_start_message(b, BATTLE_MS0008, mixer);
    else if (b->message == BATTLE_MS0008) battle_start_message(b, BATTLE_MS0009, mixer);
    else if (b->message == BATTLE_MS0009) battle_release(b, s);
}

/* After enemies_update: StartResorption, the Zk08's death, and a restart (the battle is set up again). */
static inline void tutorial_battle_events(TutorialBattle *b, const Player *p, const Enemies *s, Crates *crates,
                                          CollisionGrid *grid) {
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_RESPAWN && (b->state == BATTLE_INTRO || b->state == BATTLE_FIGHT)) {
            message_stop(&b->msg);
            b->state = BATTLE_IDLE;
            b->enemy = b->message = -1;
            b->resorption = b->skip = 0;
            b->ignore_dash = b->scripted;
            b->ignore_attack = 0;
            crates_set_walls(crates, grid, NULL, 0);
            return;
        }
    if (b->enemy < 0) return;
    for (int i = 0; i < s->event_count; i++) {
        const EnemyEvent *e = &s->events[i];
        if (e->enemy != b->enemy) continue;
        if (e->type == EEV_WEAKEN && !b->resorption) {
            b->resorption = 1;
            b->ignore_attack = 1;
            b->ignore_dash = 0;
            b->events |= BATTLE_EV_RESORPTION;
        } else if (e->type == EEV_ABSORB || e->type == EEV_EXPLODE) {
            b->state = BATTLE_DONE;
            b->events |= BATTLE_EV_END;
            b->enemy = -1;
            b->ignore_attack = b->ignore_dash = 0;
            b->after_t = 0.0f;
            crates_set_walls(crates, grid, NULL, 0);
            return;
        }
    }
}

static inline void tutorial_battle_input(const TutorialBattle *b, PlayerInput *in) {
    if (tutorial_battle_locks_input(b)) {
        memset(in, 0, sizeof(*in));
        return;
    }
    if (b->ignore_dash) in->dash_pressed = in->dash_held = 0;
    if (b->ignore_attack) in->shoot_pressed = in->shoot_held = 0;
}

/* Camera zones whose left/right limits Kismet has switched off. */
static inline uint64_t tutorial_battle_unlimited(const TutorialBattle *b) {
    return b->state == BATTLE_DONE ? 1ull << BATTLE_CAMERA_ZONE : 0;
}

static inline int tutorial_battle_hud_hidden(const TutorialBattle *b) { return b->state == BATTLE_INTRO; }

static inline float tutorial_battle_fade(const TutorialBattle *b) {
    if (b->state != BATTLE_INTRO || !b->skip) return 0.0f;
    if (b->skip_t < BATTLE_SKIP_FADE_OUT) return b->skip_t / BATTLE_SKIP_FADE_OUT;
    return fmaxf(0.0f, 1.0f - (b->skip_t - BATTLE_SKIP_FADE_OUT) / BATTLE_SKIP_FADE_IN);
}

static inline const MessagePlayer *tutorial_battle_message(const TutorialBattle *b) {
    return message_active(&b->msg) ? &b->msg : NULL;
}

#endif
