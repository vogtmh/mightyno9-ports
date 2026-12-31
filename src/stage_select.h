#ifndef MN9_STAGE_SELECT_H
#define MN9_STAGE_SELECT_H

#include "message_window.h"

/* City, the eight Mighty stages, Prison, Robot Factory, Battle Colosseum (the stage-select assets' cards), then
   the Ray DLC's stage. */
#define SELECT_STAGE_COUNT 13
#define SELECT_CARD_COUNT 12
#define STAGE_COLOSSEUM 11
#define STAGE_PROGRESS_MAX_SECONDS (10000u * 60u * 60u - 1u)

typedef struct {
    uint32_t cleared, recorded;
    uint32_t score[SELECT_STAGE_COUNT], rank[SELECT_STAGE_COUNT];
    /* Ray's own clears (the original's StageDataDLC1: PlayerGroupID 1); her picture stories follow these. */
    uint32_t ray_cleared;
    /* Beck's and Call's own clears: only the stage card's checkmarks (port addition). */
    uint32_t beck_cleared, call_cleared;
    uint32_t ray_briefing_seen; /* DLCNewOpenFlag bit 0, independent of stage clears. */
    uint32_t clear_seconds;   /* Campaign PlayTime, including replays. */
} StageProgress;

static inline int stage_progress_story(const StageProgress *progress, int stage, int character) {
    /* FinalDemo switches to AfterEv08 on Beck replays too: picture story 11, credits, then the room epilogue. */
    if (stage == STAGE_COLOSSEUM && character == 0) return 11;
    if (character < 0 || character > 2 || character == 1 || stage < 0 || stage >= SELECT_STAGE_COUNT ||
        ((character == 2 ? progress->ray_cleared : progress->cleared) & (1u << stage))) return 0;
    if (character == 2) {
        if (stage == 0) return 20;
        if (stage == 10) return 23;
        if (stage == 11) return 24;
        if (stage > 8) return 0;
        unsigned mighty_count = 1;
        for (unsigned mighty = 1; mighty <= 8; mighty++) mighty_count += (progress->ray_cleared >> mighty) & 1u;
        return mighty_count == 4 ? 21 : mighty_count == 8 ? 22 : 0;
    }
    if (stage == 0) return 1;
    const uint32_t cleared = progress->cleared | (1u << stage);
    if (stage <= 8) {
        unsigned count = 0;
        for (unsigned mighty = 1; mighty <= 8; mighty++) count += (cleared >> mighty) & 1u;
        switch (count) {
            case 1: return 2;
            case 3: return 3;
            case 5: return 4;
            case 7: return 5;
            case 8: return 6;
            default: return 0;
        }
    }
    if ((stage == 9 || stage == 10) && (cleared & 0x600u) == 0x600u) return 7;
    return 0;
}

static inline int stage_progress_before_story(const StageProgress *progress, int stage, int character) {
    if (character == 0 && stage == 11) return 9;
    if (character == 2 && stage == 0 && !(progress->cleared & 1u)) return 26;
    return 0;
}

/* Stage availability beyond the campaign: the Ray stage's files exist, the Unlock all stages cheat. */
enum { STAGE_OPT_RAY = 1, STAGE_OPT_ALL = 2 };

/* MN9UISelectStage.CheckStagePlayable; the Ray stage (MN9DLCData_Stage DLCOpenCondition) opens with the City. */
static inline int stage_progress_available(const StageProgress *progress, int stage, unsigned options) {
    if (stage < 0 || stage >= SELECT_STAGE_COUNT) return 0;
    if (stage == SELECT_CARD_COUNT && !(options & STAGE_OPT_RAY)) return 0;
    if (options & STAGE_OPT_ALL) return 1;
    if (stage == 0) return 1;
    if (!(progress->cleared & 1u)) return 0;
    if (stage <= 8 || stage == SELECT_CARD_COUNT) return 1;
    if ((progress->cleared & 0x1feu) != 0x1feu) return 0;
    return stage < 11 || (progress->cleared & 0x600u) == 0x600u;
}

/* MN9UISelectStage.GetAdviceEnable / InitAdviceStageID: a stage's Advice is a call from the Mighty Number met in
   another stage, so it opens once that stage is cleared; the last three always have it, the City (and the Ray
   stage) never. */
static inline int stage_advice_available(const StageProgress *progress, int stage) {
    static const signed char after[SELECT_STAGE_COUNT] = {-1, 6, 1, 7, 5, 2, 8, 4, 3, SELECT_STAGE_COUNT,
                                                          SELECT_STAGE_COUNT, SELECT_STAGE_COUNT, -1};
    if (stage < 0 || stage >= SELECT_STAGE_COUNT || after[stage] < 0) return 0;
    return after[stage] == SELECT_STAGE_COUNT || (progress->cleared >> after[stage] & 1u);
}

static inline int stage_progress_next(const StageProgress *progress, unsigned options) {
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++)
        if (stage_progress_available(progress, stage, options) && !(progress->cleared & (1u << stage))) return stage;
    return 0;
}

static inline void stage_progress_complete(StageProgress *progress, int stage, uint32_t score, uint32_t rank) {
    if (stage < 0 || stage >= SELECT_STAGE_COUNT) return;
    const uint32_t bit = 1u << stage;
    if (!(progress->recorded & bit) || score > progress->score[stage]) {
        progress->score[stage] = score;
        progress->rank[stage] = rank;
    }
    progress->cleared |= bit;
    progress->recorded |= bit;
}

/* MN9_SaveData.AddPlayTime takes whole seconds from each campaign result, even if its score is not a record. */
static inline void stage_progress_add_clear_time(StageProgress *progress, float seconds) {
    const uint32_t left = STAGE_PROGRESS_MAX_SECONDS - progress->clear_seconds;
    if (seconds > 0) progress->clear_seconds += (double)seconds >= left ? left : (uint32_t)seconds;
}

/* The clear also counts for the character who made it (character 2: Ray, ApplyResultNormal's StageDataDLC1). */
static inline void stage_progress_cleared_by(StageProgress *progress, int stage, int character) {
    if (stage < 0 || stage >= SELECT_STAGE_COUNT || character < 0 || character > 2) return;
    uint32_t *mask = character == 2 ? &progress->ray_cleared :
                     character == 1 ? &progress->call_cleared : &progress->beck_cleared;
    *mask |= 1u << stage;
}

enum { SELECT_BROWSE, SELECT_ACTION, SELECT_EXPLAIN, SELECT_BRIEFING };
/* SELECT_EV_STAGE: start select->stage (a stage other than the City). */
enum { SELECT_EV_NONE, SELECT_EV_TUTORIAL, SELECT_EV_BACK, SELECT_EV_STAGE };

#define STAGE_CITY 0
#define STAGE_OIL_PLATFORM 1
#define STAGE_MILITARY_BASE 5
#define STAGE_WATER_WORKS 2
#define STAGE_POWER_PLANT 3
#define STAGE_XEL_MINE 4
#define STAGE_RADIO_TOWER 6
#define STAGE_HIGHWAY 7
#define STAGE_CAPITOL 8
#define STAGE_PRISON 9
#define STAGE_ROBOT_FACTORY 10
#define STAGE_RAY 12
/* EX Mode solo challenges 1..CHALLENGE_STAGES play as stages STAGE_CHALLENGE + n - 1 (src/challenge.h); outside
   SELECT_STAGE_COUNT, so stage progress ignores them. */
#define STAGE_CHALLENGE 13
#define CHALLENGE_STAGES 23
static inline int stage_is_challenge(int stage) {
    return stage >= STAGE_CHALLENGE && stage < STAGE_CHALLENGE + CHALLENGE_STAGES;
}
/* Stages whose footholds.bin moves MN9Gm01Pawn footholds (src/oil_platform.h): the Xel Mine, the Robot Factory and
   the challenges with a Gm15Move lift (the target maps 4, 7-14 and 20). */
static inline int stage_has_footholds(int stage) {
    const int challenge = stage - STAGE_CHALLENGE + 1;
    return stage == STAGE_XEL_MINE || stage == STAGE_ROBOT_FACTORY ||
           (stage_is_challenge(stage) &&
            (challenge == 4 || (challenge >= 7 && challenge <= 14) || challenge == 20 || challenge == 23));
}
/* Each Mighty stage's boss gives Beck its weapon: clearing stage N (1..8) unlocks weapon N (PLAYER_WEAPON_*). */
static inline unsigned stage_weapons(unsigned cleared) { return cleared & 0x1feu; }
/* Ray earns her variation codes from her own clears (SetInitialSpecialWeapon reads SpecialWeaponTblDLC1). */
static inline unsigned stage_progress_weapons(const StageProgress *progress, int character) {
    return stage_weapons(character == 2 ? progress->ray_cleared : progress->cleared);
}
static inline int stage_has_arena_boss(int stage) {
    return stage == STAGE_MILITARY_BASE || stage == STAGE_HIGHWAY || stage == STAGE_POWER_PLANT ||
           stage == STAGE_WATER_WORKS || stage == STAGE_CAPITOL || stage == STAGE_OIL_PLATFORM ||
           stage == STAGE_RADIO_TOWER || stage == STAGE_RAY || stage == STAGE_XEL_MINE || stage == STAGE_PRISON ||
           stage == STAGE_COLOSSEUM;
}

/* Every stage has a package (src/stage_package.h); the City is the Tutorial. */
static inline int stage_playable(int stage) { return stage >= STAGE_CITY && stage < SELECT_STAGE_COUNT; }

typedef struct {
    const char *name;
    const MessagePage *pages;
    int count;
    const MessagePage *advice;
    int advice_count;
} SelectStage;

/* StageSelectStageWindow.Move: TIME_MOVE_EFF frames from where each card is to its new place. */
#define STAGE_SELECT_MOVE_TIME (10.0f / 60)
/* Default__MN9UISelectStage StageKeyRepeatIntervalFirst / StageKeyRepeatInterval (frames at 60 fps). */
#define STAGE_SELECT_REPEAT_FIRST (30.0f / 60)
#define STAGE_SELECT_REPEAT (15.0f / 60)

/* action: 0 Start, 1 Explain, 2 Advice; advice: stages whose Advice is open (bit per stage); focus_time: since the
   focused button last changed (its 'over' glow pulses); card_x/card_rot: each card's place when the move began. */
typedef struct {
    int active, stage, mode, action;
    int order[SELECT_STAGE_COUNT], count;
    unsigned advice, options;  /* options: STAGE_OPT_* */
    float time, move_time, action_time, focus_time;
    float card_x[SELECT_STAGE_COUNT], card_rot[SELECT_STAGE_COUNT];
    float info_alpha[SELECT_STAGE_COUNT];
    /* hold_dir/hold_time: the held direction and how long it repeated; glow_time: since the selection changed,
       glow_prev/glow_from: the card left then and its glow at that moment. */
    int hold_dir, glow_prev;
    float hold_time, glow_time, glow_from;
    MessagePlayer message;
} StageSelect;

static inline void stage_select_progress(StageSelect *select, const StageProgress *progress) {
    select->count = 0;
    select->advice = 0;
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++)
        select->advice |= (unsigned)stage_advice_available(progress, stage) << stage;
    for (int cleared = 1; cleared >= 0; cleared--)
        for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++)
            if (stage_progress_available(progress, stage, select->options) &&
                !!(progress->cleared & (1u << stage)) == cleared)
                select->order[select->count++] = stage;
    select->stage = stage_progress_next(progress, select->options);
}

static inline int stage_select_position(const StageSelect *select) {
    int position = -1;
    for (int index = 0; index < select->count; index++)
        if (select->order[index] == select->stage) position = index;
    return position;
}

static inline int stage_select_at(const StageSelect *select, int offset) {
    const int position = stage_select_position(select);
    if (position < 0 || position + offset < 0 || position + offset >= select->count) return -1;
    return select->order[position + offset];
}

/* StageSelectStageWindow.MoveSetTime: _x 960 + 140 per place, the side cards 394 further out and turned 90 degrees
   about their vertical axis (stage pixels, halved for the view); rot in radians. */
static inline void stage_select_card_rest(int offset, float *x, float *rot) {
    *x = 480 + 70.0f * offset + (offset < 0 ? -197.0f : offset > 0 ? 197.0f : 0);
    *rot = offset < 0 ? -1.5707963f : offset > 0 ? 1.5707963f : 0;
}

/* Where the card `offset` places from the selected one is now: x and rot both eased by sin(pi/2 * t) (StartEffXAndRotY,
   TIME_EFF_INTERPOLATE_TYPE_SIN). */
static inline void stage_select_card(const StageSelect *select, int stage, int offset, float *x, float *rot) {
    float rest_x, rest_rot;
    stage_select_card_rest(offset, &rest_x, &rest_rot);
    *x = rest_x, *rot = rest_rot;
    if (select->move_time >= STAGE_SELECT_MOVE_TIME || stage < 0 || stage >= SELECT_STAGE_COUNT) return;
    const float eased = sinf(1.5707963f * fmaxf(0, select->move_time) / STAGE_SELECT_MOVE_TIME);
    *x = select->card_x[stage] + (rest_x - select->card_x[stage]) * eased;
    *rot = select->card_rot[stage] + (rest_rot - select->card_rot[stage]) * eased;
}

static inline int stage_select_moving(const StageSelect *select) {
    return select->move_time < STAGE_SELECT_MOVE_TIME;
}

/* StageSelectStageWindow.StartSelectEff: the selected card's glow holds full brightness for 10 frames, fades to 25%
   over 30 and back over 30, round again; it fades in over 5 frames when the card is selected and the card left fades
   its glow out over 5. */
static inline float stage_select_glow_cycle(float frames) {
    const float cycle = fmodf(fmaxf(0, frames), 70);
    return cycle < 10 ? 1 : cycle < 40 ? 1 - .75f * (cycle - 10) / 30 : .25f + .75f * (cycle - 40) / 30;
}

static inline float stage_select_glow(const StageSelect *select, int stage) {
    const float frames = select->glow_time * 60;
    if (stage == select->stage) return stage_select_glow_cycle(frames) * fminf(1, frames / 5);
    if (stage == select->glow_prev && frames < 5) return select->glow_from * (1 - frames / 5);
    return 0;
}

/* Held left/right on the cards: a press moves at once, holding moves again after 30 frames, then every 15. */
static inline int stage_select_repeat(StageSelect *select, int move, int held, float dt) {
    if (move || !held || held != select->hold_dir) {
        select->hold_dir = move ? move : held;
        select->hold_time = 0;
        return move;
    }
    select->hold_time += fmaxf(0, dt);
    if (select->hold_time + 1e-4f < STAGE_SELECT_REPEAT_FIRST) return 0;
    select->hold_time -= STAGE_SELECT_REPEAT;
    return held;
}

/* Select `next`: every card starts over from where it is (TimeEffDeleteAllSameMCTimeEffData, then the move). */
static inline void stage_select_move(StageSelect *select, int next) {
    select->glow_from = stage_select_glow(select, select->stage);
    select->glow_prev = select->stage;
    select->glow_time = 0;
    const int position = stage_select_position(select);
    for (int index = 0; index < select->count && position >= 0; index++) {
        const int stage = select->order[index];
        float x, rot;
        stage_select_card(select, stage, index - position, &x, &rot);
        select->card_x[stage] = x;
        select->card_rot[stage] = rot;
    }
    select->stage = next;
    select->move_time = 0;
}

/* The selected stage's action menu has Advice (a third button). */
static inline int stage_select_advice(const StageSelect *select, const SelectStage *stages) {
    return select->stage >= 0 && select->stage < SELECT_STAGE_COUNT && (select->advice >> select->stage & 1u) &&
           stages[select->stage].advice_count > 0;
}

static inline void stage_select_fade(StageSelect *select, float dt) {
    const float step = fmaxf(0, dt) / .25f;
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++) {
        const int selected = select->mode == SELECT_BROWSE && select->stage == stage;
        select->info_alpha[stage] = selected ? fminf(1, select->info_alpha[stage] + step) :
                                             fmaxf(0, select->info_alpha[stage] - step);
    }
}

static inline void stage_select_open(StageSelect *select, const AudioBank *bank) {
    const unsigned options = select->options;
    memset(select, 0, sizeof(*select));
    select->options = options;
    select->active = 1;
    select->move_time = STAGE_SELECT_MOVE_TIME;
    select->glow_prev = -1;
    stage_select_progress(select, &(StageProgress){.cleared = 1});
    message_init(&select->message, bank);
}

static inline int stage_select_message(const StageSelect *select) {
    return select->mode == SELECT_EXPLAIN || select->mode == SELECT_BRIEFING;
}

static inline void stage_select_ray_message(StageSelect *select, AudioMixer *mixer, int confirm, int cancel, float dt) {
    MessagePlayer *message = &select->message;
    if (cancel && select->mode == SELECT_EXPLAIN) {
        if (mixer) audio_stop_sfx(mixer);
        message_stop(message);
    } else if (confirm && message->state == MSG_SHOWING) {
        if (mixer && message->voices) {
            const int cue = audio_find_cue(message->voices, message->pages[message->page].cue);
            if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        }
        message->t = message->voice;
        message_update(message, mixer, 0);
    } else if (select->mode == SELECT_BRIEFING) {
        message_update_with_hold(message, mixer, dt, 0.6f);
    } else if (message->state != MSG_SHOWING) {
        /* Explain keeps the DLC's manual advance. */
        message_update(message, mixer, dt);
    }
    if (!message_active(message)) {
        if (select->mode == SELECT_BRIEFING) select->action_time = select->focus_time = 0;
        select->mode = SELECT_ACTION;
    }
}

static inline int stage_select_update(StageSelect *select, const SelectStage *stages, AudioMixer *mixer,
                                      int move, int confirm, int cancel, float dt) {
    if (!select->active) return SELECT_EV_NONE;
    select->time += dt;
    select->glow_time += fmaxf(0, dt);
    if (select->mode != SELECT_BROWSE) select->action_time += dt, select->focus_time += dt;
    select->move_time = fminf(STAGE_SELECT_MOVE_TIME, select->move_time + fmaxf(0, dt));
    if (stage_select_message(select)) {
        if (select->stage == STAGE_RAY) stage_select_ray_message(select, mixer, confirm, cancel, dt);
        else if (cancel || (confirm && select->message.state == MSG_SHOWING)) {
            if (mixer) audio_stop_sfx(mixer);
            message_stop(&select->message);
        } else {
            if (select->message.state == MSG_SHOWING)
                select->message.t = fminf(select->message.t, fmaxf(0, select->message.voice - dt - 0.05f));
            message_update(&select->message, mixer, dt);
        }
        if (!message_active(&select->message)) select->mode = SELECT_ACTION;
        stage_select_fade(select, dt);
        return SELECT_EV_NONE;
    }
    if (cancel) {
        if (select->mode == SELECT_ACTION) select->mode = SELECT_BROWSE;
        else return SELECT_EV_BACK;
    } else if (select->mode == SELECT_BROWSE) {
        if (move) {
            const int next = stage_select_at(select, move > 0 ? 1 : -1);
            if (next >= 0) stage_select_move(select, next);
        }
        if (confirm) {
            select->mode = SELECT_ACTION;
            select->action_time = select->focus_time = 0;
            select->action = stage_playable(select->stage) ? 0 : 1;
        }
    } else {
        const SelectStage *stage = &stages[select->stage];
        const int actions = 2 + stage_select_advice(select, stages);
        if (move) {
            select->action = (select->action + (move > 0 ? 1 : actions - 1)) % actions;
            select->focus_time = 0;
        }
        const MessagePage *pages = select->action == 2 ? stage->advice : stage->pages;
        const int count = select->action == 2 ? stage->advice_count : stage->count;
        if (confirm && select->action && count > 0) {
            message_open(&select->message, mixer, pages, 0, count);
            select->mode = SELECT_EXPLAIN;
        } else if (confirm && select->action == 0 && stage_playable(select->stage)) {
            return select->stage == STAGE_CITY ? SELECT_EV_TUTORIAL : SELECT_EV_STAGE;
        }
    }
    stage_select_fade(select, dt);
    return SELECT_EV_NONE;
}

#endif