#ifndef MN9_BOSS_RATES_H
#define MN9_BOSS_RATES_H
/* MN9HitController_Boss.AttackKindDamageRate into the weaken accumulation, effective per boss (the archetype's
   BossHitController over Default__MN9BsNNPawn over Default__MN9BossPawn, whose Pl03 kinds default to .3).
   Beck indexed by PLAYER_WEAPON_* (0 = buster, HAK_Spw09), Ray by variation code (0 = claws, HAK_Pl03W00).
   Call's regular shot also uses HAK_Spw09. K9's eye handles damage separately. */
#include "player.h"

typedef struct {
    float beck[PLAYER_WEAPON_COUNT], ray[PLAYER_WEAPON_COUNT];
} BossRates;

/*                                        buster pyro  cryo  dyna  mic   bat   avi   bra   cou */
static const BossRates BOSS_RATES_BS10 = {{.5f, .9f, 1.4f, .5f, .5f, .8f, .8f, .6f, 1.0f},
                                          {.4f, .9f, .5f, .4f, .5f, .3f, .5f, .5f, .5f}};
static const BossRates BOSS_RATES_BS01 = {{.5f, .5f, .7f, .3f, .3f, .5f, 1.2f, .4f, .7f},
                                          {.4f, .5f, .4f, .2f, .4f, .1f, 1.4f, .3f, .3f}};
static const BossRates BOSS_RATES_BS02 = {{.5f, 1.0f, .3f, .3f, .2f, .4f, .3f, .3f, .4f},
                                          {.4f, 1.0f, .3f, .2f, .4f, .1f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS03 = {{.5f, .3f, .3f, .3f, .2f, .3f, .2f, .7f, .3f},
                                          {.4f, .2f, .2f, .1f, .4f, .2f, .2f, .7f, .2f}};
static const BossRates BOSS_RATES_BS04 = {{.5f, .6f, .7f, .3f, .3f, 1.3f, .5f, .4f, .7f},
                                          {.4f, .4f, .3f, .2f, .4f, .8f, .3f, .3f, .3f}};
static const BossRates BOSS_RATES_BS05 = {{.5f, .5f, 1.2f, .3f, .2f, .5f, .3f, .4f, .5f},
                                          {.4f, .5f, .8f, .2f, .4f, .1f, .3f, .3f, .3f}};
static const BossRates BOSS_RATES_BS06 = {{.5f, .2f, .3f, .3f, .1f, .3f, .2f, .4f, .9f},
                                          {.4f, .2f, .2f, .1f, .2f, .2f, .2f, .2f, .8f}};
static const BossRates BOSS_RATES_BS07 = {{.5f, .4f, .3f, .3f, .5f, .4f, .3f, .3f, .6f},
                                          {.4f, .3f, .2f, .1f, .8f, .1f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS08 = {{.5f, .3f, .3f, .3f, .2f, .4f, .2f, .3f, .2f},
                                          {.4f, .3f, .2f, .3f, .2f, .1f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS12 = {{.5f, .5f, 1.2f, .3f, .3f, .5f, .5f, .4f, 2.0f},
                                          {.4f, .4f, 1.2f, .3f, .3f, .1f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS12_HEAD = {{.5f, .4f, .5f, .5f, .2f, .5f, .3f, .4f, .8f},
                                               {.4f, .2f, .3f, .3f, .2f, .1f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS15 = {{.5f, .3f, .3f, .3f, .1f, .3f, .2f, .3f, .8f},
                                          {.4f, .1f, .1f, .1f, .2f, .1f, .2f, .3f, .5f}};
static const BossRates BOSS_RATES_BS16 = {{.5f, .6f, .4f, .3f, .1f, .5f, .3f, .3f, .3f},
                                          {.4f, .6f, .2f, .2f, .2f, .1f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS18 = {{.5f, .6f, .7f, .3f, .4f, .6f, .9f, 1.0f, 1.0f},
                                          {.4f, .6f, .6f, .2f, .5f, .1f, .3f, 1.0f, .3f}};
static const BossRates BOSS_RATES_BS19 = {{.5f, .5f, 1.0f, .3f, .2f, .4f, .5f, .3f, .3f},
                                          {.4f, .3f, .6f, .2f, .3f, .2f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS20 = {{.5f, .4f, .2f, .3f, .1f, .3f, .4f, .3f, .5f},
                                          {.3f, .3f, .3f, .3f, .3f, .3f, .3f, .3f, .3f}};

/* The form that fired a Beck shell. */
static inline int boss_shot_weapon(const Shot *s) {
    switch (s->kind) {
    case SHOT_BLAST: return PLAYER_WEAPON_BATTALION;  /* Ray's blasts use their explicit variation code. */
    case SHOT_FREEZE: return PLAYER_WEAPON_CRYO;
    case SHOT_BIT: return PLAYER_WEAPON_DYNA;
    case SHOT_STICKY: return PLAYER_WEAPON_BATTALION;
    case SHOT_PROPELLER: return PLAYER_WEAPON_AVIATOR;
    case SHOT_RICOCHET: return PLAYER_WEAPON_COUNTERSHADE;
    default: return PLAYER_WEAPON_BUSTER;
    }
}

static inline float boss_shot_rate(const BossRates *r, const Player *p, const Shot *s) {
    if (p->character == PLAYER_CALL) return r->beck[0];
    if (s->ray > 0 && s->ray < PLAYER_WEAPON_COUNT) return r->ray[s->ray];
    return p->character == PLAYER_RAY ? r->ray[0] : r->beck[boss_shot_weapon(s)];
}

static inline float boss_attack_rate(const BossRates *r, const Player *p) {
    const int w = p->weapon >= 0 && p->weapon < PLAYER_WEAPON_COUNT ? p->weapon : 0;
    if (p->character == PLAYER_CALL) return r->beck[0];
    if (p->character != PLAYER_RAY) return r->beck[w];
    if (p->attack.state == ATTACK_SLASH) return r->ray[PLAYER_WEAPON_BRANDISH];
    if (player_attack_tackle(p)) return r->ray[p->attack.tackle_weapon];
    return r->ray[0];
}

static inline int boss_scaled_damage(int damage, float rate) {
    if (damage <= 0 || rate <= 0) return 0;
    const int scaled = (int)(damage * rate);
    return scaled > 0 ? scaled : 1;
}

#endif
