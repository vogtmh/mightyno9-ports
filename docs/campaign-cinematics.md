# Campaign cinematics

Which scenes the port plays, when they play, and how they are exported. See [stage notes](stage-notes.md) for in-level gameplay.

## Sources and import

All artwork, rooms, models, animations, subtitles, voices and music come from the user's own game installation. The inspected Linux installation with DLC contains no prerendered movies; Ray's illustrated sequences are `MN9UIDemo`/Scaleform assets in the DLC packages.

| Import job | Contents |
| --- | --- |
| `lab`, `laboratory` | Tutorial room, shared cast and metadata |
| `campaign` | Scripted scenes AfterEv02–08 and SelectEv01 |
| `picture-stories` | Illustrations and credits; Ray's stories need the DLC |
| `stages` | In-level scenes and dialogue |

Full imports run all of them. For a partial refresh, run `lab,laboratory,campaign` together, because `lab-white.bin` and `lab-scene.bin` must come from the same export. See the [importer usage](../asset-importer/README.md#build-the-vpk).

## Scenes

Scene IDs name the runtime assets under `story/` or the equivalent scripted sequence.

| Scene ID | Original scene | Trigger |
| --- | --- | --- |
| 1 | AfterEv01 | Beck's first City clear, existing tutorial lab |
| 2, 3, 4, 5, 6 | AfterEv02..06 | Beck's first, third, fifth, seventh and eighth Mighty clears |
| 7 | AfterEv07 | Both Prison and Robot Factory cleared |
| 8 | AfterEv08 epilogue | After the staff roll that follows scene 11 |
| 9 | SelectEv01 | Before entering Colosseum as Beck |
| 10 | PictureDemo02 | Held illustration within SelectEv01, not a standalone scene |
| 11 | PictureDemo03 | Beck's Colosseum clear (AfterEv08 opens with it) |
| 20 | PictureDemo_Pl03_AE01 | Ray's City clear |
| 21, 22 | PictureDemo_Pl03_AE05, AE09 | Fourth and eighth Mighty clears as Ray |
| 23 | PictureDemo_Pl03_AE10 | Robot Factory clear as Ray |
| 24 | PictureDemo_Pl03_AE11 | Colosseum clear as Ray |
| 25 | PictureDemo_Pl03_EP | Ray's post-credits epilogue |
| 26 | PictureDemo_Pl03_SE01 | Before Ray enters City if it is not cleared in the shared campaign |
| 30 | Credit.CreditArchetype | After Beck's scene 11 (then scene 8) or Ray's scene 24 |

- Milestones are evaluated before the clear is recorded. Beck's use the shared campaign clears, Ray's use her own.
- Beck's Colosseum ending also plays on replays.
- Scenes before a stage return to the chosen stage and character, not to stage selection.
- Pause freezes a scene and its audio. **Confirm** skips it; picture scenes allow this only once the original does.
- In the credits, **Confirm** jumps to the next part and cancel skips the rest. Ray's epilogue still plays afterward.
- The picture sequence after **New Game** is separate: its captions come from `frontend.bin`.

## Scenes around stages

- **Oil Platform:** Aviator's flybys and his strike on the chimneys need a fresh Beck story run with Radio Tower cleared. Otherwise the chimneys fall when Beck comes close.
- **Vermilion Destroyer:** Confirming the card for the first time as Beck opens a nine-page briefing. Unlike the original, it advances by itself, 0.6 s after each voice line. **Explain** replays it. Ray's last exchange plays before Mission Clear, and Beck's radio report after the results.

## Colosseum

- **Opening:** On fresh Beck runs, Aviator carries Beck in before Ready/Go. The conversation and Aviator's second flight follow during the first battle. Ray, loaded saves and challenges skip this.
- **Trinity:** After the last hit, the return from the kill room starts an 11.5 s reveal, then Mission Clear and Results. Next on Results starts `FinalDemo` in the same arena, followed by scenes 11, 30 and 8. The reveal also plays for Beck in EX time attack and at the end of Boss Rush, without `FinalDemo`.
- **Ray:** She uses her own finisher on every clear. It fades to white and goes straight to Results, without the reveal, Mission Clear or `FinalDemo`. Her first clear continues with scenes 24, 30 and 25.

## Scene format

`scene.bin` version 3 stores the original scene logic, not snapshots. The [exporter](../asset-importer/src/export/story_script.rs) compiles it and the [runtime](../src/story_script.h) plays it:

- the Kismet graph as steps: fades, delays, cameras, Matinee tracks, dialogue pages, sounds, music and variables
- each actor's `DemoActionTbl`, merged with its archetypes, which often hold the starting pose and direction
- props that appear, disappear or break, exported as level movers
- live screens, which show the cast through an extra camera
- eye and mouth animation keys

Color grading is baked into the room textures. Cast models and music are shared between scenes in `story/cast/` and `story/music/`.

AfterEv08 originally opens with PictureDemo03 and the staff roll in one movie. The port plays these first as scenes 11 and 30, so the scripted epilogue treats that movie as finished.

## Known differences

- Particle emitters in story rooms, such as the prison screens in AfterEv07, are static meshes.
- Room lighting and post-processing are approximate; the prison rooms are lighter than the original.
- Call switches poses at the end of the hub pan instead of crossfading.
- Picture movies are converted to timed frames, sounds and subtitles. ActionScript is not interpreted.
- Credits are larger for the Vita screen, with one backer per line. The full roll takes about 5.4 hours; the original takes 3.6.
- There are no separate campaign saves for Beck and Ray, and no per-player flags for scenes already seen.
