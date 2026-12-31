#ifndef MN9_BECK_SFX_H
#define MN9_BECK_SFX_H
/* Beck's sounds as MN9Pl01Pawn plays them: jump / dash-jump / land cues, DashSoundCue[DashSoundCount] (the count
   climbs with chained dashes and resets 0.7 s after the last one), the buster's ShotSoundCue, and footsteps from the
   animations' AnimNotify_Footstep. */
#include <string.h>

#include "audio.h"
#include "character.h"
#include "player.h"

/* MN9Pl03Pawn.InitVoice's tables that the game plays */
enum { RAY_VOICE_JUMP, RAY_VOICE_CLAW, RAY_VOICE_BUMP, RAY_VOICE_BACK_JUMP, RAY_VOICE_FLIP_JUMP, RAY_VOICE_HANG,
       RAY_VOICE_LEDGE, RAY_VOICE_CLIMB, RAY_VOICE_ROLL, RAY_VOICE_HURT, RAY_VOICE_RECOVER, RAY_VOICE_GRABBED,
       RAY_VOICE_BITS, RAY_VOICE_LOCK, RAY_VOICE_BOMB, RAY_VOICE_STEALTH = RAY_VOICE_BOMB + 3, RAY_VOICES };

typedef struct {
    int foot, land, jump, dash_jump, shot, dash[3], hurt, death, climb, stomp;
    int bank_foot;  /* the main bank's footstep cue, which the animation notifies name */
    int dash_count, last_clip;
    float dash_timer, last_time;
    int shot_power;
    /* special weapons: shots by Shot.kind, Pyro charge level / blasts, sticky bullet, slashes, ricochet bounce */
    int kind_shot[SHOT_KINDS], level, bomb, bomb_large, stick, ignition, slash, charge, fall, fall_land, dizzy,
        reflect;
    int spin, spin_voice, dizzy_voice, spinning, last_attack;
    int tray_window, tray_cursor;  /* MN9CokMain ASPlWinTransformOpen / ASPlSetTransformSelect */
    int transform, transform_water;
    int mic_move[2], mic_top[2], mic_crash[2], mic_turn[2], mic_playing, mic_state, mic_fast;
    /* MN9Shell_Spw04Tackle NormalHitSe / CriticalHitSe (and water ones), Spw04VoiceBlow / Spw04VoiceStump */
    int mic_hit[2], mic_critical[2], mic_blow_voice, mic_stamp_voice;
    float mic_volume;
    /* Call / Ray (their skin banks only): BarrierSoundCue / BarrierBreakSoundCue, the JetSound loop, ScratchSound of
       Scratch / Scratch3 */
    int barrier, barrier_break, jet, claw, claw3, jetting;
    /* Ray: MN9_PL3_Change_Weapon_Cue, Shell_Pl03W02FreezeBullet BoundSoundCue / ExplosionSound */
    int change, freeze_bound, freeze_vanish;
    /* W08Stealth ON / OFF, Shell_Pl03W08Tackle DashSoundCue[3], Shell_Pl03W01Blast SoundCue_Blast, W01FireLoopSoundCue */
    int stealth_on, stealth_off, stealth_dash[3], blast, fire_loop, firing;
    /* Shell_Pl03W07Slash ScratchSound, W07SlashChargeCue, Shell_Pl03W07Bomb BombSound */
    int ray_slash, ray_charge, ray_bomb;
    /* Shell_Pl03W06Searcher SearchSoundCue (every 0.7 s), Marker RockOnSoundCue, Shell_Pl03W06Tackle DashSoundCue[3] */
    int search, lock, homing_dash[3];
    int hook_catch;  /* MN9HangableActor.CatchSe */
    int water_dive;  /* MN9WaterVolume.EntrySound / ExitSound */
    int hook_loop;   /* PropellerSe: one MN9SoundUnifyActor loop for the hooks around */
    float hook_volume;  /* playing volume, < 0 = stopped */
    int drill_stick;  /* Shell_Pl03W04Arm StickSoundCue */
    int discharge, discharging;  /* Shell_Pl03W03ElecBullet ElectricSeAudioComponent (PlayLoopSe) */
    int moribund[2], moribund_playing;  /* Ray's MoribundAudioComponent cues (dry, water); the playing one or -1 */
    float search_timer;
    int voice[RAY_VOICES], voice_playing;  /* Ray's action voices; VoiceComponent plays one at a time (-1: none yet) */
    int voice_attack, voice_hang;          /* attack state (with the claw level) and hang mode at the last update */
} BeckSfx;

/* Bad-status audio belongs to the main bank, independent of changes to Beck's skin cues. */
static inline void beck_confuse_sound(AudioMixer *m, int *playing, int active) {
    if (!m->bank) {
        *playing = 0;
    } else if (active && !*playing) {
        const int cue = audio_find_cue(m->bank, "player_confuse");
        if (cue < 0) return;
        audio_play(m, cue, 1);
        *playing = cue + 1;
    } else if (!active && *playing) {
        audio_stop_cue(m, *playing - 1);
        *playing = 0;
    }
}

/* A main bank cue, or the skin bank's cue of the same name (AUDIO_SKIN_CUE + index) if it has one. */
static inline int beck_sfx_cue(const AudioBank *bank, const AudioBank *skin, const char *name) {
    const int own = skin ? audio_find_cue(skin, name) : -1;
    return own >= 0 ? AUDIO_SKIN_CUE + own : audio_find_cue(bank, name);
}

/* skin: the Retro Hero bank (RetroBeck_Archetype's cues under the main bank's names), or NULL. */
static inline void beck_sfx_init(BeckSfx *s, const AudioBank *bank, const AudioBank *skin) {
    s->bank_foot = audio_find_cue(bank, "foot");
    s->foot = beck_sfx_cue(bank, skin, "foot");
    s->land = beck_sfx_cue(bank, skin, "land");
    s->stomp = audio_find_cue(bank, "stomp");
    if(s->stomp<0)s->stomp=s->land; /* old external audio banks remain audible */
    s->jump = beck_sfx_cue(bank, skin, "jump");
    s->dash_jump = beck_sfx_cue(bank, skin, "dash_jump");
    s->shot = beck_sfx_cue(bank, skin, "shot");
    s->shot_power = beck_sfx_cue(bank, skin, "shot_power");
    if (s->shot_power < 0) s->shot_power = s->shot;
    s->dash[0] = beck_sfx_cue(bank, skin, "dash0");
    s->dash[1] = beck_sfx_cue(bank, skin, "dash1");
    s->dash[2] = beck_sfx_cue(bank, skin, "dash2");
    s->hurt = beck_sfx_cue(bank, skin, "hurt");
    s->death = beck_sfx_cue(bank, skin, "death");
    s->climb = beck_sfx_cue(bank, skin, "climb");
    static const char *const kind_names[SHOT_KINDS] = {"shot", "spw02_shot", "spw03_shot", "spw05_shot", "",
                                                       "spw08_shot", "spw06_shot", "ray_w04_shot", "ray_w03_ripple"};
    for (int k = 0; k < SHOT_KINDS; k++) s->kind_shot[k] = beck_sfx_cue(bank, skin, kind_names[k]);
    s->level = audio_find_cue(bank, "spw01_level");
    s->bomb = audio_find_cue(bank, "spw01_bomb");
    s->bomb_large = audio_find_cue(bank, "spw01_bomb_large");
    s->stick = audio_find_cue(bank, "spw05_stick");
    s->ignition = audio_find_cue(bank, "spw05_ignition");
    s->slash = audio_find_cue(bank, "spw07_slash");
    s->charge = audio_find_cue(bank, "spw07_charge");
    s->fall = audio_find_cue(bank, "spw07_fall");
    s->fall_land = audio_find_cue(bank, "spw07_land");
    s->dizzy = audio_find_cue(bank, "spw07_dizzy");
    s->spin = audio_find_cue(bank, "spw07_spin");
    s->spin_voice = audio_find_cue(bank, "spw07_spin_voice");
    s->dizzy_voice = audio_find_cue(bank, "spw07_dizzy_voice");
    s->spinning = 0;
    s->last_attack = 0;
    s->reflect = audio_find_cue(bank, "spw08_reflect");
    s->tray_window = audio_find_cue(bank, "sys_window");
    s->tray_cursor = audio_find_cue(bank, "sys_cursor");
    s->transform = beck_sfx_cue(bank, skin, "beck_transform");
    s->transform_water = beck_sfx_cue(bank, skin, "beck_transform_water");
    if (s->transform_water < 0) s->transform_water = s->transform;
    s->mic_move[0] = beck_sfx_cue(bank, skin, "spw04_move");
    s->mic_move[1] = beck_sfx_cue(bank, skin, "spw04_move_water");
    s->mic_top[0] = beck_sfx_cue(bank, skin, "spw04_top");
    s->mic_top[1] = beck_sfx_cue(bank, skin, "spw04_top_water");
    s->mic_crash[0] = beck_sfx_cue(bank, skin, "spw04_crash");
    s->mic_crash[1] = beck_sfx_cue(bank, skin, "spw04_crash_water");
    s->mic_turn[0] = beck_sfx_cue(bank, skin, "spw04_turn");
    s->mic_turn[1] = beck_sfx_cue(bank, skin, "spw04_turn_water");
    s->mic_hit[0] = beck_sfx_cue(bank, skin, "spw04_squash");
    s->mic_hit[1] = beck_sfx_cue(bank, skin, "spw04_squash_water");
    s->mic_critical[0] = beck_sfx_cue(bank, skin, "spw04_blowaway");
    s->mic_critical[1] = beck_sfx_cue(bank, skin, "spw04_blowaway_water");
    s->mic_blow_voice = audio_find_cue(bank, "spw04_blow_voice");
    s->mic_stamp_voice = audio_find_cue(bank, "spw04_stamp_voice");
    s->mic_playing = -1;
    s->mic_state = s->mic_fast = 0;
    s->mic_volume = 0.0f;
    s->barrier = beck_sfx_cue(bank, skin, "call_barrier");
    s->barrier_break = beck_sfx_cue(bank, skin, "call_barrier_break");
    s->jet = beck_sfx_cue(bank, skin, "call_jet");
    s->claw = beck_sfx_cue(bank, skin, "ray_claw");
    s->claw3 = beck_sfx_cue(bank, skin, "ray_claw3");
    s->change = beck_sfx_cue(bank, skin, "ray_change");
    s->freeze_bound = beck_sfx_cue(bank, skin, "ray_w02_bound");
    s->freeze_vanish = beck_sfx_cue(bank, skin, "ray_w02_vanish");
    s->stealth_on = beck_sfx_cue(bank, skin, "ray_w08_on");
    s->stealth_off = beck_sfx_cue(bank, skin, "ray_w08_off");
    static const char *const voices[RAY_VOICES] = {
        "voice_ray_jump", "voice_ray_claw", "voice_ray_bump", "voice_ray_back_jump", "voice_ray_flip_jump",
        "voice_ray_hang", "voice_ray_ledge", "voice_ray_climb", "voice_ray_roll", "voice_ray_hurt",
        "voice_ray_recover", "voice_ray_grabbed", "voice_ray_bits", "voice_ray_w06_lock", "voice_ray_w07_bomb0",
        "voice_ray_w07_bomb1", "voice_ray_w07_bomb2", "voice_ray_w08_start"};
    for (int k = 0; k < RAY_VOICES; k++) s->voice[k] = beck_sfx_cue(bank, skin, voices[k]);
    s->voice_playing = -1;
    s->voice_attack = s->voice_hang = 0;
    s->stealth_dash[0] = beck_sfx_cue(bank, skin, "ray_w08_dash0");
    s->stealth_dash[1] = beck_sfx_cue(bank, skin, "ray_w08_dash1");
    s->stealth_dash[2] = beck_sfx_cue(bank, skin, "ray_w08_dash2");
    s->blast = beck_sfx_cue(bank, skin, "ray_w01_blast");
    s->fire_loop = beck_sfx_cue(bank, skin, "ray_w01_fire");
    s->ray_slash = beck_sfx_cue(bank, skin, "ray_w07_slash");
    s->ray_charge = beck_sfx_cue(bank, skin, "ray_w07_charge");
    s->ray_bomb = beck_sfx_cue(bank, skin, "ray_w07_bomb");
    s->search = beck_sfx_cue(bank, skin, "ray_w06_search");
    s->lock = beck_sfx_cue(bank, skin, "ray_w06_lock");
    s->hook_catch = beck_sfx_cue(bank, skin, "gm29_catch");
    s->water_dive = beck_sfx_cue(bank, skin, "water_dive");
    s->hook_loop = audio_find_cue(bank, "gm29_propeller");
    s->hook_volume = -1.0f;
    s->homing_dash[0] = beck_sfx_cue(bank, skin, "ray_w06_dash0");
    s->homing_dash[1] = beck_sfx_cue(bank, skin, "ray_w06_dash1");
    s->homing_dash[2] = beck_sfx_cue(bank, skin, "ray_w06_dash2");
    s->search_timer = 0.0f;
    s->drill_stick = beck_sfx_cue(bank, skin, "ray_w04_stick");
    s->discharge = beck_sfx_cue(bank, skin, "ray_w03_discharge");
    s->discharging = 0;
    s->moribund[0] = beck_sfx_cue(bank, skin, "ray_moribund");
    s->moribund[1] = beck_sfx_cue(bank, skin, "ray_moribund_water");
    if (s->moribund[1] < 0) s->moribund[1] = s->moribund[0];
    s->moribund_playing = -1;
    s->firing = 0;
    s->jetting = 0;
    s->dash_count = 0;
    s->dash_timer = 0;
    s->last_clip = -1;
    s->last_time = 0;
}

/* Footstep notifies between the previous and the current time of the playing clip. */
static inline void beck_sfx_notifies(BeckSfx *s, AudioMixer *m, const AudioBank *bank, const Player *p, const Character *c) {
    const int clip = p->to.clip;
    if (clip < 0 || (uint32_t)clip >= c->clip_count) return;
    const float len = character_clip_length(c, clip);
    float t0 = clip == s->last_clip ? s->last_time : -1e-3f, t1 = p->to.time;
    s->last_clip = clip;
    s->last_time = t1;
    if (t1 <= t0) return;
    int wrapped = 0;
    if (p->to.loop && len > 0) {
        const float base = (float)(int)(t0 / len) * len;
        t0 -= base;
        t1 -= base;
        wrapped = t1 > len;
    }
    for (uint32_t i = 0; i < bank->notify_count; i++) {
        const AudioNotify *n = &bank->notifies[i];
        if (strcmp(n->clip, c->clips[clip].name) != 0) continue;
        if ((n->time > t0 && n->time <= t1) || (wrapped && n->time + len <= t1))
            audio_play(m, n->cue == s->bank_foot ? s->foot : n->cue, 1.0f);
    }
}

/* PlayVoiceSound: VoiceComponent takes the new cue, which ends the one still playing. */
static inline void ray_voice(BeckSfx *s, AudioMixer *m, int voice) {
    if (s->voice[voice] < 0) return;  /* a bank from before the voices */
    if (s->voice_playing >= 0) audio_stop_cue(m, s->voice_playing);
    s->voice_playing = s->voice[voice];
    audio_play(m, s->voice_playing, 1.0f);
}

/* PlayVoice / PlayCommonVoice, both quiet while a message shows (IsDispUIMessage). */
static inline void ray_voices(BeckSfx *s, AudioMixer *m, const Player *p, int msg_open) {
    const int attack = p->attack.state == ATTACK_CLAW ? ATTACK_CLAW + 256 * p->attack.level : p->attack.state;
    const int attack_started = attack != s->voice_attack, hang_started = p->hang != s->voice_hang;
    s->voice_attack = attack;
    s->voice_hang = p->hang;
    if (p->character != PLAYER_RAY || msg_open) return;
    for (int i = 0; i < p->event_count; i++) {
        switch (p->events[i].type) {
        case PEV_JUMP:
        case PEV_DASH_JUMP: ray_voice(s, m, RAY_VOICE_JUMP); break;
        case PEV_SHIFT_JUMP: ray_voice(s, m, p->shift == SHIFT_BACK ? RAY_VOICE_BACK_JUMP : RAY_VOICE_FLIP_JUMP); break;
        case PEV_HURT: ray_voice(s, m, RAY_VOICE_HURT); break;
        case PEV_RECOVER: ray_voice(s, m, RAY_VOICE_RECOVER); break;
        case PEV_GRABBED: ray_voice(s, m, RAY_VOICE_GRABBED); break;
        case PEV_BITS: ray_voice(s, m, RAY_VOICE_BITS); break;
        case PEV_LOCK_ON: ray_voice(s, m, RAY_VOICE_LOCK); break;
        case PEV_STEALTH:  /* BeginState: not with bStealthSave */
            if (p->events[i].shot == STEALTH_FRESH) ray_voice(s, m, RAY_VOICE_STEALTH);
            break;
        default: break;
        }
    }
    if (hang_started && p->hang == HANG_HOOK) ray_voice(s, m, RAY_VOICE_HANG);
    else if (hang_started && p->hang == HANG_HOLD) ray_voice(s, m, RAY_VOICE_LEDGE);
    else if (hang_started && p->hang == HANG_CLIMB) ray_voice(s, m, RAY_VOICE_CLIMB);
    else if (hang_started && p->hang == HANG_ROLL) ray_voice(s, m, RAY_VOICE_ROLL);
    if (!attack_started) return;
    if (attack == TACKLE_BUMP) ray_voice(s, m, RAY_VOICE_BUMP);
    else if (attack == ATTACK_CLAW + 256 * 2) ray_voice(s, m, RAY_VOICE_CLAW);  /* ScratchCount 2: the third only */
    else if (attack == ATTACK_BOMB)
        ray_voice(s, m, RAY_VOICE_BOMB + (p->combo >= 40 ? 2 : p->combo >= 20 ? 1 : 0));  /* W07Combo2Value / 1Value */
}

static inline void beck_sfx_update_with_message(BeckSfx *s, AudioMixer *m, const AudioBank *bank, const Player *p,
                                                const Character *c, float dt, int msg_open) {
    s->dash_timer -= dt;
    if (s->dash_timer <= 0) s->dash_count = 0;
    if (p->dash_started) {
        const int homing = p->dash_dir[0] != 0.0f || p->dash_dir[1] != 0.0f;
        audio_play(m, homing && s->homing_dash[0] >= 0 ? s->homing_dash[s->dash_count] :
                      p->stealth && s->stealth_dash[0] >= 0 ? s->stealth_dash[s->dash_count] : s->dash[s->dash_count],
                   1.0f);
        if (s->dash_count < 2) s->dash_count++;
        s->dash_timer = 0.7f;
    }
    int stomp_landed=0;
    for(int i=0;i<p->event_count;i++)stomp_landed|=p->events[i].type==PEV_SWOOP_LAND;
    unsigned fired = 0;  /* a Dynatron volley is five shots and one ShotSoundCue */
    for (int i = 0; i < p->event_count; i++) {
        const PlayerEvent *e = &p->events[i];
        const Shot *shot = e->shot >= 0 && e->shot < PLAYER_MAX_SHOTS ? &p->shots[e->shot] : NULL;
        switch (e->type) {
        case PEV_SHOT_FIRED:
            if (!shot || (fired >> shot->kind & 1u)) break;
            fired |= 1u << shot->kind;
            if (shot->ray == PLAYER_WEAPON_PYRO) audio_play(m, s->blast, 1.0f);
            else if (shot->ray == PLAYER_WEAPON_BRANDISH) break;  /* the bomb's HurtRadius2 is silent */
            else if (shot->kind == SHOT_BUSTER) audio_play(m, shot->powered ? s->shot_power : s->shot, 1.0f);
            else audio_play(m, s->kind_shot[shot->kind], 1.0f);
            break;
        case PEV_CHARGE_LEVEL:
            audio_play(m, p->character == PLAYER_RAY && s->ray_charge >= 0 ? s->ray_charge :
                          p->weapon == PLAYER_WEAPON_BRANDISH ? s->charge : s->level, 1.0f);
            break;
        case PEV_BLAST: audio_play(m, e->shot >= 3 ? s->bomb_large : s->bomb, 1.0f); break;
        case PEV_SHOT_STICK:
            if (shot && shot->kind == SHOT_STICKY) audio_play(m, s->stick, 1.0f);
            if (shot && shot->kind == SHOT_DRILL) audio_play(m, s->drill_stick, 1.0f);
            break;
        case PEV_SHOT_EXPLODE: audio_play(m, s->ignition, 1.0f); break;
        case PEV_SHOT_BOUNCE: audio_play(m, shot && shot->ray ? s->freeze_bound : s->reflect, 1.0f); break;
        case PEV_SHOT_HIT:
        case PEV_SHOT_VANISH:
            if (shot && shot->ray == PLAYER_WEAPON_CRYO) audio_play(m, s->freeze_vanish, 1.0f);
            break;
        case PEV_WEAPON_CHANGE: audio_play(m, s->change, 1.0f); break;
        case PEV_TRANSFORM:
            if (e->shot == 0 && p->character == PLAYER_BECK)  /* Ray's StartChange only plays PL3_Change_Weapon */
                audio_play(m, p->in_water ? s->transform_water : s->transform, 1.0f);
            break;
        case PEV_MIC_SPIN:
            audio_play(m, s->mic_turn[!!p->in_water], 1.0f);
            break;
        case PEV_MIC_HIT: audio_play(m, s->mic_hit[!!p->in_water], 1.0f); break;
        case PEV_MIC_BLOW:  /* HitTouched plays NormalHitSe and CriticalHitSe; NotifyHitBlow the voice */
            audio_play(m, s->mic_hit[!!p->in_water], 1.0f);
            audio_play(m, s->mic_critical[!!p->in_water], 1.0f);
            audio_play(m, e->shot == 1 ? s->mic_stamp_voice : s->mic_blow_voice, 1.0f);
            break;
        case PEV_STEALTH: audio_play(m, s->stealth_on, 1.0f); break;
        case PEV_STEALTH_END: audio_play(m, s->stealth_off, 1.0f); break;
        case PEV_SLASH: audio_play(m, p->character == PLAYER_RAY && s->ray_slash >= 0 ? s->ray_slash : s->slash, 1.0f); break;
        case PEV_BOMB_SLASH: audio_play(m, s->ray_bomb, 1.0f); break;
        case PEV_LOCK_ON: audio_play(m, s->lock, 1.0f); break;
        case PEV_HOOK: audio_play(m, s->hook_catch, 1.0f); break;
        case PEV_SPLASH: audio_play(m, s->water_dive, 1.0f); break;
        case PEV_SPIN:  /* StartSpinSlash: SpinSlashSoundLp + PlayVoice(0) */
            if (s->spinning) audio_stop_cue(m, s->spin);
            audio_play(m, s->spin, 1.0f);
            audio_play(m, s->spin_voice, 1.0f);
            s->spinning = 1;
            break;
        case PEV_FALL_SLASH: audio_play(m, s->fall, 1.0f); break;
        case PEV_FALL_SLASH_LAND: audio_play(m, s->fall_land, 1.0f); break;
        case PEV_HOVER: audio_play(m, s->kind_shot[SHOT_PROPELLER], 0.6f); break;
        case PEV_TRAY_OPEN:  /* opening also selects the reserve */
            audio_play(m, s->tray_window, 1.0f);
            audio_play(m, s->tray_cursor, 1.0f);
            break;
        case PEV_TRAY_CURSOR: audio_play(m, s->tray_cursor, 1.0f); break;
        case PEV_BARRIER: audio_play(m, s->barrier, 1.0f); break;
        case PEV_BARRIER_END: audio_play(m, s->barrier_break, 1.0f); break;
        case PEV_CLAW: audio_play(m, e->shot == 2 ? s->claw3 : s->claw, 1.0f); break;
        case PEV_JUMP: audio_play(m, s->jump, 1.0f); break;
        case PEV_DASH_JUMP:
        case PEV_SHIFT_JUMP: audio_play(m, s->dash_jump, 1.0f); break;
        case PEV_LAND: if(!stomp_landed)audio_play(m, s->land, 1.0f); break;
        case PEV_SWOOP_LAND: audio_play(m, s->stomp, 1.5f); break;
        case PEV_FREEZE: audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "enemy_freeze"), 1); break;
        case PEV_THAW: audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "player_thaw"), 1); break;
        case PEV_HURT: audio_play(m, s->hurt, 1.0f); break;
        case PEV_DEATH: audio_play(m, s->death, 1.0f); break;
        case PEV_CLIMB: audio_play(m, s->climb, 1.0f); break;
        default: break;
        }
    }
    /* EndSpinSlash stops the loop; landing in PlayerSpw07SpinSlashWaiting plays DizzySoundCue and the sigh */
    const int attack = p->weapon == PLAYER_WEAPON_BRANDISH ? p->attack.state : 0;
    if (s->spinning && attack != ATTACK_SPIN) {
        audio_stop_cue(m, s->spin);
        s->spinning = 0;
    }
    if (attack == ATTACK_DIZZY && s->last_attack != ATTACK_DIZZY) {
        audio_play(m, s->dizzy, 1.0f);
        audio_play(m, s->dizzy_voice, 1.0f);
    }
    s->last_attack = attack;
    const int mic = p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_MIC && p->health > 0 &&
                    !p->hidden && !p->change;
    const int mic_state = mic ? p->attack.state : TACKLE_NONE;
    const int mic_moving = mic_state == TACKLE_DRIVE;
    const int mic_cue = s->mic_move[!!p->in_water];
    const float mic_volume = !mic ? 0.0f : mic_moving ? fminf(1.0f, s->mic_volume + dt / 0.5f) :
                             fmaxf(0.0f, s->mic_volume - dt / 0.2f);
    if (s->mic_playing >= 0 && (mic_volume <= 0.0f || (mic_moving && s->mic_playing != mic_cue))) {
        audio_stop_cue(m, s->mic_playing);
        s->mic_playing = -1;
    }
    if (mic_moving && s->mic_playing < 0 && mic_cue >= 0) {
        audio_play(m, mic_cue, mic_volume);
        s->mic_playing = mic_cue;
    } else if (s->mic_playing >= 0 && mic_volume != s->mic_volume)
        audio_cue_volume(m, s->mic_playing, mic_volume);
    s->mic_volume = mic_volume;
    const int mic_fast = mic_moving && !p->attack.turn && p->attack.time >= PLAYER_TACKLE_TOP_SPEED_TIME;
    if (mic_fast && !s->mic_fast) audio_play(m, s->mic_top[!!p->in_water], 1.0f);
    if (mic_state == TACKLE_BUMP && s->mic_state != TACKLE_BUMP)
        audio_play(m, s->mic_crash[!!p->in_water], 1.0f);
    s->mic_state = mic_state;
    s->mic_fast = mic_fast;
    /* MN9Pl02Pawn.StartVernier / StopVernier: the jet loop while hovering */
    if (p->hover != s->jetting) {
        if (p->hover) audio_play(m, s->jet, 0.8f);
        else audio_stop_cue(m, s->jet);
        s->jetting = p->hover;
    }
    /* UpdateChargeW01 / ResetChargeW01: W01FireLoopComponent while Ray holds Pyrogen's Detonation Stand-by */
    if (p->ray_charge != s->firing) {
        if (p->ray_charge) audio_play(m, s->fire_loop, 1.0f);
        else audio_stop_cue(m, s->fire_loop);
        s->firing = p->ray_charge;
    }
    /* MN9Shell_Pl03W06Searcher.PlaySoundTimer: SearchSoundCue at once, then every 0.7 s */
    if (!p->search) s->search_timer = 0.0f;
    else if ((s->search_timer -= dt) <= 0.0f) {
        audio_play(m, s->search, 1.0f);
        s->search_timer = 0.7f;
    }
    /* DrawElectricRays: PlayLoopSe / StopLoopSe as a stuck bullet enters / leaves BitDamageDistance */
    int zapping = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        const Shot *shot = &p->shots[i];
        const float dy = shot->pos[1] - p->y, dz = shot->pos[2] - (p->z + 64.0f);
        zapping |= shot->active && shot->ray && shot->kind == SHOT_BIT && shot->stuck && dy * dy + dz * dz < 1200.0f * 1200.0f;
    }
    if (zapping != s->discharging) {
        if (zapping) audio_play(m, s->discharge, 1.0f);
        else audio_stop_cue(m, s->discharge);
        s->discharging = zapping;
    }
    /* MN9Pl03Pawn.StartMoribund picks the cue by TouchingWaterVolume and loops it until EndMoribund */
    const int moribund = p->character == PLAYER_RAY && p->moribund && p->health > 0;
    if (moribund && s->moribund_playing < 0 && s->moribund[!!p->in_water] >= 0) {
        s->moribund_playing = s->moribund[!!p->in_water];
        audio_play(m, s->moribund_playing, 1.0f);
    } else if (!moribund && s->moribund_playing >= 0) {
        audio_stop_cue(m, s->moribund_playing);
        s->moribund_playing = -1;
    }
    beck_sfx_notifies(s, m, bank, p, c);
    ray_voices(s, m, p, msg_open);
}

static inline void beck_sfx_update(BeckSfx *s, AudioMixer *m, const AudioBank *bank, const Player *p, const Character *c,
                                   float dt) {
    beck_sfx_update_with_message(s, m, bank, p, c, dt, 0);
}

/* MN9_Gm29_Propeller_LP_Cue: RadiusMin 1500, RadiusMax 2000 from the nearest hook (heard at Beck). */
static inline void beck_sfx_hooks(BeckSfx *s, AudioMixer *m, const Player *p, const Level *lv) {
    if (s->hook_loop < 0) return;
    float nearest = 1e30f;
    for (uint32_t i = 0; i < lv->volume_count; i++) {
        if (lv->volumes[i].type != VOLUME_HANG) continue;
        const float dy = lv->volumes[i].box[0] - p->y, dz = lv->volumes[i].box[1] - (p->z + 64.0f);
        nearest = fminf(nearest, sqrtf(dy * dy + dz * dz));
    }
    const float v = fminf(1.0f, fmaxf(0.0f, (2000.0f - nearest) / 500.0f));
    if (v > 0.0f && s->hook_volume < 0.0f) audio_play(m, s->hook_loop, v);
    else if (v <= 0.0f && s->hook_volume >= 0.0f) audio_stop_cue(m, s->hook_loop);
    else if (v > 0.0f && fabsf(v - s->hook_volume) > 0.01f) audio_cue_volume(m, s->hook_loop, v);
    else return;
    s->hook_volume = v > 0.0f ? v : -1.0f;
}

#endif
