//! Stage-start overlay (MN9Game effectStart.effectStart: "Systems" / "Ready..." / "GO!") -> start-effect.bin
//! (export_start_effect.py).

use super::movie::{movie_of, play, stage_texture_quality, stem, texture_rgba, write_movie, Bitmap};
use super::Context;

/// MN9UIStartEffContent callbacks; must match src/start_effect.h.
const EVENTS: [(&str, u32); 5] = [
    ("'PlaySEChara'", 1),
    ("'PlayVoice'", 2),
    ("'PlaySEGo'", 4),
    ("FSCommand:EffectStart PlayerStart", 8),
    ("FSCommand:EffectStart End", 16),
];

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "effectStart.effectStart")?;
    let events = |text: &str| {
        EVENTS
            .iter()
            .filter(|(key, _)| text.contains(key))
            .map(|(_, bit)| bit)
            .sum()
    };
    let (frames, events) = play(&movie, &events, &|bits| bits & 16 != 0, 2000)?;
    let bytes = write_movie(movie.rate, &frames, &events, &mut |bitmap| {
        let Bitmap::Id(id) = bitmap else {
            return Err("unexpected named texture".into());
        };
        let image = movie.images.get(id).ok_or("missing bitmap")?;
        let name = format!("effectStart.{}", stem(&image.file));
        let rgba = texture_rgba(&package, &context.source.cooked, &name)?;
        Ok(stage_texture_quality(
            &rgba,
            image.width as f64,
            image.height as f64,
            context.quality,
        ))
    })?;
    context.write("start-effect.bin", &bytes)
}
