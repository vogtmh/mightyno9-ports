#ifndef MN9_TUTORIAL_INTRO_H
#define MN9_TUTORIAL_INTRO_H
/* The City's (Map10_Tutorial_Persistent00) own script after the shared stage start (src/stage_start.h): its
   'EffectStart PlayerStart' starts SubSeq_TutStartDemo: after 1.5 s the camera blends to StartDemoCamera (0.5 s)
   while it dollies (InterpData_11, 1 s); then Beck walks to Note_59 and MS0000..MS0003 play. Every message end sets
   NPC01's bKismetNextFlag (Npc01_Tut_Demo1.DemoActionTbl); "Yes, sir!" plays PlWin, PlWinReturn, Stay. At its end
   the camera returns (ReturnBlendTime) and control is handed back. */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "message_window.h"
#include "player.h"
#include "stage_start.h"
#include "viewer.h"

#define INTRO_DEMO_DELAY 1.5f     /* SeqAct_Delay_14 */
#define INTRO_CAMERA_BLEND 0.5f   /* MN9SeqActCamInterpToCamActor_4.BlendTime */
#define INTRO_DOLLY_TIME 1.0f     /* InterpData_11 */
#define INTRO_CAMERA_RETURN 1.0f  /* MN9SeqActCamInterpToCamActor.ReturnBlendTime (class default) */
#define INTRO_MESSAGE_DELAY 2.0f  /* SeqAct_Delay_0 between MS0000 and MS0001 */
#define INTRO_BECK_BLEND 0.15f
#define INTRO_NOTE59_Y 3610.0f    /* SeqAct_AIMoveToActor destination Note_59 */
#define INTRO_FOV_SCALE 0.95263f  /* StartDemoCamera's FOVAngle 45 through the viewer's 47 degrees: tan(22.5)/tan(23.5) */
#define INTRO_NPC_BLEND 0.1f      /* MN9DemoPawn.InitBlendTime: AnimNodeBlendByProperty.BlendTime default */
#define INTRO_NPC_RADIUS 512.0f
#define INTRO_PAGES 5
#define INTRO_MESSAGES 4

/* MN9Npc01Pawn_0 Location (144, 3920, 80) - CollisionHeight 80 (MeshOriginPoint MOP_Bottom) + mesh Translation.Z -2. */
static const float intro_professor_pos[3] = {144.0f, 3920.0f, -2.0f};
/* StartDemoCamera (CameraActor_0, rotation 0) and InterpData_11's relative move (two CurveAuto keys, flat tangents). */
static const float intro_camera_pos[3] = {-2259.11f, 3792.0f, 304.0f}, intro_camera_dolly[3] = {1088.0f, -16.0f, -160.0f};

/* TutorialStage.int MS0000..MS0003 (MS0002 has two pages), all EWindowType_Caption. */
static const MessagePage intro_pages[INTRO_PAGES] = {
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "Professor!", "me01_1"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CAPTION, "Dr. White",
     "Ah, Beck! And functioning normally, it would appear.\nWhat on earth has happened?! It's chaos everywhere!",
     "me01_2"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CAPTION, "Dr. White",
     "Well well, we won't figure it out here. We must make\nfor the laboratory, and quickly!", "me01_3"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CAPTION, "Dr. White",
     "Beck, you forge ahead and clear a secure path.\nI'll follow and monitor your progress.", "me01_4"},
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "Yes, sir!", "me01_5"}};
/* First page and page count of MS0000..MS0003. */
static const int intro_messages[INTRO_MESSAGES][2] = {{0, 1}, {1, 1}, {2, 2}, {4, 1}};

/* Dr. White: MN9Npc01Pawn demo states and the Npc01_AnimTree AnimActionState children they select. */
enum { NPC_STAY, NPC_REVERSAL, NPC_OPST_TO_START, NPC_THINK, NPC_OPST };
enum { NPC_CLIP_STAY, NPC_CLIP_REV_BEFORE, NPC_CLIP_REV_BEHIND, NPC_CLIP_OPST_START, NPC_CLIP_OPST, NPC_CLIP_THINK,
       NPC_CLIPS };
static const char *const intro_npc_clip_names[NPC_CLIPS] = {"Npc01_Stay", "Npc01_ReversalBefore", "Npc01_ReversalBehind",
                                                           "Npc01_TalkStartOpSt", "Npc01_TalkingOpSt", "Npc01_Think"};
/* Npc01_Tut_Demo1.DemoActionTbl: state, bKismetEnable, AnimBlendTime when bChangeAnimBlendTime (else -1). */
static const struct { int state, kismet; float blend; } intro_npc_actions[] = {
    {NPC_STAY, 1, -1}, {NPC_REVERSAL, 0, -1}, {NPC_OPST_TO_START, 1, -1}, {NPC_THINK, 1, 0.5f},
    {NPC_OPST, 1, 0.5f}, {NPC_STAY, 1, 0.2f}, {NPC_REVERSAL, 1, -1}};
#define INTRO_NPC_ACTIONS ((int)(sizeof(intro_npc_actions) / sizeof(intro_npc_actions[0])))

typedef struct {
    const Character *c;
    int clips[NPC_CLIPS];
    int action;       /* DemoActionTbl index; -1 = DemoIdling */
    int state, flag;  /* NPC_*, bKismetNextFlag */
    int facing;       /* DirLR: +1 towards +Y */
    int behind;       /* DemoReversal: ReversalBehind is playing */
    int next_clip;    /* MN9AnimBlendByFlow: the loop after the start clip, -1 = none */
    AnimLayer from, to;
    float blend, blend_time;
} IntroNpc;

enum { INTRO_BECK_WIN, INTRO_BECK_WIN_RETURN, INTRO_BECK_STAY, INTRO_BECK_CLIPS };

typedef struct {
    int active, finished;
    float demo_t, end_t;     /* since SubSeq_TutStartDemo / since control returned; < 0 = not yet */
    const AudioBank *bank;
    int message;             /* MS0000.. index, -1 = none yet */
    MessagePlayer msg;
    float gap;               /* SeqAct_Delay_0 running */
    int walking;             /* AIMoveToActor Note_59 */
    float win_t;             /* PlayerDemoAnim time, < 0 = not playing */
    int beck_clips[INTRO_BECK_CLIPS];
    IntroNpc npc;
} TutorialIntro;

static inline float intro_clip_length(const Character *c, int clip) {
    return c && clip >= 0 ? character_clip_length(c, clip) : 0.0f;
}

static inline void intro_npc_play(IntroNpc *n, int clip, int loop, int next, float blend_time) {
    n->from = n->to;
    n->to = (AnimLayer){n->clips[clip], 0.0f, loop};
    n->next_clip = next >= 0 ? n->clips[next] : -1;
    n->blend_time = blend_time;
    n->blend = blend_time > 0.0f && n->from.clip >= 0 ? 0.0f : 1.0f;
}

static inline float intro_npc_action_blend(const IntroNpc *n) {
    return n->action >= 0 && intro_npc_actions[n->action].blend >= 0.0f ? intro_npc_actions[n->action].blend
                                                                         : INTRO_NPC_BLEND;
}

static inline void intro_npc_enter(IntroNpc *n, int state) {
    const float blend = intro_npc_action_blend(n);
    n->state = state;
    n->behind = 0;
    switch (state) {
    case NPC_REVERSAL: intro_npc_play(n, NPC_CLIP_REV_BEFORE, 0, -1, blend); break;
    case NPC_OPST_TO_START: intro_npc_play(n, NPC_CLIP_OPST_START, 0, NPC_CLIP_OPST, blend); break;
    case NPC_THINK: intro_npc_play(n, NPC_CLIP_THINK, 1, -1, blend); break;
    case NPC_OPST: intro_npc_play(n, NPC_CLIP_OPST, 1, -1, blend); break;
    default: intro_npc_play(n, NPC_CLIP_STAY, 1, -1, blend); break;
    }
}

/* MN9Npc01Pawn.GotoNextDemoState */
static inline void intro_npc_next(IntroNpc *n) {
    n->flag = 0;
    if (n->action + 1 >= INTRO_NPC_ACTIONS) return;
    n->action++;
    intro_npc_enter(n, intro_npc_actions[n->action].state);
}

/* skipped: MN9Npc01Pawn.DemoSkip (Stay, facing +Y), used when the opening does not play. */
static inline void intro_npc_init(IntroNpc *n, const Character *c, int skipped) {
    memset(n, 0, sizeof(*n));
    n->c = c;
    for (int k = 0; k < NPC_CLIPS; k++) n->clips[k] = c ? character_clip(c, intro_npc_clip_names[k]) : -1;
    n->from = n->to = (AnimLayer){n->clips[NPC_CLIP_STAY], 0.0f, 1};
    n->blend = 1.0f;
    n->facing = 1;
    n->next_clip = -1;
    n->state = NPC_STAY;
    n->action = skipped ? INTRO_NPC_ACTIONS - 1 : -1;
    n->flag = !skipped;  /* Npc01_Tut_Demo1.bKismetNextFlag: DemoIdling moves on at once */
}

static inline void intro_npc_update(IntroNpc *n, float dt) {
    n->from.time += dt;
    n->to.time += dt;
    if (n->blend < 1.0f) n->blend = fminf(1.0f, n->blend + dt / n->blend_time);
    const float len = intro_clip_length(n->c, n->to.clip);
    if (!n->to.loop && n->to.time >= len) {
        if (n->state == NPC_REVERSAL && !n->behind) {
            /* DemoReversal: AnimActionBlend.BlendTime = 0, DirLR = !DirLR, SetFaceLR, ReversalBehind. */
            n->facing = -n->facing;
            intro_npc_play(n, NPC_CLIP_REV_BEHIND, 0, -1, 0.0f);
            n->behind = 1;
        } else if (n->state == NPC_REVERSAL) {
            intro_npc_enter(n, NPC_STAY);  /* GotoState(StateNameTbl[0]) keeps DemoActionId */
        } else if (n->next_clip >= 0) {
            n->to = (AnimLayer){n->next_clip, n->to.time - len, 1};
            n->next_clip = -1;
            n->blend = 1.0f;
        } else {
            n->to.time = len;
        }
    }
    if (n->action < 0) {
        if (n->flag) intro_npc_next(n);
    } else if (n->state != NPC_REVERSAL && (!intro_npc_actions[n->action].kismet || n->flag)) {
        /* DemoWaitState / DemoAnimWaitState: GotoNextDemoStateCheck once the action Time (0.001 s) ran out. */
        intro_npc_next(n);
    }
}

static inline void tutorial_intro_init(TutorialIntro *s, const AudioBank *bank, const Character *beck,
                                       const Character *professor, int enabled) {
    static const char *const beck_names[INTRO_BECK_CLIPS] = {"Pl01_Win", "Pl01_WinReturn", "Pl01_Stay"};
    memset(s, 0, sizeof(*s));
    s->active = enabled;
    s->demo_t = s->end_t = s->win_t = -1.0f;
    s->message = -1;
    s->bank = bank;
    message_init(&s->msg, bank);
    for (int k = 0; k < INTRO_BECK_CLIPS; k++) s->beck_clips[k] = beck ? character_clip(beck, beck_names[k]) : -1;
    intro_npc_init(&s->npc, professor, !enabled);
}

static inline int tutorial_intro_locks_input(const TutorialIntro *s) { return s->active && !s->finished; }

/* Input lock of the shared stage start plus the City's demo after it. */
static inline int intro_locks_input(const StageStart *start, const TutorialIntro *city) {
    return stage_start_locks_input(start) || tutorial_intro_locks_input(city);
}

/* Skip straight to gameplay: camera back at the play view, Dr. White idling, Beck controllable. */
static inline void tutorial_intro_skip(TutorialIntro *s) {
    if (!tutorial_intro_locks_input(s)) return;
    s->finished = 1;
    s->walking = 0;
    message_stop(&s->msg);
    s->win_t = -1.0f;
    s->gap = 0.0f;
    s->demo_t = INTRO_DEMO_DELAY + INTRO_DOLLY_TIME;
    s->end_t = INTRO_CAMERA_RETURN;                      /* the camera is already back at the gameplay view */
    intro_npc_init(&s->npc, s->npc.c, 1);               /* MN9Npc01Pawn.DemoSkip: final Stay, facing +Y */
}

static inline void intro_play(AudioMixer *mixer, int cue) {
    if (mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

static inline void intro_start_message(TutorialIntro *s, int k, AudioMixer *mixer) {
    s->message = k;
    message_open(&s->msg, mixer, intro_pages, intro_messages[k][0], intro_messages[k][1]);
    /* MS0002 EndMessage opens MS0003 and starts SeqAct_PlayerDemoAnim_0. */
    if (k == INTRO_MESSAGES - 1) s->win_t = 0.0f;
}

/* 'MS0002 EndPage0' and every EndMessage set NPC01's bKismetNextFlag; EndMessage opens the next message. */
static inline void intro_message_events(TutorialIntro *s, AudioMixer *mixer) {
    if (s->message == 2 && s->msg.end_page == intro_messages[2][0]) s->npc.flag = 1;
    if (!s->msg.ended) return;
    s->npc.flag = 1;
    if (s->message == 0) {
        s->gap = INTRO_MESSAGE_DELAY;
    } else if (s->message + 1 < INTRO_MESSAGES) {
        intro_start_message(s, s->message + 1, mixer);
    } else {
        s->finished = 1;
        s->walking = 0;
        s->end_t = 0.0f;
    }
}

/* Call once per simulated frame after stage_start_update and before player_update. */
static inline void tutorial_intro_update(TutorialIntro *s, const StageStart *start, AudioMixer *mixer, const Player *p,
                                         float dt) {
    intro_npc_update(&s->npc, dt);
    if (!s->active) return;
    if (s->demo_t >= 0.0f) s->demo_t += dt;
    else if (start->since_player >= 0.0f) s->demo_t = start->since_player;  /* 'EffectStart PlayerStart' */
    if (s->end_t >= 0.0f) s->end_t += dt;
    if (s->demo_t < 0.0f || s->finished) return;
    if (s->message < 0 && s->demo_t >= INTRO_DEMO_DELAY + INTRO_DOLLY_TIME) {
        s->walking = 1;
        intro_start_message(s, 0, mixer);
    }
    if (s->walking && p->y >= INTRO_NOTE59_Y - 4.0f) s->walking = 0;
    if (s->win_t >= 0.0f) s->win_t += dt;
    if (s->message < 0) return;
    if (s->gap > 0.0f) {
        if ((s->gap -= dt) <= 0.0f) intro_start_message(s, 1, mixer);
        return;
    }
    message_update(&s->msg, mixer, dt);
    intro_message_events(s, mixer);
}

/* Replaces the player's input while the scripts own Beck. */
static inline void tutorial_intro_input(const TutorialIntro *s, PlayerInput *in) {
    if (!tutorial_intro_locks_input(s)) return;
    memset(in, 0, sizeof(*in));
    if (s->walking) in->move = 1.0f;
}

/* Beck's win pose while the demo animates him; 0 = not now. */
static inline int tutorial_intro_beck_pose(const TutorialIntro *s, const Character *c, const Player *p, AnimLayer *from,
                                           AnimLayer *to, float *blend) {
    if (!s->active || !c) return 0;
    const int *k = s->beck_clips;
    if (s->finished || s->win_t < 0.0f || k[INTRO_BECK_WIN] < 0 || k[INTRO_BECK_WIN_RETURN] < 0 || k[INTRO_BECK_STAY] < 0)
        return 0;
    /* SeqAct_PlayerDemoAnim sets the next animation on the same node: no blend between them. */
    const float u = s->win_t, l1 = character_clip_length(c, k[INTRO_BECK_WIN]);
    const float l2 = character_clip_length(c, k[INTRO_BECK_WIN_RETURN]);
    *to = u < l1 ? (AnimLayer){k[INTRO_BECK_WIN], u, 0}
        : u < l1 + l2 ? (AnimLayer){k[INTRO_BECK_WIN_RETURN], u - l1, 0}
                      : (AnimLayer){k[INTRO_BECK_STAY], u - l1 - l2, 1};
    *from = p->to;
    *blend = fminf(1.0f, u / INTRO_BECK_BLEND);
    return 1;
}

/* cam holds the gameplay camera; blends it to StartDemoCamera and back. */
static inline void tutorial_intro_camera(const TutorialIntro *s, float plane_x, Camera *cam) {
    if (!s->active || s->demo_t < INTRO_DEMO_DELAY) return;
    float a = fminf(1.0f, (s->demo_t - INTRO_DEMO_DELAY) / INTRO_CAMERA_BLEND);
    if (s->finished && (a = 1.0f - s->end_t / INTRO_CAMERA_RETURN) <= 0.0f) return;
    const float u = fminf(1.0f, (s->demo_t - INTRO_DEMO_DELAY) / INTRO_DOLLY_TIME), h = u * u * (3.0f - 2.0f * u);
    float target[3];
    for (int i = 0; i < 3; i++) target[i] = intro_camera_pos[i] + intro_camera_dolly[i] * h;
    target[0] = plane_x + (target[0] - plane_x) * INTRO_FOV_SCALE;
    for (int i = 0; i < 3; i++) cam->pos[i] += (target[i] - cam->pos[i]) * a;
    cam->pitch *= 1.0f - a;
    cam->yaw = 0.0f;
}

/* The dialogue window while one is on screen, else NULL. */
static inline const MessagePlayer *tutorial_intro_message(const TutorialIntro *s) {
    return s->active && message_active(&s->msg) ? &s->msg : NULL;
}

/* Dr. White's pose and model matrix. MN9Pawn.UpdateRotation turns him to yaw 16384 / 49152 and Npc01_AnimTree
   mirrors the skeleton for -Y (AnimNodeMirror on CurrentYawLR): together a mirror along Y, as for Beck. */
static inline int tutorial_intro_npc_pose(const TutorialIntro *s, AnimLayer *from, AnimLayer *to, float *blend,
                                          float model[12]) {
    const IntroNpc *n = &s->npc;
    if (n->to.clip < 0) return 0;
    *to = n->to;
    *from = n->from.clip >= 0 ? n->from : n->to;
    *blend = n->blend;
    const float f = (float)n->facing;
    const float m[12] = {1, 0, 0, 0, f, 0, 0, 0, 1, intro_professor_pos[0], intro_professor_pos[1], intro_professor_pos[2]};
    memcpy(model, m, sizeof(m));
    return 1;
}

static inline int tutorial_intro_npc_mirrored(const TutorialIntro *s) { return s->npc.facing < 0; }

#endif
