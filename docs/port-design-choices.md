# Port design choices and differences

The port keeps the original shoot, weaken and absorb loop. This record distinguishes deliberate changes from technical approximations and unfinished fidelity work. For a player overview, see the [README](../README.md).

## Gameplay

| ID | Choice | Effect |
| --- | --- | --- |
| G1 | No campaign lives stock or Game Over | Death returns the player to a checkpoint. Campaign death and Restart Checkpoint share in-memory rollback; special modes and older/off-checkpoint loads may use the older reset until a fresh checkpoint. Retry assistance still counts attempts. Standalone 1-Ups refill health. |
| G2 | In-stage saves | Save in all campaign stages when gameplay is in a safe state, not during forced battles, cinematics or other unsafe sequences. The checkpoint autosave can wait for a safe state before writing. A persistent save reconstructs the world on load rather than storing the runtime snapshot. |
| G3 | Slot-local campaigns | Each manual slot owns its clears, unlocks and records. Overwriting or deleting one doesn't write to the others. Autosave is one global latest snapshot across playthroughs. |
| G4 | Optional cheats | Unlimited Life suppresses ordinary damage; No Knockback independently suppresses recoil and stagger. Lethal hazards still trigger checkpoint return. Ammo, weapon, stage and Ray unlock assistance are separate toggles. With Cheats menu enabled, the campaign pause menu offers **Next checkpoint** when the next restart has a safe landing and no scripted sequence blocks the jump. Queued ambient dialogue and ordinary spawned enemies can delay a disk save without blocking the jump. The jump becomes the active retry point but does not write an autosave. |
| G5 | Movement calibrated against original traces (approximation) | The runtime uses its own physics: dash-jump carry, steering and jump priority are tuned against observed behavior rather than running UE3 physics. A dash into a wall ends at once for Beck and Call; in the original it runs its time for everyone. Ray's does here too, since her tackle has to reach what she is touching. |
| G6 | Targeted enemy tuning | Zk06 carrier movement is slowed; weakened carriers drop their container and hover. A drum carrier doesn't set off the drum it has just dropped: at the slower speed it often swoops into it. Dust Boxer's close-range throw speed is capped to avoid overshooting. |
| G7 | Survivable contact hazards | Most previously lethal spikes, floors, walls and active nets deal ordinary damage (4 HP before defenses) with normal hit invulnerability and knockback. Spikes, barbed wire and active nets retain their original purple hues; inactive/warning strands remain harmless. Bottomless pits, fall-out, Highway asphalt falls, the challenge maps' pits (all but challenge 20's spikes) and some crushing still kill. Power Plant turbines are still one-hit kills in normal play. |
| G8 | Call is a full campaign character | In the original campaign, Call is playable only in Prison. In the port, she can be selected like any other character for every unlocked campaign stage, including the optional Vermilion Destroyer stage. Beck and Ray can also play Prison in the campaign. EX time attacks and Boss Rush still use Call for Prison. |
| G9 | Call can have three shots in flight | Call has no weapon forms. Her unpowered buster can have three shots in flight instead of the original one; the powered limit, speed and damage are unchanged. |
| G10 | Local single-player modes | EX Mode has Challenge (Solo), Boss Rush and Records. Co-op challenges, online Race Battle and online Ranking are not ported. |
| G11 | Boost and overcharge replace health stocks | Blue Xels add 2 HP directly, Stock items add 100%, and health can reach 300%. There is no Heal binding. Normal health pickups cap at 100%; boost resets on ordinary stage entry or death. Boss Rush carries health forward, and EX challenges allow boost only where the original permits stocks. The segmented HUD shows normal health, boost and overcharge. |
| G12 | Pyrogen's Hellfire grab is survivable | The grab releases after one ordinary 8 HP hit rather than always killing. It can still kill at low health. |
| G13 | Two extra Highway checkpoints | The first safe landing in the tunnel and in sunset sets a checkpoint. Death and Restart Checkpoint stay in the destination area without replaying the transfer. |
| G14 | Mine drills keep patrolling with Battalion's help | The helper still destroys `10_Gm23`; the remaining patrols keep their round trips so they don't seal the lower passage. The cave blocker and lethal crushing remain. |
| G15 | Extra time for the late Factory switches | The four timed Pyro switches disable their nets for four seconds instead of two. Earlier one-push switches retain their authored timing. |
| G16 | Enemies stay behind | Survivors of the Colosseum lift battle sleep once Beck has passed its exit and is out of range, and wake if he returns; in the original nothing in the stage script stops them, and here they used up the effects of the later stage. During the Highway's two area changes, including White's warning, enemies keep moving but don't fire and their shots vanish. |
| G17 | Normal difficulty only | The initial release has no difficulty setting, and Boss Rush runs at Normal instead of the original's forced Hard. Hard, Hyper and Expert may follow later: from Hard on, bosses also gain new mechanics, such as more patterns for Trinity's absorb attack or a second shadow for Countershade. |

## Interface and controls

| ID | Choice | Effect |
| --- | --- | --- |
| U1 | Persistent form reserve | An unlocked weapon tray can collapse to the reserved form instead of disappearing. |
| U2 | Completed-first stage ordering | Cleared cards appear before uncleared cards; campaign unlock gates still apply. |
| U3 | Platform-specific controls | Vita uses L to cycle forms, Triangle to apply or revert and R for Action Shift. Vita touch and remaps, and Android touch and controller input, adapt the interface to each device. |
| U4 | Explicit resume workflow | New Game and Load Game replace the former entry points. Load Game opens the saved run or returns a completed save to the hub. |
| U5 | Less repeated hub dialogue | Call doesn't speak each time focus moves to a stage or option. Requested briefings and story dialogue remain. |
| U6 | No extra stage-start confirmation | Start the stage or its pending story scene as soon as the character is chosen. Exit and return-to-title still ask. |
| U7 | Per-character markers, shared scores | A stage card shows blue for Beck, pink for Call and dark red for Ray. Best score and rank are shared per stage; Ray earns codes from her own clears. |
| U8 | Widescreen HUD | Health, form tray and score sit closer to the edges without shrinking the HUD artwork. |

## Presentation

| ID | Choice | Effect |
| --- | --- | --- |
| V1 | Softer, adjustable flames | Instead of hard masked cutouts, flame edges blend with scenery. Opacity is adjustable from 0% to 100% in 25-point steps (default 50%); 0% retains glow. |
| V2 | Less intrusive particles | Dash swirl, smaller dash particles and smoke were tuned for readability, not copied pixel for pixel. |
| V3 | More readable rain | Highway uses a pale blue-white colour and tuned opacity, retaining the source sheet geometry and cadence. |
| V4 | Removed tiny cheek markings | Beck's cheek hatch geometry appeared as distracting specks at handheld scale. |
| V5 | Simplified lighting and materials (adaptation) | Baked lightmaps, wet-surface highlights and simpler fog/glow replace some view-dependent UE3 work. Keep shared rules where possible; use stage-specific exceptions when warranted by the scene or measured cost. In Prison's elevator room and on the approach to it, one lamp stands for the original six and bloom uses fewer samples. |
| V6 | Smaller post-processing pipeline (adaptation) | Apply original stage grading where available, with port-specific bloom and approximated or omitted refraction/depth effects. Bloom can be set to Full (default), Simple or Off; Vita uses Simple instead of Full in Trinity's fight and the Colosseum's lift and updrafts. |
| V7 | Clear blue water | Water Works Bureau uses clear blue water, rather than the original brown water. |
| V8 | Ray's own finisher (adaptation) | Her placement, camera, tunnel, laser and teleport materials follow the original data. The teleport glow's noise is frozen, and on Vita only the final laser has (simple) bloom, to keep its speed. |
| V9 | Pyrogen's additive fire walls (adaptation) | A dedicated shader reproduces the source masks and erosion while using the port's flame-intensity setting and simpler colour pipeline. |
| V10 | Cheaper Trinity effects (adaptation) | Her shots are prerendered sprites instead of clouds of small cubes. On Vita, Convergence Radiation and the bubbles below the worm use squares instead of cubes, and the room behind her encounter card is a still picture. **Radiation beam** in the Graphics options sets the beam's detail. |
| V11 | Stronger finale quake | When the Colosseum is about to collapse, small camera jolts (under half a degree) are added to the original's quake, which is hardly visible. Controllers rumble along, as they do at the impacts of Trinity's fight; the original only rumbles for damage. |

## Performance priorities

- **P1 — Fast loading:** convert and pack content in advance, keep waits short and release stage resources between loads.
- **P2 — Smooth 60 FPS:** prioritize consistent frame times on real Vita hardware. This is a target, not a claim that the original always runs slower or that the port hits 60 in every scene.
- **P3 — Lower-resolution full-screen effects:** selected large particle effects use a smaller render target and composite back over the scene. The tradeoff is a softer look in exchange for less overdraw.

Record visual quality and frame pacing alongside benchmark averages. A desktop capture, successful VPK build or successful stage-load loop doesn't establish Vita gameplay performance.

## How the port was built

The runtime, the **Mighty Light Engine**, is native C written for this game, not a port of UE3 or a compatibility layer for the PC executable. The [importer](../asset-importer/README.md) reads locally owned cooked packages and converts supported assets and metadata to native banks. Original UnrealScript, Kismet, Matinee and material behavior were studied to reconstruct the game, not shipped as a general interpreter. Vita uses GXM/vita2d and custom shaders; [Android and desktop](android-port.md) share the game loop via SDL2 and OpenGL. The hub, supported Scaleform artwork and timelines, and [cinematics](campaign-cinematics.md) are drawn natively; reference recordings are for comparison, never bundled substitutes. Neither the source project nor public releases distribute original game data.

Incomplete material behavior, camera timings, stage events, AI and effects are not deliberate changes unless recorded as such above. When updating a decision, retain its ID and separate reference observations from device measurements.
