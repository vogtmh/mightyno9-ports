#ifndef MN9_TUTORIAL_MONITOR_H
#define MN9_TUTORIAL_MONITOR_H
/* The Tutorial's big-monitor news cutscene (Map10_Tutorial_Persistent00 Main_Sequence, Trigger_1 Touch):
   PlayerDemo + HUD Out, after SeqAct_Delay_16 (0.5 s) MN9SeqActCamInterpToCamActor_1 blends (1 s, EaseInOut) to
   Gm12_BigMonitor_Camera (CameraActor_2) while SeqAct_Interp_3 flies it to the monitor; then MS0004 (4 pages),
   MS0005 (7 pages) and MS0006 drive MN9ChangeMaterialParamActor_Gm12 (ChangeNum 0..5 = the material's TextureNum,
   zoom, panner, camera flashes) and the Mighty No. 6 capture; SeqAct_Interp_1 pulls back and the camera returns.
   The monitor material (M_Gm12) is ported from its compiled GLSL and uniform expressions (RefShaderCache). */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "message_window.h"
#include "player.h"
#include "tutorial_intro.h"
#include "viewer.h"

/* Trigger_1: Location (0, 12160, 1267.45), CylinderComponent radius 200, half-height 973.44. */
#define MONITOR_TRIGGER_Y 12160.0f
#define MONITOR_TRIGGER_Z 1267.45f
#define MONITOR_TRIGGER_RADIUS 200.0f
#define MONITOR_TRIGGER_HALF 973.44f
#define MONITOR_PLAYER_RADIUS 34.0f
#define MONITOR_PLAYER_HALF 64.0f
#define MONITOR_DELAY 0.5f          /* SeqAct_Delay_16 */
#define MONITOR_BLEND 1.0f          /* MN9SeqActCamInterpToCamActor_1.BlendTime, VTBlend_EaseInOut, BlendExp 2 */
#define MONITOR_RETURN 1.0f         /* ReturnBlendTime (class default) */
#define MONITOR_INTERP3 1.9f        /* InterpData_0 */
#define MONITOR_INTERP1 1.5f        /* InterpData_1 */
#define MONITOR_NOISE_DELAY 0.5f    /* SeqAct_Delay_1 */
#define MONITOR_FOV_SX 2.4142136f   /* CameraActor FOVAngle 45: 1/tan(22.5 deg) */
#define MONITOR_SKIP_FADE_OUT 0.3f  /* SubSeq_Skip_Gm12_BigMonitor_0 SeqAct_NotifyStartFade_0 */
#define MONITOR_SKIP_FADE_IN 1.0f   /* SeqAct_NotifyStartFade_9 (class default FadeTime) */
#define MONITOR_PAGES 12

/* CameraActor_2 and the two InterpTrackMoves (IMF_RelativeToInitial: offsets from each track's first key). */
static const float monitor_camera_pos[3] = {-2259.0f, 12160.0f, 864.0f};
typedef struct { float t, p[3], arrive[3], leave[3]; int linear; } MonitorKey;
static const MonitorKey monitor_interp3[4] = {
    {0.0f, {5248.004f, -0.04f, 287.998f}, {0, 0.0007f, 0}, {0, 0, 0}, 0},
    {0.8f, {9461.268f, -0.04f, 635.835f}, {3400.295f, -0.033f, 280.721f}, {3400.295f, -0.033f, 280.721f}, 0},
    {1.1f, {10140.395f, -0.04f, 691.902f}, {806.526f, 0, 66.585f}, {806.526f, 0, 66.585f}, 0},
    {1.9f, {10348.446f, -0.04f, 709.079f}, {0, 0.053f, 0}, {0, 0.053f, 0}, 1}};
static const MonitorKey monitor_interp1[2] = {
    {0.0f, {15744.013f, -0.114f, 863.993f}, {0, 0, 0}, {0, 0, 0}, 0},
    {1.5f, {10496.008f, -0.077f, 575.996f}, {0, 0, 0}, {0, 0, 0}, 1}};

enum { MONITOR_MS0004, MONITOR_MS0005, MONITOR_MS0006, MONITOR_MESSAGES };
/* TutorialStage.int MS0004..MS0006: EWindowType_Connection except Beck's caption. */
static const MessagePage monitor_pages[MONITOR_PAGES] = {
    {MSG_CHARA_OTHER, 1, MSG_WINDOW_CONNECTION, "News Anchor",
     "Once again, the President has declared\na country-wide state of emergency.", "me01_6"},
    {MSG_CHARA_OTHER, 1, MSG_WINDOW_CONNECTION, "News Anchor",
     "This, based on reports of haywire robots\nrampaging out of control in all 52 states.", "me01_7"},
    {MSG_CHARA_OTHER, 1, MSG_WINDOW_CONNECTION, "News Anchor",
     "I'm being told we have a comment from Gregory\nGraham, CEO of Cherry Dynamics.", "me01_8"},
    {MSG_CHARA_OTHER, 1, MSG_WINDOW_CONNECTION, "News Anchor",
     "CherryDyn, of course, being the world's leading\nrobot manufacturer. Let's go there now, live...", "me01_9"},
    {MSG_CHARA_NPC, 5, MSG_WINDOW_CONNECTION, "Mr. Graham",
     "My fellow Americans: In this time of crisis,\nwe at CherryDyn would just like to express...", "me01_10"},
    {MSG_CHARA_NPC, 5, MSG_WINDOW_CONNECTION, "Mr. Graham",
     "That this ISN'T OUR FAULT! It's that Dr.\nBlackwell! HE'S the one behind this! Blame him!", "me01_11"},
    {MSG_CHARA_NPC, 5, MSG_WINDOW_CONNECTION, "Mr. Graham",
     "*Ahem* We at CherryDyn are doing all we can to\nhelp fix the situation...but it's BLACKWELL's F--", "me01_12"},
    {MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi", "Hel-looo? Is this thing on?", "me01_13"},
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "Avi?!", "me01_14"},
    {MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi",
     "*Ahem* And now, let's go live to our eye in the sky,\nAvi, for today's Avi News traffic report!", "me01_15"},
    {MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi",
     "Thanks, Avi! As you can see we've got a few\naccidents eastbound on...well, everywhere.", "me01_16"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "Mighty No. 6?! What does he think he's doing?!\nUnless...could he be malfunctioning too?", "me01_17"}};
/* First page and page count of MS0004..MS0006. */
static const int monitor_messages[MONITOR_MESSAGES][2] = {{0, 4}, {4, 7}, {11, 1}};
#define MONITOR_FIRST_MS0005 4
#define MONITOR_LAST_MS0005 10

/* The live feed: CaptureGm12 (SceneCapture2DActor_0, rotation 0, FieldOfView 20, T_Gm12_Model_Bs06 1024x576 at
   FrameRate 15) films Gm12Demo_Bs06 and its two camera pawns, which follow the hidden dummies SkeletalMeshActor_16/18/19
   (ParentLocationRotationUpdate: fixed, yaw 32768) high above the city, against the sky. */
#define FEED_SX 5.6712818f          /* 1/tan(10 deg) */
#define FEED_INTERVAL (1.0f / 15.0f)
#define FEED_ANIM_BLEND 0.1f        /* AnimNodeBlendByProperty.BlendTime default */
#define FEED_YAW 1.5707963f         /* actor yaw 32768 in the viewer's convention (meshes face +Y at 0) */
static const float feed_camera_pos[3] = {12382.088f, -36504.996f, 56925.574f};
static const float feed_bs06_pos[3] = {12922.002f, -36511.996f, 56764.0f};
/* MN9Bs06PawnMonitorDemo extends MN9Bs06Pawn (not MN9Bs06PawnDemo): mesh Translation (0, 0, 78), DrawScale 1. */
static const float feed_bs06_mesh[3] = {0.0f, 0.0f, 78.0f};
#define FEED_DRONE_SCALE 1.25f      /* Default__MN9Bs06CameraPawn.DrawScale */
static const float feed_drone_pos[2][3] = {{13249.998f, -36591.996f, 56836.0f}, {13257.998f, -36399.996f, 56804.0f}};
/* bs06.bin clips (tools/export_bs06.py): Bs06_MonitorDemo AnimActionState 13 Zoom, 14 StayHand; per-bone overlays. */
enum { FEED_ZOOM, FEED_STAY_HAND, FEED_PROPELLER, FEED_JET, FEED_DRONE, FEED_CLIPS };
static const char *const feed_clip_names[FEED_CLIPS] = {"Bs06_Zoom", "Bs06_StayHand", "Bs06_propeller",
                                                        "Bs06_JetRotation", "Bs06_Camera_DemoStay"};

/* ChangeMaterialParamActor.Gm12_MonitorMaterialActor CameraFlash00/01ParamList: WaitTime, FlashParam value, SoundSeCue. */
typedef struct { float wait, value; int cue; } MonitorFlashStep;
static const MonitorFlashStep monitor_flash[2][7] = {
    {{0.17f, 0, 0}, {0.03f, 0.2f, 1}, {0.91f, 0, 0}, {0.05f, 0.2f, 1}, {1.18f, 0, 0}, {0.05f, 0.2f, 1}, {0.76f, 0, 0}},
    {{0.47f, 0, 0}, {0.05f, 0.2f, 1}, {0.5f, 0, 0}, {0.05f, 0.2f, 1}, {0.91f, 0, 0}, {0.05f, 0.2f, 1}, {1.12f, 0, 0}}};

/* MN9ChangeMaterialParamActor_Gm12 state; ChangeNum selects M_Gm12's TextureNum. */
typedef struct {
    int change_num;
    float zoom, zoom_time, panner, panner_time;
    int zoom_flag, panner_flag;
    int flash_flag[2], flash_before[2], flash_index[2];
    float flash_time[2], flash_value[2];
    float time;  /* material Time */
} MonitorMaterial;

typedef struct {
    int started, active, finished;
    float t;                              /* since Trigger_1 was touched */
    float cam_t, interp1_t, return_t;     /* < 0 = not yet */
    int message;                          /* MONITOR_MS000x shown last, -1 = none */
    MessagePlayer msg;
    float noise_t;                        /* SeqAct_Delay_1, < 0 = not running */
    int skip, skipped;                    /* Gm12Skip */
    float skip_t;
    int capture;                          /* CaptureGm12.bEnable */
    int bs06_state, camera_state;         /* DemoNotifyState of Gm12Demo_Bs06 / its two camera pawns */
    float bs06_t;                         /* since bs06_state last changed */
    int anim, prev_anim, face;            /* FEED_ZOOM / FEED_STAY_HAND; FaceLR (-1 = AnimNodeMirror child) */
    float anim_t, prev_t, anim_blend, overlay_t, drone_t;
    float feed_clock;
    int feed_due;                         /* the capture renders this frame (15 fps) */
    int feed_clips[FEED_CLIPS];
    float from_pos[3], from_pitch;        /* the gameplay view the blend locked (bLockOutgoing) */
    int from_valid;
    const AudioBank *bank;
    int cue_screen, cue_noise, cue_flash;
    MonitorMaterial mat;
} TutorialMonitor;

/* ChangeMaterialParamActor.Gm12_MonitorMaterialActor: InitMaterialParameter (ZoomScale 1, PannerParam 0.1). */
static inline void monitor_material_init(MonitorMaterial *m, int change_num) {
    memset(m, 0, sizeof(*m));
    m->change_num = change_num;
    m->zoom = 1.0f;
    m->panner = 0.1f;
}

/* InterpolationMaterialParameter: linear from v0 to v1; at the end it stops without writing the last value. */
static inline int monitor_interpolate(float *value, float *now, float v0, float v1, float length, float dt) {
    *now += dt;
    if (*now >= length) {
        *now = length;
        return 0;
    }
    *value = v0 + (v1 - v0) / length * *now;
    return 1;
}

/* MN9ChangeMaterialParamActor_Gm12.Tick. Flash cue: CameraFlash01 plays CameraFlash00ParamList's cue (as shipped). */
static inline void monitor_material_update(MonitorMaterial *m, AudioMixer *mixer, int cue_flash, float dt) {
    m->time += dt;
    if (m->change_num < 0) m->change_num = 0;
    if (m->change_num > 9) m->change_num = 9;
    if (m->zoom_flag) m->zoom_flag = monitor_interpolate(&m->zoom, &m->zoom_time, 1.0f, 1.6f, 25.0f, dt);
    if (m->panner_flag) m->panner_flag = monitor_interpolate(&m->panner, &m->panner_time, 0.1f, 0.17f, 14.0f, dt);
    for (int k = 0; k < 2; k++) {
        if (!m->flash_flag[k]) {
            if (m->flash_before[k]) {
                m->flash_index[k] = 0;
                m->flash_value[k] = monitor_flash[k][0].value;
            }
        } else if ((m->flash_time[k] += dt) >= monitor_flash[k][m->flash_index[k]].wait) {
            m->flash_time[k] = 0.0f;
            m->flash_index[k] = (m->flash_index[k] + 1) % 7;
            m->flash_value[k] = monitor_flash[k][m->flash_index[k]].value;
            if (monitor_flash[0][m->flash_index[0]].cue && mixer && cue_flash >= 0) audio_play(mixer, cue_flash, 1.0f);
        }
    }
    for (int k = 0; k < 2; k++) m->flash_before[k] = m->flash_flag[k];
}

/* Shader inputs. News (TextureNum 0..2): image texture diffuse + news_image[], flash mask diffuse + 2 with channel
   flash_select, telop diffuse + 3, scan/text diffuse + 0. Plain (3..5): plain_image (diffuse + 6 noise, the Bs06
   feed, diffuse + 7), lerp to white by flicker. image uv = uv * image.xy + image.zw; scroll: scan uv = uv + xy,
   text uv = uv1 + (z, 0). */
enum { MONITOR_FEED = -1 };
typedef struct {
    int news, image;            /* image: texture offset from diffuse, or MONITOR_FEED */
    float uv[4], scroll[4];
    float flash[4];             /* F00, F01, flicker (plain), 0 */
    float select[4];            /* flash mask channel */
} MonitorParams;

static inline float monitor_frac(float x) { return x - floorf(x); }

static inline void monitor_params(const MonitorMaterial *m, MonitorParams *p) {
    static const int image[3] = {1, 4, 5};
    const int n = m->change_num > 5 ? 5 : m->change_num;
    const float t = m->time;
    memset(p, 0, sizeof(*p));
    p->scroll[0] = p->scroll[1] = monitor_frac(t * 0.2f);
    p->scroll[2] = monitor_frac(t * 0.1f);
    p->news = n <= 2;
    p->flash[0] = m->flash_value[0];
    p->flash[1] = m->flash_value[1];
    if (n <= 2) {
        p->image = image[n];
        p->select[n == 0 ? 0 : n == 1 ? 1 : 2] = 1.0f;
        if (n == 0) {
            /* (uv - (0.5, 0.3)) / clamp(ZoomScale, 1, 2) + (1.5, 1.3), wrapped */
            const float s = 1.0f / fminf(fmaxf(m->zoom, 1.0f), 2.0f);
            p->uv[0] = p->uv[1] = s;
            p->uv[2] = 0.5f - 0.5f * s;
            p->uv[3] = 0.3f - 0.3f * s;
        } else if (n == 1) {
            p->uv[0] = p->uv[1] = 1.0f;
        } else {
            p->uv[0] = p->uv[1] = 0.83f;
            p->uv[2] = fminf(fmaxf(m->panner, 0.1f), 0.17f);
        }
    } else if (n == 3) {
        /* Floor(Frac(Time * Speed 3) * Count2 3) picks uv, -uv, 1.5 uv; flicker = (sin(Time * 8.97598) + 1) / 2 * 0.2 */
        const int frame = (int)floorf(monitor_frac(t * 3.0f) * 3.0f);
        const float s = frame == 0 ? 1.0f : frame == 1 ? -1.0f : 1.5f;
        p->image = 6;
        p->uv[0] = p->uv[1] = s;
        p->flash[2] = (sinf(fmodf(t * 8.97598f, 6.2831853f)) + 1.0f) * 0.5f * 0.2f;
    } else {
        p->image = n == 4 ? MONITOR_FEED : 7;
        p->uv[0] = p->uv[1] = 1.0f;
    }
}

static inline void tutorial_monitor_init(TutorialMonitor *s, const AudioBank *bank) {
    memset(s, 0, sizeof(*s));
    s->cam_t = s->interp1_t = s->return_t = s->noise_t = -1.0f;
    s->message = -1;
    s->bank = bank;
    message_init(&s->msg, bank);
    s->face = 1;
    for (int k = 0; k < FEED_CLIPS; k++) s->feed_clips[k] = -1;
    s->cue_screen = bank ? audio_find_cue(bank, "gm12_screen_change") : -1;
    s->cue_noise = bank ? audio_find_cue(bank, "gm12_noise") : -1;
    s->cue_flash = bank ? audio_find_cue(bank, "camera_flash") : -1;
    /* SubSeq_Gm12Init: Gm12_Flag not set -> Monitor 0, CaptureGm12 off. */
    monitor_material_init(&s->mat, 0);
}

static inline int tutorial_monitor_locks_input(const TutorialMonitor *s) { return s->active; }

static inline void monitor_play(const TutorialMonitor *s, AudioMixer *mixer, int cue) {
    (void)s;
    if (mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

static inline void monitor_set_bs06(TutorialMonitor *s, int state) {
    s->bs06_state = state;
    s->bs06_t = 0.0f;
    if (state == 2) {
        /* BossZoomR: ChangeAnimActionState(13) */
        s->anim = FEED_ZOOM;
        s->anim_t = s->overlay_t = 0.0f;
        s->anim_blend = 1.0f;
        s->face = 1;
    } else if (state == 3) {
        s->face = -1;  /* TEST */
    } else if (state == 4) {
        /* BossStayHand: SetFaceLR(false, true), ChangeAnimActionState(14) */
        s->prev_anim = s->anim;
        s->prev_t = s->anim_t;
        s->anim = FEED_STAY_HAND;
        s->anim_t = s->anim_blend = 0.0f;
        s->face = -1;
    }
}

static inline void monitor_start_message(TutorialMonitor *s, int k, AudioMixer *mixer) {
    s->message = k;
    message_open(&s->msg, mixer, monitor_pages, monitor_messages[k][0], monitor_messages[k][1]);
}

/* The CokMessage FSCommands of Main_Sequence (each guarded by Gm12Skip == False). */
static inline void monitor_message_events(TutorialMonitor *s, AudioMixer *mixer) {
    if (s->skip) return;
    MonitorMaterial *m = &s->mat;
    const int page = s->msg.end_page;
    if (page == MONITOR_FIRST_MS0005) {  /* MS0005 EndPage0 */
        m->change_num = 2;
        m->panner_flag = 1;
        monitor_play(s, mixer, s->cue_screen);
    } else if (page == MONITOR_FIRST_MS0005 + 2) {  /* EndPage2: live feed on, noise first */
        s->capture = 1;
        m->change_num = 3;
        s->noise_t = 0.0f;
        monitor_play(s, mixer, s->cue_screen);
        monitor_play(s, mixer, s->cue_noise);
        m->flash_flag[0] = m->flash_flag[1] = 0;
    } else if (page == MONITOR_FIRST_MS0005 + 4) {  /* EndPage4 */
        monitor_set_bs06(s, 4);
    } else if (page == MONITOR_LAST_MS0005) {  /* EndPage6: Monitor 5 */
        monitor_play(s, mixer, s->cue_screen);
        m->change_num = 5;
    }
    if (!s->msg.ended) return;
    if (s->message == MONITOR_MS0004) {
        monitor_set_bs06(s, 2);
        m->change_num = 1;
        monitor_play(s, mixer, s->cue_screen);
        monitor_start_message(s, MONITOR_MS0005, mixer);
    } else if (s->message == MONITOR_MS0005) {
        monitor_start_message(s, MONITOR_MS0006, mixer);
        s->interp1_t = 0.0f;
    }
}

/* Player control, HUD, SetStageFlag Gm12_Flag; the Bs06 actors and the capture are destroyed. */
static inline void monitor_finish(TutorialMonitor *s) {
    s->active = 0;
    s->finished = 1;
    s->capture = 0;
}

/* Kismet skip (SubSeq_Skip_Gm12_BigMonitor_0): close the messages, fade out, cancel, camera back, Monitor 5, fade in.
   Only between the camera move starting and SeqAct_Interp_1 completing. */
static inline int tutorial_monitor_can_skip(const TutorialMonitor *s) {
    return s->active && !s->skip && s->cam_t >= 0.0f && s->return_t < 0.0f;
}

static inline void tutorial_monitor_skip(TutorialMonitor *s, AudioMixer *mixer) {
    if (!tutorial_monitor_can_skip(s)) return;
    s->skip = s->skipped = 1;
    s->skip_t = 0.0f;
    message_stop(&s->msg);
    if (mixer) audio_stop_sfx(mixer);
}

static inline int monitor_touching(const Player *p) {
    const float cz = p->z + MONITOR_PLAYER_HALF;
    return fabsf(p->y - MONITOR_TRIGGER_Y) < MONITOR_TRIGGER_RADIUS + MONITOR_PLAYER_RADIUS &&
           fabsf(cz - MONITOR_TRIGGER_Z) < MONITOR_TRIGGER_HALF + MONITOR_PLAYER_HALF;
}

/* Once per simulated frame before player_update; p is the player as of the previous frame. */
static inline void tutorial_monitor_update(TutorialMonitor *s, AudioMixer *mixer, const Player *p, int allowed, float dt) {
    monitor_material_update(&s->mat, mixer, s->cue_flash, dt);
    if (!s->started && allowed && p->dead_time <= 0.0f && monitor_touching(p)) {
        s->started = s->active = 1;
        s->t = 0.0f;
    }
    if (!s->active) {
        /* MS0006 keeps playing after control returns; its voice ends it. */
        message_update(&s->msg, mixer, dt);
        return;
    }
    const float prev = s->t;
    s->t += dt;
    s->bs06_t += dt;
    s->anim_t += dt;
    s->prev_t += dt;
    s->overlay_t += dt;
    s->drone_t += dt;
    s->anim_blend = fminf(1.0f, s->anim_blend + dt / FEED_ANIM_BLEND);
    if (s->capture && s->mat.change_num == 4) {
        if ((s->feed_clock -= dt) <= 0.0f) {
            s->feed_clock += FEED_INTERVAL;
            if (s->feed_clock < 0.0f) s->feed_clock = FEED_INTERVAL;
            s->feed_due = 1;
        }
    }
    if (s->skip) {
        const float was = s->skip_t;
        s->skip_t += dt;
        if (was < MONITOR_SKIP_FADE_OUT && s->skip_t >= MONITOR_SKIP_FADE_OUT) {
            s->mat.flash_flag[0] = s->mat.flash_flag[1] = 0;
            s->mat.change_num = 5;
            s->noise_t = -1.0f;
        }
        if (s->skip_t >= MONITOR_SKIP_FADE_OUT + MONITOR_SKIP_FADE_IN) monitor_finish(s);
        return;
    }
    if (prev < MONITOR_DELAY && s->t >= MONITOR_DELAY) s->cam_t = 0.0f;
    else if (s->cam_t >= 0.0f) {
        const float was = s->cam_t;
        s->cam_t += dt;
        if (was < MONITOR_INTERP3 && s->cam_t >= MONITOR_INTERP3) {
            /* SeqAct_Interp_3 Completed: MS0004, Monitor 0 + ZoomScaleFlag, Camera Flash Start. */
            s->mat.change_num = 0;
            s->mat.zoom_flag = 1;
            s->mat.flash_flag[0] = s->mat.flash_flag[1] = 1;
            monitor_start_message(s, MONITOR_MS0004, mixer);
        }
    }
    if (s->noise_t >= 0.0f && (s->noise_t += dt) >= MONITOR_NOISE_DELAY) {
        s->noise_t = -1.0f;
        monitor_set_bs06(s, 3);
        s->camera_state = 1;
        s->drone_t = 0.0f;
        monitor_play(s, mixer, s->cue_screen);
        s->mat.change_num = 4;
    }
    if (s->interp1_t >= 0.0f && s->return_t < 0.0f && (s->interp1_t += dt) >= MONITOR_INTERP1) s->return_t = 0.0f;
    else if (s->return_t >= 0.0f && (s->return_t += dt) >= MONITOR_RETURN) monitor_finish(s);
    message_update(&s->msg, mixer, dt);
    monitor_message_events(s, mixer);
}

static inline void tutorial_monitor_input(const TutorialMonitor *s, PlayerInput *in) {
    if (tutorial_monitor_locks_input(s)) memset(in, 0, sizeof(*in));
}

static inline float monitor_ease(float a) {
    a = fminf(fmaxf(a, 0.0f), 1.0f);
    return a < 0.5f ? 0.5f * (2 * a) * (2 * a) : 1.0f - 0.5f * (2 * (1 - a)) * (2 * (1 - a));
}

/* FInterpCurve: cubic Hermite with the keys' per-second tangents (CIM_Linear keys: straight segment). */
static inline void monitor_track(const MonitorKey *k, int n, float t, float out[3]) {
    int i = 0;
    while (i + 2 < n && t >= k[i + 1].t) i++;
    const float dt = k[i + 1].t - k[i].t, x = fminf(fmaxf((t - k[i].t) / dt, 0.0f), 1.0f);
    const float h00 = 2 * x * x * x - 3 * x * x + 1, h10 = x * x * x - 2 * x * x + x, h01 = 3 * x * x - 2 * x * x * x,
                h11 = x * x * x - x * x;
    for (int c = 0; c < 3; c++)
        out[c] = k[i].linear ? k[i].p[c] + (k[i + 1].p[c] - k[i].p[c]) * x
                             : h00 * k[i].p[c] + h10 * dt * k[i].leave[c] + h01 * k[i + 1].p[c] +
                                   h11 * dt * k[i + 1].arrive[c];
}

static inline void monitor_camera_actor(const TutorialMonitor *s, float out[3]) {
    float a[3], b[3];
    monitor_track(monitor_interp3, 4, fminf(s->cam_t, MONITOR_INTERP3), a);
    for (int c = 0; c < 3; c++) out[c] = monitor_camera_pos[c] + a[c] - monitor_interp3[0].p[c];
    if (s->interp1_t >= 0.0f) {
        monitor_track(monitor_interp1, 2, fminf(s->interp1_t, MONITOR_INTERP1), b);
        for (int c = 0; c < 3; c++) out[c] += b[c] - monitor_interp1[0].p[c];
    }
}

/* cam holds the gameplay camera; returns the projection scale (1/tan(FOV/2)). */
static inline float tutorial_monitor_camera(TutorialMonitor *s, Camera *cam) {
    if (!s->active || s->cam_t < 0.0f || (s->skip && s->skip_t >= MONITOR_SKIP_FADE_OUT)) return VIEW_SX;
    if (!s->from_valid) {
        memcpy(s->from_pos, cam->pos, sizeof(s->from_pos));
        s->from_pitch = cam->pitch;
        s->from_valid = 1;
    }
    float target[3];
    monitor_camera_actor(s, target);
    if (s->return_t >= 0.0f) {
        /* ReturnToNormalCamera: from the (now still) camera actor back to the live side-scrolling camera. */
        const float a = monitor_ease(s->return_t / MONITOR_RETURN);
        for (int c = 0; c < 3; c++) cam->pos[c] = target[c] + (cam->pos[c] - target[c]) * a;
        cam->pitch *= a;
        cam->yaw = 0.0f;
        return MONITOR_FOV_SX + (VIEW_SX - MONITOR_FOV_SX) * a;
    }
    const float a = monitor_ease(s->cam_t / MONITOR_BLEND);
    for (int c = 0; c < 3; c++) cam->pos[c] = s->from_pos[c] + (target[c] - s->from_pos[c]) * a;
    cam->pitch = s->from_pitch * (1.0f - a);
    cam->yaw = 0.0f;
    return VIEW_SX + (MONITOR_FOV_SX - VIEW_SX) * a;
}

/* Black over the scene while the skip fades. */
static inline float tutorial_monitor_fade(const TutorialMonitor *s) {
    if (!s->active || !s->skip) return 0.0f;
    if (s->skip_t < MONITOR_SKIP_FADE_OUT) return s->skip_t / MONITOR_SKIP_FADE_OUT;
    return fmaxf(0.0f, 1.0f - (s->skip_t - MONITOR_SKIP_FADE_OUT) / MONITOR_SKIP_FADE_IN);
}

/* The dialogue window while one is on screen, else NULL. */
static inline const MessagePlayer *tutorial_monitor_message(const TutorialMonitor *s) {
    return message_active(&s->msg) ? &s->msg : NULL;
}

/* The Bs06 and camera-drone models (NULL = no feed). */
static inline void tutorial_monitor_feed_init(TutorialMonitor *s, const Character *bs06, const Character *drone) {
    for (int k = 0; k < FEED_CLIPS; k++) {
        const Character *c = k == FEED_DRONE ? drone : bs06;
        s->feed_clips[k] = c ? character_clip(c, feed_clip_names[k]) : -1;
    }
}

/* The monitor shows the capture (TextureNum 4); render it when feed_due. */
static inline int tutorial_monitor_feed_live(const TutorialMonitor *s) {
    return s->active && s->capture && s->mat.change_num == 4 && s->feed_clips[FEED_ZOOM] >= 0;
}

/* Capture camera: looks along +X; View via camera_view_fov(cam, view, FEED_SX). */
static inline void tutorial_monitor_feed_camera(Camera *cam) {
    memset(cam, 0, sizeof(*cam));
    memcpy(cam->pos, feed_camera_pos, sizeof(cam->pos));
}

/* Row-vector 4x3 model matrix of a pawn at a dummy (yaw 32768), mesh offset in actor space. face -1: AnimNodeMirror
   swaps the skeleton's sides (mesh X); UpdateRotation is empty for these pawns, so there is no half turn. */
static inline void feed_model(const float pos[3], const float mesh[3], int face, float scale, float model[12]) {
    const float c = cosf(FEED_YAW) * scale, sn = sinf(FEED_YAW) * scale, f = (float)face;
    const float m[12] = {c * f, sn * f, 0, -sn, c, 0, 0, 0, scale,
                         pos[0] - mesh[0], pos[1] - mesh[1], pos[2] + mesh[2]};  /* actor yaw 32768 negates x, y */
    memcpy(model, m, sizeof(m));
}

/* Mighty No. 6: Zoom / StayHand (blended), propeller (overlay flag 1) and jets (flag 2); returns overlay count. */
static inline int tutorial_monitor_bs06_pose(const TutorialMonitor *s, AnimLayer *from, AnimLayer *to, float *blend,
                                             AnimLayer overlays[2], uint8_t masks[2], float model[12]) {
    const int *k = s->feed_clips;
    *to = (AnimLayer){k[s->anim], s->anim_t, 1};
    *from = s->anim_blend < 1.0f ? (AnimLayer){k[s->prev_anim], s->prev_t, 1} : *to;
    *blend = s->anim_blend;
    overlays[0] = (AnimLayer){k[FEED_PROPELLER], s->overlay_t, 1};
    overlays[1] = (AnimLayer){k[FEED_JET], s->overlay_t, 1};
    masks[0] = 1;
    masks[1] = 2;
    feed_model(feed_bs06_pos, feed_bs06_mesh, s->face, 1.0f, model);
    return 2;
}

/* MN9Bs06CameraPawnDemo.StateDemo (DemoNotifyState 1): visible, AnimActionState 2 (Bs06_Camera_DemoStay). */
static inline int tutorial_monitor_drone_pose(const TutorialMonitor *s, int i, AnimLayer *layer, float model[12]) {
    static const float none[3] = {0, 0, 0};
    if (s->camera_state != 1 || s->feed_clips[FEED_DRONE] < 0) return 0;
    *layer = (AnimLayer){s->feed_clips[FEED_DRONE], s->drone_t, 1};
    feed_model(feed_drone_pos[i], none, 1, FEED_DRONE_SCALE, model);
    return 1;
}

static inline int tutorial_monitor_bs06_mirrored(const TutorialMonitor *s) { return s->face < 0; }

#endif
