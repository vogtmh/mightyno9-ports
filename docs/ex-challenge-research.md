# EX Mode reference

The original rules for challenges, time attacks and Boss Rush, and how the port implements them.

## Solo challenges

| # | Map | Challenge | Clear / fail | Rules | Authored enemies and gimmicks |
|---|---|---|---|---|---|
| 1 | 01 | Head for the goal! | goal / time 60 s, health | no shoot or dash | Zk07, Zk08; 3 speed pickups |
| 2 | 02 | Grab onto places to climb! | goal / time 60 s | no shoot or dash | hangable actors, ladders, Gm01 |
| 3 | 03 | Make good use of AcXelerate | goal / time 60 s | no shoot | Zk08, Zk09, Zk16, Zk22 |
| 4 | 04 | Break all targets! | kill 20 / time 90 s | no health stock | Zk43, Gm01 |
| 5 | 05 | Get a 100% Combo! | 10 combo / time 150 s | no health stock | Zk06, Zk08, Zk16, Zk28; Xel pickup |
| 6 | 06 | Proceed with caution! | goal / time 90 s | no shoot | Gm37 laser nets, ladders |
| 7–14 | 07–14 | Break all targets! (one per form) | kill 20 / time 90 s | always powered up, one form, no health stock | same layout as 4 |
| 15 | 15 | Use explosions to hold out | survive 60 s / health | no walk/dash/jump, powered up (Pyrogen) | Zk07 waves |
| 16 | 16 | Deal with the land mines | goal / time 100 s | no dash, powered up (Cryosphere), 1 health | 38 Gm28 mines, restart trigger |
| 17 | 17 | Survive until time runs out! | survive 60 s / health | 1 health, no health stock (Dynatron) | Zk06/07/08/12/16/28 waves |
| 18 | 18 | Use the Bound effect | goal / health | no dash, powered up (Seismic), 999 s | Zk03, Zk09, Gm28 mines, Gm37 nets |
| 19 | 19 | End it in six shots! | kill 13 / no bullets | forced ladder, no jump/dash, 6 bullets (Battalion) | Zk01/03/07/16/28/31, Gm24 and Gm27 |
| 20 | 20 | Make it to the top | goal / health | 999 s (Aviator) | Zk11, Zk20, Zk30, Gm01, spikes, ladders |
| 21 | 21 | Cut through enemy attacks! | survive 60 s / health | no walk/dash/jump, 10 health (Brandish) | Zk22, Zk25 waves |
| 22 | 22 | Snipe enemies out of the air! | kill 35 / time 120 s | powered up, extended range (Countershade) | Zk03, Zk22 waves |
| 23 | 23 | Use everything you got | goal / time 240 s | all abilities | 23 enemy types; oil, mines, laser nets, belts, moving floors |
| 24–35 | story | Time Attack (one per stage) | stage clear / death | Normal, no Patch support; 33 is Call | story stages |
| 36 | story | Clear the level without losing a life | all stages / death | same rules, time and score | chained story stages |

Unless noted, a challenge has 60 s, 20 health, one life and all abilities.

## Unlocking

In the original, clearing a stage opens challenges for every save file, including new ones. Clearing a challenge never opens another. The port derives what each save has opened from its cleared stages and adds it to the shared `challenges.dat`, at startup and whenever the hub opens.

| Stage cleared | Opens in the original |
| --- | --- |
| City | 1–6 (also EX Challenge and Ranking) |
| Each Mighty stage (Oil through Capitol) | That boss's target challenge (7–14) and form challenge (15–22) |
| All eight Mighty stages | 24–32 (also Race Battle) |
| Prison | 33 (also Co-op) |
| Robot Factory | 34 |
| Prison and Robot Factory | 23 |
| Battle Colosseum | 35, 36 (also Boss Rush) |

## Challenge maps

The rules are in `MN9Game.upk` (`ChallengeSingleCD001..036`), the texts in `ChallengeSingleCTD001..036`. Challenges 1–23 have their own maps, `CH_SINGLE_01..23.upk`. The [exporter](../asset-importer/src/export/challenges.rs) runs them through the stage pipeline and adds `challenge.bin` with the merged rules; [`src/challenge.h`](../src/challenge.h) plays them as stages 13–35.

- **Always powered up:** The absorb timer stays at full strength. The player starts in the first allowed form.
- **Out of bullets (19):** After the last shot there are 2 s left to clear the challenge.
- **Forced ladder (19):** The player can't leave the ladder and stops at the bottom.
- **Extended range (22):** Countershade's shots reach 2,800 units horizontally and 2,000 vertically instead of 1,600 and 1,000.
- **Laser nets (6):** Two switching nets are on for 3.2 s, including 1.2 s of warning, and off for 0.5 s. Two others never switch.
- **Waves (5, 15, 17, 21, 22):** Sets follow the original event links, not their numbers; 17 runs `0-3-6-1-4-5-2`. 5 and 15 repeat, 21 and 22 end. Single enemies can have their own health and movement values.
- **Unused original content:** In 1, 2, 3, 6 and 23 an off-course trigger has no spawners attached. Challenge 23 also contains gimmicks that were never placed. The exporter omits both.
- **Score (15, 17, 21, 23):** A clear adds the clear bonus and the points per hit taken, counting hits rather than lost health.

Challenges 1–23 return to the EX screen without stage results. `challenges.dat` stores clears, best times and scores, the Boss Rush time and what has been opened. The timer and the failure screen use native text instead of the original Flash movies.

The info box on the EX and pause screens is exported to `ex-detail.bin` and drawn by [`src/ex_detail.h`](../src/ex_detail.h). Without the file, the EX screen lists the rules as plain text and the pause menu has no box. Boss Rush has none in the original either.

## Story time attacks (24–36)

Challenges 24–35 play the twelve stages in this order: City, Oil Platform, Water Works, Power Plant, Mine, Military Base, Radio Tower, Highway, Capitol, Prison (as Call), Robot Factory, Colosseum. Challenge 36 plays all of them in a row and records total time and score. The player has one life and all forms, and there are no supply robots. Only 36 shows stage results.

In the port ([`src/time_attack.h`](../src/time_attack.h)), the timer runs from first control to the end of Mission Clear. Save, weapon and epilogue scenes are skipped; the City's skippable opening stays. The original start panel is missing. Retry restarts the stage, or the whole run for 36.

## Boss Rush

Twelve bosses in fixed order: the City's, the eight Mighty bosses, Prison's boss as Call, then Robot Factory's and the Colosseum's. Health carries over as a fraction of the maximum, Beck keeps his health stocks, and weapon energy refills. The original has an achievement for clearing it in under 1,200 s.

The port ([`src/boss_rush.h`](../src/boss_rush.h), [`src/boss_rush_stage.h`](../src/boss_rush_stage.h)) loads each story stage at its boss room and skips the intro and the card dialogue. The timer runs from GO to the kill. After a death, the player can retry from the first boss or quit. The EX tab and the hub show the best time.
