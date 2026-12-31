#ifndef MN9_BOSS_RUSH_STAGE_H
#define MN9_BOSS_RUSH_STAGE_H
/* Boss Rush in a loaded stage (src/boss_rush.h): the room's SeqCond_IsBossRush branch spawns the boss and fires
   SetBossReady at once (no BossBattleStartScene: no walk-in, card or start dialogue). */
#include "arena_boss.h"
#include "boss_rush.h"
#include "factory_bs12.h"
#include "highway.h"
#include "stage_dialogue.h"
#include "tutorial_boss.h"

/* The boss ready in its room (held by boss_rush_holding until the GO); the arena closed around Beck. */
static inline void boss_rush_ready(int stage, BossBs05 *bs05, int *bs05_health, TutorialBoss *boss, FactoryBs12 *bs12,
                                   Highway *highway, Player *p, Crates *crates, CollisionGrid *grid, Level *level,
                                   const AudioBank *bank) {
    boss->rush = 1;
    if (stage == STAGE_CITY) {
        boss_ready(boss, NULL);
        boss_step(boss, BOSS_FIGHT);
        boss->notify = 7;
        return;
    }
    if (stage == STAGE_ROBOT_FACTORY) {
        factory_bs12_debug_fight(bs12, p, NULL);
        return;
    }
    if (!stage_has_arena_boss(stage)) return;
    if (stage == STAGE_HIGHWAY && highway) highway_clear_arena(highway, level);
    arena_boss_init_stage(stage, bs05, grid, level, bank, p);
    *bs05_health = arena_boss_health(stage);
    bs05->state = BS05_WAIT;
    if (stage == STAGE_XEL_MINE) bs05->d7.card_skipped = 1;  /* SetBossReady: the demo pillars stand on the ground */
    bs05->crates = crates;
    bs05->grid = grid;
    bs05->walk_in = 0;
    bs05_arena_walls(bs05);
    if (stage == STAGE_PRISON) bs11_debug_fight(bs05, p);
    if (stage == STAGE_COLOSSEUM) bs13_debug_fight(bs05, p, bs05_health);
}

/* The battle's boss is beaten: its kill room (or, K9 and Trinity, its end scene) has started. */
static inline int boss_rush_boss_beaten(int stage, const BossBs05 *bs05, const TutorialBoss *boss,
                                        const FactoryBs12 *bs12) {
    if (stage == STAGE_CITY) return boss->step >= BOSS_DYING;
    if (stage == STAGE_ROBOT_FACTORY) return bs12->step == BS12_DYING || bs12->step == BS12_DONE || bs12->finish_due;
    return bs05->state == BS05_DYING || bs05->state == BS05_DEAD || boss->step != BOSS_IDLE;
}

/* Only the fights' own lines: the stage's start, touch and scene messages are not in the boss rooms' Kismet. */
static inline void boss_rush_dialogue(StageDialogueRun *run) {
    for (int i = 0; run->data && i < run->data->message_count; i++) {
        if (run->data->messages[i].kind == DIALOGUE_COMBAT) continue;
        run->done[i] = 1;
        run->wait[i] = -1.0f;
    }
}
/* The arena boss's finish in a Boss Rush (instead of arena_boss_finish): the kill room ends the battle; K9 and
   Trinity (no kill room, their end scene already ran) end it at once. */
static inline void boss_rush_finish(int stage, TutorialBoss *boss, const BossBs05 *b, AudioMixer *mixer,
                                    const Player *p, const ResultThresholds *thresholds) {
    boss->rush = 1;
    if (stage == STAGE_PRISON || stage == STAGE_COLOSSEUM) {
        boss->white = 1.0f;
        boss_step(boss, BOSS_FINISHED);
        return;
    }
    arena_boss_finish(stage, boss, b, mixer, p, thresholds, 0, NULL, NULL);
}

#endif
