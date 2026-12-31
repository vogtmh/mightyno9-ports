use super::story_script::{self, Shared};
use super::Context;

pub const OUTPUTS: &[&str] = &[
    "story/01/scene.bin", "story/01/audio.bin",
    "story/02/scene.bin", "story/02/audio.bin", "story/02/level.bin",
    "story/03/scene.bin", "story/03/audio.bin", "story/03/level.bin",
    "story/04/scene.bin", "story/04/audio.bin", "story/04/level.bin",
    "story/05/scene.bin", "story/05/audio.bin", "story/05/level.bin",
    "story/06/scene.bin", "story/06/audio.bin", "story/06/level.bin",
    "story/07/scene.bin", "story/07/audio.bin", "story/07/level.bin",
    "story/08/scene.bin", "story/08/audio.bin", "story/08/level.bin",
    "story/09/scene.bin", "story/09/audio.bin", "story/09/level.bin",
    "story/cast/npc01.bin", "story/cast/npc02.bin", "story/cast/npc03.bin", "story/cast/npc04.bin",
    "story/cast/npc05.bin", "story/cast/pl02.bin", "story/cast/spw09.bin",
    "story/music/cue_bgm_menu.bin", "story/music/cue_bgm_dm1.bin", "story/music/cue_bgm_dm2.bin",
    "story/music/cue_bgm_epilogue.bin", "story/music/cue_bgm_staffroll.bin",
];

pub fn run(ctx: &Context) -> Result<(), String> {
    let mut shared = Shared::default();
    let mut files = Vec::new();
    // AfterEv01 plays in the native laboratory.bin (the lab job's room with its live remote feed).
    files.extend(story_script::export_scene(ctx, 1, "AfterEv01_Persistent00", "AfterEvent01", Some("laboratory.bin"), &mut shared)?);
    for event in 2..=8 {
        let persistent = format!("AfterEv{event:02}_Persistent00");
        files.extend(story_script::export_scene(ctx, event, &persistent, &format!("AfterEvent{event:02}"), None, &mut shared)?);
        ctx.step(event as f32 / 10.0);
    }
    files.extend(story_script::export_scene(ctx, 9, "SelectEv01_Persistent00", "SelectEvent01", None, &mut shared)?);
    files.extend(story_script::write_casts(ctx, &shared)?);
    for file in files {
        if !OUTPUTS.contains(&file.as_str()) {
            return Err(format!("campaign OUTPUTS lacks {file}"));
        }
    }
    Ok(())
}
