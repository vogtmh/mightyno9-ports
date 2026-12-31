//! CokSpw01's foot-level charge gauge, indexed by charge level and progress.

use super::absorb::{goto, label, sprite};
use super::movie::{
    movie_of, stage_texture_quality, stem, texture_rgba, write_movie, Bitmap, Instance,
};
use super::Context;
use crate::swf::{IDENTITY, NO_CX};

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "CokSpw01.CokSpw01")?;
    let place = movie.root.frames[0]
        .place
        .iter()
        .find(|place| place.name.as_deref() == Some("gaugeAll"))
        .ok_or("CokSpw01 has no gaugeAll")?;
    let timeline = sprite(&movie, place.character.ok_or("gaugeAll without character")?)?;
    let mut frames = Vec::new();
    let mut sink = Vec::new();
    for level in 1..=5 {
        let start = label(
            &timeline,
            &if level == 5 {
                "overheat".into()
            } else {
                format!("Lv{}", level - 1)
            },
        )?;
        for phase in 0..if level == 5 { 1 } else { 60 } {
            let mut gauge = Instance::new(timeline.clone());
            goto(&movie, &mut gauge, start)?;
            // Normal charge intervals are 2, 2 and 4 seconds; retain the level-up flash.
            let ticks = if level < 4 {
                phase * if level == 3 { 4 } else { 2 }
            } else {
                phase
            };
            for _ in 0..if level == 5 {
                timeline.frames.len() - start - 1
            } else {
                ticks
            } {
                gauge.advance(&movie, &mut sink)?;
            }
            if level <= 4 {
                let name = format!("gaugeColor_ani{}", level.min(3));
                let child = gauge
                    .items
                    .values_mut()
                    .find(|item| item.name.as_deref() == Some(&name))
                    .and_then(|item| item.instance.as_mut())
                    .ok_or_else(|| format!("gaugeAll has no {name}"))?;
                let mut progress = Instance::new(child.timeline.clone());
                // Lv3 retains the previous progress clip at full charge.
                let frame = if level == 4 {
                    child.timeline.frames.len() - 1
                } else {
                    phase.saturating_sub(1)
                };
                goto(&movie, &mut progress, frame)?;
                *child = progress;
            }
            let mut quads = Vec::new();
            gauge.quads(&movie, &IDENTITY, &NO_CX, 1, &mut quads)?;
            if quads.is_empty() {
                return Err(format!("CokSpw01 level {level} phase {phase} is empty"));
            }
            frames.push(quads);
        }
    }
    let bytes = write_movie(movie.rate, &frames, &vec![0; frames.len()], &mut |bitmap| {
        let Bitmap::Id(id) = bitmap else {
            return Err("unexpected named Pyro texture".into());
        };
        let info = movie.images.get(id).ok_or("missing Pyro bitmap")?;
        let rgba = texture_rgba(
            &package,
            &context.source.cooked,
            &format!("CokSpw01.{}", stem(&info.file)),
        )?;
        Ok(stage_texture_quality(
            &rgba,
            info.width as f64,
            info.height as f64,
            context.quality,
        ))
    })?;
    context.write("pyrocharge.bin", &bytes)
}
