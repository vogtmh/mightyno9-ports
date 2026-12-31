# Campaign stage notes

What to know before changing or testing a stage: restart points, deliberate differences from the original, known gaps and what to check. Stages without special notes are not listed. Coordinates are world Y/Z; original `PlayerStart` positions are actor centers, not player feet. See [development](../DEVELOPMENT.md) for imports.

## Water Works Bureau

**Sources:** `Map05_WWB_Persistent00`, `WWB08`–`WWB13`; [Pyrogen's cameo](../src/wwb_pyrogen.h), [level export](../asset-importer/src/export/level_extra.rs).

- Pyrogen's second cameo plays on Beck's story route after Oil Platform is cleared, as long as the restart ID is below 7. From 7 on, the ice is already thawed. The port reads this from the saved checkpoint, not from Beck's position.
- If the cameo's dialogue is missing, the ice is thawed silently.

**Differences from the original**

- Pyrogen stands 64 units lower than authored in his second cameo, so his boots meet the railing as in retail footage.
- Cryosphere's intro jump lands at a position fitted to retail's framing.
- Ice is baked into the textures, without view-dependent reflections. The Bs16 puck's surface is an approximation.

**Check:** Play the route with and without Oil Platform cleared. Save and reload past the second cameo: the thaw must persist without replaying the blast. The [stage-package tests](../tests/stage_package_test.c) cover both cameos.

## Power Plant

**Sources:** `Map06_EGP10`–`Map06_EGP13`, `Map06_EGP_Persistent00`; [stage controller](../src/power_plant.h), [Dynatron](../src/boss_bs03.h).

- Shaking off an attached bit takes 30 direction or jump presses, not shots.
- After the kill room, Dynatron returns to `Note_0` (Y88107/Z5935), above the arena floor. Beck then absorbs her; Ray finds her already collapsed.

**Known gaps**

- Dynatron's feeding, approach and retreat before the boss card are incomplete, and her extra horn effects are missing.
- The shared boss door is gray instead of using the authored colors.
- Fog sheets have no depth fade or parallax. The blackout haze and the stair-room framing near Y5645 still need a comparison with retail.

**Check:** Play the boss room with bloom on and off, and listen for a discharge sound that keeps looping. The [`boss_bs03` tests](../tests/boss_bs03_test.c) cover timing and the kill-room return.

## Mine

**Sources:** `Map07_Mine_Persistent00`, `Map07_Mine02`, `Map07_Mine08`; [machinery](../src/mine_machines.h), [Battalion's cameo](../src/mine_battalion.h), [Seismic](../src/boss_bs04.h).

| Restart ID | PlayerStart | Y | Z |
| --- | --- | ---: | ---: |
| 0 | `PlayerStart_1` | 1027 | 16720 |
| 1 | `PlayerStart_3` | 14169 | 13328 |
| 2 | `PlayerStart_4` | 22329 | 10128 |
| 3 | `PlayerStart_6` | 23023 | 3984 |
| 4 | `PlayerStart_7` | 31349 | 1552 |
| 5 | `PlayerStart_0` | 41674 | 656 |

- `100` and `101` are special boss starts. At restart 2 the drills are already running.
- There are three kinds of route rock: regular riprap, reinforced bedrock that only Battalion's blasts break, and gates that only the machinery breaks.
- Battalion's route destroys drill `10_Gm23` and leaves `11`–`13` running, as intended.
- A lift that pins Beck against the ceiling kills him, even with Unlimited Life.
- The cave 1-Up (Y7873/Z13919) stays taken after a checkpoint restart.

**Difference from the original:** The camera shakes less during the earthquake.

**Known gaps:** The foothold at the timber crib near Y20733, some Gm25/Gm23 presentation, and a small geometry difference past the spike pit, which is a dead end in both versions.

**Check:** Reload the autosave above the patrol ladder (Y22329/Z10130). Test the solo ledge near Y38335/Z576 and the assisted lower path before and after a checkpoint return. The [passage tests](../tests/mine_passages_test.c) cover the routes, the boss intro and the defeat.

## Radio Tower

**Sources:** `Map09_RT_Persistent00` and its streamed packages; [carrier and hooks](../src/radio_tower.h), [stage events](../src/radio_event.h), [Aviator](../src/boss_bs06.h).

| Restart ID | PlayerStart | Y | Z |
| --- | --- | ---: | ---: |
| 0 | `PlayerStart_0` | 589 | 80 |
| 1 | `PlayerStart_10` | 5440 | 4176 |
| 2 | `PlayerStart_3` | 864 | 9972 |
| 3 | `PlayerStart_4` | 1824 | 14352 |
| 4 | `PlayerStart_8` | −768 | 41008 |
| 5 | `PlayerStart_9` | −96 | 44656 |
| 6 | `PlayerStart_6` | 6144 | 47984 |
| 7 | `PlayerStart_7` | 5152 | 54640 |

- `100` and `101` at Z68048 are not ordinary entries.
- The mid-boss ends with a kill or, without attacking, when the carrier leaves after about 100 s.
- Scripted hook rides lock jump, dash and drop. Ordinary hooks stay controllable.
- Saving is blocked on the moving carrier.

**Difference from the original:** The carrier holds its position at the handoff, so the return hook stays reachable.

**Known gaps:** The airship monitor shows a still image. Some materials and parts of the boss presentation are approximate.

**Check:** Play both the kill and the timeout path, including the landing from the exit hook. Save on the stable platform near Z54048, then take the last hook into the boss arena.

## Highway

**Sources:** `Map13_HighWay_Persistent00`, `Map13_HIW09`; [route controller](../src/highway.h), [Brandish](../src/boss_bs07.h).

- The stage starts at `PlayerStart_1` (Y2035), not at the first serialized start.
- The area changes are at Y33342 and Y51504.
- The encounter at Y8769 ends after 23 s. Its reward needs at least ten kills; enemies destroyed by the scenery don't count.
- The tunnel encounter at Y47991 spawns its sets in the order `0, 1, 3, 2`. Its reward needs a clear in under 35 s. Set 3's drums roll and explode after 3 s, or earlier on contact.
- The sunset scroll covers 22,268 units in 90 s. Its walls hold back Beck, but not crates or enemies.
- Mic's two helper scenes need a cleared Mine.

**Difference from the original:** The port adds a checkpoint after each area change.

**Known gaps:** The sunset's sun disk and moving clouds are missing, and wet-road reflections are static. Lamp bloom still needs a comparison. Brandish's attack volumes don't match the original collision exactly.

**Check:** Retry and reload just after both area changes; Beck must stay in the new area. Finish all four tunnel sets, then play the sunset scroll through to Brandish. The [Highway tests](../tests/highway_test.c) cover the route logic.

## Robot Factory

**Sources:** `Map14_Factory_Persistent00`, `Map14_Factory_page10`; [stage controller](../src/factory.h), [cameos](../src/factory_cameos.h), [M.O.M. and Nameless](../src/factory_bs12.h).

| Restart ID | Persistent sequence | Entry trigger |
| --- | --- | --- |
| 1 | `Demo_5` (White's booth) | `Trigger_1` |
| 2 | `Demo_1` (Bs03/Bs05/Bs06 cameo) | `Trigger_0` |
| 3 | `Bs19Event_Begin` | `Trigger_7` |
| 4 | `Demo_2` (Aviator) | `Trigger_13` |
| 5 | `Bs18Event_Begin` | `Trigger_12` / `Trigger_16` |
| 7 | `Demo_3` (support battle) | `Trigger_4` |
| 8 | `Demo_4` (Bs01/Bs03/Bs05) | `Trigger_3` |

- The gray lamp housings around Y6909–7682 are authored scenery, not enemy debris.
- Bs19's shutter only takes hits while it is open.
- Absorbing Nameless's head breaks down the guardian and exposes M.O.M.'s window. Beck can hit it standing on the wreck.

**Differences from the original**

- The last four timed switches give four seconds of blackout instead of two.
- M.O.M.'s tower is turned to face the wreck; the hit volumes are unchanged.

**Known gap:** The exhibits' local lighting.

**Check:** Clear the stacked conveyor near Y18782/Z896 with Aviator's propeller held; the crate there is not a ledge. Enter through both elevated Bs18 doors, and hit the late shutter with a Countershade ricochet. On Android, the tunnel must stay visible throughout the finisher. The [passage tests](../tests/factory_passages_test.c) cover the collision routes.

## Vermilion Destroyer

**Sources:** `Map16_RayStage_Persistent00`, the DLC's `CrimsonDestroyer.int`; [Ray encounters](../src/boss_bs20.h). For the briefing and the ending, see [campaign cinematics](campaign-cinematics.md).

- Beck's first battle has no boss card, gauge or absorption. Ray retreats after enough damage or after 60 s.
- Skipping the warehouse dialogue must not replay cues from skipped pages, and still leads to the drop into the sewer.
- After the beam, Ray must keep falling through the hole while the camera returns.
- Zk52 robot dogs run at up to 100 units/s for 2.5 s, then at up to 1,000 units/s. They wait 1 s before turning. The sewer warning lasts until they jump.

**Known gaps:** The original awards 5,000 points for clearing the first battle in under 40 s; the port doesn't. Some attack choices ignore the battle clock. The beam's animated texture and glow are approximations.

**Check:** Play the warehouse sequence normally and skipped, and watch the beam, the sound and the drop on the device. The [`bs20_mb1`](../tests/bs20_mb1_test.c) and [`ray_zk52`](../tests/zk52_test.c) tests cover the timing. The Ray performance test starts at the second encounter and skips this part.
