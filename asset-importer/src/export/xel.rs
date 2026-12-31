//! Xel buff icons (MN9Game CokMain buff01..05 clips) -> xel.bin (export_xel.py).

use super::movie::{movie_of, stage_texture_quality, stem, texture_rgba, write_movie, Bitmap, Instance};
use super::Context;
use crate::swf::{Character, IDENTITY, NO_CX};

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "CokMain.CokMain")?;
    let icon = movie
        .characters()
        .find_map(|(_, character)| match character {
            Character::Sprite(timeline) if timeline.label("buff01Open").is_some() => Some(timeline),
            _ => None,
        })
        .ok_or("no buff icon clip")?;
    let mut frames = Vec::new();
    let mut sink = Vec::new();
    for kind in 1..=5 {
        let start = icon
            .label(&format!("buff0{kind}Open"))
            .ok_or_else(|| format!("no buff0{kind}Open label"))?;
        let place = icon.frames[start]
            .place
            .iter()
            .find(|place| place.name.as_deref() == Some("buff01"))
            .ok_or("no buff01 clip")?;
        let timeline =
            super::absorb::sprite(&movie, place.character.ok_or("buff01 without character")?)?;
        if timeline.frames.len() != if kind <= 3 { 600 } else { 1 } {
            return Err(format!(
                "buff0{kind}: unexpected {} frames",
                timeline.frames.len()
            ));
        }
        let mut instance = Instance::new(timeline.clone());
        for _ in 0..timeline.frames.len() {
            instance.advance(&movie, &mut sink)?;
            let mut quads = Vec::new();
            instance.quads(&movie, &IDENTITY, &NO_CX, 1, &mut quads)?;
            if quads.is_empty() {
                return Err(format!("buff0{kind}: empty frame"));
            }
            frames.push(quads);
        }
    }
    if frames.len() != 1802 {
        return Err(format!("expected 1802 frames, got {}", frames.len()));
    }
    let events = vec![0; frames.len()];
    let bytes = write_movie(movie.rate, &frames, &events, &mut |bitmap| {
        let Bitmap::Id(id) = bitmap else {
            return Err("unexpected named texture".into());
        };
        let info = movie.images.get(id).ok_or("missing bitmap")?;
        let rgba = texture_rgba(
            &package,
            &context.source.cooked,
            &format!("CokMain.{}", stem(&info.file)),
        )?;
        Ok(stage_texture_quality(&rgba, info.width as f64, info.height as f64, context.quality))
    })?;
    context.write("xel.bin", &bytes)
}
