#ifndef MN9_ENEMY_FX_H
#define MN9_ENEMY_FX_H
/* Enemy effects and sounds, as MN9EnemyPawn / MN9Zk07Pawn / MN9Zk08Pawn / MN9Zk05Pawn / MN9Shell_BulletNormal /
   MN9Shell_Zk05Trash play them: WeakenEffect loops at 'Center' while weakened, ExplosionEffect when absorbed,
   BlowedExplosionEffect when shot to pieces, the bullet's flight / hit / vanish effects, FireSound, Zk08's detect and
   down sounds, Zk05's lid sound, the trash's ProjEffects / mineball sound / eff_Explosion + bomb, the absorb grade. */
#include "audio.h"
#include "enemy.h"
#include "particles.h"

#define BS16_JETS 7
#define ZK10_FX 10  /* flame effects per Zk10, shared by its bars: a tip FlameEdgeEffect and segment FlameEffects each */

typedef struct {
    int weak[ENEMY_MAX], bullets[ENEMY_MAX_BULLETS], trash[ENEMY_MAX_TRASH], xels[ENEMY_MAX_XELS];
    int sys_weak, sys_death, sys_explode, sys_bullet, sys_hit, sys_vanish, sys_appear, sys_trash, sys_xel[XEL_KINDS];
    int detergent[ENEMY_MAX], barrier[ENEMY_MAX], barrier_detail[ENEMY_MAX], laser[ENEMY_MAX], omen[ENEMY_MAX];
    int sys_detergent, sys_barrier, sys_barrier_detail, sys_laser, sys_omen;
    int sys_zk26_laser, zk26_sound;
    int renaturation[ENEMY_MAX], waking[ENEMY_MAX], sys_renaturation;
    int ice[ENEMY_MAX], ice_full[ENEMY_MAX], sys_ice, sys_ice_full;
    int cue_front, cue_back, cue_ready, cue_move, cue_stick, cue_charge, cue_laser, cue_barrier, barrier_sound;
    int sys_box_break, sys_muzzle;
    int boss_bullet[BULLET_FX_COUNT], boss_flash, zk30_mesh;
    int sys_bs16_spark, sys_bs16_smash;  /* MN9Shell_Bs16Ball CreateSpark / StartSmashEffect */
    int sys_bs02_ground, sys_bs02_middle_ground, sys_bs02_icehit;
    /* Water Works: Zk13's appear, Zk15's floc armour (kept on per enemy), Zk14's water pillars. */
    int sys_zk13_appear, sys_zk15_armor, sys_zk15_crush, sys_zk15_growth, sys_column, sys_column_freeze;
    int armor[ENEMY_MAX], column[ENEMY_MAX_PILLARS], column_freeze[ENEMY_MAX_PILLARS], zk13_sound;
    int sys_bs16_charge, sys_bs16_appear, sys_bs16_jet, sys_bs16_swing, sys_bs16_death;
    int bs16_charge[ENEMY_MAX], bs16_jets[ENEMY_MAX][BS16_JETS], bs16_swing[ENEMY_MAX], bs16_generator;
    /* The spark is brief; the smash trail follows the puck while it is charged. */
    int bs16_spark, bs16_smash, bs16_spark_frames;
    /* Zk17 electrification / AttackSignEffect and Zk18 marble at 'Fire'; Zk17's MN9_ZK17_Electric_LP_Cue. */
    int shell[ENEMY_MAX], sign[ENEMY_MAX], sys_zk17_shell, sys_zk17_sign, sys_zk18_marble, electric_sound;
    /* Capitol: Zk31's discharge (MN9Shell_Zk31Attack AttackTemplate) and chaff, Zk32's jets, Zk33's broken armour. */
    int sys_zk31_attack, sys_zk31_chaff, sys_zk32_jet, sys_zk33_armor, sys_landing, zk31_sound;
    int zk32_jets[ENEMY_MAX][3];
    /* Oil Platform: Zk10's flame bars (FlameEdgeEffect at each tip, FlameEffect on as many other segments as the budget allows), its herald, Zk11's muzzle/impact, Zk12's armour. */
    int zk10[ENEMY_MAX][ZK10_FX], zk10_herald[ENEMY_MAX][4], sys_zk10_flame, sys_zk10_omen, sys_zk11_muzzle, sys_zk11_hit, sys_zk12_armor;
    int sys_zk12_bomb_break, zk10_sound;
    /* Ray stage: Zk50 SelfDestructionExprode, Zk51 EffBite, Zk52 SplashEffect / BubbleEffect (+ their loops). */
    int sys_zk50_debris, sys_zk51_bite, sys_zk52_pop, sys_zk52_omen, bubble[ENEMY_MAX], zk51_sound, zk52_sound;
    /* Mine: Zk19 dig dust (Drill_Move_LP while digging), Zk20 muzzle flash / stone break, Zk21 blast and its
       Explosion_Omen (Explo_Herald_LP) kept on until it blows. */
    int sys_zk19_dig, sys_zk20_muzzle, sys_zk20_break, sys_zk21_explosion, sys_zk21_omen, zk21_omen[ENEMY_MAX];
    int zk19_dig[ENEMY_MAX], zk19_sound, zk21_sound;
    /* Prison: Zk34's Shell_Zk34SearchLight on 'Search' (orange searching, red once it found Call; Search_LP while
       lit) and its RepairEffect on 'Center' (repair_LP) while it repairs. */
    int sys_zk34_search, sys_zk34_repair, zk34_light[ENEMY_MAX], zk34_repair[ENEMY_MAX], zk34_search_sound,
        zk34_repair_sound;
    /* Colosseum: Zk40's NoiseEffect on 'Center' (EffectScale) while it lives, its pieces' zk40_shell_B. */
    int sys_zk40_noise, sys_zk40_shell_b, zk40_noise[ENEMY_MAX];
    /* Prison: Zk36's two Shell_Zk36SearchLight on L_Eye / R_Eye (Sensor_LP while searching), its tomahawk's
       ProjEffects zk36_rotary (Axe_Fly_LP) while out, its DeathEffect zk36_hit on 'Center'; the Zk35 bomb's
       OmenEffect (Zk26 laser loop) from BombOmenTimer. */
    int sys_zk36_search, sys_zk36_rotary, sys_zk36_hit, sys_zk35_explosion, sys_zk35_omen;
    int zk36_light[ENEMY_MAX][2], zk36_rotary[ENEMY_MAX], zk36_death[ENEMY_MAX], zk35_omen[ENEMY_MAX];
    int zk36_sensor_sound, zk36_fly_sound, zk35_omen_sound;
    int cue_explode, cue_shot, cue_detect, cue_down, cue_good, cue_great, cue_appear, cue_lid, cue_mineball, cue_bomb,
        cue_xel, cue_box_break, cue_box_land, cue_arm_open, cue_arm_close, cue_fall_attack, cue_propeller;
    /* Zk23 ProjDashOmenEffect (zk23_DashOmen) and MoveHighSe while it tackles. */
    int sys_zk23_dash, zk23_dash[ENEMY_MAX], zk23_dash_sound;
} EnemyFx;

/* MN9PickupXel EffectTemplate of each type's ArchetypedPickupXel, indexed by enemy_xel_kind. */
static inline void enemy_fx_init(EnemyFx *f, const EffectLibrary *lib, const AudioBank *bank) {
    for (int i = 0; i < ENEMY_MAX; i++) f->weak[i] = -1;
    for (int i = 0; i < ENEMY_MAX; i++)
        f->detergent[i] = f->barrier[i] = f->barrier_detail[i] = f->laser[i] = f->omen[i] = f->renaturation[i] = -1;
    for (int i = 0; i < ENEMY_MAX; i++) f->waking[i] = 0;
    for (int i = 0; i < ENEMY_MAX; i++) f->ice[i] = -1, f->ice_full[i] = 0;
    f->sys_ice = effects_find(lib, "enemy_freeze");
    f->sys_ice_full = effects_find(lib, "enemy_freeze_full");
    for (int i = 0; i < ENEMY_MAX; i++) {
        f->armor[i] = f->bs16_charge[i] = f->bs16_swing[i] = f->zk23_dash[i] = -1;
        for (int j = 0; j < BS16_JETS; j++) f->bs16_jets[i][j] = -1;
    }
    f->sys_zk23_dash = effects_find(lib, "zk23_dash");
    f->zk23_dash_sound = 0;
    f->zk13_sound = 0;
    for (int i = 0; i < ENEMY_MAX_PILLARS; i++) f->column[i] = f->column_freeze[i] = -1;
    for (int i = 0; i < ENEMY_MAX; i++) f->shell[i] = f->sign[i] = -1;
    f->sys_zk17_shell = effects_find(lib, "zk17_electrification");
    f->sys_zk17_sign = effects_find(lib, "zk17_omen");
    f->sys_zk18_marble = effects_find(lib, "zk18_marble");
    f->electric_sound = 0;
    f->sys_zk31_attack = effects_find(lib, "zk31_attack");
    f->sys_zk31_chaff = effects_find(lib, "zk31_chaff");
    f->sys_zk32_jet = effects_find(lib, "zk32_jet");
    for (int i = 0; i < ENEMY_MAX; i++)
        for (int j = 0; j < 3; j++) f->zk32_jets[i][j] = -1;
    f->sys_zk33_armor = effects_find(lib, "zk33_armor");
    f->sys_landing = effects_find(lib, "landing_smoke");
    for (int i = 0; i < ENEMY_MAX; i++)
        for (int j = 0; j < ZK10_FX; j++) f->zk10[i][j] = j < 4 ? (f->zk10_herald[i][j] = -1) : -1;
    f->sys_zk10_flame = effects_find(lib, "zk10_flame");
    f->sys_zk10_omen = effects_find(lib, "zk10_omen");
    f->sys_zk11_muzzle = effects_find(lib, "zk11_muzzle");
    f->sys_zk11_hit = effects_find(lib, "zk11_hit");
    f->sys_zk12_armor = effects_find(lib, "zk12_armor");
    f->sys_zk12_bomb_break = effects_find(lib, "zk12_bomb_break");
    f->zk10_sound = 0;
    f->zk31_sound = 0;
    f->sys_zk50_debris = effects_find(lib, "zk50_debris");
    f->sys_zk51_bite = effects_find(lib, "zk51_bite");
    f->sys_zk52_pop = effects_find(lib, "zk52_pop");
    f->sys_zk52_omen = effects_find(lib, "zk52_pop_omen");
    for (int i = 0; i < ENEMY_MAX; i++) f->bubble[i] = -1;
    f->zk51_sound = f->zk52_sound = 0;
    f->sys_zk19_dig = effects_find(lib, "zk19_dig");
    f->sys_zk20_muzzle = effects_find(lib, "zk20_muzzle");
    f->sys_zk20_break = effects_find(lib, "zk20_stone_break");
    f->sys_zk21_explosion = effects_find(lib, "zk21_explosion");
    f->sys_zk21_omen = effects_find(lib, "zk21_omen");
    for (int i = 0; i < ENEMY_MAX; i++) f->zk19_dig[i] = f->zk21_omen[i] = -1;
    f->zk19_sound = f->zk21_sound = 0;
    f->sys_zk34_search = effects_find(lib, "zk34_search");
    f->sys_zk34_repair = effects_find(lib, "zk34_repair");
    for (int i = 0; i < ENEMY_MAX; i++) f->zk34_light[i] = f->zk34_repair[i] = -1;
    f->zk34_search_sound = f->zk34_repair_sound = 0;
    f->sys_zk40_noise = effects_find(lib, "zk40_noise");
    f->sys_zk40_shell_b = effects_find(lib, "zk40_shell_b");
    for (int i = 0; i < ENEMY_MAX; i++) f->zk40_noise[i] = -1;
    f->sys_zk36_search = effects_find(lib, "zk36_search");
    f->sys_zk36_rotary = effects_find(lib, "zk36_rotary");
    f->sys_zk36_hit = effects_find(lib, "zk36_hit");
    f->sys_zk35_explosion = effects_find(lib, "zk35_explosion");
    f->sys_zk35_omen = effects_find(lib, "zk35_omen");
    for (int i = 0; i < ENEMY_MAX; i++)
        f->zk36_light[i][0] = f->zk36_light[i][1] = f->zk36_rotary[i] = f->zk36_death[i] = f->zk35_omen[i] = -1;
    f->zk36_sensor_sound = f->zk36_fly_sound = f->zk35_omen_sound = 0;
    f->sys_detergent = effects_find(lib, "zk04_detergent");
    f->sys_renaturation = effects_find(lib, "zk24_renaturation");
    f->sys_barrier = effects_find(lib, "zk09_barrier");
    f->sys_barrier_detail = effects_find(lib, "zk09_barrier_detail");
    f->sys_laser = effects_find(lib, "zk09_laser");
    f->sys_zk26_laser = effects_find(lib, "zk26_laser");
    f->zk26_sound = 0;
    f->sys_omen = effects_find(lib, "zk09_omen");
    f->cue_front = audio_find_cue(bank, "zk04_front");
    f->cue_back = audio_find_cue(bank, "zk04_back");
    f->cue_ready = audio_find_cue(bank, "zk09_ready");
    f->cue_move = audio_find_cue(bank, "zk09_move");
    f->cue_stick = audio_find_cue(bank, "zk09_stick");
    f->cue_charge = audio_find_cue(bank, "zk09_charge");
    f->cue_laser = audio_find_cue(bank, "zk09_laser");
    f->cue_barrier = audio_find_cue(bank, "zk09_barrier");
    f->barrier_sound = 0;
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) f->bullets[i] = -1;
    f->bs16_spark = f->bs16_smash = f->bs16_generator = -1;
    f->bs16_spark_frames = 0;
    for (int i = 0; i < ENEMY_MAX_TRASH; i++) f->trash[i] = -1;
    for (int i = 0; i < ENEMY_MAX_XELS; i++) f->xels[i] = -1;
    f->sys_xel[0] = effects_find(lib, "xel_stock");
    f->sys_xel[1] = effects_find(lib, "xel_power");
    f->sys_xel[2] = effects_find(lib, "xel_defense");
    f->sys_xel[XEL_SPEED] = effects_find(lib, "xel_speed");
    if (f->sys_xel[2] < 0) f->sys_xel[2] = f->sys_xel[0];
    f->sys_box_break = effects_find(lib, "crate_break");
    f->sys_muzzle = effects_find(lib, "zk01_muzzle");
    f->cue_box_break = audio_find_cue(bank, "crate_break");
    f->cue_box_land = audio_find_cue(bank, "crate_land");
    f->cue_arm_open = audio_find_cue(bank, "zk06_arm_open");
    f->cue_arm_close = audio_find_cue(bank, "zk06_arm_close");
    f->cue_fall_attack = audio_find_cue(bank, "zk06_fall_attack");
    f->cue_propeller = audio_find_cue(bank, "zk06_propeller");
    f->cue_xel = audio_find_cue(bank, "xel_pickup");
    f->sys_weak = effects_find(lib, "weak");
    f->sys_death = effects_find(lib, "death");
    f->sys_explode = effects_find(lib, "explode");
    f->sys_bullet = effects_find(lib, "enemy_bullet");
    f->boss_bullet[BULLET_FX_NORMAL] = f->sys_bullet;
    f->boss_bullet[BULLET_FX_BS05_MISSILE] = effects_find(lib, "bs05_missile");
    f->boss_bullet[BULLET_FX_BS05_GATLING] = effects_find(lib, "enemy_bullet");
    f->boss_bullet[BULLET_FX_BS05_GUN] = effects_find(lib, "bs05_gun");
    f->boss_bullet[BULLET_FX_BS06_SWEEP] = effects_find(lib, "bs06_sweep_shell");
    if (f->boss_bullet[BULLET_FX_BS06_SWEEP] < 0) f->boss_bullet[BULLET_FX_BS06_SWEEP] = f->sys_bullet;
    f->boss_bullet[BULLET_FX_ZK17] = effects_find(lib, "zk17_shell");
    f->boss_bullet[BULLET_FX_ZK18] = effects_find(lib, "zk18_shell");
    f->boss_bullet[BULLET_FX_BS16] = effects_find(lib, "bs16_puck");
    const int arena_stay = effects_find(lib, "bs02_arena_stay");
    f->boss_bullet[BULLET_FX_BS02] = effects_find(lib, "bs02_middle_flight");
    if (f->boss_bullet[BULLET_FX_BS02] < 0)
        f->boss_bullet[BULLET_FX_BS02] = arena_stay >= 0 ? arena_stay : effects_find(lib, "bs02_shell");
    const int old_ice = effects_find(lib, "spw02_shell");
    f->boss_bullet[BULLET_FX_BS02_STAY] = arena_stay;
    f->boss_bullet[BULLET_FX_BS02_BOUND] = effects_find(lib, "bs02_arena_bound");
    f->boss_bullet[BULLET_FX_BS02_BARRAGE] = effects_find(lib, "bs02_arena_barrage");
    /* Old packs lack arena systems. Use their ice weapon art rather than the shared blue cube. */
    for (int kind = BULLET_FX_BS02_STAY; kind <= BULLET_FX_BS02_BARRAGE; kind++)
        if (f->boss_bullet[kind] < 0) f->boss_bullet[kind] = old_ice;
    f->sys_bs02_ground = effects_find(lib, "bs02_arena_grounding");
    if (f->sys_bs02_ground < 0) f->sys_bs02_ground = f->boss_bullet[BULLET_FX_BS02_STAY];
    f->sys_bs02_middle_ground = effects_find(lib, "bs02_middle_grounding");
    if (f->sys_bs02_middle_ground < 0) f->sys_bs02_middle_ground = f->sys_bs02_ground;
    f->sys_bs02_icehit = effects_find(lib, "spw02_hit");
    f->boss_bullet[BULLET_FX_ZK11] = effects_find(lib, "zk11_fireball");
    f->boss_bullet[BULLET_FX_ZK12_BOMB] = effects_find(lib, "zk12_bomb");
    f->boss_bullet[BULLET_FX_ZK12_PILLAR] = effects_find(lib, "zk12_pillar");
    f->boss_bullet[BULLET_FX_BS08] = effects_find(lib, "bs08_shell");
    f->boss_bullet[BULLET_FX_BS08_MAD] = effects_find(lib, "bs08_shell_mad");
    f->boss_bullet[BULLET_FX_BS15] = f->sys_bullet;
    f->boss_bullet[BULLET_FX_BS15_MISSILE] = effects_find(lib, "zk22_missile");
    f->boss_bullet[BULLET_FX_ZK20] = effects_find(lib, "zk20_stone");
    f->boss_bullet[BULLET_FX_ZK40] = effects_find(lib, "zk40_shell_a");
    f->boss_bullet[BULLET_FX_MISSILE] = effects_find(lib, "enemy_missile");
    f->boss_bullet[BULLET_FX_ZK30] = f->boss_bullet[BULLET_FX_MISSILE];
    f->sys_bs16_spark = effects_find(lib, "bs16_spark");
    f->sys_bs16_smash = effects_find(lib, "bs16_smash");
    f->sys_zk13_appear = effects_find(lib, "zk13_appear");
    f->sys_bs16_charge = effects_find(lib, "bs16_charge");
    f->sys_bs16_appear = effects_find(lib, "bs16_appear");
    f->sys_bs16_jet = effects_find(lib, "bs16_jet");
    f->sys_bs16_swing = effects_find(lib, "bs16_swing");
    f->sys_bs16_death = effects_find(lib, "bs16_death");
    f->sys_zk15_armor = effects_find(lib, "zk15_armor");
    f->sys_zk15_crush = effects_find(lib, "zk15_armor_crush");
    f->sys_zk15_growth = effects_find(lib, "zk15_armor_growth");
    f->sys_column = effects_find(lib, "gm17_column");
    f->sys_column_freeze = effects_find(lib, "gm17_column_freeze");
    f->boss_flash = effects_find(lib, "bs05_flash");
    f->sys_hit = effects_find(lib, "shot_hit");
    f->sys_vanish = effects_find(lib, "shot_vanish");
    f->sys_appear = effects_find(lib, "enemy_appear");
    f->sys_trash = effects_find(lib, "zk05_shell");
    f->cue_explode = audio_find_cue(bank, "explode");
    f->cue_shot = audio_find_cue(bank, "enemy_shot");
    f->cue_detect = audio_find_cue(bank, "zk08_detect");
    f->cue_down = audio_find_cue(bank, "zk08_down");
    f->cue_good = audio_find_cue(bank, "absorb_good");
    f->cue_great = audio_find_cue(bank, "absorb_great");
    f->cue_appear = audio_find_cue(bank, "enemy_appear");
    f->cue_lid = audio_find_cue(bank, "zk05_lid");
    f->cue_mineball = audio_find_cue(bank, "zk05_mineball");
    f->cue_bomb = audio_find_cue(bank, "bomb");
}

/* WeakenEffect.SetColorParameter('xellcolor', ArchetypedPickupXel.WeakenEffectColor): every eff_zk_weak emitter takes
   its colour from ColorByParameter. */
static inline void enemy_fx_weak_position(const Enemies *enemies, const Enemy *enemy, float out[3]) {
    enemy_center(enemies, enemy, out);
    if (enemies->models[enemy->type]) enemy_socket(enemies, enemy, "Center", out);
}

static inline int enemy_fx_spawn_weak(const EnemyFx *f, EffectWorld *w, int type, const float pos[3]) {
    float c[3];
    enemy_weaken_effect_color(type, c);
    const int h = fx_spawn(w, f->sys_weak, pos);
    fx_set_tint(w, h, c[0], c[1], c[2]);
    fx_set_scale(w, h, enemy_effect_scale(type));
    return h;
}

/* PlayDying scales ExplosionEffect by EffectScale. The burst replaces the hidden mesh, so it takes
   precedence over cosmetic particles. */
static inline void enemy_fx_spawn_death(const EnemyFx *f, EffectWorld *w, int type, const float pos[3]) {
    fx_set_scale(w, fx_spawn_impact(w, f->sys_death, pos), enemy_effect_scale(type));
}

/* mixer may be NULL (no audio). */
static inline void enemy_fx_attached(EffectWorld *world, int *handle, int system, int enabled, int hazard,
                                     const float pos[3]) {
    if (!enabled || system < 0) { fx_kill(world, *handle); *handle = -1; return; }
    if (!fx_alive(world, *handle))
        *handle = hazard ? fx_spawn_projectile(world, system, pos) : fx_spawn(world, system, pos);
    fx_move(world, *handle, pos);
}

static inline void enemy_fx_bank_cue(AudioMixer *m, const char *name) {
    if (m && m->cue_bank) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, name), 1.0f);
}

static inline void enemy_fx_zk52_cue(AudioMixer *m, const EnemyEvent *e, const char *normal, const char *wire) {
    if (!m || !m->cue_bank) return;
    int cue = (e->level & ZK52_EVENT_WIRE_FLOOR) ? audio_find_cue(m->cue_bank, wire) : -1;
    if (cue < 0) cue = audio_find_cue(m->cue_bank, normal);
    audio_play_bank_cue(m, cue, 1.0f);
}

static inline void enemy_fx_bs16_socket(EffectWorld *w, const Enemies *s, const Enemy *e, int *handle, int sys,
                                       const char *socket, int pitch, int yaw, int enabled, float scale) {
    float at[3], rows[9];
    if (!enabled || sys < 0 || !enemy_socket_frame(s, e, socket, pitch, at, rows)) {
        if (*handle >= 0) fx_deactivate(w, *handle);
        *handle = -1;
        return;
    }
    if (!fx_alive(w, *handle)) *handle = fx_spawn(w, sys, at);
    if (yaw) {  /* Fire_MDBoost has relative yaw +16384, rather than a pitch adjustment. */
        for (int k = 0; k < 3; k++) {
            const float x = rows[k];
            rows[k] = rows[3 + k];
            rows[3 + k] = -x;
        }
    }
    fx_move(w, *handle, at);
    fx_set_basis(w, *handle, rows);
    fx_set_scale(w, *handle, scale);
}

static inline void enemy_fx_bs16_pawn(EnemyFx *f, EffectWorld *w, const Enemies *s, int i) {
    static const char *const jets[BS16_JETS] = {
        "Fire_MDBoost", "Fire_FGun", "Fire_BGun", "Fire_LFBoost", "Fire_LBBoost", "Fire_RFBoost", "Fire_RBBoost"
    };
    static const int pitch[BS16_JETS] = {0, 1, -1, 1, -1, 1, -1};
    const Enemy *e = &s->e[i];
    const int live = e->alive && enemy_is_bs16(e->type) && e->state != EST_BS16_DYING;
    const int attack = live && e->state == EST_ATTACK;
    const unsigned mask = enemy_bs16_jet_mask(e);
    for (int j = 0; j < BS16_JETS; j++) {
        const int on = (mask & (1u << j)) != 0;
        if (!on && f->bs16_jets[i][j] < 0) continue;
        enemy_fx_bs16_socket(w, s, e, &f->bs16_jets[i][j], f->sys_bs16_jet, jets[j], pitch[j], j == 0,
                            on, j != 0 && e->state == EST_RETURN ? .5f : 1.0f);
    }
    enemy_fx_bs16_socket(w, s, e, &f->bs16_charge[i], f->sys_bs16_charge, "Center", 0, 0,
                        live && e->charge > 0.0f, 1.0f);
    enemy_fx_bs16_socket(w, s, e, &f->bs16_swing[i], f->sys_bs16_swing, "Swing", 0, 0, attack && e->phase, 1.0f);
}

static inline void enemy_fx_update(EnemyFx *f, EffectWorld *w, AudioMixer *m, const Enemies *s) {
    for (int i = 0; i < s->event_count; i++) {
        const EnemyEvent *e = &s->events[i];
        const int k = e->enemy, b = e->bullet;
        switch (e->type) {
        case EEV_WEAKEN: {
            float center[3];
            enemy_fx_weak_position(s, &s->e[k], center);
            fx_deactivate(w, f->weak[k]);
            f->weak[k] = enemy_fx_spawn_weak(f, w, s->e[k].type, center);
            if (m && s->e[k].type == ENEMY_ZK08) audio_play(m, f->cue_down, 1.0f);
            break;
        }
        case EEV_RECOVER:
            fx_deactivate(w, f->weak[k]);
            f->weak[k] = -1;
            break;
        case EEV_ABSORB:
        case EEV_EXPLODE:
        case EEV_ZK29_CRASH:
            fx_kill(w, f->weak[k]);
            f->weak[k] = -1;
            if (!(e->type == EEV_ABSORB && enemy_is_bs16(s->e[k].type))) {
                /* Ordinary buster kills use eff_death, not the BlowedExplosionEffect. */
                enemy_fx_spawn_death(f, w, s->e[k].type, e->pos);
                /* MN9Zk50Pawn.PlayDying after SelfDestruction: SelfDestructionExprode. */
                if (e->type == EEV_EXPLODE && k >= 0 && k < s->count && s->e[k].type == ENEMY_ZK50H)
                    fx_spawn(w, f->sys_zk50_debris, e->pos);
                if (m) audio_play(m, f->cue_explode, 1.0f);
            }
            /* ArchetypedResorptionGradeSound[grade]: great, good, none. */
            if (m && e->type == EEV_ABSORB && enemy_resorption_grade(e->level) < 2)
                audio_play(m, enemy_resorption_grade(e->level) ? f->cue_good : f->cue_great, 1.0f);
            if (e->type == EEV_ABSORB && b >= 0) {
                /* PickupXel EffectTemplate: eff_Xel_heal (PickupXel_Stock) / eff_Xel_power (Zk05's PickupXel_Power). */
                fx_kill(w, f->xels[b]);
                f->xels[b] = fx_spawn_projectile(w, f->sys_xel[enemy_xel_kind(s->xels[b].type)], s->xels[b].pos);
            }
            break;
        case EEV_XEL_PICKUP:
        case EEV_XEL_VANISH:
            fx_deactivate(w, f->xels[b]);
            f->xels[b] = -1;
            if (m && e->type == EEV_XEL_PICKUP) audio_play(m, f->cue_xel, 1.0f);
            break;
        case EEV_FIRE: {
            const int kind = s->bullets[b].fx_kind;
            if (kind == BULLET_FX_BS16) {
                fx_deactivate(w, f->bs16_generator);
                f->bs16_generator = -1;
            }
            fx_kill(w, f->bullets[b]);
            f->bullets[b] = kind == BULLET_FX_ZK30 && f->zk30_mesh ? -1 :
                            fx_spawn_projectile(w, f->boss_bullet[kind], e->pos);
            fx_set_yaw(w, f->bullets[b], s->bullets[b].dir > 0 ? 1.5707963f : -1.5707963f);
            if (kind == BULLET_FX_BS05_GUN) fx_spawn(w, f->boss_flash, e->pos);
            if (k >= 0 && k < s->count && s->e[k].type == ENEMY_ZK01) fx_spawn(w, f->sys_muzzle, e->pos);
            if (m) {
                if (kind == BULLET_FX_NORMAL) audio_play(m, f->cue_shot, 1.0f);
                else if (kind == BULLET_FX_ZK17) enemy_fx_bank_cue(m, "zk17_shot");
                else if (kind == BULLET_FX_BS02 || kind == BULLET_FX_BS02_STAY || kind == BULLET_FX_BS02_BOUND)
                    enemy_fx_bank_cue(m, "bs02_shot");
                else if (kind == BULLET_FX_ZK12_BOMB) enemy_fx_bank_cue(m, "zk12_shot");
                else if (kind == BULLET_FX_ZK12_PILLAR) enemy_fx_bank_cue(m, "zk12_bomb");
                else if (kind == BULLET_FX_ZK40) enemy_fx_bank_cue(m, "zk40_piece_fire");
                else if (kind == BULLET_FX_MISSILE) enemy_fx_bank_cue(m, "zk03_fire");
                else if (kind == BULLET_FX_ZK11 || kind >= BULLET_FX_BS08) {}  /* volley / stage sounds of their own */
                else if (kind != BULLET_FX_ZK18 && kind != BULLET_FX_BS16 && kind != BULLET_FX_BS05_MISSILE)  /* Zk18: one Discharge for the four (EEV_ZK18_DISCHARGE) */
                    enemy_fx_bank_cue(m, kind == BULLET_FX_BS05_GUN ? "bs05_cannon" : "bs05_shot");
            }
            break;
        }
        case EEV_ZK26_SEPARATE:
            enemy_fx_bank_cue(m, "zk26_separate");
            break;
        case EEV_ZK50_SWING:  /* ST_Swing: Zk50Se[0], the swing notify Zk50Se[1] */
            enemy_fx_bank_cue(m, "zk50_head_appear");
            enemy_fx_bank_cue(m, "zk50_swing");
            break;
        case EEV_ZK50_BREAK:  /* InitBreakOff: BreakOffEffect + Zk50Se[2] */
            fx_spawn(w, f->sys_explode, e->pos);
            enemy_fx_bank_cue(m, "zk50_bomb");
            break;
        case EEV_ZK50_BOUND:
            enemy_fx_bank_cue(m, "zk50_bound");
            break;
        case EEV_ZK51_FIND:
            enemy_fx_bank_cue(m, "zk51_find");
            enemy_fx_bank_cue(m, "zk51_fly");
            break;
        case EEV_ZK51_CLING:  /* EffBite at the bite point */
            fx_spawn(w, f->sys_zk51_bite, e->pos);
            break;
        case EEV_ZK51_KNOCK:
            enemy_fx_bank_cue(m, "zk51_knock");
            break;
        case EEV_ZK52_OUT:  /* SplashEffect + Zk52Se[0] */
            fx_spawn(w, f->sys_zk52_pop, e->pos);
            enemy_fx_bank_cue(m, "zk52_water_out");
            break;
        case EEV_ZK52_LAND:
            enemy_fx_zk52_cue(m, e, "zk52_land", "zk52_land_wire");
            break;
        case EEV_ZK52_DOWN:
            enemy_fx_zk52_cue(m, e, "zk52_down", "zk52_down_wire");
            break;
        case EEV_ZK52_FOOTSTEP: {
            static const char *const normal[] = {"zk52_foot1", "zk52_foot2", "zk52_foot3", "zk52_foot4"};
            static const char *const wire[] = {"zk52_foot1_wire", "zk52_foot2_wire", "zk52_foot3_wire", "zk52_foot4_wire"};
            const int foot = e->level & ~ZK52_EVENT_WIRE_FLOOR;
            if (foot >= 1 && foot <= 4) enemy_fx_zk52_cue(m, e, normal[foot - 1], wire[foot - 1]);
            break;
        }
        case EEV_ZK19_OUT:  /* Ground_Out */
            enemy_fx_bank_cue(m, "zk19_out");
            break;
        case EEV_ZK34_SIGHT:  /* ChangeColorSearchLight(true): ZK34_SeTbl[4] */
            enemy_fx_bank_cue(m, "zk34_sight");
            break;
        case EEV_ZK34_DASH:
            enemy_fx_bank_cue(m, "zk34_dash");
            break;
        case EEV_ZK34_OPEN:
            enemy_fx_bank_cue(m, "zk34_open");
            break;
        case EEV_ZK34_CLOSE:
            enemy_fx_bank_cue(m, "zk34_close");
            break;
        case EEV_GM46_BLOCK:  /* ChangeBlockMesh: Gm46_metamorphosis + SeTable[0] */
            fx_spawn(w, w->lib ? effects_find(w->lib, "gm46_block") : -1, e->pos);
            enemy_fx_bank_cue(m, "gm46_transform");
            break;
        case EEV_GM46_BREAK:  /* PlayDying: Gm46_Break + the Zk explosion sound */
            fx_spawn_impact(w, w->lib ? effects_find(w->lib, "gm46_break") : -1, e->pos);
            audio_play(m, f->cue_explode, 1.0f);
            break;
        case EEV_GM46_REVIVE:  /* StartRecovery: Gm46_revival + SeTable[1] */
            fx_spawn(w, w->lib ? effects_find(w->lib, "gm46_revival") : -1, e->pos);
            enemy_fx_bank_cue(m, "gm46_regenerate");
            break;
        case EEV_ZK40_HOMING:  /* StateHoming: ProjEffects.SetTemplate(Zk40ShellBArchetype) + TranceSound */
            fx_kill(w, f->bullets[b]);
            f->bullets[b] = fx_spawn_projectile(w, f->sys_zk40_shell_b, e->pos);
            enemy_fx_bank_cue(m, "zk40_piece_homing");
            break;
        case EEV_ZK36_DETECT:  /* SoundCueTbl[0..4] */
            enemy_fx_bank_cue(m, "zk36_detect");
            break;
        case EEV_ZK36_READY:
            enemy_fx_bank_cue(m, "zk36_ready");
            break;
        case EEV_ZK36_ROLLING:
            enemy_fx_bank_cue(m, "zk36_rolling");
            break;
        case EEV_ZK36_THROW:
            enemy_fx_bank_cue(m, "zk36_throw");
            break;
        case EEV_ZK36_CATCH:
        case EEV_ZK36_BREAK:
            enemy_fx_bank_cue(m, "zk36_back");
            break;
        case EEV_ZK36_HIT:  /* HitTomahawk (Hit_Axe), StartDeathEffect: zk36_hit on 'Center' */
            if (k >= 0 && k < s->count) {
                float at[3];
                if (!s->models[s->e[k].type] || !enemy_socket(s, &s->e[k], "Center", at)) enemy_center(s, &s->e[k], at);
                fx_kill(w, f->zk36_death[k]);
                f->zk36_death[k] = fx_spawn(w, f->sys_zk36_hit, at);
            }
            enemy_fx_bank_cue(m, "zk36_hit");
            break;
        case EEV_ZK36_DEAD:  /* SoundCueTbl[7] */
            enemy_fx_bank_cue(m, "zk36_hit");
            break;
        case EEV_ZK36_SPARK:  /* the tomahawk's Effect_Spark */
            fx_spawn(w, f->sys_bs16_spark, e->pos);
            break;
        case EEV_ZK35_READY:
            enemy_fx_bank_cue(m, "zk35_ready");
            break;
        case EEV_ZK35_BITE:
            enemy_fx_bank_cue(m, "zk35_bite");
            break;
        case EEV_ZK35_SMOKE:  /* SmokeTemplate at Location.Z - 20 */
            fx_spawn(w, f->sys_landing, e->pos);
            break;
        case EEV_ZK35_BOMB:  /* StartBomb: ExplosionTemplate + MN9_SE_bomb_Cue at ExplosionLocation */
            fx_spawn_impact(w, f->sys_zk35_explosion >= 0 ? f->sys_zk35_explosion : f->sys_explode, e->pos);
            if (m) audio_play(m, f->cue_bomb, 1.0f);
            break;
        case EEV_ZK35_GONE:  /* ForceDied: the regular death burst */
            enemy_fx_spawn_death(f, w, s->e[k].type, e->pos);
            if (m) audio_play(m, f->cue_explode, 1.0f);
            break;
        case EEV_ZK22_PASS:
            enemy_fx_bank_cue(m, "zk22_pass");
            break;
        case EEV_ZK20_HERALD:
            enemy_fx_bank_cue(m, "zk20_herald");
            break;
        case EEV_ZK20_SHOT:  /* MuzzleFlash at 'Fire' + Shot */
            fx_spawn(w, f->sys_zk20_muzzle, e->pos);
            enemy_fx_bank_cue(m, "zk20_shot");
            break;
        case EEV_ZK21_JUMP:
            enemy_fx_bank_cue(m, "zk21_move");
            break;
        case EEV_ZK21_BOMB:  /* StartBomb: ExplosionEffect + MN9_SE_bomb */
            fx_spawn_impact(w, f->sys_zk21_explosion, e->pos);
            enemy_fx_bank_cue(m, "zk21_bomb");
            break;
        case EEV_ZK26_READY:
            enemy_fx_bank_cue(m, "zk26_ready");
            break;
        case EEV_ZK26_COMBINE:
            enemy_fx_bank_cue(m, "zk26_combine");
            break;
        case EEV_ZK27_MOVE:
            enemy_fx_bank_cue(m, "zk27_move");
            break;
        case EEV_ZK27_HERALD:
            enemy_fx_bank_cue(m, "zk27_herald");
            break;
        case EEV_ZK27_THROW:
            enemy_fx_bank_cue(m, "zk27_throw");
            break;
        case EEV_ZK27_RETURN:
            enemy_fx_bank_cue(m, "zk27_return");
            break;
        case EEV_ZK27_CATCH:
            enemy_fx_bank_cue(m, "zk27_catch");
            break;
        case EEV_ZK18_OPEN:
            enemy_fx_bank_cue(m, "zk18_open");
            break;
        case EEV_ZK18_CLOSE:
            enemy_fx_bank_cue(m, "zk18_close");
            break;
        case EEV_ZK18_CHARGE:
            enemy_fx_bank_cue(m, "zk18_charge");
            break;
        case EEV_ZK18_DISCHARGE:
            enemy_fx_bank_cue(m, "zk18_discharge");
            break;
        case EEV_ZK16_MOVE:  /* SEMoveStart */
            enemy_fx_bank_cue(m, "zk16_move");
            break;
        case EEV_ZK16_TURN:  /* SETurnStart */
            enemy_fx_bank_cue(m, "zk16_turn");
            break;
        case EEV_ZK16_LAND:  /* SeLand */
            enemy_fx_bank_cue(m, "zk16_land");
            break;
        case EEV_BS02_LAND:  /* PlaySeLand */
            enemy_fx_bank_cue(m, "bs02_land");
            break;
        case EEV_BS02_JUMP:
            enemy_fx_bank_cue(m, "bs02_jump");
            break;
        case EEV_BS02_ARENA_BOUNCE:
            enemy_fx_bank_cue(m, "bs02_bound");
            break;
        case EEV_BS02_ARENA_GROUND:
            fx_kill(w, f->bullets[b]);
            f->bullets[b] = fx_spawn_projectile(w, s->bullets[b].fx_kind == BULLET_FX_BS02 ?
                                               f->sys_bs02_middle_ground : f->sys_bs02_ground, e->pos);
            enemy_fx_bank_cue(m, "enemy_freeze");
            break;
        case EEV_BS16_APPEAR:
            fx_spawn_cinematic(w, f->sys_bs16_appear >= 0 ? f->sys_bs16_appear : f->sys_appear, e->pos);
            if (m) audio_play(m, f->cue_appear, 1.0f);
            break;
        case EEV_BS16_GENERATE:
            fx_deactivate(w, f->bs16_generator);
            f->bs16_generator = fx_spawn_cinematic(w, f->sys_appear, e->pos);
            break;
        case EEV_BS16_SWING:
            enemy_fx_bank_cue(m, "bs16_roll");
            break;
        case EEV_BS16_DIE:
            fx_spawn_impact(w, f->sys_bs16_death >= 0 ? f->sys_bs16_death : f->sys_death, e->pos);
            enemy_fx_bank_cue(m, "bs16_explode");
            break;
        case EEV_BS16_SMASH:
        case EEV_BS16_BOUNCE: {  /* CreateSpark + PlayHitWallSe */
            fx_deactivate(w, f->bs16_spark);
            const float radius = s->bullets[b].radius;
            const float at[3] = {e->pos[0], e->pos[1] + radius * e->path[0], e->pos[2] + radius * e->path[1]};
            f->bs16_spark = fx_spawn(w, f->sys_bs16_spark, at);
            fx_set_rotation(w, f->bs16_spark, atan2f(e->path[1], fabsf(e->path[0])),
                            e->path[0] < 0.0f ? -1.5707963f : 1.5707963f);
            f->bs16_spark_frames = 6;
            enemy_fx_bank_cue(m, "bs16_hit");
            break;
        }
        case EEV_SHIELD:
            if (e->bullet >= 0) {  /* Call's shield intercepts an enemy shell. */
                fx_spawn_impact(w, effects_find(w->lib, "shield_reflect"), e->pos);
                enemy_fx_bank_cue(m, "shield_reflect");
            }
            break;
        case EEV_BOX_LAND:
            if (m) audio_play(m, f->cue_box_land, 1.0f);
            break;
        case EEV_BOX_BREAK:
            /* CreateExplosionEffect: BreakSe, ExplosionEffect at Location + CollisionHeight (the mesh's middle). */
            fx_spawn(w, f->sys_box_break, e->pos);
            if (m) audio_play(m, f->cue_box_break, 1.0f);
            break;
        case EEV_DRUM_LAND:
            enemy_fx_bank_cue(m, "zk06_drum_land");
            break;
        case EEV_DRUM_EXPLODE:
            fx_spawn(w, effects_find(w->lib, "explode_large"), e->pos);
            enemy_fx_bank_cue(m, "gm27_explode");
            break;
        case EEV_ARM_OPEN:
            if (m) audio_play(m, f->cue_arm_open, 1.0f);
            break;
        case EEV_ARM_CLOSE:
            if (m) audio_play(m, f->cue_arm_close, 1.0f);
            break;
        case EEV_FALL_ATTACK:
            if (m) audio_play(m, f->cue_fall_attack, 1.0f);
            break;
        case EEV_PROPELLER:
            if (m) audio_play(m, f->cue_propeller, 1.0f);
            break;
        case EEV_MOVE_FRONT:
            if (m) audio_play(m, f->cue_front, 1.0f);
            break;
        case EEV_MOVE_BACK:
            if (m) audio_play(m, f->cue_back, 1.0f);
            break;
        case EEV_LASER_READY:
            if (m) audio_play(m, f->cue_ready, 1.0f);
            break;
        case EEV_LASER_MOVE:
            if (m) audio_play(m, f->cue_move, 1.0f);
            break;
        case EEV_LASER_STICK:
            if (m) audio_play(m, f->cue_stick, 1.0f);
            break;
        case EEV_LASER_CHARGE:
            if (m) audio_play(m, f->cue_charge, 1.0f);
            break;
        case EEV_LASER_FIRE:
            if (m) audio_play(m, f->cue_laser, 1.0f);
            break;
        case EEV_ZK30_BREAK:
        case EEV_BULLET_HIT:
        case EEV_BULLET_VANISH: {
            const int kind = e->bullet_kind;
            if (kind == BULLET_FX_ZK12_PILLAR) {  /* the fire pillar just burns out */
                fx_deactivate(w, f->bullets[b]);
                f->bullets[b] = -1;
                break;
            }
            fx_kill(w, f->bullets[b]);
            f->bullets[b] = -1;
            if (kind == BULLET_FX_BS16) {
                fx_deactivate(w, f->bs16_generator);
                f->bs16_generator = -1;
            }
            if (kind == BULLET_FX_BS02 || enemy_bs02_arena_bullet(kind)) {
                if (kind != BULLET_FX_BS02_BARRAGE && e->type == EEV_BULLET_HIT)
                    fx_spawn_impact(w, f->sys_bs02_icehit, e->pos);
                break;
            }
            if (kind == BULLET_FX_ZK30) {
                if (e->type == EEV_ZK30_BREAK) fx_spawn(w, f->sys_hit, e->pos);
                else if (e->type == EEV_BULLET_HIT) {
                    fx_spawn_impact(w, f->sys_explode, e->pos);
                    if (m) audio_play(m, f->cue_bomb, 1);
                }
                break;
            }
            /* MN9Shell_Bs05FootMissile: ProjExplosionTemplate eff_Explosion + ExplosionSound MN9_SE_bomb_Cue */
            if (kind == BULLET_FX_BS15_MISSILE ||
                ((kind == BULLET_FX_BS05_MISSILE || kind == BULLET_FX_MISSILE) && e->type == EEV_BULLET_HIT)) {
                fx_spawn_impact(w, f->sys_explode, e->pos);
                if (m) audio_play(m, f->cue_bomb, 1);
                break;
            }
            if (kind == BULLET_FX_ZK11 || kind == BULLET_FX_ZK12_BOMB) {  /* HitEffect / BreakEffect */
                fx_spawn(w, kind == BULLET_FX_ZK11 ? f->sys_zk11_hit : f->sys_zk12_bomb_break, e->pos);
                break;
            }
            if (kind == BULLET_FX_ZK20) {  /* MN9Shell_Zk20Stone: BreakEffect + BreakSound */
                fx_spawn(w, f->sys_zk20_break, e->pos);
                enemy_fx_bank_cue(m, "zk20_break");
                break;
            }
            if (kind == BULLET_FX_ZK40) {  /* MN9Shell_Zk40Piece.Explode: ExplosionSound */
                if (e->type == EEV_BULLET_HIT) {
                    fx_spawn(w, f->sys_hit, e->pos);
                    enemy_fx_bank_cue(m, "zk40_piece_explode");
                }
                break;
            }
            /* MN9Shell_Zk18ElectroBullet.Delete shrinks it away: no impact effect of its own. MN9Shell_Bs05Gatling:
               ProjExplosionTemplate eff_hit, no ExplosionSound (bs05_BulletHit + Bullet_Wallhit belong to the
               main-gun shell only; its lifetime-0 rocks stay with the stuck shell). */
            fx_spawn(w, kind == BULLET_FX_ZK18 || e->type == EEV_BULLET_VANISH ? f->sys_vanish : f->sys_hit,
                     e->pos);
            break;
        }
        case EEV_DETECT:
            if (m) audio_play(m, f->cue_detect, 1.0f);
            break;
        case EEV_APPEAR:
            if (k >= 0 && k < s->count && s->e[k].type == ENEMY_ZK13) {
                /* CheckSpawnAppearEffect: AppearTemplate where it breaks the floor, SeTable[0] (Fly_Out) */
                fx_spawn(w, f->sys_zk13_appear, e->pos);
                enemy_fx_bank_cue(m, "zk13_fly");
                break;
            }
            /* StartAppear: AppearEffectTemplate at the 'Center' socket (taken as the collision centre), EffectScale 1. */
            fx_spawn(w, f->sys_appear, e->pos);
            if (m) audio_play(m, f->cue_appear, 1.0f);
            break;
        case EEV_ZK13_TACKLE:
            enemy_fx_bank_cue(m, "zk13_tackle");
            break;
        case EEV_ZK14_SPOUT:  /* the pillar's PillarEffect at its foot, PlaySESpout */
            fx_kill(w, f->column[b]);
            f->column[b] = fx_spawn(w, f->sys_column, e->pos);
            enemy_fx_bank_cue(m, "zk14_spout");
            break;
        case EEV_PILLAR_FREEZE:
            fx_kill(w, f->column_freeze[b]);
            f->column_freeze[b] = fx_spawn(w, f->sys_column_freeze, e->pos);
            break;
        case EEV_PILLAR_END:
            fx_deactivate(w, f->column[b]);
            fx_deactivate(w, f->column_freeze[b]);
            f->column[b] = f->column_freeze[b] = -1;
            break;
        case EEV_ZK31_APPEAR:
            enemy_fx_bank_cue(m, "zk31_appear");
            break;
        case EEV_ZK31_ATTACK:
            enemy_fx_bank_cue(m, "zk31_antenna_out");
            break;
        case EEV_ZK31_ATTACK_END:
            enemy_fx_bank_cue(m, "zk31_antenna_in");
            break;
        case EEV_ZK31_HIDE: {  /* ChaffTemplate at 'Center' */
            float c[3];
            enemy_fx_weak_position(s, &s->e[k], c);
            fx_spawn(w, f->sys_zk31_chaff, c);
            enemy_fx_bank_cue(m, "zk31_hide");
            break;
        }
        case EEV_ZK32_JUMP:
            enemy_fx_bank_cue(m, "zk32_jump");
            break;
        case EEV_ZK32_LAND: {  /* SmokeEffectAndSoundPawn: eff_Landingsmoke x1.3 at the feet */
            const float at[3] = {s->plane_x + s->e[k].x, e->pos[1], e->pos[2]};
            fx_set_scale(w, fx_spawn(w, f->sys_landing, at), 1.3f);
            enemy_fx_bank_cue(m, "zk32_land");
            break;
        }
        case EEV_ZK32_HEAD:
            enemy_fx_bank_cue(m, "zk32_broken");
            break;
        case EEV_ZK33_ARMOR:  /* CreateBreakArmorEffect at 'Center' */
            fx_spawn(w, f->sys_zk33_armor, e->pos);
            if (m) audio_play(m, f->cue_bomb, 1.0f);
            break;
        case EEV_ZK11_JUMP:
            enemy_fx_bank_cue(m, "zk11_jump");
            break;
        case EEV_ZK11_SHOT:
            fx_spawn(w, f->sys_zk11_muzzle, e->pos);
            enemy_fx_bank_cue(m, "zk11_shot");
            break;
        case EEV_ZK12_TACKLE:
            enemy_fx_bank_cue(m, "zk12_tackle");
            break;
        case EEV_ZK12_JUMP:
            enemy_fx_bank_cue(m, "zk12_jump");
            break;
        case EEV_ZK12_TURN:
            enemy_fx_bank_cue(m, "zk12_turn");
            break;
        case EEV_ZK12_BUMP:
            enemy_fx_bank_cue(m, "zk12_bump");
            break;
        case EEV_ZK12_ROLL:
            enemy_fx_bank_cue(m, "zk12_roll");
            break;
        case EEV_ZK23_MOVE:
            enemy_fx_bank_cue(m, "zk23_move");
            break;
        case EEV_ZK23_SLIP:
            enemy_fx_bank_cue(m, "zk23_slip");
            break;
        case EEV_ZK23_ARM:
            enemy_fx_bank_cue(m, "zk23_arm");
            break;
        case EEV_ZK12_ARMOR: {  /* BreakArmorEffect at 'Center' */
            float c[3];
            enemy_fx_weak_position(s, &s->e[k], c);
            fx_spawn(w, f->sys_zk12_armor, c);
            if (m) audio_play(m, f->cue_bomb, 1.0f);
            break;
        }
        case EEV_ZK15_GROW: {  /* ArmorGrowthEffect at its level's scale, ZK15_floc_grow */
            const int h = fx_spawn(w, f->sys_zk15_growth, e->pos);
            fx_set_scale(w, h, 1.0f + 0.5f * (float)(s->e[k].armor - 1));
            enemy_fx_bank_cue(m, "zk15_grow");
            break;
        }
        case EEV_ZK15_ARMOR:  /* ArmorCrushEffect; CrushSound once it is gone */
            fx_spawn(w, f->sys_zk15_crush, e->pos);
            if (e->level <= 0) enemy_fx_bank_cue(m, "zk15_lost");
            break;
        case EEV_LID:
            if (m) audio_play(m, f->cue_lid, 1.0f);
            break;
        case EEV_TRASH_SPAWN:
            fx_kill(w, f->trash[b]);
            f->trash[b] = fx_spawn_projectile(w, f->sys_trash, s->trash[b].pos);
            break;
        case EEV_TRASH_BOUNCE:
            if (m) audio_play(m, f->cue_mineball, 1.0f);
            break;
        case EEV_TRASH_EXPLODE:
        case EEV_TRASH_VANISH:
            fx_kill(w, f->trash[b]);
            f->trash[b] = -1;
            if (e->type == EEV_TRASH_EXPLODE) {
                fx_spawn(w, f->sys_explode, e->pos);
                if (m) audio_play(m, f->cue_bomb, 1.0f);
            }
            break;
        default:
            break;
        }
    }

    if (f->bs16_spark >= 0 && --f->bs16_spark_frames <= 0) {
        fx_deactivate(w, f->bs16_spark);
        f->bs16_spark = -1;
    }
    int zk23_dashing = 0;
    for (int i = 0; i < s->count; i++) {
        const Enemy *en = &s->e[i];
        if (en->alive && en->type == ENEMY_ZK15 && en->armor_scale > 0.05f) {
            const float at[3] = {s->plane_x + en->x, en->y, en->z};
            if (!fx_alive(w, f->armor[i])) {
                f->armor[i] = fx_spawn(w, f->sys_zk15_armor, at);
                /* A local mesh (radius 25.86, particle size 2.5). Don't spend vertices on distant floc. */
                fx_set_cull_radius(w, f->armor[i], 70.0f);
            }
            fx_move(w, f->armor[i], at);
            fx_set_scale(w, f->armor[i], en->armor_scale);
        } else if (f->armor[i] >= 0) {
            fx_kill(w, f->armor[i]);
            f->armor[i] = -1;
        }
        if (enemy_is_bs16(en->type) || f->bs16_jets[i][0] >= 0 || f->bs16_charge[i] >= 0 || f->bs16_swing[i] >= 0)
            enemy_fx_bs16_pawn(f, w, s, i);
        /* ChangeActiveDashEffect: on the pawn (turned with its facing), deactivated so the dust settles. */
        if (en->alive && en->active && en->type == ENEMY_ZK23 && en->dash) {
            const float at[3] = {s->plane_x + en->x, en->y, en->z};
            if (!fx_alive(w, f->zk23_dash[i])) f->zk23_dash[i] = fx_spawn(w, f->sys_zk23_dash, at);
            fx_move(w, f->zk23_dash[i], at);
            fx_set_rotation(w, f->zk23_dash[i], 0.0f, en->facing > 0 ? 1.5707963f : -1.5707963f);
        } else if (f->zk23_dash[i] >= 0) {
            fx_deactivate(w, f->zk23_dash[i]);
            f->zk23_dash[i] = -1;
        }
        zk23_dashing |= en->alive && en->active && en->type == ENEMY_ZK23 && en->dash;
    }
    if (m && m->cue_bank && zk23_dashing != f->zk23_dash_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk23_dash");
        if (zk23_dashing) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk23_dash_sound = zk23_dashing;
    for (int i = 0; i < ENEMY_MAX_TRASH; i++) {
        if (s->trash[i].active) fx_move(w, f->trash[i], s->trash[i].pos);
        else { fx_kill(w, f->trash[i]); f->trash[i] = -1; }
    }
    const EnemyBullet *charged_puck = NULL;
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
        const EnemyBullet *b = &s->bullets[i];
        if (!b->active) { fx_kill(w, f->bullets[i]); f->bullets[i] = -1; continue; }
        if (b->bs02_grounded) continue;  /* stationary grounding template */
        fx_move(w, f->bullets[i], b->pos);
        if (b->fx_kind == BULLET_FX_BS16) {
            fx_set_roll(w, f->bullets[i], b->bs16_spin);
            if (b->bs16_charge_reflections > 0) charged_puck = b;
        } else if ((b->fx_kind >= BULLET_FX_BS08 && b->angled) || b->depth_leg) {
            const float depth = b->depth_leg ? b->vx : 0;
            fx_set_rotation(w, f->bullets[i], atan2f(b->vz, sqrtf(depth * depth + b->vy * b->vy)),
                            atan2f(b->vy, depth));
        }
    }
    /* Follow the live charge, not the smash event: a full pool can reject or evict the trail mid-rally. */
    if (charged_puck) {
        if (fx_active(w, f->bs16_smash)) fx_move(w, f->bs16_smash, charged_puck->pos);
        else f->bs16_smash = fx_spawn_projectile_trail(w, f->sys_bs16_smash, charged_puck->pos);
    } else if (f->bs16_smash >= 0) {
        fx_deactivate(w, f->bs16_smash);
        f->bs16_smash = -1;
    }
    for (int i = 0; i < ENEMY_MAX_XELS; i++)
        if (s->xels[i].active) fx_move(w, f->xels[i], s->xels[i].pos);
    int barrier_sound = 0, electric = 0, zk31_attack = 0, zk10_burning = 0, zk26_laser = 0, bubbling = 0, zk13_open = 0;
    int digging = 0, zk21_omens = 0, zk34_lit = 0, zk34_repairing = 0, zk36_sensor = 0, zk36_fly = 0, zk35_omens = 0;
    for (int i = 0; i < s->count; i++) {
        const Enemy *en = &s->e[i];
        if (en->type == ENEMY_ZK32) {
            static const char *const jets[3] = {"Fire_B", "Fire_L", "Fire_R"};
            /* Approach uses jets until descent; combat jumps use PlayVernierTime. */
            const int on = en->alive && en->active && !en->blown && !en->hold &&
                (en->state == EST_APPEAR_UP || (en->state == EST_ATTACK && en->state_time < 0.2f));
            for (int j = 0; j < 3; j++) {
                int *handle = &f->zk32_jets[i][j];
                float at[3], basis[9];
                if (on && enemy_socket_frame(s, en, jets[j], 0, at, basis)) {
                    enemy_fx_attached(w, handle, f->sys_zk32_jet, 1, 0, at);
                    fx_set_basis(w, *handle, basis);
                } else {
                    fx_deactivate(w, *handle);
                    *handle = -1;
                }
            }
        }
        /* Zk10: FlameHerald effects at the active bars' Fire sockets while heralding; once the bars extend, each
           tip's FlameEdgeEffect and the segments' FlameEffect (spread over the segments within the effect budget). */
        static const char *const fire[4] = {"Fire_T", "Fire_D", "Fire_L", "Fire_R"};
        const int zk10 = en->alive && en->active && en->type == ENEMY_ZK10;
        for (int d = 0; d < 4; d++) {
            const int on = zk10 && en->state == EST_HERALD && (en->variant & (1 << d));
            float at[3] = {s->plane_x, en->y, en->z};
            if (on) enemy_socket(s, en, fire[d], at);
            if (!on && f->zk10_herald[i][d] >= 0) {
                fx_deactivate(w, f->zk10_herald[i][d]);
                f->zk10_herald[i][d] = -1;
            } else if (on) {
                enemy_fx_attached(w, &f->zk10_herald[i][d], f->sys_zk10_omen, 1, 0, at);
                float oy = at[1] - en->y, oz = at[2] - en->z;
                const float ol = sqrtf(oy * oy + oz * oz);
                if (ol > 1e-3f) {
                    oy /= ol, oz /= ol;
                    const float outward[9] = {0.0f, oy, oz, 1.0f, 0.0f, 0.0f, 0.0f, oz, -oy};
                    fx_set_basis(w, f->zk10_herald[i][d], outward);
                }
            }
        }
        float seg[32][3];
        const int burning = zk10 && (en->state == EST_OMEN || en->state == EST_ATTACK);
        const int n = burning ? enemy_zk10_flames(s, en, seg, 32, 0) : 0, per = en->shots > 8 ? 8 : en->shots;
        const int bars = per > 0 ? n / per : 0, budget = bars > 0 ? ZK10_FX / bars : 0;
        int used = 0;
        for (int b = 0; b < bars; b++) {
            const int at = b * per, tip = at + per - 1;
            /* The flames drift along their Fire socket's X: across the bar, in the screen plane. */
            float dy = seg[tip][1] - (per > 1 ? seg[at][1] : en->y), dz = seg[tip][2] - (per > 1 ? seg[at][2] : en->z);
            const float len = sqrtf(dy * dy + dz * dz);
            if (len > 1e-3f) dy /= len, dz /= len;
            else dy = 0.0f, dz = 1.0f;
            const float basis[9] = {0.0f, -dz, dy, 1.0f, 0.0f, 0.0f, 0.0f, dy, dz};
            /* FlameEdgeEffect: the tip segment's SideL socket, 32 units out along the bar; its X points outwards. */
            const float edge[3] = {seg[tip][0], seg[tip][1] + 32.0f * dy, seg[tip][2] + 32.0f * dz};
            const float outward[9] = {0.0f, dy, dz, 1.0f, 0.0f, 0.0f, 0.0f, dz, -dy};
            const int slots = budget - 1 < per ? budget - 1 : per;
            for (int j = -1; j < slots && used < ZK10_FX; j++, used++) {
                const int k = j < 0 ? tip : tip - (2 * j + 1) * per / (2 * slots);
                enemy_fx_attached(w, &f->zk10[i][used], j < 0 ? f->sys_zk10_omen : f->sys_zk10_flame, 1, 1,
                                  j < 0 ? edge : seg[k]);
                fx_set_basis(w, f->zk10[i][used], j < 0 ? outward : basis);
            }
        }
        for (int j = used; j < ZK10_FX; j++) enemy_fx_attached(w, &f->zk10[i][j], -1, 0, 0, NULL);
        zk10_burning |= n > 0;
    }
    if (m && m->cue_bank && zk10_burning != f->zk10_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk10_flame");
        if (zk10_burning) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk10_sound = zk10_burning;
    for (int i = 0; i < s->count; i++) {
        const Enemy *enemy = &s->e[i];
        const int active = enemy->alive && enemy->active;
        zk13_open |= active && enemy->type == ENEMY_ZK13 && enemy->state == EST_OMEN;
        float root[3] = {s->plane_x, enemy->y, enemy->z - 60.0f};
        enemy_fx_attached(w, &f->detergent[i], f->sys_detergent, active && enemy->type == ENEMY_ZK04, 0, root);
        const int barrier = active && enemy->type == ENEMY_ZK09 && enemy->barrier;
        enemy_fx_attached(w, &f->barrier_detail[i], f->sys_barrier_detail, barrier, 1, enemy->barrier_from);
        enemy_fx_attached(w, &f->barrier[i], f->sys_barrier, barrier, 0, enemy->barrier_from);
        fx_set_beam(w, f->barrier[i], enemy->barrier_from, enemy->barrier_to, 384.0f);
        fx_set_beam(w, f->barrier_detail[i], enemy->barrier_from, enemy->barrier_to, 384.0f);
        barrier_sound |= barrier;
        const int laser = active && ((enemy->type == ENEMY_ZK09 && enemy->state == EST_ATTACK) || enemy->type == ENEMY_ZK26) &&
                          !enemy_weakened(enemy) && enemy->laser_length > 0.0f;
        enemy_fx_attached(w, &f->laser[i], enemy->type == ENEMY_ZK26 ? f->sys_zk26_laser : f->sys_laser, laser, 1, enemy->laser_from);
        if (enemy->type == ENEMY_ZK26) fx_set_beam_z(w, f->laser[i], enemy->laser_from, enemy->laser_to, 330.0f);
        else fx_set_beam(w, f->laser[i], enemy->laser_from, enemy->laser_to, 533.0f);
        zk26_laser |= laser && enemy->type == ENEMY_ZK26;
        const int omen = active && enemy->type == ENEMY_ZK09 && enemy->state == EST_OMEN && enemy->phase &&
                         enemy->wait > 0.1f && !enemy_weakened(enemy);
        if (omen) enemy_socket(s, enemy, "Fire", root);
        enemy_fx_attached(w, &f->omen[i], f->sys_omen, omen, 0, root);
        if (omen) fx_set_rotation(w, f->omen[i], enemy->aim, enemy->facing > 0 ? 1.5707963f : -1.5707963f);
        /* MN9Zk24Pawn.StateWakeUp: ChangeActiveRenaturationEffect(true) on 'Center' + SoundCue_Regene; EndState
           deactivates the effect, so its particles fade out on their own. */
        const int waking = active && enemy->type == ENEMY_ZK24 && enemy->state == EST_APPEAR_UP;
        if (waking) {
            float center[3];
            enemy_fx_weak_position(s, enemy, center);
            if (!f->waking[i]) {
                f->renaturation[i] = fx_spawn(w, f->sys_renaturation, center);
                if (m) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, "zk24_regene"), 1.0f);
            }
            fx_move(w, f->renaturation[i], center);
        } else if (f->waking[i]) {
            fx_deactivate(w, f->renaturation[i]);
            f->renaturation[i] = -1;
        }
        f->waking[i] = waking;
        /* AppendBadStatusFreeze: eff_freeze while it keeps moving; weakened, StateFreeze encases it (eff_freeze_Full). */
        const int frozen = active && enemy->freeze > 0.0f, full = enemy_weakened(enemy);
        if (!frozen || f->ice_full[i] != full) {
            fx_kill(w, f->ice[i]);
            f->ice[i] = -1;
            f->ice_full[i] = full;
        }
        if (frozen) {
            float center[3];
            enemy_fx_weak_position(s, enemy, center);
            if (!fx_alive(w, f->ice[i])) {
                /* impact priority: built before the weak effects, whose meshes can fill the vertex budget */
                f->ice[i] = fx_spawn_impact(w, full ? f->sys_ice_full : f->sys_ice, center);
                fx_set_scale(w, f->ice[i], enemy_effect_scale(enemy->type));
                if (full) enemy_fx_bank_cue(m, "enemy_freeze");
            }
            fx_move(w, f->ice[i], center);
        }
        /* Zk17 electrification / Zk18 marble at 'Fire' (DrawScale), Zk17's AttackSignEffect. */
        const int zk17 = active && enemy->type == ENEMY_ZK17, zk18 = active && enemy->type == ENEMY_ZK18;
        const int shell = (zk17 || zk18) && enemy->shell_state != SHELL_NONE;
        const int sign = zk17 && enemy->attack_sign > 0.0f;
        if (shell || sign) {
            float fire[3] = {s->plane_x, enemy->y, enemy->z};
            enemy_socket(s, enemy, "Fire", fire);
            enemy_fx_attached(w, &f->shell[i], zk17 ? f->sys_zk17_shell : f->sys_zk18_marble, shell, 1, fire);
            fx_set_scale(w, f->shell[i], enemy->shell_scale);
            enemy_fx_attached(w, &f->sign[i], f->sys_zk17_sign, sign, 0, fire);
        } else if (enemy->type != ENEMY_ZK31) {
            enemy_fx_attached(w, &f->shell[i], -1, 0, 0, NULL);
            if (f->sign[i] >= 0) fx_deactivate(w, f->sign[i]);
            f->sign[i] = -1;
        }
        electric |= zk17 && shell;
        /* Zk31's MN9Shell_Zk31Attack at M_Center while StateAttack, with its Electro_Attack loop. */
        const int zk31 = active && enemy->type == ENEMY_ZK31 && enemy->state == EST_ATTACK;
        if (enemy->type == ENEMY_ZK31) {
            float c[3];
            enemy_fx_weak_position(s, enemy, c);
            enemy_fx_attached(w, &f->shell[i], f->sys_zk31_attack, zk31, 1, c);
            if (zk31) fx_set_scale(w, f->shell[i], 1.5f);  /* DefaultEffectScale 1.5 * EffectScaleDifficulty[0] 1 */
        }
        zk31_attack |= zk31;
        /* StateHiding starts the bubbles; StateJumpingWait ends them at the actual leap. */
        const int hiding = active && enemy->type == ENEMY_ZK52 &&
                           (enemy->state == EST_GENERATE || enemy->state == EST_HERALD);
        const float bubble_pos[3] = {s->plane_x + enemy->x - 200.0f, enemy->y, enemy->z - 45.0f};  /* Zk52BubbleOffset */
        if (!hiding && f->bubble[i] >= 0) {
            fx_deactivate(w, f->bubble[i]);
            f->bubble[i] = -1;
        } else if (hiding) enemy_fx_attached(w, &f->bubble[i], f->sys_zk52_omen, 1, 0, bubble_pos);
        bubbling |= hiding;
        const int zk19 = active && enemy->type == ENEMY_ZK19 &&
                         (enemy->state == EST_HERALD || enemy->state == EST_WILD);
        if (!zk19) {
            if (f->zk19_dig[i] >= 0) {
                fx_deactivate(w, f->zk19_dig[i]);
                f->zk19_dig[i] = -1;
            }
        } else if (!fx_alive(w, f->zk19_dig[i])) {
            /* Anchor the loop at this rock face; the emitted debris can finish after the drill leaves it. */
            const int lower = fabsf(enemy->z - enemy->area[1]) < fabsf(enemy->z - enemy->area[0]);
            const float contact[3] = {s->plane_x, enemy->y, enemy->area[lower]};
            f->zk19_dig[i] = fx_spawn(w, f->sys_zk19_dig, contact);
        }
        digging |= zk19;
        /* Zk21: the omen from BombTime - OmenTime until StateBomb. */
        const int zk21 = enemy->alive && enemy->type == ENEMY_ZK21 && enemy->attack_ready && enemy->state != EST_ATTACK;
        if (zk21 || f->zk21_omen[i] >= 0) {
            float c[3];
            enemy_center(s, enemy, c);
            if (!zk21) {
                fx_deactivate(w, f->zk21_omen[i]);
                f->zk21_omen[i] = -1;
            } else enemy_fx_attached(w, &f->zk21_omen[i], f->sys_zk21_omen, 1, 0, c);
        }
        zk21_omens |= zk21;
        /* Zk34: the search light follows the 'Search' socket (RelativeRotation pitch 90) through the neck sweep. */
        const int zk34 = enemy->alive && enemy->type == ENEMY_ZK34 && s->models[ENEMY_ZK34];
        const int lit = zk34 && active && enemy->shell_state != ZK34_LIGHT_OFF;
        if (lit || f->zk34_light[i] >= 0) {
            float at[3], rows[9];
            if (lit && enemy_socket_frame(s, enemy, "Search", 1, at, rows)) {
                enemy_fx_attached(w, &f->zk34_light[i], f->sys_zk34_search, 1, 0, at);
                fx_set_basis(w, f->zk34_light[i], rows);
                /* ChangeColor: LightColor (255, 160, 0) searching, (255, 0, 0) found */
                fx_set_tint(w, f->zk34_light[i], 1.0f, enemy->shell_state == ZK34_LIGHT_FOUND ? 0.0f : 0.63f, 0.0f);
            } else enemy_fx_attached(w, &f->zk34_light[i], f->sys_zk34_search, 0, 0, at);
        }
        zk34_lit |= lit;
        const int repairing = zk34 && active && enemy->state == EST_DAMAGE && enemy->phase == 1;
        if (repairing || f->zk34_repair[i] >= 0) {
            float at[3];
            if (!repairing || !enemy_socket(s, enemy, "Center", at)) {
                fx_deactivate(w, f->zk34_repair[i]);
                f->zk34_repair[i] = -1;
            } else enemy_fx_attached(w, &f->zk34_repair[i], f->sys_zk34_repair, 1, 0, at);
        }
        zk34_repairing |= repairing;
        /* Zk40: PostBeginPlay attaches NoiseEffect to 'Center'; StartDying_Individual kills it. */
        const int noisy = active && enemy_is_zk40(enemy->type) && s->models[enemy->type];
        if (noisy || f->zk40_noise[i] >= 0) {
            float at[3], basis[9];
            enemy_center(s, enemy, at);
            const int attached = noisy && enemy_socket_frame(s, enemy, "Center", 0, at, basis);
            enemy_fx_attached(w, &f->zk40_noise[i], f->sys_zk40_noise, noisy, 0, at);
            if (noisy) {
                fx_set_scale(w, f->zk40_noise[i], enemy_effect_scale(enemy->type));
                if (attached) fx_set_basis(w, f->zk40_noise[i], basis);
            }
        }
        /* Zk36: both search lights follow L_Eye / R_Eye (RelativeRotation pitch 90) while on. */
        const int zk36 = enemy->alive && enemy->type == ENEMY_ZK36 && s->models[ENEMY_ZK36];
        const int zk36_lit = zk36 && active && enemy->shell_state != ZK34_LIGHT_OFF;
        for (int side = 0; side < 2; side++) {
            if (!zk36_lit && f->zk36_light[i][side] < 0) continue;
            float at[3], rows[9];
            if (zk36_lit && enemy_socket_frame(s, enemy, side ? "R_Eye" : "L_Eye", 1, at, rows)) {
                enemy_fx_attached(w, &f->zk36_light[i][side], f->sys_zk36_search, 1, 0, at);
                fx_set_basis(w, f->zk36_light[i][side], rows);
                /* ChangeColor: LightColor (255, 160, 0) searching, (255, 0, 0) found */
                fx_set_tint(w, f->zk36_light[i][side], 1.0f, enemy->shell_state == ZK34_LIGHT_FOUND ? 0.0f : 0.63f, 0.0f);
            } else enemy_fx_attached(w, &f->zk36_light[i][side], f->sys_zk36_search, 0, 0, at);
        }
        zk36_sensor |= zk36_lit && enemy->state == EST_IDLE;
        /* its DeathEffect stays on 'Center' until it is gone */
        if (f->zk36_death[i] >= 0) {
            float at[3];
            if (!zk36 || enemy->state != EST_BACK_STOP || !enemy_socket(s, enemy, "Center", at)) {
                fx_deactivate(w, f->zk36_death[i]);
                f->zk36_death[i] = -1;
            } else fx_move(w, f->zk36_death[i], at);
        }
        /* the tomahawk's zk36_rotary while it flies */
        const int flying = enemy_zk36_saw_out(enemy);
        if (flying || f->zk36_rotary[i] >= 0) {
            float at[3];
            enemy_center(s, enemy, at);
            enemy_fx_attached(w, &f->zk36_rotary[i], f->sys_zk36_rotary, flying, 1, at);
        }
        zk36_fly |= flying;
        /* Zk35: the bomb's OmenEffect from BombOmenTimer until it blows */
        const int bomb_omen = enemy->alive && enemy->type == ENEMY_ZK35 && enemy->head && enemy->shell_state;
        if (bomb_omen || f->zk35_omen[i] >= 0) {
            const float at[3] = {s->plane_x + enemy->x, enemy->laser_to[1], enemy->laser_to[2]};
            enemy_fx_attached(w, &f->zk35_omen[i], f->sys_zk35_omen, bomb_omen, 0, at);
        }
        zk35_omens |= bomb_omen;
    }
    if (m && m->cue_bank && zk13_open != f->zk13_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk13_open");
        if (zk13_open) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk13_sound = zk13_open;
    if (m && m->cue_bank && digging != f->zk19_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk19_dig");
        if (digging) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk19_sound = digging;
    if (m && m->cue_bank && zk21_omens != f->zk21_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk21_herald");
        if (zk21_omens) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk21_sound = zk21_omens;
    if (m && m->cue_bank && zk34_lit != f->zk34_search_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk34_search");
        if (zk34_lit) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk34_search_sound = zk34_lit;
    if (m && m->cue_bank && zk34_repairing != f->zk34_repair_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk34_repair");
        if (zk34_repairing) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk34_repair_sound = zk34_repairing;
    /* Zk36 SensorLoopSe, the tomahawk's FlyingLoopSe, the Zk35 bomb's OmenLoopSe */
    const int loops[3] = {zk36_sensor, zk36_fly, zk35_omens};
    int *playing[3] = {&f->zk36_sensor_sound, &f->zk36_fly_sound, &f->zk35_omen_sound};
    static const char *const loop_cues[3] = {"zk36_sensor", "zk36_fly", "zk35_omen"};
    for (int k = 0; k < 3; k++) {
        if (m && m->cue_bank && loops[k] != *playing[k]) {
            const int cue = audio_find_cue(m->cue_bank, loop_cues[k]);
            if (loops[k]) audio_play_bank_cue(m, cue, 1.0f);
            else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
        }
        *playing[k] = loops[k];
    }
    if (m && m->cue_bank && bubbling != f->zk52_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk52_bubble");
        if (bubbling) audio_play_bank_cue(m, cue, 0.6f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk52_sound = bubbling;
    const int clinging = s->zk51_clinging > 0;
    if (m && m->cue_bank && clinging != f->zk51_sound) {  /* SeTable Cling_LP while one holds Beck */
        const int cue = audio_find_cue(m->cue_bank, "zk51_cling");
        if (clinging) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk51_sound = clinging;
    if (m && m->cue_bank && zk31_attack != f->zk31_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk31_attack");
        if (zk31_attack) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk31_sound = zk31_attack;
    if (m && m->cue_bank && zk26_laser != f->zk26_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk26_laser");
        if (zk26_laser) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->zk26_sound = zk26_laser;
    if (m && m->cue_bank && electric != f->electric_sound) {
        const int cue = audio_find_cue(m->cue_bank, "zk17_electric");
        if (electric) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    f->electric_sound = electric;
    if (m && barrier_sound != f->barrier_sound) {
        if (barrier_sound) audio_play(m, f->cue_barrier, 1.0f);
        else audio_stop_cue(m, f->cue_barrier);
    }
    f->barrier_sound = barrier_sound;
    for (int i = 0; i < s->count; i++)
        if (!s->e[i].alive || !enemy_weakened(&s->e[i]) || !s->e[i].active) {
            fx_kill(w, f->weak[i]);
            f->weak[i] = -1;
        } else {
            float c[3];
            enemy_fx_weak_position(s, &s->e[i], c);
            if (!fx_alive(w, f->weak[i])) f->weak[i] = enemy_fx_spawn_weak(f, w, s->e[i].type, c);
            fx_move(w, f->weak[i], c);
        }
}

#endif
