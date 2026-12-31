//! The optional Retro Hero DLC (DLC/RetroHero): Beck's 8-bit standard form for gameplay and cinematics plus his
//! retro sounds (RetroBeck_Archetype). Without the DLC the job writes nothing and removes older output, so the game
//! stops offering the look.

use std::fs;

use super::{audio, character, lab, Context, Dlc};

pub const BECK: &str = "dlc/retrohero/beck.bin";
pub const LAB_BECK: &str = "dlc/retrohero/lab-beck.bin";
pub const AUDIO: &str = "dlc/retrohero/audio.bin";
pub const OUTPUTS: [&str; 3] = [BECK, LAB_BECK, AUDIO];

pub fn run(ctx: &Context) -> Result<(), String> {
    if !ctx
        .source
        .dlc
        .iter()
        .any(|(kind, _)| *kind == Dlc::RetroHero)
    {
        for output in OUTPUTS {
            let path = ctx.out.join(output);
            if path.exists() {
                fs::remove_file(&path).map_err(|error| format!("{}: {error}", path.display()))?;
            }
        }
        // Only succeeds for folders left empty.
        let _ = fs::remove_dir(ctx.out.join("dlc/retrohero"));
        let _ = fs::remove_dir(ctx.out.join("dlc"));
        return Ok(());
    }
    character::run_retro(ctx, BECK)?;
    lab::run_retro_beck(ctx, LAB_BECK)?;
    audio::run_retro(ctx, AUDIO)
}
