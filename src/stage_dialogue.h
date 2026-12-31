#ifndef MN9_STAGE_DIALOGUE_H
#define MN9_STAGE_DIALOGUE_H
/* A stage package's CokMessage dialogue (dialogue.bin, tools/export_stage.py write_dialogue): the pages of every
   GFxAction_OpenMovieArchetype MSnnnn of the stage's maps and the Kismet event upstream of it -
   stage start (SeqEvent_LevelLoaded), touching a Trigger / MN9HostPlayerTrigger, the end of another message
   ('MSnnnn EndMessage' FSCommand) or the boss battle's start scene - plus the Delays on the way. Messages behind a
   CompareBool True branch (story flags such as WaterWorksCleared, the boss ExMode) are kept but never played.
   Each message plays once per run (SeqEvent_Touch MaxTriggerCount 1, CheckPassRestartId); the boss chain replays
   with every new boss start. Voices are the package audio.bin's voice_<page> cues (audio_play_bank_cue). */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "file_io.h"
#include "message_window.h"
#include "player.h"

enum { DIALOGUE_START, DIALOGUE_TOUCH, DIALOGUE_AFTER, DIALOGUE_BOSS, DIALOGUE_COMBAT, DIALOGUE_SCRIPTED, DIALOGUE_DEFEAT,
       DIALOGUE_DEFEATED };
#define DIALOGUE_CONDITIONAL 1
#define DIALOGUE_WATERWORKS 2
/* Behind SeqAct_IsStageCleared(StageID_MilitaryBase) True: Mine's Battalion help (not ported, so never granted). */
#define DIALOGUE_MILITARYBASE 4
/* Run condition only: Ray plays. Her runs have no talk (the Kismets' SeqCond_PlayerType Ray branches skip the
   messages): every message but the stage scripts' own ends at once when it would open. */
#define DIALOGUE_RAY_PLAYER 256u
#define DIALOGUE_MAX 32
#define DIALOGUE_MAX_PAGES 256
#define DIALOGUE_NAME 32
#define DIALOGUE_TEXT 256
#define DIALOGUE_CUE 32
#define DIALOGUE_PAGE_SIZE (12 + DIALOGUE_NAME + DIALOGUE_TEXT + DIALOGUE_CUE)
#define DIALOGUE_MESSAGE_SIZE 44

typedef struct {
    int id, first, count, kind, after, flags;
    float delay;
    float box[4];  /* DIALOGUE_TOUCH: the trigger cylinder as y0, z0, y1, z1 */
    int boss;      /* opened by the boss start scene, directly or after another boss message */
} DialogueMessage;

typedef struct {
    MessagePage *pages;
    char *strings;
    int page_count, message_count;
    DialogueMessage messages[DIALOGUE_MAX];
} StageDialogue;

static inline void stage_dialogue_free(StageDialogue *d) {
    free(d->pages);
    free(d->strings);
    memset(d, 0, sizeof(*d));
}

static inline int dialogue_index(const StageDialogue *d, int id) {
    for (int i = 0; i < d->message_count; i++)
        if (d->messages[i].id == id) return i;
    return -1;
}

/* 0 on success; d is left empty on failure. */
static inline int stage_dialogue_parse(StageDialogue *d, const uint8_t *data, size_t size) {
    memset(d, 0, sizeof(*d));
    uint32_t h[4];
    if (!data || size < sizeof(h)) return -1;
    memcpy(h, data, sizeof(h));
    if (memcmp(data, "MN9D", 4) || h[1] != 1 || !h[2] || h[2] > DIALOGUE_MAX_PAGES || h[3] > DIALOGUE_MAX ||
        size != sizeof(h) + (size_t)h[2] * DIALOGUE_PAGE_SIZE + (size_t)h[3] * DIALOGUE_MESSAGE_SIZE)
        return -1;
    d->pages = calloc(h[2], sizeof(*d->pages));
    d->strings = calloc(h[2], DIALOGUE_NAME + DIALOGUE_TEXT + DIALOGUE_CUE);
    if (!d->pages || !d->strings) goto fail;
    const uint8_t *p = data + sizeof(h);
    for (uint32_t i = 0; i < h[2]; i++, p += DIALOGUE_PAGE_SIZE) {
        int32_t v[3];
        memcpy(v, p, sizeof(v));
        if (v[0] < MSG_CHARA_PLAYER || v[0] > MSG_CHARA_OTHER || v[1] < 0 || v[1] > 99 ||
            (v[2] != MSG_WINDOW_CAPTION && v[2] != MSG_WINDOW_CONNECTION))
            goto fail;
        char *s = d->strings + (size_t)i * (DIALOGUE_NAME + DIALOGUE_TEXT + DIALOGUE_CUE);
        memcpy(s, p + 12, DIALOGUE_NAME + DIALOGUE_TEXT + DIALOGUE_CUE);
        s[DIALOGUE_NAME - 1] = s[DIALOGUE_NAME + DIALOGUE_TEXT - 1] = s[DIALOGUE_NAME + DIALOGUE_TEXT + DIALOGUE_CUE - 1] = 0;
        d->pages[i] = (MessagePage){v[0], v[1], v[2], s, s + DIALOGUE_NAME, s + DIALOGUE_NAME + DIALOGUE_TEXT};
    }
    d->page_count = (int)h[2];
    for (uint32_t i = 0; i < h[3]; i++, p += DIALOGUE_MESSAGE_SIZE) {
        DialogueMessage *m = &d->messages[i];
        int32_t v[6];
        memcpy(v, p, sizeof(v));
        memcpy(&m->delay, p + 24, 4);
        memcpy(m->box, p + 28, sizeof(m->box));
        m->id = v[0], m->first = v[1], m->count = v[2], m->kind = v[3], m->after = v[4], m->flags = v[5];
        if (m->first < 0 || m->count < 1 || m->first + m->count > d->page_count || m->kind < DIALOGUE_START ||
            m->kind > DIALOGUE_DEFEATED || !(m->delay >= 0.0f && m->delay < 60.0f) ||
            (m->kind == DIALOGUE_TOUCH && !(m->box[0] <= m->box[2] && m->box[1] <= m->box[3])))
            goto fail;
    }
    d->message_count = (int)h[3];
    for (int i = 0; i < d->message_count; i++) {
        DialogueMessage *m = &d->messages[i];
        if (m->kind == DIALOGUE_AFTER && dialogue_index(d, m->after) < 0) goto fail;
        m->boss = m->kind == DIALOGUE_BOSS || m->kind == DIALOGUE_DEFEATED;
    }
    for (int changed = 1; changed;) {  /* boss chains: messages following a boss message */
        changed = 0;
        for (int i = 0; i < d->message_count; i++) {
            DialogueMessage *m = &d->messages[i];
            if (!m->boss && m->kind == DIALOGUE_AFTER && d->messages[dialogue_index(d, m->after)].boss)
                m->boss = changed = 1;
        }
    }
    return 0;
fail:
    stage_dialogue_free(d);
    return -1;
}

static inline int stage_dialogue_load(StageDialogue *d, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int result = stage_dialogue_parse(d, data, size);
    free(data);
    return result;
}

typedef struct {
    const StageDialogue *data;
    MessagePlayer msg;
    int current;                /* the message on screen, -1 = none */
    int ended_id;
    unsigned conditions;
    uint8_t done[DIALOGUE_MAX]; /* opened (or skipped) this run */
    uint8_t manual[DIALOGUE_MAX]; /* queued by the scene instead of its exported trigger */
    float wait[DIALOGUE_MAX];   /* pending: seconds until it opens; < 0 = not pending */
} StageDialogueRun;

static inline int dialogue_playable(const DialogueMessage *m) {
    return !(m->flags & (DIALOGUE_CONDITIONAL | DIALOGUE_MILITARYBASE));
}

static inline int dialogue_allowed(const StageDialogueRun *run, const DialogueMessage *message) {
    return (!(message->flags & DIALOGUE_CONDITIONAL) ||
            ((message->flags & DIALOGUE_WATERWORKS) && (run->conditions & DIALOGUE_WATERWORKS))) &&
           (!(message->flags & DIALOGUE_MILITARYBASE) || (run->conditions & DIALOGUE_MILITARYBASE));
}

/* A new run: start messages wait for their delays. data NULL = no dialogue. */
static inline void stage_dialogue_reset(StageDialogueRun *r, const StageDialogue *data, const AudioBank *bank,
                                        const AudioBank *voices) {
    memset(r, 0, sizeof(*r));
    r->data = data && data->message_count ? data : NULL;
    r->current = -1;
    r->ended_id = -1;
    message_init(&r->msg, bank);
    r->msg.voices = voices;
    for (int i = 0; i < DIALOGUE_MAX; i++) r->wait[i] = -1.0f;
    for (int i = 0; r->data && i < r->data->message_count; i++)
        if (r->data->messages[i].kind == DIALOGUE_START && dialogue_playable(&r->data->messages[i]))
            r->wait[i] = r->data->messages[i].delay;
}

static inline void dialogue_queue(StageDialogueRun *r, int i) {
    const DialogueMessage *m = &r->data->messages[i];
    if (!r->done[i] && r->wait[i] < 0.0f && dialogue_allowed(r, m)) r->wait[i] = m->delay;
}

/* The GameStart message stays out (EX time attacks: SubSeq_GameStart's GameMode branch opens the challenge info
   instead of MS0000). */
static inline void stage_dialogue_skip_start(StageDialogueRun *r) {
    for (int i = 0; r->data && i < r->data->message_count; i++)
        if (r->data->messages[i].kind == DIALOGUE_START) r->done[i] = 1, r->wait[i] = -1.0f;
}

static inline void stage_dialogue_trigger(StageDialogueRun *run, int id) {
    if (!run->data) return;
    const int index = dialogue_index(run->data, id);
    if (index >= 0 && run->data->messages[index].kind == DIALOGUE_SCRIPTED) dialogue_queue(run, index);
}

static inline void stage_dialogue_manual(StageDialogueRun *run, int id) {
    const int index = run->data ? dialogue_index(run->data, id) : -1;
    if (index >= 0) run->manual[index] = 1;
}

/* A script opens message id whatever its trigger (once per run, after its delay). */
static inline void stage_dialogue_open_id(StageDialogueRun *run, int id) {
    if (!run->data) return;
    const int index = dialogue_index(run->data, id);
    if (index >= 0) dialogue_queue(run, index);
}

/* The boss start scene: its messages (again, after a retry) wait for their delays. */
static inline void stage_dialogue_boss(StageDialogueRun *r) {
    for (int i = 0; r->data && i < r->data->message_count; i++) {
        if (!r->data->messages[i].boss && r->data->messages[i].kind != DIALOGUE_COMBAT) continue;
        r->done[i] = 0;
        r->wait[i] = -1.0f;
        if (r->data->messages[i].kind == DIALOGUE_BOSS) dialogue_queue(r, i);
    }
}

static inline void stage_dialogue_combat(StageDialogueRun *run) {
    for (int index = 0; run->data && index < run->data->message_count; index++)
        if (run->data->messages[index].kind == DIALOGUE_COMBAT) dialogue_queue(run, index);
}

/* SeqAct_BsWinMessage: Beck died in a boss battle; the boss gloats with one of its lines, picked at random. */
static inline void stage_dialogue_defeat(StageDialogueRun *run, unsigned pick) {
    int count = 0;
    for (int index = 0; run->data && index < run->data->message_count; index++)
        count += run->data->messages[index].kind == DIALOGUE_DEFEAT;
    if (!count) return;
    pick %= (unsigned)count;
    for (int index = 0; index < run->data->message_count; index++) {
        if (run->data->messages[index].kind != DIALOGUE_DEFEAT || pick--) continue;
        run->done[index] = 0;
        dialogue_queue(run, index);
        return;
    }
}

/* A boss message is pending or on screen (the start scene holds Beck and the boss). */
static inline int stage_dialogue_boss_busy(const StageDialogueRun *r) {
    if (!r->data) return 0;
    if (r->current >= 0 && r->data->messages[r->current].boss && message_active(&r->msg)) return 1;
    for (int i = 0; i < r->data->message_count; i++)
        if (r->data->messages[i].boss && r->wait[i] >= 0.0f) return 1;
    return 0;
}

/* SeqAct_BsDefeatMessage: the beaten boss's last words after the kill room. */
static inline void stage_dialogue_defeated(StageDialogueRun *run) {
    for (int index = 0; run->data && index < run->data->message_count; index++)
        if (run->data->messages[index].kind == DIALOGUE_DEFEATED) {
            run->done[index] = 0;
            dialogue_queue(run, index);
        }
}

static inline int stage_dialogue_defeated_busy(const StageDialogueRun *run) {
    for (int index = 0; run->data && index < run->data->message_count; index++)
        if (run->data->messages[index].kind == DIALOGUE_DEFEATED &&
            (run->wait[index] >= 0.0f || (run->current == index && message_active(&run->msg))))
            return 1;
    return 0;
}

/* Message id is waiting to open or on screen. */
static inline int stage_dialogue_busy(const StageDialogueRun *run, int id) {
    if (!run->data) return 0;
    const int index = dialogue_index(run->data, id);
    if (index < 0) return 0;
    return run->wait[index] >= 0.0f || (run->current == index && message_active(&run->msg));
}

static inline void dialogue_stop_voice(StageDialogueRun *run, AudioMixer *mixer) {
    if (!mixer || !run->msg.pages || run->msg.page < 0) return;
    const char *name = run->msg.pages[run->msg.page].cue;
    int cue = run->msg.bank && name ? audio_find_cue(run->msg.bank, name) : -1;
    if (cue < 0 && run->msg.voices && name) {
        cue = audio_find_cue(run->msg.voices, name);
        if (cue >= 0) cue += AUDIO_BANK_CUE;
    }
    if (cue >= 0) audio_stop_cue(mixer, cue);
}

/* A scene's skip (SeqAct_CloseMessage): message id closes or stops waiting, without its follow-ups. */
static inline void stage_dialogue_close(StageDialogueRun *run, AudioMixer *mixer, int id) {
    if (!run->data) return;
    const int index = dialogue_index(run->data, id);
    if (index < 0) return;
    run->wait[index] = -1.0f;
    if (run->current != index) return;
    dialogue_stop_voice(run, mixer);
    message_stop(&run->msg);
    run->current = -1;
}

/* A level reload re-arms a scene: message id may open again. */
static inline void stage_dialogue_rearm(StageDialogueRun *run, AudioMixer *mixer, int id) {
    if (!run->data) return;
    const int index = dialogue_index(run->data, id);
    if (index < 0) return;
    stage_dialogue_close(run, mixer, id);
    run->done[index] = 0;
}

/* held: the game holds Beck (a cutscene, a dialogue hold). Messages shown while he plays are never skipped: the button
   stays a jump. */
static inline int stage_dialogue_skip(StageDialogueRun *run, AudioMixer *mixer, int held) {
    if (!run->data) return 0;
    const int current = run->current;
    const int cinematic = current >= 0 ? run->data->messages[current].boss : stage_dialogue_boss_busy(run);
    if ((!message_active(&run->msg) || !held) && !cinematic) return 0;
    dialogue_stop_voice(run, mixer);
    message_stop(&run->msg);
    run->current = -1;
    for (int index = 0; index < run->data->message_count; index++) {
        const DialogueMessage *message = &run->data->messages[index];
        if (cinematic && message->boss) {
            run->done[index] = 1;
            run->wait[index] = -1;
        } else if (!run->manual[index] && !cinematic && current >= 0 && message->kind == DIALOGUE_AFTER &&
                   message->after == run->data->messages[current].id) dialogue_queue(run, index);
    }
    return 1;
}

/* Respawn during the boss scene: its messages close and wait for the next boss start. */
static inline void stage_dialogue_cancel_boss(StageDialogueRun *r) {
    if (!r->data) return;
    if (r->current >= 0 && (r->data->messages[r->current].boss ||
                            r->data->messages[r->current].kind == DIALOGUE_COMBAT)) {
        message_stop(&r->msg);
        r->current = -1;
    }
    for (int i = 0; i < r->data->message_count; i++)
        if (r->data->messages[i].boss || r->data->messages[i].kind == DIALOGUE_COMBAT) r->wait[i] = -1.0f;
}

static inline int dialogue_touching(const DialogueMessage *m, const Player *p) {
    const float z = p->z + 64.0f;  /* the collision cylinder centre */
    return p->y + 34.0f >= m->box[0] && p->y - 34.0f <= m->box[2] && z + 64.0f >= m->box[1] && z - 64.0f <= m->box[3];
}

/* allowed: Beck is in play (no cutscene of the stage holds the screen). */
static inline void stage_dialogue_update(StageDialogueRun *r, AudioMixer *mixer, const Player *p, int allowed,
                                         float dt) {
    r->ended_id = -1;
    if (!r->data) return;
    const StageDialogue *d = r->data;
    for (int i = 0; i < d->message_count; i++)
        if (!r->manual[i] && d->messages[i].kind == DIALOGUE_TOUCH && p->dead_time <= 0.0f &&
            dialogue_touching(&d->messages[i], p))
            dialogue_queue(r, i);
    for (int i = 0; i < d->message_count; i++) {
        if (r->wait[i] < 0.0f) continue;
        r->wait[i] = fmaxf(0.0f, r->wait[i] - dt);
        if (r->wait[i] > 0.0f || message_active(&r->msg) || (!allowed && !d->messages[i].boss)) continue;
        r->wait[i] = -1.0f;
        r->done[i] = 1;
        if ((r->conditions & DIALOGUE_RAY_PLAYER) && d->messages[i].kind != DIALOGUE_SCRIPTED) {
            r->ended_id = d->messages[i].id;
            for (int k = 0; k < d->message_count; k++)
                if (!r->manual[k] && d->messages[k].kind == DIALOGUE_AFTER && d->messages[k].after == r->ended_id)
                    dialogue_queue(r, k);
            continue;
        }
        r->current = i;
        message_open(&r->msg, mixer, d->pages, d->messages[i].first, d->messages[i].count);
    }
    message_update(&r->msg, mixer, dt);
    if (r->msg.ended && r->current >= 0) {
        const int ended = d->messages[r->current].id;
        r->ended_id = ended;
        r->current = -1;
        for (int i = 0; i < d->message_count; i++)
            if (!r->manual[i] && d->messages[i].kind == DIALOGUE_AFTER && d->messages[i].after == ended)
                dialogue_queue(r, i);
    }
}

/* Zero-based EndPage<n> for MSnnnn in this dialogue update, or -1. The last page can end in
   the same update as EndMessage, after current has already been cleared. */
static inline int stage_dialogue_end_page(const StageDialogueRun *r, int id) {
    if (!r->data || r->msg.end_page < 0) return -1;
    int index = r->current;
    if (index < 0 && r->msg.ended) index = dialogue_index(r->data, r->ended_id);
    if (index < 0 || r->data->messages[index].id != id) return -1;
    return r->msg.end_page - r->data->messages[index].first;
}

static inline const MessagePlayer *stage_dialogue_message(const StageDialogueRun *r) {
    return message_active(&r->msg) ? &r->msg : NULL;
}

/* A message other than a mid-fight combat line is on screen. */
static inline int stage_dialogue_open(const StageDialogueRun *run) {
    return run->data && run->current >= 0 && message_active(&run->msg) &&
           run->data->messages[run->current].kind != DIALOGUE_COMBAT;
}

#endif
