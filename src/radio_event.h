#ifndef MN9_RADIO_EVENT_H
#define MN9_RADIO_EVENT_H

/* Radio Tower after the middle boss (Map09_RT_Persistent00 SubSequenceHangable Event00Base / NormalEvent /
   OfficialEvent): Aviator flies past the carrier with six Zk03; without Capitol cleared the Zk03 fire on the carrier
   and it crashes, with Capitol cleared Countershade shoots them down. The Kismet graph is transcribed below; actor
   placements, model native transforms, notes and Matinees come from stages/rt/event.bin. */

#include "radio_tower.h"
#include "particles.h"
#include "stage_dialogue.h"

enum { RADIO_EVENT_NOTES = 13, RADIO_EVENT_ACTORS = 25, RADIO_EVENT_MODELS = 6, RADIO_EVENT_MATINEES = 25 };
enum { REM_BS06, REM_ZK03, REM_BOMB, REM_BS08, REM_BIT, REM_GM01 };
enum { REA_BS06 = 0, REA_ZK03 = 1, REA_MISSILE = 7, REA_BOMB = 13, REA_BS08 = 19, REA_BIT, REA_SHELL, REA_SHELL_ATK,
       REA_RIDE, REA_DEMO };
/* write_event EVENT_MATINEES order. */
enum { REI_ENTRY, REI_STAY, REI_RISE, REI_ZK_STAY, REI_ZK_ATTACK, REI_ZK_LEAVE, REI_LEAVE, REI_MISSILE,
       REI_BS08_SIT = 13, REI_BIT_STAY, REI_BIT_SPIN, REI_SHELL_EFF, REI_SHELL, REI_BS08_LEAVE, REI_BS08_ARRIVE,
       REI_MISSILE_STAY, REI_DAMAGE, REI_ESCAPE, REI_BIT_SPREAD, REI_FLYBY };
enum { REN_11, REN_12, REN_16, REN_17, REN_18, REN_19, REN_20, REN_21, REN_22, REN_23, REN_24, REN_25, REN_27 };
#define RADIO_EVENT_KEYS 8

typedef struct {
    float time, rate;
    char clip[32];
    uint32_t flags; /* 1 looping, 2 SlotA overlay */
} RadioEventAnim;

typedef struct {
    char name[16];
    OilFoothold pos, rot;
    unsigned anim_count, event_count, sound_count;
    RadioEventAnim anims[RADIO_EVENT_KEYS];
    struct { float time; char name[16]; } events[RADIO_EVENT_KEYS];
    struct { float time; char cue[48]; } sounds[RADIO_EVENT_KEYS];
} RadioEventGroup;

typedef struct {
    float length;
    unsigned group_count;
    RadioEventGroup groups[2];
} RadioEventMatinee;

typedef struct {
    int visible, playing, looping, matinee, group, parent;
    const char *socket;
    float time, clock;
    float pos[3], basis[3][3], start_pos[3], start_basis[3][3];
} RadioEventActor;

typedef struct { float at; uint8_t op, a, b, c; } RadioEventAction;

typedef struct {
    const char *system;
    int actor, note, handle, done, oneshot;
    const char *socket;
} RadioEventFx;

enum { REO_PLAY, REO_LOOP, REO_STOP, REO_SHOW, REO_HIDE, REO_TELEPORT, REO_DETACH, REO_FX, REO_FX_NOTE, REO_KILL_FX,
       REO_SOUND, REO_DIALOGUE, REO_CRUSH, REO_END, REO_ZK03_RISE, REO_MISSILE, REO_ZK03_LEAVE, REO_BURST };

typedef struct {
    int loaded, official, active, started, ended, crushed, skip_enabled, skipping, entry_done, step, hook_message;
    float notes[RADIO_EVENT_NOTES][3];
    int32_t note_rotations[RADIO_EVENT_NOTES][3];
    unsigned models[RADIO_EVENT_ACTORS];
    float placements[RADIO_EVENT_ACTORS][3];
    int32_t rotations[RADIO_EVENT_ACTORS][3];
    float native_origin[RADIO_EVENT_MODELS][3];
    int32_t native_rotation[RADIO_EVENT_MODELS][3];
    RadioEventMatinee matinees[RADIO_EVENT_MATINEES];
    const Character *characters[RADIO_EVENT_MODELS];
    RadioEventActor actors[RADIO_EVENT_ACTORS];
    RadioEventAction queue[128];
    unsigned queue_count;
    RadioEventFx fx[24];
    unsigned fx_count;
    const char *sounds[16];
    int sound_main[16];
    unsigned sound_count, rotor_on, line_on, floor_on, flames_on;
    int dialogue_id, shake;
    float clock, fade, skip_time;
    float flyby_trigger[3], flyby_radius, flyby_height, flyby_time;
    int flyby; /* 0 waiting, 1 flying, 2 done */
    uint32_t posed;
    float skin[RADIO_EVENT_ACTORS][128][12];
} RadioEvent;

static inline void radio_event_basis(const float pitch, float yaw, float roll, float basis[3][3]) {
    const float angles[3] = {pitch, yaw, roll};
    radio_rotation_basis(angles, basis);
}

static inline void radio_event_units(const int32_t units[3], float basis[3][3]) {
    const float k = 6.28318530718f / 65536;
    radio_event_basis(units[0] * k, units[1] * k, units[2] * k, basis);
}

static inline void radio_event_actor_reset(RadioEvent *event, int index) {
    RadioEventActor *actor = &event->actors[index];
    memset(actor, 0, sizeof(*actor));
    actor->matinee = actor->group = actor->parent = -1;
    memcpy(actor->pos, event->placements[index], sizeof(actor->pos));
    radio_event_units(event->rotations[index], actor->basis);
}

static inline void radio_event_play(RadioEvent *event, int index, int matinee, int looping);

static inline void radio_event_reset(RadioEvent *event) {
    const int loaded = event->loaded, official = event->official;
    event->active = event->started = event->ended = event->crushed = event->skip_enabled = event->skipping = 0;
    event->entry_done = event->step = 0;
    event->queue_count = event->fx_count = event->sound_count = 0;
    event->rotor_on = event->line_on = event->floor_on = event->flames_on = 0;
    event->dialogue_id = -1;
    event->shake = 0;
    event->clock = event->fade = event->skip_time = 0;
    event->hook_message = 0;
    event->flyby = 0;
    event->flyby_time = 0;
    event->posed = 0;
    if (!loaded) return;
    for (int index = 0; index < RADIO_EVENT_ACTORS; index++) radio_event_actor_reset(event, index);
    /* Main_Sequence level start: the bombs ride Aviator's L/R_Mis2..4, the missiles each Zk03's gunpod. */
    static const char *const bombs[6] = {"R_Mis2", "R_Mis3", "R_Mis4", "L_Mis2", "L_Mis3", "L_Mis4"};
    for (int index = 0; index < 6; index++) {
        event->actors[REA_BOMB + index].parent = REA_BS06;
        event->actors[REA_BOMB + index].socket = bombs[index];
        event->actors[REA_MISSILE + index].parent = REA_ZK03 + index;
        event->actors[REA_MISSILE + index].socket = "Fire";
    }
    /* ChkOfficiaResidence: Countershade waits seated on his ride (SeqAct_Interp_22 / _9) or is destroyed. */
    if (official) {
        for (int index = REA_BS08; index <= REA_RIDE; index++) event->actors[index].visible = index == REA_BS08 ||
            index == REA_BIT || index == REA_RIDE;
        radio_event_play(event, REA_BS08, REI_BS08_SIT, 1);
        radio_event_play(event, REA_BIT, REI_BIT_STAY, 1);
    }
}

static inline int radio_event_curve(OilFoothold *curve, float length, const uint8_t *data, size_t size, size_t *at) {
    memset(curve, 0, sizeof(*curve));
    if (size - *at < 4) return 0;
    uint32_t count;
    memcpy(&count, data + *at, 4);
    if (!count) {
        *at += 4;
        return 1;
    }
    curve->length = length;
    return radio_airship_parse_curve(curve, data, size, at);
}

static inline int radio_event_parse(RadioEvent *event, const uint8_t *data, size_t size, int official) {
    memset(event, 0, sizeof(*event));
    size_t at = 8;
    uint32_t version;
    if (!data || size < at || memcmp(data, "MN9Y", 4)) return 0;
    memcpy(&version, data + 4, 4);
    if (version != 1) return 0;
    const size_t fixed = RADIO_EVENT_NOTES * 24 + RADIO_EVENT_ACTORS * 28 + (RADIO_EVENT_MODELS - 1) * 24;
    if (size - at < fixed) return 0;
    for (int note = 0; note < RADIO_EVENT_NOTES; note++, at += 24) {
        memcpy(event->notes[note], data + at, 12);
        memcpy(event->note_rotations[note], data + at + 12, 12);
        for (int axis = 0; axis < 3; axis++) if (!isfinite(event->notes[note][axis])) return 0;
    }
    for (int index = 0; index < RADIO_EVENT_ACTORS; index++, at += 28) {
        memcpy(&event->models[index], data + at, 4);
        memcpy(event->placements[index], data + at + 4, 12);
        memcpy(event->rotations[index], data + at + 16, 12);
        if (event->models[index] >= RADIO_EVENT_MODELS) return 0;
        for (int axis = 0; axis < 3; axis++) if (!isfinite(event->placements[index][axis])) return 0;
    }
    for (int model = 0; model < RADIO_EVENT_MODELS - 1; model++, at += 24) {
        memcpy(event->native_origin[model], data + at, 12);
        memcpy(event->native_rotation[model], data + at + 12, 12);
        for (int axis = 0; axis < 3; axis++) if (!isfinite(event->native_origin[model][axis])) return 0;
    }
    for (int index = 0; index < RADIO_EVENT_MATINEES; index++) {
        RadioEventMatinee *matinee = &event->matinees[index];
        if (size - at < 8) return 0;
        memcpy(&matinee->length, data + at, 4);
        memcpy(&matinee->group_count, data + at + 4, 4);
        at += 8;
        if (!(matinee->length > 0 && matinee->length < 600) || !matinee->group_count || matinee->group_count > 2)
            return 0;
        for (unsigned g = 0; g < matinee->group_count; g++) {
            RadioEventGroup *group = &matinee->groups[g];
            if (size - at < 16) return 0;
            memcpy(group->name, data + at, 16);
            at += 16;
            if (!memchr(group->name, 0, 16)) return 0;
            if (!radio_event_curve(&group->pos, matinee->length, data, size, &at) ||
                !radio_event_curve(&group->rot, matinee->length, data, size, &at)) return 0;
            if (size - at < 4) return 0;
            memcpy(&group->anim_count, data + at, 4);
            at += 4;
            if (group->anim_count > RADIO_EVENT_KEYS || size - at < group->anim_count * 44u) return 0;
            for (unsigned k = 0; k < group->anim_count; k++, at += 44) {
                RadioEventAnim *anim = &group->anims[k];
                memcpy(&anim->time, data + at, 4);
                memcpy(anim->clip, data + at + 4, 32);
                memcpy(&anim->rate, data + at + 36, 4);
                memcpy(&anim->flags, data + at + 40, 4);
                if (!memchr(anim->clip, 0, 32) || !isfinite(anim->time) || !(anim->rate > 0)) return 0;
            }
            if (size - at < 4) return 0;
            memcpy(&group->event_count, data + at, 4);
            at += 4;
            if (group->event_count > RADIO_EVENT_KEYS || size - at < group->event_count * 20u) return 0;
            for (unsigned k = 0; k < group->event_count; k++, at += 20) {
                memcpy(&group->events[k].time, data + at, 4);
                memcpy(group->events[k].name, data + at + 4, 16);
                if (!memchr(group->events[k].name, 0, 16)) return 0;
            }
            if (size - at < 4) return 0;
            memcpy(&group->sound_count, data + at, 4);
            at += 4;
            if (group->sound_count > RADIO_EVENT_KEYS || size - at < group->sound_count * 52u) return 0;
            for (unsigned k = 0; k < group->sound_count; k++, at += 52) {
                memcpy(&group->sounds[k].time, data + at, 4);
                memcpy(group->sounds[k].cue, data + at + 4, 48);
                if (!memchr(group->sounds[k].cue, 0, 48)) return 0;
            }
        }
    }
    if (size - at != 20) return 0;
    memcpy(event->flyby_trigger, data + at, 12);
    memcpy(&event->flyby_radius, data + at + 12, 4);
    memcpy(&event->flyby_height, data + at + 16, 4);
    at += 20;
    if (!(event->flyby_radius > 0) || !(event->flyby_height > 0)) return 0;
    if (at != size) return 0;
    event->loaded = 1;
    event->official = official != 0;
    radio_event_reset(event);
    return 1;
}

static inline int radio_event_load(RadioEvent *event, const char *path, int official) {
    size_t size = 0;
    uint8_t *data = path ? file_read_all(path, &size) : NULL;
    const int ok = radio_event_parse(event, data, size, official);
    free(data);
    return ok;
}

static inline void radio_event_at(RadioEvent *event, float delay, int op, int a, int b, int c) {
    if (event->queue_count >= sizeof(event->queue) / sizeof(event->queue[0])) return;
    event->queue[event->queue_count++] = (RadioEventAction){event->clock + delay, (uint8_t)op, (uint8_t)a, (uint8_t)b,
                                                            (uint8_t)c};
}

static inline void radio_event_play(RadioEvent *event, int index, int matinee, int looping) {
    RadioEventActor *actor = &event->actors[index];
    actor->matinee = matinee;
    actor->group = 0;
    actor->time = 0;
    actor->playing = 1;
    actor->looping = looping;
    memcpy(actor->start_pos, actor->pos, sizeof(actor->pos));
    memcpy(actor->start_basis, actor->basis, sizeof(actor->basis));
}

static inline void radio_event_fx(RadioEvent *event, const char *system, int actor, const char *socket, int note) {
    if (event->fx_count >= sizeof(event->fx) / sizeof(event->fx[0])) return;
    const int oneshot = note >= 0 || !strcmp(system, "explode");
    event->fx[event->fx_count++] = (RadioEventFx){system, actor, note, -1, 0, oneshot, socket};
}

/* SeqAct_Teleport: location and (bUpdateRotation default) rotation of the note. */
static inline void radio_event_teleport(RadioEvent *event, int index, int note) {
    memcpy(event->actors[index].pos, event->notes[note], sizeof(float) * 3);
    radio_event_units(event->note_rotations[note], event->actors[index].basis);
}

static inline void radio_event_sound(RadioEvent *event, const char *cue, int main_bank) {
    if (event->sound_count >= sizeof(event->sounds) / sizeof(event->sounds[0])) return;
    event->sound_main[event->sound_count] = main_bank;
    event->sounds[event->sound_count++] = cue;
}

static inline void radio_event_hide(RadioEvent *event, int index) {
    event->actors[index].visible = event->actors[index].playing = 0;
    for (unsigned fx = 0; fx < event->fx_count; fx++)
        if (event->fx[fx].actor == index) event->fx[fx].done = 1;
}

/* Matinee group at time t relative to its first key (IMF_RelativeToInitial: Actor * inv(Key0) * Key(t)). */
static inline void radio_event_apply(RadioEventActor *actor, const RadioEventGroup *group, float time) {
    float key_pos[3] = {0}, zero_pos[3] = {0}, key[3][3], zero[3][3], relative[3][3], inverse[3][3];
    const float k = .01745329252f;
    radio_event_basis(0, 0, 0, key);
    radio_event_basis(0, 0, 0, zero);
    if (group->pos.key_count)
        for (int axis = 0; axis < 3; axis++) {
            key_pos[axis] = oil_key_curve(&group->pos, time, axis);
            zero_pos[axis] = oil_key_curve(&group->pos, 0, axis);
        }
    if (group->rot.key_count) {
        radio_event_basis(oil_key_curve(&group->rot, time, 1) * k, oil_key_curve(&group->rot, time, 2) * k,
                          oil_key_curve(&group->rot, time, 0) * k, key);
        radio_event_basis(oil_key_curve(&group->rot, 0, 1) * k, oil_key_curve(&group->rot, 0, 2) * k,
                          oil_key_curve(&group->rot, 0, 0) * k, zero);
    }
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) inverse[row][column] = zero[column][row];
    float delta[3];
    for (int axis = 0; axis < 3; axis++) {
        delta[axis] = 0;
        for (int c = 0; c < 3; c++) delta[axis] += (key_pos[c] - zero_pos[c]) * inverse[c][axis];
    }
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) {
            relative[row][column] = 0;
            for (int c = 0; c < 3; c++) relative[row][column] += key[row][c] * inverse[c][column];
        }
    for (int axis = 0; axis < 3; axis++) {
        actor->pos[axis] = actor->start_pos[axis];
        for (int c = 0; c < 3; c++) actor->pos[axis] += delta[c] * actor->start_basis[c][axis];
    }
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) {
            actor->basis[row][column] = 0;
            for (int c = 0; c < 3; c++) actor->basis[row][column] += relative[row][c] * actor->start_basis[c][column];
        }
}

static inline void radio_event_model(const RadioEvent *event, int index, float model[12]) {
    const RadioEventActor *actor = &event->actors[index];
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 3; column++) model[row * 3 + column] = actor->basis[row][column];
    memcpy(model + 9, actor->pos, 3 * sizeof(float));
    const unsigned type = event->models[index];
    if (type == REM_GM01) return;
    float native[3][3], mounted[12];
    radio_event_units(event->native_rotation[type], native);
    memcpy(mounted, model, sizeof(mounted));
    for (int axis = 0; axis < 3; axis++) {
        for (int row = 0; row < 3; row++) {
            model[row * 3 + axis] = 0;
            for (int c = 0; c < 3; c++) model[row * 3 + axis] += native[row][c] * mounted[c * 3 + axis];
        }
        model[9 + axis] = mounted[9 + axis];
        for (int c = 0; c < 3; c++) model[9 + axis] += event->native_origin[type][c] * model[c * 3 + axis];
    }
}

/* The actor's base clip/time and the SlotA overlay of its current Matinee group. */
static inline int radio_event_compute_pose(const RadioEvent *event, int index, float skin[128][12]) {
    const RadioEventActor *actor = &event->actors[index];
    const Character *character = event->characters[event->models[index]];
    if (!character || character->bone_count > 128) return 0;
    const RadioEventGroup *group = actor->matinee >= 0 ? &event->matinees[actor->matinee].groups[actor->group] : NULL;
    AnimLayer base = {-1, 0, 1}, overlay = {-1, actor->clock, 1};
    for (unsigned key = 0; group && key < group->anim_count; key++) {
        const RadioEventAnim *anim = &group->anims[key];
        if (anim->time > actor->time + 1e-4f) continue;
        const int clip = character_clip(character, anim->clip);
        if (clip < 0) continue;
        if (anim->flags & 2) overlay = (AnimLayer){clip, actor->clock * anim->rate, 1};
        else base = (AnimLayer){clip, (actor->time - anim->time) * anim->rate, (int)(anim->flags & 1)};
    }
    if (base.clip < 0) {
        static const char *const idle[RADIO_EVENT_MODELS] = {"Bs06_Stay", "Zk03_Stay", NULL, "Bs08_StaySit", "Bs08bit_Stay",
                                                             NULL};
        const char *name = idle[event->models[index]];
        base = (AnimLayer){name ? character_clip(character, name) : -1, actor->clock, 1};
    }
    if (base.clip < 0) {
        const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        for (uint32_t bone = 0; bone < character->bone_count; bone++) memcpy(skin[bone], identity, sizeof(identity));
        return 1;
    }
    if (event->models[index] == REM_BS06) {
        const AnimLayer overlays[2] = {{character_clip(character, "Bs06_propeller"), actor->clock, 1},
                                       {character_clip(character, "Bs06_JetRotation"), actor->clock, 1}};
        const float weights[2] = {1, 1};
        const uint8_t masks[2] = {1, 2};
        if (overlays[0].clip >= 0 && overlays[1].clip >= 0) {
            character_pose_layers(character, NULL, &base, 1, overlays, weights, masks, 2, skin);
            return 1;
        }
    }
    (void)overlay;
    character_pose(character, NULL, &base, 1, NULL, 0, 0, skin);
    return 1;
}

/* Cached per frame: radio_event_update clears the cache before stepping actors in index order (parents first). */
static inline const float (*radio_event_pose(RadioEvent *event, int index))[12] {
    if (!(event->posed & (1u << index))) {
        if (!radio_event_compute_pose(event, index, event->skin[index])) return NULL;
        event->posed |= 1u << index;
    }
    return (const float (*)[12])event->skin[index];
}

static inline int radio_event_socket(RadioEvent *event, int index, const char *socket, float out[3]) {
    const Character *character = event->characters[event->models[index]];
    memcpy(out, event->actors[index].pos, 3 * sizeof(float));
    if (!character || !socket) return 0;
    const float (*skin)[12] = radio_event_pose(event, index);
    float model[12];
    if (!skin) return 0;
    radio_event_model(event, index, model);
    return character_socket(character, socket, skin, model, out);
}

static inline void radio_event_dialogue(RadioEvent *event, int id) { event->dialogue_id = id; }

static inline void radio_event_crush(RadioEvent *event) {
    if (event->crushed) return;
    event->crushed = 1;
    radio_event_fx(event, "gm31_crash", -1, NULL, -1);
}

/* Event00Base, reached from Event00Base_Death_In (+0.5 s BossGauge delay) or _NotDeath_In (+1 s PlayerDemo delay). */
static inline void radio_event_start(RadioEvent *event) {
    if (!event->loaded || event->started) return;
    event->started = event->active = 1;
    event->skip_enabled = 1;
    radio_event_dialogue(event, 6);
    static const int notes[6] = {REN_18, REN_17, REN_19, REN_11, REN_16, REN_12};
    for (int index = 0; index < 6; index++) {
        radio_event_teleport(event, REA_ZK03 + index, notes[index]);
        event->actors[REA_ZK03 + index].visible = 1;
        event->actors[REA_MISSILE + index].visible = 1;
        event->actors[REA_BOMB + index].visible = 1;
    }
    event->actors[REA_BS06].visible = 1;
    radio_event_play(event, REA_BS06, REI_ENTRY, 0);
}

/* Zk03Move: each Zk03 rises (InterpData_23) after its own delay, then loops Zk03StayData. */
static inline void radio_event_rise(RadioEvent *event) {
    static const float delays[6] = {.2f, 0, .1f, .4f, .3f, .4f};
    for (int index = 0; index < 6; index++) radio_event_at(event, delays[index], REO_ZK03_RISE, REA_ZK03 + index, 0, 0);
}

static inline void radio_event_mark(RadioEvent *event, int index, const char *name) {
    if (!strcmp(name, "Eff00") || !strcmp(name, "JetEff")) {
        radio_event_fx(event, "bs06_jet", index, "R_Jet", -1);
        radio_event_fx(event, "bs06_jet", index, "L_Jet", -1);
        radio_event_fx(event, "bs06_remiges", index, "R_Wing", -1);
        radio_event_fx(event, "bs06_remiges", index, "L_Wing", -1);
    } else if (!strcmp(name, "Eff00End")) {
        for (unsigned fx = 0; fx < event->fx_count; fx++)
            if (event->fx[fx].actor == index) event->fx[fx].done = 1;
    } else if (!strcmp(name, "Zk03Move")) {
        if (event->actors[index].matinee == REI_ENTRY) radio_event_rise(event);
        else {
            static const float delays[6] = {.3f, .1f, .2f, .1f, 0, .3f};
            for (int zk = 0; zk < 6; zk++) radio_event_at(event, delays[zk], REO_ZK03_LEAVE, REA_ZK03 + zk, 0, 0);
        }
    } else if (!strcmp(name, "Atk00")) {
        const int zk = index - REA_ZK03;
        radio_event_fx(event, "zk22_missile", REA_MISSILE + zk, NULL, -1);
        radio_event_sound(event, "zk03_missile", 0);
        RadioEventActor *missile = &event->actors[REA_MISSILE + zk];
        missile->parent = -1;
        radio_event_play(event, REA_MISSILE + zk, REI_MISSILE + event->step, 0);
        if (event->step == 2) radio_event_at(event, 0, REO_CRUSH, 0, 0, 0);
    } else if (!strcmp(name, "Nexit")) {
        static const int order[6] = {4, 0, 1, 2, 3, 5};
        if (++event->step < 6) radio_event_at(event, 0, REO_MISSILE, REA_ZK03 + order[event->step], 0, 0);
    } else if (!strcmp(name, "MissilEff00")) {
        radio_event_fx(event, "explode", index, NULL, -1);
        radio_event_sound(event, "bomb", 1);
        event->shake = 1;
        radio_event_hide(event, index);
    } else if (!strncmp(name, "Explosion0", 10) && name[10] >= '1' && name[10] <= '6') {
        /* SeqAct_Interp_12 explosions: a burst at the note, the Zk03 destroyed 0.3 s later. */
        static const int notes[6] = {REN_22, REN_23, REN_24, REN_25, REN_21, REN_20};
        static const int targets[6] = {4, 0, 1, 2, 3, 5};
        const int shot = name[10] - '1';
        radio_event_fx(event, "explode", -1, NULL, notes[shot]);
        radio_event_at(event, .3f, REO_BURST, REA_ZK03 + targets[shot], 0, 0);
    }
}

/* A Matinee completed (SeqAct_Interp Completed outputs). */
static inline void radio_event_completed(RadioEvent *event, int index, int matinee) {
    if (matinee == REI_ENTRY) {
        event->entry_done = 1;
        radio_event_play(event, REA_BS06, REI_STAY, 1);
    } else if (matinee == REI_RISE || matinee == REI_ZK_ATTACK) radio_event_play(event, index, REI_ZK_STAY, 1);
    else if (matinee == REI_ZK_LEAVE) radio_event_hide(event, index);
    else if (matinee == REI_LEAVE || matinee == REI_ESCAPE) {
        for (int bomb = 0; bomb < 6; bomb++) radio_event_hide(event, REA_BOMB + bomb);
        radio_event_hide(event, REA_BS06);
        if (matinee == REI_ESCAPE) {
            radio_event_fx(event, "gm01_vernier", REA_RIDE, NULL, -1);
            radio_event_play(event, REA_BS08, REI_BS08_ARRIVE, 0);
            radio_event_play(event, REA_RIDE, REI_BS08_ARRIVE, 0);
            event->actors[REA_RIDE].group = 1;
        }
    } else if (matinee == REI_BIT_SPREAD) {
        radio_event_play(event, REA_BIT, REI_BIT_SPIN, 1);
        radio_event_play(event, REA_SHELL, REI_SHELL, 0);
    } else if (matinee == REI_SHELL) {
        radio_event_hide(event, REA_SHELL);
        radio_event_play(event, REA_SHELL_ATK, REI_SHELL_EFF, 0);
        radio_event_play(event, REA_BS06, REI_DAMAGE, 0);
        radio_event_dialogue(event, 8);
    } else if (matinee == REI_BS08_ARRIVE && index == REA_BS08) radio_event_dialogue(event, 11);
    else if (matinee == REI_BS08_LEAVE && index == REA_BS08) {
        for (int actor = REA_BS08; actor <= REA_RIDE; actor++) radio_event_hide(event, actor);
    } else if (matinee == REI_SHELL_EFF) radio_event_hide(event, REA_SHELL_ATK);    else if (matinee == REI_FLYBY) event->flyby_time = -5; /* Delay_10 5 s -> Destroy_11 */}

/* A message closed (GFxEvent_FSCommand MSxxxx EndMessage). */
static inline void radio_event_message_end(RadioEvent *event, int id) {
    if (!event->started || event->skipping) return;
    if (id == 6) radio_event_dialogue(event, 7);
    else if (id == 7) event->step = -1; /* SeqCond_CompareBool_5 polls until the entry Matinee completed */
    else if (id == 9) {
        event->skip_enabled = 0;
        radio_event_dialogue(event, 10);
        radio_event_at(event, .5f, REO_END, 0, 0, 0);
    } else if (id == 8) {
        radio_event_play(event, REA_BS06, REI_ESCAPE, 0);
    } else if (id == 11) {
        event->skip_enabled = 0;
        radio_event_play(event, REA_BS08, REI_BS08_LEAVE, 0);
        radio_event_play(event, REA_BIT, REI_BS08_LEAVE, 0);
        radio_event_play(event, REA_RIDE, REI_BS08_LEAVE, 0);
        event->actors[REA_RIDE].group = 1;
        radio_event_at(event, 0, REO_END, 0, 0, 0);
    }
}

/* NormalEvent_In / OfficialEvent_In, once both MS0007 closed and the entry Matinee completed. */
static inline void radio_event_branch(RadioEvent *event) {
    if (event->official) {
        radio_event_teleport(event, REA_BIT, REN_27);
        radio_event_teleport(event, REA_SHELL, REN_27);
        radio_event_teleport(event, REA_SHELL_ATK, REN_27);
        radio_event_fx(event, "bs08_shell_omen", REA_SHELL, NULL, -1);
        radio_event_fx(event, "bs08_shell", REA_SHELL_ATK, NULL, -1);
        radio_event_play(event, REA_BIT, REI_BIT_SPREAD, 0);
        for (int index = 0; index < 6; index++) radio_event_play(event, REA_MISSILE + index, REI_MISSILE_STAY, 1);
    } else {
        event->step = 0;
        radio_event_at(event, 0, REO_MISSILE, REA_ZK03 + 4, 0, 0);
    }
}

static inline void radio_event_skip(RadioEvent *event) {
    if (!event->active || !event->skip_enabled || event->skipping) return;
    event->skipping = 1;
    event->skip_enabled = 0;
    event->skip_time = 0;
    event->dialogue_id = -1;
}

static inline void radio_event_action(RadioEvent *event, const RadioEventAction *action) {
    switch (action->op) {
    case REO_ZK03_RISE: radio_event_play(event, action->a, REI_RISE, 0); break;
    case REO_ZK03_LEAVE:
        if (event->actors[action->a].visible) radio_event_play(event, action->a, REI_ZK_LEAVE, 0);
        break;
    case REO_MISSILE: radio_event_play(event, action->a, REI_ZK_ATTACK, 0); break;
    case REO_CRUSH:
        radio_event_crush(event);
        radio_event_dialogue(event, 9);
        radio_event_at(event, 3, REO_PLAY, REA_BS06, REI_LEAVE, 0);
        break;
    case REO_PLAY: radio_event_play(event, action->a, action->b, 0); break;
    case REO_BURST:
        radio_event_hide(event, action->a);
        radio_event_hide(event, action->a - REA_ZK03 + REA_MISSILE);
        radio_event_sound(event, "bomb", 1);
        break;
    case REO_END:
        event->ended = 1;
        event->skip_enabled = 0;
        break;
    }
}

/* One frame. message_end: the dialogue id that closed this frame or -1. */
static inline void radio_event_update(RadioEvent *event, int message_end, float dt) {
    if (!event->loaded || !(dt >= 0) || !isfinite(dt)) return;
    event->posed = 0;
    for (int index = 0; index < RADIO_EVENT_ACTORS; index++) event->actors[index].clock += dt;
    if (event->active) event->clock += dt;
    if (event->active && event->skipping) {
        /* SubSeq_MiddleBossAfterEv_Skip: 1.5 s fade out, everything destroyed, 1.5 s fade in, then the hook. */
        event->skip_time += dt;
        event->fade = fminf(1, event->skip_time / 1.5f);
        if (event->skip_time >= 1.5f && event->skip_time - dt < 1.5f) {
            for (int index = 0; index < RADIO_EVENT_ACTORS; index++) radio_event_hide(event, index);
            event->queue_count = 0;
            if (!event->official) radio_event_crush(event);
        }
        if (event->skip_time >= 1.5f) event->fade = fmaxf(0, 1 - (event->skip_time - 1.5f) / 1.5f);
        if (event->skip_time >= 3.5f) {
            event->ended = 1;
            event->active = event->skipping = 0;
        }
        return;
    }
    if (event->active && message_end >= 0) radio_event_message_end(event, message_end);
    if (event->active && event->step == -1 && event->entry_done) {
        event->step = 0;
        radio_event_branch(event);
    }
    for (unsigned index = 0; event->active && index < event->queue_count;) {
        if (event->queue[index].at > event->clock) {
            index++;
            continue;
        }
        const RadioEventAction action = event->queue[index];
        event->queue[index] = event->queue[--event->queue_count];
        radio_event_action(event, &action);
    }
    for (int index = 0; index < RADIO_EVENT_ACTORS; index++) {
        RadioEventActor *actor = &event->actors[index];
        if (actor->parent >= 0 && actor->visible) {
            float base[3];
            radio_event_socket(event, actor->parent, actor->socket, base);
            memcpy(actor->pos, base, sizeof(base));
            memcpy(actor->basis, event->actors[actor->parent].basis, sizeof(actor->basis));
        }
        if (!actor->playing || actor->matinee < 0) continue;
        event->posed &= ~(1u << index);
        const RadioEventMatinee *matinee = &event->matinees[actor->matinee];
        const RadioEventGroup *group = &matinee->groups[actor->group];
        const float previous = actor->time;
        float time = previous + dt;
        int completed = 0;
        if (actor->looping) time = fmodf(time, matinee->length);
        else if (time >= matinee->length) time = matinee->length, completed = 1;
        for (unsigned key = 0; key < group->event_count; key++) {
            const float at = group->events[key].time;
            if ((at >= previous && at < time) || (previous == 0 && at == 0 && time > 0))
                radio_event_mark(event, index, group->events[key].name);
        }
        for (unsigned key = 0; key < group->sound_count; key++) {
            const float at = group->sounds[key].time;
            if (!((at >= previous && at < time) || (previous == 0 && at == 0 && time > 0))) continue;
            const char *cue = group->sounds[key].cue;
            if (strstr(cue, "MainRotor")) {
                if (!event->rotor_on) radio_event_sound(event, "bs06_rotor", 0), event->rotor_on = 1;
            } else if (strstr(cue, "bs6_dash")) radio_event_sound(event, "bs06_dash", 0);
            else if (strstr(cue, "bs6_Move")) radio_event_sound(event, "bs06_move", 0);
            else if (strstr(cue, "bs8_shot")) radio_event_sound(event, "bs08_shot", 0);
            else if (strstr(cue, "bit_reflect")) radio_event_sound(event, "bs08_reflect", 0);
            else if (strstr(cue, "bit_spread")) radio_event_sound(event, "bs08_spread", 0);
            else if (strstr(cue, "make_line")) radio_event_sound(event, "bs08_line", 0), event->line_on = 1;
            else if (strstr(cue, "Foothold")) radio_event_sound(event, "gm01_move", 0), event->floor_on = 1;
        }
        actor->time = time;
        if (actor->playing) radio_event_apply(actor, group, time);
        if (completed) {
            actor->playing = 0;
            radio_event_completed(event, index, actor->matinee);
        }
    }
}

/* Spawns, moves and retires the effects, plays queued sounds. */
static inline void radio_event_effects(RadioEvent *event, EffectWorld *world, AudioMixer *mixer, const AudioBank *main_bank,
                                       const float ship[3]) {
    for (unsigned index = 0; world && index < event->fx_count;) {
        RadioEventFx *fx = &event->fx[index];
        float position[3] = {0};
        if (fx->note >= 0) memcpy(position, event->notes[fx->note], sizeof(position));
        else if (fx->actor >= 0) radio_event_socket(event, fx->actor, fx->socket, position);
        else if (ship) memcpy(position, ship, sizeof(position));
        if (!fx->done && fx->handle < 0) {
            const int system = effects_find(world->lib, fx->system);
            fx->handle = system >= 0 ? fx_spawn_impact(world, system, position) : -1;
            if (fx->handle < 0 || fx->oneshot) fx->done = 2;
        } else if (!fx->done && !fx_alive(world, fx->handle)) fx->done = 2;
        else if (!fx->done) fx_move(world, fx->handle, position);
        if (fx->done) {
            if (fx->done == 1 && fx->handle >= 0) fx_deactivate(world, fx->handle);
            event->fx[index] = event->fx[--event->fx_count];
            continue;
        }
        index++;
    }
    for (unsigned index = 0; mixer && index < event->sound_count; index++) {
        const AudioBank *bank = event->sound_main[index] ? main_bank : mixer->cue_bank;
        const int cue = bank ? audio_find_cue(bank, event->sounds[index]) : -1;
        if (cue < 0) continue;
        if (event->sound_main[index]) audio_play(mixer, cue, 1);
        else audio_play_bank_cue(mixer, cue, 1);
    }
    event->sound_count = 0;
    if (mixer && mixer->cue_bank) {
        const int rotor = audio_find_cue(mixer->cue_bank, "bs06_rotor");
        if (rotor >= 0 && event->rotor_on && !event->actors[REA_BS06].visible && !event->actors[REA_DEMO].visible) {
            audio_stop_cue(mixer, AUDIO_BANK_CUE + rotor);
            event->rotor_on = 0;
        }
        const int flames = audio_find_cue(mixer->cue_bank, "gm31_flames");
        if (flames >= 0 && event->crushed == 1 && !event->flames_on) {
            audio_play_bank_cue(mixer, flames, 1);
            event->flames_on = 1;
        }
        const int line = audio_find_cue(mixer->cue_bank, "bs08_line");
        if (line >= 0 && event->line_on && !event->actors[REA_SHELL].playing) {
            audio_stop_cue(mixer, AUDIO_BANK_CUE + line);
            event->line_on = 0;
        }
        const int floor = audio_find_cue(mixer->cue_bank, "gm01_move");
        if (floor >= 0 && event->floor_on && !event->actors[REA_RIDE].playing) {
            audio_stop_cue(mixer, AUDIO_BANK_CUE + floor);
            event->floor_on = 0;
        }
    }
}

/* The burning carrier is gone (Gm31 bEnd / death timer): its fire and loop stop. */
static inline void radio_event_retire(RadioEvent *event, AudioMixer *mixer) {
    for (unsigned index = 0; index < event->fx_count; index++)
        if (event->fx[index].actor < 0 && event->fx[index].note < 0) event->fx[index].done = 1;
    if (event->crushed) event->crushed = 2;
    if (mixer && mixer->cue_bank && event->flames_on) {
        const int flames = audio_find_cue(mixer->cue_bank, "gm31_flames");
        if (flames >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + flames);
        event->flames_on = 0;
    }
}

static inline void radio_event_stop_audio(RadioEvent *event, AudioMixer *mixer) {
    if (!mixer || !mixer->cue_bank) return;
    for (const char *const *name = (const char *const[]){"bs06_rotor", "gm31_flames", "bs08_line", "gm01_move", NULL};
         *name; name++) {
        const int cue = audio_find_cue(mixer->cue_bank, *name);
        if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    }
    event->rotor_on = event->flames_on = 0;
}

static inline void radio_event_checkpoint(RadioEvent *event, RadioMiddleScene *scene, RadioTower *radio,
                                          RadioAirship *airship, Level *level, Player *player, StageDialogueRun *dialogue,
                                          EffectWorld *world, AudioMixer *mixer) {
    radio_middle_stop_feedback(scene, world, mixer);
    radio_event_stop_audio(event, mixer);
    for (unsigned index = 0; world && index < event->fx_count; index++)
        if (event->fx[index].handle >= 0) fx_kill(world, event->fx[index].handle);
    radio_event_reset(event);
    event->hook_message = 0;
    radio_tower_reset(radio, level);
    player->plane_x = level->plane_x;
    radio_middle_scene_reset(scene);
    const int restart = radio_airship_restart_id(airship, level, player);
    radio_airship_reset(airship, restart);
    radio_airship_deck_move(airship, level, airship->pawn_position, 0);
    if (!dialogue || !dialogue->data) return;
    if (dialogue->current >= 0) {
        const int id = dialogue->data->messages[dialogue->current].id;
        if (id >= 5 && id <= 12) stage_dialogue_skip(dialogue, mixer, 1);
    }
    for (int id = 5; id <= 12; id++) {
        const int index = dialogue_index(dialogue->data, id);
        if (index < 0) continue;
        dialogue->done[index] = restart >= (id == 12 ? 6 : 5);
        dialogue->wait[index] = -1;
    }
    dialogue->ended_id = -1;
}

static inline void radio_event_respawn(RadioEvent *event, RadioMiddleScene *scene, RadioTower *radio,
                                       RadioAirship *airship, Level *level, Player *player, StageDialogueRun *dialogue,
                                       EffectWorld *world, AudioMixer *mixer) {
    if (player_has_event(player, PEV_RESPAWN))
        radio_event_checkpoint(event, scene, radio, airship, level, player, dialogue, world, mixer);
}

/* SubSeqDemoBs06MBsAfter: touching Trigger_2 before restart point 6 sends Aviator past the tower (SeqAct_Interp_5),
   MS0012 after Delay_14 (1 s); Delay_10 removes him 5 s after the Matinee. */
static inline void radio_event_flyby(RadioEvent *event, const Player *player, int restart_id, float dt) {
    if (!event->loaded || event->flyby == 2) return;
    if (!event->flyby) {
        if (restart_id >= 6) {
            event->flyby = 2;
            return;
        }
        const float z = player->z + 64;
        if (player->dead_time > 0 || fabsf(player->y - event->flyby_trigger[1]) > event->flyby_radius + 34 ||
            fabsf(z - event->flyby_trigger[2]) > event->flyby_height + 64) return;
        event->flyby = 1;
        event->flyby_time = 0;
        radio_event_actor_reset(event, REA_DEMO);
        event->actors[REA_DEMO].visible = 1;
        radio_event_play(event, REA_DEMO, REI_FLYBY, 0);
        return;
    }
    const float before = event->flyby_time;
    event->flyby_time += dt;
    if (before < 1 && event->flyby_time >= 1) event->dialogue_id = 12;
    if (before < 0 && event->flyby_time >= 0) {
        radio_event_hide(event, REA_DEMO);
        event->flyby = 2;
    }
}

/* The middle boss's after-route and its demo for one frame. skip: the confirm press (MN9SeqEventKismetSkip). */
static inline void radio_event_after(RadioEvent *event, RadioMiddleScene *scene, RadioTower *radio,
                                     RadioAirship *airship, Level *level, Player *player, StageDialogueRun *dialogue,
                                     AudioMixer *mixer, int skip, float dt) {
    if (radio->middle_started && !event->hook_message) {
        /* MN9SeqEventHangableAttach_0 -> SeqCond_CompareBool_11 (once) -> MS0005 */
        event->hook_message = 1;
        if (dialogue) stage_dialogue_trigger(dialogue, 5);
    }
    radio_middle_scene_after(scene, radio, airship, level, player, dt);
    if (scene->event_request) {
        scene->event_request = 0;
        scene->descend = !event->official;
        radio_event_start(event);
        if (!event->loaded) scene->event_done = 1;
    }
    radio_event_update(event, dialogue ? dialogue->ended_id : -1, dt);
    radio_event_flyby(event, player, radio_airship_restart_id(airship, level, player), dt);
    if (skip && event->skip_enabled) {
        radio_event_skip(event);
        if (dialogue) stage_dialogue_skip(dialogue, mixer, 1);
    }
    if (event->dialogue_id >= 0) {
        if (dialogue) stage_dialogue_trigger(dialogue, event->dialogue_id);
        event->dialogue_id = -1;
    }
    if (scene->route == 5) scene->fade = event->fade;
    if (event->ended && scene->route == 5) scene->event_done = 1;
    if (radio->middle_exited && event->crushed == 1) radio_event_retire(event, mixer);
}

/* Visible actor: model index, model matrix and its skin (valid until the next update). The shells are hidden holders
   of their effects (SeqAct_ToggleHidden). */
static inline const float (*radio_event_actor(RadioEvent *event, int index, unsigned *type, float model[12]))[12] {
    if (!event->loaded || !event->actors[index].visible || index == REA_SHELL || index == REA_SHELL_ATK) return NULL;
    *type = event->models[index];
    if (!event->characters[*type]) return NULL;
    radio_event_model(event, index, model);
    return radio_event_pose(event, index);
}

#endif
