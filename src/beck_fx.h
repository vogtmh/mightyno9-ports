#ifndef MN9_BECK_FX_H
#define MN9_BECK_FX_H
/* Beck's particle effects, driven the way MN9Pl01Pawn / MN9Spw09Pawn / MN9Shell_Spw09Buster drive them:
   - dash: PlayDashEffect follows the 'Center' socket (AbsoluteRotation: world axes), StopDashEffect bursts dash_end,
     a dust puff at 'Foot' on the ground;
   - shots: flight effect on each shell, muzzle flash at 'FireL', hit / vanish effects where a shell ends;
   - swoop: effect while diving, end + smoke at the feet on landing;
   - Action Shift jumps: ReverseJumpSmokeTemplate at 'Foot' on take-off, the afterimage trail on 'Center' until the apex. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "character.h"
#include "particles.h"
#include "player.h"

typedef struct {
    int dash, end, swoop, muzzle, shots[PLAYER_MAX_SHOTS], afterimage, heal, death, transform;
    /* MN9Shell_Spw05Bullet.WallEffect: attached to the bullet, so it goes when the bullet does */
    int stuck[PLAYER_MAX_SHOTS];
    int sys_dash, sys_end, sys_smoke, sys_shot, sys_hit, sys_vanish, sys_muzzle, sys_swoop, sys_swoop_end, sys_swoop_smoke;
    int sys_hurt, sys_death, sys_appear, sys_shift_smoke, sys_afterimage, sys_heal, sys_transform;
    int sys_power_shot, sys_boost[3], boost[3], boost_on[3];
    /* special weapons: per Shot.kind flight / end / muzzle systems, and the effects held on Beck */
    int sys_kind[SHOT_KINDS][3], sys_charge, sys_blast, sys_overheat, sys_stuck, sys_explosion, sys_spin,
        sys_slash[2], sys_sword_charge, sys_whirl, sys_fall, sys_shock;
    int charge, overheat, hover, whirl, fall;
    int sys_headfire, headfire;
    int sys_dyna_rays, sys_dyna_origin, dyna_rays[PLAYER_MAX_SHOTS], dyna_origin;
    int sys_mic_armor, mic_armor, sys_mic_spin, mic_spin;
    int sys_mic_hit, sys_mic_critical;  /* MN9Shell_Spw04Tackle HitEffect / CriticalHitEffect (MyEmitterPool) */
    /* Call (Pl02_Effect): shell, dash, barrier shell and its end, hover jet, death; Ray borrows Brandish's slashes */
    int sys_call_shot, sys_call_dash, sys_call_barrier, sys_call_barrier_end, sys_call_jet, sys_call_death;
    int barrier, jet[2];
    /* Ray (dlc/ray/effects.bin, appended to the library): Pl03Pawn's scratch templates [normal, next, third, walk,
       ladder, hang][FaceLR < 0], the one ScratchEffect component; Dash/CrouchDash/Swoop templates (its
       DashEndEffectComponent has none) */
    int sys_ray_claw[6][2], ray_claw, sys_ray_dash, sys_ray_dash_low, sys_ray_fall;
    /* Ray's variation-code shells by weapon: flight, end (-1 = the buster's hit / vanish), muzzle flash */
    int sys_ray_shell[PLAYER_WEAPON_COUNT][3];
    int ray_muzzle_weapon, ray_muzzle_left;
    /* W08StealthStart/EndEffect, Shell_Pl03W08Tackle's DashEffectTemplate, ArmData[3].ArmEffect (Pyrogen's held
       Detonation Stand-by on FireL / FireR) */
    int sys_ray_stealth, sys_ray_w08_dash, sys_ray_arm_fire, ray_arm[2], sys_ray_transform;
    /* ArmData[6].ArmEffect on FireL04 / FireR04; inactive local-space particles can still follow the socket. */
    int sys_ray_drill, ray_drill[2], ray_drill_tail[2];
    /* Pl03Pawn's slash templates [normal / walk, ladder, hang][FaceLR < 0], W07ChargeEffect, Shell_Pl03W07Bomb's
       ProjFlightTemplate */
    int sys_ray_slash[3][2], sys_ray_w07_charge, sys_ray_bomb;
    /* Shell_Pl03W06Searcher / Marker ProjFlightTemplate (on Ray / on the target's Center), Shell_Pl03W06Tackle's
       DashEffectTemplate */
    int sys_ray_search, sys_ray_lock, sys_ray_w06_dash, ray_search, ray_lock;
    /* Shell_Pl03W03ElecBall's flight, ElectricRaysOrigin(2) on the stuck bullet and on Ray while it zaps */
    int sys_ray_ripple, sys_ray_zap, ray_zap[2], sys_ray_rays, ray_rays;
    /* MN9WaterVolume.EntryEffect / ExitEffect (eff_dive at the surface), PlayBubbleEffects (dash in water) */
    int sys_water_dive, sys_dash_bubble, bubble;
    int sys_frozen, sys_thaw, frozen;
    int sys_confuse, confuse;
} BeckFx;

static inline void beck_fx_init(BeckFx *f, const EffectLibrary *lib) {
    f->dash = f->end = f->swoop = f->muzzle = f->afterimage = f->heal = f->death = f->transform = -1;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) f->shots[i] = f->stuck[i] = -1;
    f->sys_dash = effects_find(lib, "dash");
    f->sys_end = effects_find(lib, "dash_end");
    f->sys_smoke = effects_find(lib, "dash_smoke");
    f->sys_shot = effects_find(lib, "shot");
    f->sys_hit = effects_find(lib, "shot_hit");
    f->sys_vanish = effects_find(lib, "shot_vanish");
    f->sys_muzzle = effects_find(lib, "muzzle");
    f->sys_swoop = effects_find(lib, "swoop");
    f->sys_swoop_end = effects_find(lib, "swoop_end");
    f->sys_swoop_smoke = effects_find(lib, "swoop_smoke");
    f->sys_hurt = effects_find(lib, "hurt");
    f->sys_death = effects_find(lib, "beck_death");
    f->sys_appear = effects_find(lib, "beck_appear");
    f->sys_shift_smoke = effects_find(lib, "backjump_smoke");
    f->sys_afterimage = effects_find(lib, "afterimage");
    f->sys_heal = effects_find(lib, "heal");
    f->sys_transform = effects_find(lib, "beck_transform");
    f->sys_power_shot = effects_find(lib, "shot_power");
    if (f->sys_power_shot < 0) f->sys_power_shot = f->sys_shot;
    static const char *const kinds[SHOT_KINDS][3] = {
        {"shot", "shot_hit", "muzzle"}, {"spw02_shell", "spw02_hit", "spw02_muzzle"},
        {"spw03_bit", "spw03_break", "spw03_shot"}, {"spw05_shell", "spw05_stuck", "spw05_muzzle"}, {"", "", ""},
        {"spw08_shell", "shot_hit", "muzzle"}, {"spw06_propeller", "", ""}, {"", "", ""}, {"", "", ""}};
    for (int k = 0; k < SHOT_KINDS; k++)
        for (int n = 0; n < 3; n++) f->sys_kind[k][n] = kinds[k][n][0] ? effects_find(lib, kinds[k][n]) : -1;
    f->sys_charge = effects_find(lib, "spw01_charge");
    f->sys_headfire = effects_find(lib, "spw01_headfire");
    f->headfire = -1;
    f->sys_dyna_rays = effects_find(lib, "spw03_rays");
    f->sys_dyna_origin = effects_find(lib, "spw03_origin");
    f->sys_mic_armor = effects_find(lib, "spw04_armor");
    f->sys_mic_spin = effects_find(lib, "spw04_spin");
    f->sys_mic_hit = effects_find(lib, "spw04_hit");
    f->sys_mic_critical = effects_find(lib, "spw04_hit_critical");
    f->mic_armor = -1;
    f->mic_spin = -1;
    f->dyna_origin = -1;
    for (int shot = 0; shot < PLAYER_MAX_SHOTS; shot++) f->dyna_rays[shot] = -1;
    f->sys_blast = effects_find(lib, "spw01_blast");
    f->sys_overheat = effects_find(lib, "spw01_overheat");
    f->sys_stuck = effects_find(lib, "spw05_stuck");
    f->sys_explosion = effects_find(lib, "spw05_explosion");
    f->sys_spin = effects_find(lib, "spw06_spin");
    f->sys_slash[0] = effects_find(lib, "spw07_slash");
    f->sys_slash[1] = effects_find(lib, "spw07_slash_reverse");
    f->sys_sword_charge = effects_find(lib, "spw07_charge");
    f->sys_whirl = effects_find(lib, "spw07_whirl");
    f->sys_fall = effects_find(lib, "spw07_fall");
    f->sys_shock = effects_find(lib, "spw07_shock");
    f->charge = f->overheat = f->hover = f->whirl = f->fall = -1;
    f->sys_call_shot = effects_find(lib, "call_shot");
    f->sys_call_dash = effects_find(lib, "call_dash");
    f->sys_call_barrier = effects_find(lib, "call_barrier");
    f->sys_call_barrier_end = effects_find(lib, "call_barrier_end");
    f->sys_call_jet = effects_find(lib, "call_jet");
    f->sys_call_death = effects_find(lib, "call_death");
    f->barrier = f->jet[0] = f->jet[1] = -1;
    static const char *const RAY_CLAWS[6] = {"ray_claw", "ray_claw_next", "ray_claw_third", "ray_claw_run",
                                             "ray_claw_ladder", "ray_claw_hang"};
    for (int k = 0; k < 6; k++) {
        char name[32];
        snprintf(name, sizeof(name), "%s_r", RAY_CLAWS[k]);
        f->sys_ray_claw[k][0] = effects_find(lib, RAY_CLAWS[k]);
        f->sys_ray_claw[k][1] = effects_find(lib, name);
    }
    f->ray_claw = -1;
    f->sys_ray_dash = effects_find(lib, "ray_dash");
    f->sys_ray_dash_low = effects_find(lib, "ray_dash_low");
    f->sys_ray_fall = effects_find(lib, "ray_fall");
    for (int w = 0; w < PLAYER_WEAPON_COUNT; w++) f->sys_ray_shell[w][0] = f->sys_ray_shell[w][1] = f->sys_ray_shell[w][2] = -1;
    f->ray_muzzle_weapon = f->ray_muzzle_left = 0;
    f->sys_ray_shell[PLAYER_WEAPON_CRYO][0] = effects_find(lib, "ray_w02_shell");
    f->sys_ray_shell[PLAYER_WEAPON_CRYO][1] = effects_find(lib, "ray_w02_die");
    f->sys_ray_shell[PLAYER_WEAPON_CRYO][2] = effects_find(lib, "ray_w02_muzzle");
    f->sys_ray_shell[PLAYER_WEAPON_BATTALION][0] = effects_find(lib, "ray_w05_shell");
    f->sys_ray_shell[PLAYER_WEAPON_BATTALION][2] = effects_find(lib, "ray_w05_muzzle");
    f->sys_ray_shell[PLAYER_WEAPON_PYRO][0] = effects_find(lib, "ray_w01_explosion");
    f->sys_ray_stealth = effects_find(lib, "ray_w08_fade");
    f->sys_ray_transform = effects_find(lib, "ray_transforming");
    f->sys_ray_w08_dash = effects_find(lib, "ray_w08_dash");
    f->sys_ray_arm_fire = effects_find(lib, "ray_w01_fire");
    f->ray_arm[0] = f->ray_arm[1] = -1;
    f->sys_ray_drill = effects_find(lib, "ray_w04_drill");
    f->ray_drill[0] = f->ray_drill[1] = f->ray_drill_tail[0] = f->ray_drill_tail[1] = -1;
    static const char *const RAY_SLASHES[3] = {"ray_w07_slash", "ray_w07_slash_ladder", "ray_w07_slash_hang"};
    for (int k = 0; k < 3; k++) {
        char name[32];
        snprintf(name, sizeof(name), "%s_r", RAY_SLASHES[k]);
        f->sys_ray_slash[k][0] = effects_find(lib, RAY_SLASHES[k]);
        f->sys_ray_slash[k][1] = effects_find(lib, name);
    }
    f->sys_ray_w07_charge = effects_find(lib, "ray_w07_charge");
    f->sys_ray_bomb = effects_find(lib, "ray_w07_bomb");
    f->sys_ray_search = effects_find(lib, "ray_w06_search");
    f->sys_ray_lock = effects_find(lib, "ray_w06_lock");
    f->sys_ray_w06_dash = effects_find(lib, "ray_w06_dash");
    f->ray_search = f->ray_lock = -1;
    f->sys_ray_shell[PLAYER_WEAPON_DYNA][2] = effects_find(lib, "ray_w03_muzzle");
    f->sys_ray_ripple = effects_find(lib, "ray_w03_ripple");
    f->sys_ray_zap = effects_find(lib, "ray_w03_zap");
    f->ray_zap[0] = f->ray_zap[1] = -1;
    f->sys_ray_rays = effects_find(lib, "ray_w03_rays");
    f->ray_rays = -1;
    f->sys_water_dive = effects_find(lib, "water_dive");
    f->sys_dash_bubble = effects_find(lib, "dash_bubble");
    f->bubble = -1;
    f->sys_frozen = effects_find(lib, "enemy_freeze_full");
    f->sys_thaw = effects_find(lib, "player_thaw");
    f->frozen = -1;
    f->sys_confuse = effects_find(lib, "player_confuse");
    f->confuse = -1;
    const char *names[3] = {"boost_power", "boost_speed", "boost_armor"};
    for (int kind = 0; kind < 3; kind++) {
        f->sys_boost[kind] = effects_find(lib, names[kind]);
        f->boost[kind] = -1;
        f->boost_on[kind] = 0;
    }
}

static inline int beck_fx_ray_probe_frame(const Character *c, const char *const s[3], const float (*skin)[12],
                                          const float model[12], float handedness, float at[3], float basis[9]) {
    float aim[3], vertical[3];
    if (character_socket(c, s[0], skin, model, at) && character_socket(c, s[1], skin, model, aim) &&
        character_socket(c, s[2], skin, model, vertical)) {
        /* Socket rotation is encoded as local +X and +Z probe points, not the hand bone's axes. */
        float *forward = basis, *right = basis + 3, *up = basis + 6;
        float length2 = 0;
        for (int j = 0; j < 3; j++) {
            forward[j] = aim[j] - at[j];
            vertical[j] -= at[j];
            length2 += forward[j] * forward[j];
        }
        if (length2 > 1e-12f) {
            const float inv = 1.0f / sqrtf(length2);
            for (int j = 0; j < 3; j++) forward[j] *= inv;
            length2 = 0;
            for (int j = 0; j < 3; j++) {
                const int k = (j + 1) % 3, l = (j + 2) % 3;
                right[j] = vertical[k] * forward[l] - vertical[l] * forward[k];
                length2 += right[j] * right[j];
            }
            if (length2 > 1e-12f) {
                const float inv_right = 1.0f / sqrtf(length2);
                for (int j = 0; j < 3; j++) right[j] *= handedness * inv_right;
                for (int j = 0; j < 3; j++) {
                    const int k = (j + 1) % 3, l = (j + 2) % 3;
                    up[j] = handedness * (forward[k] * right[l] - forward[l] * right[k]);
                }
                return 1;
            }
        }
    }
    return 0;
}

static inline int beck_fx_ray_muzzle_frame(const Character *c, int weapon, int left, const float (*skin)[12],
                                          const float model[12], float at[3], float basis[9]) {
    if (weapon != PLAYER_WEAPON_BATTALION)
        return character_socket_frame(c, left ? "FireL" : "FireR", skin, model, at, basis);
    static const char *const sockets[2][3] = {{"FireR05", "FireR05_Aim", "FireR05_Up"},
                                              {"FireL05", "FireL05_Aim", "FireL05_Up"}};
    const char *const *s = sockets[!!left];
    return beck_fx_ray_probe_frame(c, s, skin, model, 1.0f, at, basis) ||
           character_socket_frame(c, s[0], skin, model, at, basis);
}

static inline float beck_fx_basis_det(const float rows[9]) {
    return rows[0] * (rows[4] * rows[8] - rows[5] * rows[7]) +
           rows[1] * (rows[5] * rows[6] - rows[3] * rows[8]) +
           rows[2] * (rows[3] * rows[7] - rows[4] * rows[6]);
}

static inline int beck_fx_ray_drill_frame(const Character *c, int arm, const float (*skin)[12],
                                         const float model[12], float at[3], float basis[9]) {
    static const char *const sockets[2][3] = {{"FireL04", "FireL04_Aim", "FireL04_Up"},
                                              {"FireR04", "FireR04_Aim", "FireR04_Up"}};
    const char *const *s = sockets[arm];
    for (uint32_t i = 0; i < c->socket_count; i++) {
        const CharSocket *socket = &c->sockets[i];
        if (strcmp(socket->name, s[0])) continue;
        /* fx_set_basis takes the images of local X/Y/Z. Keep +Y outward even under a reflected pose. */
        const float det = beck_fx_basis_det(skin[socket->bone]) * beck_fx_basis_det(model);
        return beck_fx_ray_probe_frame(c, s, skin, model, det < 0.0f ? -1.0f : 1.0f, at, basis) ||
               character_socket_frame(c, s[0], skin, model, at, basis);  /* legacy bank without probes */
    }
    return 0;
}

static inline void beck_fx_ray_drill_reset(BeckFx *f, EffectWorld *w) {
    for (int k = 0; k < 2; k++) {
        fx_kill(w, f->ray_drill[k]);
        fx_kill(w, f->ray_drill_tail[k]);
        f->ray_drill[k] = f->ray_drill_tail[k] = -1;
    }
}

static inline void beck_fx_ray_drill_update(BeckFx *f, EffectWorld *w, const Player *p, const Character *c,
                                          const float (*skin)[12], const float model[12]) {
    if (f->sys_ray_drill < 0) return;
    const int equipped = p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_MIC &&
                         p->health > 0 && !p->hidden && !p->change;
    int firing_arm = -1;
    if (equipped && !p->dashing && p->hurt_time <= 0.0f && p->dead_time <= 0.0f) {
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++) if (p->shots[i].active && p->shots[i].kind == SHOT_DRILL) {
            firing_arm = !p->shots[i].muzzle_left;
            break;
        }
    }
    const int returning = equipped && firing_arm < 0 && player_ray_drill_returning(p);
    const unsigned forms = equipped ? player_ray_arms(p) : 0;
    for (int k = 0; k < 2; k++) {
        float at[3], basis[9];
        int *handle = &f->ray_drill[k], *tail = &f->ray_drill_tail[k];
        const unsigned form = (forms >> (k ? 24 : CHAR_FORM_SHIFT)) & 15u;
        const int spin = k == firing_arm || (returning && *handle >= 0);
        const int frame = form == PLAYER_WEAPON_MIC && (spin || *handle >= 0 || *tail >= 0) &&
                          beck_fx_ray_drill_frame(c, k, skin, model, at, basis);
        if (spin && frame) {
            if (!fx_alive(w, *handle)) *handle = fx_spawn(w, f->sys_ray_drill, at);
            fx_move(w, *handle, at);
            fx_set_basis(w, *handle, basis);
        } else if (*handle >= 0) {
            fx_deactivate(w, *handle);
            if (frame && fx_alive(w, *handle)) {
                fx_kill(w, *tail);
                *tail = *handle;
            }
            *handle = -1;
        }
        if (frame && fx_alive(w, *tail)) {
            fx_move(w, *tail, at);
            fx_set_basis(w, *tail, basis);
        } else *tail = -1; /* A removed attachment can finish at its last valid transform. */
    }
}

static inline void beck_confuse_fx(BeckFx *f, EffectWorld *w, const Player *p, const float center[3]) {
    if (p->confused > 0 && p->dead_time <= 0 && !p->hidden && f->sys_confuse >= 0) {
        if (!fx_active(w, f->confuse)) f->confuse = fx_spawn(w, f->sys_confuse, center);
        fx_move(w, f->confuse, center);
    } else if (f->confuse >= 0) {
        fx_deactivate(w, f->confuse);
        f->confuse = -1;
    }
}

/* Call after player_update and character_pose; also hands the muzzle position to the player for its next shots. */
static inline void beck_fx_update(BeckFx *f, EffectWorld *w, Player *p, const Character *c, const float (*skin)[12],
                                  const float model[12]) {
    float center[3] = {model[9], model[10], model[11] + 75.0f}, foot[3] = {model[9], model[10], model[11]};
    float hold[3], hold_basis[9];
    character_socket(c, "Center", skin, model, center);
    beck_confuse_fx(f, w, p, center);
    character_socket(c, "Foot", skin, model, foot);
    /* W05 flashes use the shot's arm, not this general-purpose muzzle position. */
    if (!(p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_BATTALION))
        character_socket(c, "FireL", skin, model, p->muzzle);
    const int call = p->character == PLAYER_CALL;
    const int ray = p->character == PLAYER_RAY && f->sys_ray_dash >= 0;
    const char *change_socket = p->facing > 0 ? "FireL" : "FireR";
    const int holding = p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_AVIATOR &&
                        p->attack.state == ATTACK_HOVER;
    const int authored_hold = holding && character_socket_frame(c, "AviatorFireL", skin, model, hold, hold_basis);
    const int hold_frame = authored_hold ||
        (holding && character_socket_frame(c, "FireL", skin, model, hold, hold_basis));
    if (f->transform >= 0) {
        const float origin[3] = {model[9], model[10], model[11] + 64.0f};
        if (fx_alive(w, f->transform)) {
            if (ray) {
                float at[3], basis[9];
                if (character_socket_frame(c, change_socket, skin, model, at, basis)) {
                    fx_move(w, f->transform, at);
                    fx_set_basis(w, f->transform, basis);
                }
            } else fx_move(w, f->transform, origin);
        } else f->transform = -1;
    }
    if (p->dash_started && p->dashing) {
        fx_deactivate(w, f->dash);
        const int homing = p->attack.tackle_weapon == PLAYER_WEAPON_AVIATOR;
        const int system = ray ? (homing && f->sys_ray_w06_dash >= 0 ? f->sys_ray_w06_dash :
                                  p->attack.tackle_weapon == PLAYER_WEAPON_COUNTERSHADE && f->sys_ray_w08_dash >= 0 ? f->sys_ray_w08_dash :
                                  p->crouch && f->sys_ray_dash_low >= 0 ? f->sys_ray_dash_low : f->sys_ray_dash) :
                           call && f->sys_call_dash >= 0 ? f->sys_call_dash : f->sys_dash;
        f->dash = fx_spawn(w, system, center);
        if (p->grounded) fx_spawn(w, f->sys_smoke, foot);
        if (p->in_water) {
            fx_deactivate(w, f->bubble);
            f->bubble = fx_spawn(w, f->sys_dash_bubble, center);
        }
    }
    if (f->bubble >= 0) {
        if (fx_alive(w, f->bubble)) fx_move(w, f->bubble, center);
        else f->bubble = -1;
    }
    if (p->frozen > 0.0f) {
        if (!fx_alive(w, f->frozen)) f->frozen = fx_spawn(w, f->sys_frozen, center);
        fx_move(w, f->frozen, center);
    } else if (f->frozen >= 0) {
        fx_deactivate(w, f->frozen);
        f->frozen = -1;
    }
    if (p->dash_ended) {
        fx_deactivate(w, f->dash);
        fx_deactivate(w, f->end);
        f->end = ray ? -1 : fx_spawn(w, f->sys_end, center);
    }
    const float slash_yaw = p->facing < 0 ? -1.5707963f : 1.5707963f;
    for (int i = 0; i < p->event_count; i++) {
        const PlayerEvent *e = &p->events[i];
        const int s = e->shot >= 0 && e->shot < PLAYER_MAX_SHOTS ? e->shot : 0;
        const Shot *shot = &p->shots[s];
        const float yaw = shot->dir > 0 ? 1.5707963f : -1.5707963f, pitch = shot->pitch;
        const int kind = shot->kind;
        switch (e->type) {
        case PEV_SHOT_FIRED:
            fx_kill(w, f->shots[s]);
            fx_kill(w, f->stuck[s]);
            f->stuck[s] = -1;
            if (shot->ray) {
                const int *sys = f->sys_ray_shell[shot->ray];
                if (kind == SHOT_BLAST) {  /* MN9Shell_Pl03W01Blast.SpawnFlightEffects: DamageRadius / BlastRadiusBase */
                    if (sys[0] >= 0) fx_set_scale(w, fx_spawn(w, sys[0], e->pos), 320.0f / 96.0f);
                    break;
                }
                if (kind == SHOT_RIPPLE) {
                    f->shots[s] = fx_spawn_projectile(w, f->sys_ray_ripple, e->pos);
                    break;
                }
                /* the Seismic drill is her arm's L_shell / R_shell, the Dynatron bullet its Pl03_Bit1 mesh */
                if (sys[0] >= 0) {
                    f->shots[s] = fx_spawn_projectile(w, sys[0], e->pos);
                    fx_set_rotation(w, f->shots[s], pitch, yaw);
                }
                if (sys[2] < 0) break;
                fx_kill(w, f->muzzle);
                f->ray_muzzle_weapon = shot->ray;
                f->ray_muzzle_left = shot->muzzle_left;
                float at[3], basis[9];
                const int attached = beck_fx_ray_muzzle_frame(c, shot->ray, shot->muzzle_left, skin, model, at, basis);
                const float *fallback = shot->ray == PLAYER_WEAPON_BATTALION ? e->pos : p->muzzle;
                f->muzzle = fx_spawn(w, sys[2], attached ? at : fallback);
                if (attached) fx_set_basis(w, f->muzzle, basis);
                else fx_set_rotation(w, f->muzzle, pitch, yaw);
                break;
            }
            f->ray_muzzle_weapon = 0;
            if (kind == SHOT_BUSTER) {
                const int system = call && f->sys_call_shot >= 0 ? f->sys_call_shot :
                                   shot->powered ? f->sys_power_shot : f->sys_shot;
                f->shots[s] = fx_spawn_projectile(w, system, e->pos);
                fx_set_rotation(w, f->shots[s], pitch, yaw);
                fx_kill(w, f->muzzle);
                f->muzzle = fx_spawn(w, f->sys_muzzle, p->muzzle);
                fx_set_rotation(w, f->muzzle, pitch, yaw);
                break;
            }
            f->shots[s] = kind == SHOT_BIT ? -1 : fx_spawn_projectile(w, f->sys_kind[kind][0], e->pos);
            if (kind != SHOT_PROPELLER) fx_set_rotation(w, f->shots[s], pitch, yaw);
            if (i == 0 || p->events[i - 1].type != PEV_SHOT_FIRED) {  /* one muzzle flash per volley */
                fx_kill(w, f->muzzle);
                f->muzzle = fx_spawn(w, f->sys_kind[kind][2], e->pos);
                fx_set_rotation(w, f->muzzle, 0.0f, yaw);
            }
            break;
        case PEV_PROJECTILES_CLEAR:
            for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
                fx_kill(w, f->shots[k]);
                fx_kill(w, f->stuck[k]);
                f->shots[k] = f->stuck[k] = -1;
            }
            break;
        case PEV_SHOT_HIT:
        case PEV_SHOT_VANISH:
            fx_kill(w, f->shots[s]);
            fx_kill(w, f->stuck[s]);
            f->shots[s] = f->stuck[s] = -1;
            if (shot->ray && f->sys_ray_shell[shot->ray][1] >= 0)
                fx_set_yaw(w, fx_spawn(w, f->sys_ray_shell[shot->ray][1], e->pos), yaw);
            else if (kind == SHOT_BUSTER || kind == SHOT_RICOCHET)
                fx_set_yaw(w, fx_spawn(w, e->type == PEV_SHOT_HIT ? f->sys_hit : f->sys_vanish, e->pos), yaw);
            else if (f->sys_kind[kind][1] >= 0) fx_set_yaw(w, fx_spawn(w, f->sys_kind[kind][1], e->pos), yaw);
            break;
        case PEV_SHOT_STICK:
            if (kind == SHOT_STICKY) {
                fx_stop_worldspace_emission(w, f->shots[s]);
                fx_kill(w, f->stuck[s]);
                f->stuck[s] = fx_spawn_impact(w, f->sys_stuck, e->pos);
            }
            break;
        case PEV_SHOT_EXPLODE:
            fx_kill(w, f->shots[s]);
            fx_kill(w, f->stuck[s]);
            f->shots[s] = f->stuck[s] = -1;
            /* SpawnExplosionDamage: spw05_Explosion scaled BlastRadius / BlastRadiusBase */
            fx_set_scale(w, fx_spawn(w, f->sys_explosion, e->pos), shot->extent[0] / 300.0f);
            break;
        case PEV_SHOT_BOUNCE:
            if (!shot->ray) fx_spawn_impact(w, f->sys_hit, e->pos);
            break;
        case PEV_CHARGE_LEVEL:
            fx_kill(w, f->charge);
            f->charge = fx_spawn(w, ray && f->sys_ray_w07_charge >= 0 ? f->sys_ray_w07_charge :
                                    p->weapon == PLAYER_WEAPON_BRANDISH ? f->sys_sword_charge : f->sys_charge, center);
            break;
        case PEV_BLAST:
            fx_kill(w, f->charge);
            f->charge = -1;
            /* MN9Shell_Spw01Blast.SpawnFlightEffects: SetScale(DamageRadius / BlastRadiusBase 96) */
            {
                static const float radius[6] = {0, 192, 320, 448, 576, 576};
                fx_set_scale(w, fx_spawn_projectile(w, f->sys_blast, center), radius[e->shot > 0 && e->shot < 6 ? e->shot : 1] / 96.0f);
            }
            break;
        case PEV_OVERHEAT:
            fx_kill(w, f->overheat);
            f->overheat = fx_spawn(w, f->sys_overheat, center);
            break;
        case PEV_HOVER:
            fx_kill(w, f->hover);
            if (holding && !authored_hold)
                fprintf(stderr, "AviatorFireL missing; re-export character assets (%s)\n",
                        hold_frame ? "using FireL" : "held wind disabled");
            f->hover = hold_frame ? fx_spawn_cinematic(w, f->sys_spin, hold) : -1;
            break;
        case PEV_SLASH:
            if (ray && f->sys_ray_slash[0][0] >= 0) {
                /* MN9Pl03Pawn.PlaySlashEffects: the posture's template on socket 'Slash', Reverse while FaceLR < 0 */
                const int kind = p->ladder >= 0 ? 1 : p->hang != HANG_NONE ? 2 : 0;
                fx_deactivate(w, f->ray_claw);
                f->ray_claw = fx_spawn(w, f->sys_ray_slash[kind][kind == 1 ? p->facing > 0 : p->facing < 0], foot);
                fx_set_rotation(w, f->ray_claw, 0.0f, slash_yaw);
                break;
            }
            /* SlashEffect: Spw07_Body1 socket 'Slash' (pitch 90 yaw 90 on the rotated Global_SRT) = yaw 90 at the feet;
               the socket turns with the pawn, and FaceLR < 0 plays the mirrored ReverseEffectTemplate */
            fx_set_rotation(w, fx_spawn(w, f->sys_slash[p->facing < 0], foot), 0.0f, slash_yaw);
            break;
        case PEV_BOMB:
            fx_kill(w, f->charge);
            f->charge = -1;
            /* the shell takes her rotation: its slashes are laid out along local X, ahead of her */
            fx_set_yaw(w, fx_spawn(w, f->sys_ray_bomb, e->pos), slash_yaw);
            break;
        case PEV_LOCK_ON:
            fx_kill(w, f->ray_lock);
            f->ray_lock = fx_spawn(w, f->sys_ray_lock, e->pos);
            break;
        case PEV_CLAW:
            {
                /* MN9Pl03Pawn.PlayScratchEffects: ScratchEffect on socket 'Slash' (set up like Brandish's) takes
                   the posture's template, or its Reverse twin while FaceLR < 0 */
                const int kind = e->shot == 1 ? 1 : e->shot == 2 ? 2 : p->ladder >= 0 ? 4 :
                                 p->hang != HANG_NONE ? 5 : p->grounded && fabsf(p->vy) > 1.0f ? 3 : 0;
                const int system = f->sys_ray_claw[kind][(p->facing < 0) ^ (kind == 4)];
                fx_deactivate(w, f->ray_claw);
                f->ray_claw = fx_spawn(w, system >= 0 ? system : f->sys_slash[p->facing < 0], foot);
                fx_set_rotation(w, f->ray_claw, 0.0f, slash_yaw);
                if (system < 0 && e->shot == 2) fx_set_scale(w, f->ray_claw, 2.0f);  /* Scratch3: twice the radius */
            }
            break;
        case PEV_BARRIER:
            fx_kill(w, f->barrier);
            f->barrier = fx_spawn(w, f->sys_call_barrier, center);
            break;
        case PEV_BARRIER_END:
            fx_deactivate(w, f->barrier);
            f->barrier = -1;
            fx_spawn(w, f->sys_call_barrier_end, center);
            break;
        case PEV_SPIN:
            fx_kill(w, f->charge);
            fx_kill(w, f->whirl);
            f->charge = -1;
            f->whirl = fx_spawn(w, f->sys_whirl, foot);
            fx_set_rotation(w, f->whirl, 0.0f, slash_yaw);
            break;
        case PEV_FALL_SLASH:
            fx_kill(w, f->charge);
            fx_kill(w, f->fall);
            f->charge = -1;
            f->fall = fx_spawn(w, f->sys_fall, foot);
            fx_set_rotation(w, f->fall, 0.0f, slash_yaw);
            break;
        case PEV_FALL_SLASH_LAND:
            fx_deactivate(w, f->fall);
            f->fall = -1;
            fx_spawn(w, f->sys_shock, foot);
            fx_spawn_impact(w, f->sys_swoop_smoke, foot);
            break;
        case PEV_SHOT_PIERCE:
            fx_set_yaw(w, fx_spawn_impact(w, f->sys_hit, e->pos), yaw);
            break;
        case PEV_SWOOP_START:
            fx_deactivate(w, f->swoop);
            f->swoop = fx_spawn(w, ray && p->attack.tackle_weapon == PLAYER_WEAPON_COUNTERSHADE && f->sys_ray_w08_dash >= 0 ?
                f->sys_ray_w08_dash : ray && f->sys_ray_fall >= 0 ? f->sys_ray_fall : f->sys_swoop, center);
            break;
        case PEV_SHIFT_JUMP:
            fx_spawn(w, f->sys_shift_smoke, foot);
            fx_deactivate(w, f->afterimage);
            f->afterimage = fx_spawn(w, f->sys_afterimage, center);
            break;
        case PEV_SWOOP_LAND:
            fx_kill(w, f->swoop);
            f->swoop = -1;
            /* Use the collision impact, not an animated foot socket. Keep the
               small initial smoke quads above the floor and ahead of mesh debris. */
            {
                float impact[3]={e->pos[0],e->pos[1],e->pos[2]+8.0f};
                fx_spawn_impact(w, f->sys_swoop_smoke, impact);
                fx_spawn(w, f->sys_swoop_end, e->pos);
            }
            break;
        case PEV_THAW:
            fx_spawn_impact(w, f->sys_thaw, e->pos);
            break;
        case PEV_HURT:
            fx_spawn(w, f->sys_hurt, center);
            break;
        case PEV_STEALTH:
        case PEV_STEALTH_END:
            fx_spawn(w, f->sys_ray_stealth, center);
            break;
        case PEV_SPLASH:
            fx_spawn(w, f->sys_water_dive, e->pos);
            break;
        case PEV_TRANSFORM:  /* ChangeEffectBefore / After: pawn components at the actor's Location */
            if (p->character == PLAYER_RAY) {  /* Pl03 ChangeEffect: StartChange activates, StartChangeEndAnim stops */
                fx_deactivate(w, f->transform);
                f->transform = -1;
                if (e->shot == 0) {
                    float at[3], basis[9];
                    const int attached = character_socket_frame(c, change_socket, skin, model, at, basis);
                    f->transform = fx_spawn_impact(w, f->sys_ray_transform, attached ? at : e->pos);
                    if (attached) fx_set_basis(w, f->transform, basis);
                }
                break;
            }
            fx_kill(w, f->transform);
            f->transform = fx_spawn_impact(w, f->sys_transform, e->pos);
            break;
        case PEV_MIC_SPIN:
            fx_kill(w, f->mic_spin);
            f->mic_spin = fx_spawn_impact(w, f->sys_mic_spin, e->pos);
            break;
        case PEV_MIC_HIT:
            fx_spawn_impact(w, f->sys_mic_hit, e->pos);
            break;
        case PEV_MIC_BLOW:
            fx_spawn_impact(w, f->sys_mic_critical, e->pos);
            break;
        case PEV_HEAL:
        case PEV_XEL_READY:
            fx_kill(w, f->heal);
            f->heal = fx_spawn(w, f->sys_heal, center);
            break;
        case PEV_DEATH:
            beck_fx_ray_drill_reset(f, w);
            fx_kill(w, f->dash);
            fx_kill(w, f->end);
            fx_kill(w, f->swoop);
            fx_kill(w, f->muzzle);
            fx_kill(w, f->afterimage);
            fx_kill(w, f->heal);
            fx_kill(w, f->transform);
            f->transform = -1;
            f->dash = f->end = f->swoop = f->muzzle = f->afterimage = f->heal = -1;
            for (int shot = 0; shot < PLAYER_MAX_SHOTS; shot++) {
                fx_kill(w, f->shots[shot]);
                fx_kill(w, f->stuck[shot]);
                f->shots[shot] = f->stuck[shot] = -1;
            }
            for (int kind = 0; kind < 3; kind++) {
                fx_kill(w, f->boost[kind]);
                f->boost[kind] = -1;
                f->boost_on[kind] = 0;
            }
            fx_kill(w, f->death);
            f->death = fx_spawn_projectile(w, call && f->sys_call_death >= 0 ? f->sys_call_death : f->sys_death, e->pos);
            fx_kill(w, f->charge);
            fx_kill(w, f->overheat);
            fx_kill(w, f->hover);
            fx_kill(w, f->whirl);
            fx_kill(w, f->fall);
            fx_kill(w, f->barrier);
            fx_kill(w, f->jet[0]);
            fx_kill(w, f->jet[1]);
            f->charge = f->overheat = f->hover = f->whirl = f->fall = f->barrier = f->jet[0] = f->jet[1] = -1;
            break;
        case PEV_RESPAWN:
        case PEV_WARP:
            beck_fx_ray_drill_reset(f, w);
            fx_kill(w, f->transform);
            f->transform = -1;
            fx_kill(w, f->death);
            f->death = -1;
            fx_kill(w, f->muzzle);
            f->muzzle = -1;
            fx_kill(w, f->dash);
            fx_kill(w, f->end);
            fx_kill(w, f->swoop);
            f->dash = f->end = f->swoop = -1;
            fx_kill(w, f->afterimage);
            f->afterimage = -1;
            fx_kill(w, f->heal);
            f->heal = -1;
            for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
                fx_kill(w, f->shots[k]);
                fx_kill(w, f->stuck[k]);
                f->shots[k] = f->stuck[k] = -1;
            }
            /* Scripted relocations under a held demo (Highway area changes) have no beam-in. */
            if (e->type != PEV_WARP || !p->demo) fx_spawn(w, f->sys_appear, center);
            break;
        default:
            break;
        }
    }
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        const Shot *shot = &p->shots[i];
        if (!shot->active) continue;
        fx_move(w, f->shots[i], shot->pos);
        fx_move(w, f->stuck[i], shot->pos);
        if (shot->kind == SHOT_STICKY) {
            fx_set_hidden(w, f->shots[i], shot->sticky_cloaked);
            fx_set_hidden(w, f->stuck[i], shot->sticky_cloaked);
        }
        if (shot->kind == SHOT_PROPELLER) {
            /* The original eases the launch roll out during the first half of the 0.5 s recall. */
            const float roll = shot->retarget ? fmaxf(0.0f, 1.0f - (shot->time - shot->tick) / 0.25f) : 1.0f;
            if (shot->retarget) fx_stop_emitters(w, f->shots[i], FXF_AVIATOR_WIND);
            fx_set_orientation(w, f->shots[i], shot->pitch, shot->dir * 1.5707963f, shot->dir * roll * 1.5707963f);
        } else if (shot->kind == SHOT_RICOCHET || shot->kind == SHOT_FREEZE)
            fx_set_rotation(w, f->shots[i], atan2f(shot->vel[1], fabsf(shot->vel[0])),
                            shot->vel[0] < 0.0f ? -1.5707963f : 1.5707963f);
        else if (shot->refracted)
            fx_set_rotation(w, f->shots[i], shot->pitch, shot->dir > 0 ? 1.5707963f : -1.5707963f);
    }
    /* Effects held while the weapon state lasts. */
    if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_PYRO && p->health > 0 &&
        !p->hidden && !p->dashing && p->swoop != SWOOP_DIVE) {
        float head[3] = {model[9], model[10], model[11] + 125.0f};
        character_socket(c, "FireHead", skin, model, head);
        if (!fx_alive(w, f->headfire)) f->headfire = fx_spawn(w, f->sys_headfire, head);
        fx_move(w, f->headfire, head);
    } else {
        fx_kill(w, f->headfire);
        f->headfire = -1;
    }
    const int state = p->attack.state;
    if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_MIC && p->health > 0 && !p->hidden &&
        state == TACKLE_DRIVE && !p->attack.turn && p->attack.time >= PLAYER_TACKLE_TOP_SPEED_TIME) {
        if (!fx_alive(w, f->mic_armor)) f->mic_armor = fx_spawn_impact(w, f->sys_mic_armor, center);
        fx_move(w, f->mic_armor, center);
        fx_set_roll(w, f->mic_armor, p->facing > 0 ? 1.5707963f : -1.5707963f);
    } else {
        fx_kill(w, f->mic_armor);
        f->mic_armor = -1;
    }
    if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_MIC && p->health > 0 && !p->hidden)
        fx_move(w, f->mic_spin, &model[9]);
    else {
        fx_kill(w, f->mic_spin);
        f->mic_spin = -1;
    }
    const int charging = (p->weapon == PLAYER_WEAPON_PYRO && state == ATTACK_CHARGE) ||
                         (p->weapon == PLAYER_WEAPON_BRANDISH && p->attack.level && !state);
    if (!charging) { fx_deactivate(w, f->charge); f->charge = -1; }
    if (state != ATTACK_OVERHEAT || p->weapon != PLAYER_WEAPON_PYRO) { fx_deactivate(w, f->overheat); f->overheat = -1; }
    if (!hold_frame) { fx_deactivate(w, f->hover); f->hover = -1; }
    if (state != ATTACK_SPIN || p->weapon != PLAYER_WEAPON_BRANDISH) { fx_deactivate(w, f->whirl); f->whirl = -1; }
    if (state != ATTACK_FALL || p->weapon != PLAYER_WEAPON_BRANDISH) { fx_deactivate(w, f->fall); f->fall = -1; }
    fx_move(w, f->charge, center);
    fx_move(w, f->overheat, center);
    if (hold_frame) {
        fx_move(w, f->hover, hold);
        fx_set_basis(w, f->hover, hold_basis);
    }
    fx_move(w, f->whirl, foot);
    fx_move(w, f->fall, foot);
    static const char *const FIRES[2] = {"FireL", "FireR"};
    const unsigned forms = ray ? player_ray_arms(p) : 0;
    for (int k = 0; k < 2; k++) {
        float at[3] = {center[0], center[1], center[2]}, basis[9];
        const unsigned form = (forms >> (k ? 24 : CHAR_FORM_SHIFT)) & 15u;
        const int frame = p->ray_charge && form == PLAYER_WEAPON_PYRO && character_socket_frame(c, FIRES[k], skin, model, at, basis);
        if (frame && f->ray_arm[k] < 0) f->ray_arm[k] = fx_spawn(w, f->sys_ray_arm_fire, at);
        if (!frame && f->ray_arm[k] >= 0) { fx_deactivate(w, f->ray_arm[k]); f->ray_arm[k] = -1; }
        if (frame) {
            fx_move(w, f->ray_arm[k], at);
            fx_set_basis(w, f->ray_arm[k], basis);
        }
    }
    beck_fx_ray_drill_update(f, w, p, c, skin, model);
    /* the searcher rides on Ray while she searches (its Destroy takes the ring at once); the marker sits on its target */
    if (p->search && f->ray_search < 0) f->ray_search = fx_spawn(w, f->sys_ray_search, center);
    if (!p->search && f->ray_search >= 0) { fx_kill(w, f->ray_search); f->ray_search = -1; }
    fx_move(w, f->ray_search, center);
    /* The mark contains a zero-lifetime particle; stopping emission leaves it frozen on screen. */
    if (!p->target && f->ray_lock >= 0) { fx_kill(w, f->ray_lock); f->ray_lock = -1; }
    fx_set_foreground(w, f->ray_lock, 1);
    fx_move(w, f->ray_lock, p->target_marker);
    float dyna_head[3] = {center[0], center[1], center[2]};
    character_socket(c, "FireH", skin, model, dyna_head);
    int dyna_active = 0;
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        const Shot *bit = &p->shots[index];
        const float dy = bit->pos[1] - p->y, dz = bit->pos[2] - (p->z + 64.0f);
        const int active = p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_DYNA && p->health > 0 &&
                           bit->active && !bit->ray && bit->kind == SHOT_BIT && (bit->stuck > 0 || bit->stuck < -1) &&
                           dy * dy + dz * dz < 1200.0f * 1200.0f;
        if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_DYNA && p->health > 0 &&
            bit->active && !bit->ray && bit->kind == SHOT_BIT) {
            /* bAutoActivate false: a flying bit is only its Spw03_Item1 mesh; the origin lights while active */
            if (!active) {
                fx_kill(w, f->shots[index]);
                f->shots[index] = -1;
            } else if (!fx_alive(w, f->shots[index]) || w->inst[f->shots[index] & 255].system != f->sys_dyna_origin) {
                fx_kill(w, f->shots[index]);
                f->shots[index] = fx_spawn_projectile(w, f->sys_dyna_origin, bit->pos);
            }
        }
        if (active) {
            if (!fx_alive(w, f->dyna_rays[index]))
                f->dyna_rays[index] = fx_spawn_projectile(w, f->sys_dyna_rays, bit->pos);
            fx_set_beam_z(w, f->dyna_rays[index], bit->pos, dyna_head, 800.0f);
            dyna_active = 1;
        } else {
            fx_kill(w, f->dyna_rays[index]);
            f->dyna_rays[index] = -1;
        }
    }
    if (dyna_active) {
        if (!fx_alive(w, f->dyna_origin)) f->dyna_origin = fx_spawn_impact(w, f->sys_dyna_origin, dyna_head);
        fx_move(w, f->dyna_origin, dyna_head);
    } else {
        fx_kill(w, f->dyna_origin);
        f->dyna_origin = -1;
    }
    /* DrawElectricRays: the origins light while a stuck bullet is within BitDamageDistance */
    int zap = -1;
    for (int i = 0; i < PLAYER_MAX_SHOTS && zap < 0; i++) {
        const Shot *shot = &p->shots[i];
        const float dy = shot->pos[1] - center[1], dz = shot->pos[2] - center[2];
        if (shot->active && shot->ray && shot->kind == SHOT_BIT && shot->stuck && dy * dy + dz * dz < 1200.0f * 1200.0f)
            zap = i;
    }
    for (int k = 0; k < 2; k++) {
        const float *at = k ? center : zap >= 0 ? p->shots[zap].pos : center;
        if (zap >= 0 && f->ray_zap[k] < 0) f->ray_zap[k] = fx_spawn(w, f->sys_ray_zap, at);
        if (zap < 0 && f->ray_zap[k] >= 0) { fx_deactivate(w, f->ray_zap[k]); f->ray_zap[k] = -1; }
        fx_move(w, f->ray_zap[k], at);
    }
    if (zap >= 0 && f->ray_rays < 0) f->ray_rays = fx_spawn(w, f->sys_ray_rays, p->shots[zap].pos);
    if (zap < 0 && f->ray_rays >= 0) { fx_deactivate(w, f->ray_rays); f->ray_rays = -1; }
    if (zap >= 0) {
        const float *rgb = p->shots[zap].electric_color;
        if (rgb[0] != 0 || rgb[1] != 0 || rgb[2] != 0) {
            fx_set_tint(w, f->ray_rays, rgb[0], rgb[1], rgb[2]);
            for (int k = 0; k < 2; k++) fx_set_tint(w, f->ray_zap[k], rgb[0], rgb[1], rgb[2]);
        } else {
            fx_set_tint(w, f->ray_rays, 1, 1, 1);
            for (int k = 0; k < 2; k++) fx_set_tint(w, f->ray_zap[k], 1, 1, 1);
        }
        fx_move(w, f->ray_rays, p->shots[zap].pos);
        fx_set_beam_z(w, f->ray_rays, p->shots[zap].pos, center, 800.0f);
    }
    /* Call: the barrier shell rides on her; MN9Pl02SupportMesh.StartVernier lights a jet on each backpack arm
       (R_vernier / L_vernier, local space: they turn with the arms) while she hovers and dashes (StartDash) */
    if (!p->barrier && f->barrier >= 0) { fx_deactivate(w, f->barrier); f->barrier = -1; }
    fx_move(w, f->barrier, center);
    const int vernier = call && (p->hover || p->dashing);
    static const char *const VERNIERS[2][2] = {{"R_vernier", "R_vernier_Aim"}, {"L_vernier", "L_vernier_Aim"}};
    for (int k = 0; k < 2; k++) {
        float at[3] = {center[0], center[1], center[2]}, aim[3];
        character_socket(c, VERNIERS[k][0], skin, model, at);
        if (vernier && f->jet[k] < 0) f->jet[k] = fx_spawn(w, f->sys_call_jet, at);
        if (!vernier && f->jet[k] >= 0) { fx_deactivate(w, f->jet[k]); f->jet[k] = -1; }
        fx_move(w, f->jet[k], at);
        if (f->jet[k] >= 0 && character_socket(c, VERNIERS[k][1], skin, model, aim)) {
            const float dx = aim[0] - at[0], dy = aim[1] - at[1], dz = aim[2] - at[2];
            fx_set_rotation(w, f->jet[k], atan2f(dz, sqrtf(dx * dx + dy * dy)), atan2f(dy, dx));
        }
    }
    if (!p->dashing) { fx_deactivate(w, f->dash); f->dash = -1; }
    fx_move(w, f->ray_claw, foot);
    if (p->swoop != SWOOP_DIVE) { fx_deactivate(w, f->swoop); f->swoop = -1; }
    /* EndReverseJump / EndBackJump: DeactivateSystem; the trail fades out where it is. */
    if (p->shift != SHIFT_REVERSE && p->shift != SHIFT_BACK) { fx_deactivate(w, f->afterimage); f->afterimage = -1; }
    fx_move(w, f->afterimage, center);
    fx_move(w, f->heal, center);
    fx_move(w, f->dash, center);
    fx_move(w, f->end, center);
    fx_move(w, f->swoop, center);
    const int w05_muzzle = p->character == PLAYER_RAY && f->ray_muzzle_weapon == PLAYER_WEAPON_BATTALION;
    if ((ray || w05_muzzle) && f->ray_muzzle_weapon && fx_alive(w, f->muzzle)) {
        float at[3], basis[9];
        if (beck_fx_ray_muzzle_frame(c, f->ray_muzzle_weapon, f->ray_muzzle_left, skin, model, at, basis)) {
            fx_move(w, f->muzzle, at);
            fx_set_basis(w, f->muzzle, basis);
        }
    } else fx_move(w, f->muzzle, p->muzzle);
    for (int kind = 0; kind < 3; kind++) {
        const int enabled = p->xel_time[kind] > 0.0f && p->dead_time <= 0.0f;
        if (enabled && !f->boost_on[kind]) f->boost[kind] = fx_spawn(w, f->sys_boost[kind], center);
        if (!enabled) fx_deactivate(w, f->boost[kind]);
        f->boost_on[kind] = enabled;
        fx_move(w, f->boost[kind], center);
    }
}

#endif
