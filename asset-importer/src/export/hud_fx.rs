//! Health gauge damage animations (MN9Game CokMain.CokMain) -> hudfx.bin, plus CokScore's score frame and
//! digit strip -> ui/score-frame.png, ui/score-digits.png (export_hud_fx.py with --ui).

use super::absorb::{bitmap_id, collect, goto, label, sprite, DIGITS};
use super::message::{premultiply, write_textures, xform};
use super::movie::{movie_of, stage_texture_quality, stem, texture_rgba, Instance};
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{Character, Fill, Movie, Timeline, NO_CX};
use crate::ue3::Package;

/// First sprite (definition order) that satisfies `test`.
fn find_sprite(movie: &Movie, test: impl Fn(&Timeline) -> bool) -> Option<&Timeline> {
    movie
        .characters()
        .find_map(|(_, character)| match character {
            Character::Sprite(timeline) if test(timeline) => Some(&**timeline),
            _ => None,
        })
}

fn places_named(timeline: &Timeline, name: &str) -> bool {
    timeline
        .frames
        .iter()
        .flat_map(|frame| &frame.place)
        .any(|place| place.name.as_deref() == Some(name))
}

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "CokMain.CokMain")?;

    let gauge = find_sprite(&movie, |timeline| places_named(timeline, "gaugePlEffXel"))
        .ok_or("no gaugePlEffXel clip")?;
    let place = gauge
        .frames
        .iter()
        .flat_map(|frame| &frame.place)
        .find(|place| place.name.as_deref() == Some("gaugePlEffXel"))
        .unwrap();
    let m = place.matrix.ok_or("gaugePlEffXel without matrix")?;
    let flip = [m[0], m[1], m[2], m[3], 0.0, 0.0];
    let scatter = sprite(
        &movie,
        place.character.ok_or("gaugePlEffXel without character")?,
    )?;
    let mut sink = Vec::new();
    let mut inst = Instance::new(scatter.clone());
    inst.advance(&movie, &mut sink)?;
    goto(&movie, &mut inst, label(&scatter, "effXelScatter")?)?;
    let mut frames = Vec::new();
    loop {
        let mut out = Vec::new();
        collect(
            &movie,
            &inst,
            &flip,
            &NO_CX,
            &mut out,
            None,
            &mut [None; DIGITS],
        )?;
        frames.push(out);
        if inst.stopped || (inst.frame + 1) as usize >= scatter.frames.len() {
            break;
        }
        inst.advance(&movie, &mut sink)?;
    }

    let hud = find_sprite(&movie, |timeline| timeline.label("gaugePlShake").is_some())
        .ok_or("no gaugePlShake clip")?;
    let mut matrices = Vec::with_capacity(hud.frames.len());
    let mut current = None;
    for frame in &hud.frames {
        for place in &frame.place {
            if place.depth == 1 && place.matrix.is_some() {
                current = place.matrix;
            }
        }
        matrices.push(current);
    }
    let rest =
        matrices[label(hud, "gaugePlFrameOut")? - 1].ok_or("gaugePl has no resting matrix")?;
    let mut shake = Vec::new();
    let start = label(hud, "gaugePlShake")?;
    for (frame, m) in hud.frames.iter().zip(&matrices).skip(start) {
        let m = m.ok_or("gaugePl has no matrix")?;
        shake.push((m[4] - rest[4], m[5] - rest[5]));
        if frame
            .actions
            .iter()
            .flatten()
            .any(|action| action.contains("stop"))
        {
            break;
        }
    }

    let mut bitmaps: Vec<u32> = frames.iter().flatten().map(bitmap_id).collect();
    bitmaps.sort_unstable();
    bitmaps.dedup();
    let mut images = Vec::new();
    for &bitmap in &bitmaps {
        let info = movie
            .images
            .get(&bitmap)
            .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
        let rgba = texture_rgba(
            &package,
            &context.source.cooked,
            &format!("CokMain.{}", stem(&info.file)),
        )?;
        images.push(premultiply(&stage_texture_quality(
            &rgba,
            info.width as f64,
            info.height as f64,
            context.quality,
        )));
    }

    let mut ranges = Vec::new();
    let mut quads = Vec::new();
    let mut count = 0u32;
    for frame in &frames {
        ranges.push((count, frame.len() as u32));
        for q in frame {
            let index = bitmaps.binary_search(&bitmap_id(q)).unwrap() as i32;
            quads.extend(index.to_le_bytes());
            quads.extend((q.width as f32).to_le_bytes());
            quads.extend((q.height as f32).to_le_bytes());
            quads.extend(xform(&q.matrix, &q.cx));
            count += 1;
        }
    }
    let mut out = b"MN9K".to_vec();
    for value in [
        1,
        images.len() as u32,
        frames.len() as u32,
        count,
        shake.len() as u32,
    ] {
        out.extend(value.to_le_bytes());
    }
    out.extend((movie.rate as f32).to_le_bytes());
    write_textures(&mut out, &images);
    for (first, length) in ranges {
        out.extend(first.to_le_bytes());
        out.extend(length.to_le_bytes());
    }
    out.extend(quads);
    for (x, y) in shake {
        out.extend((x as f32).to_le_bytes());
        out.extend((y as f32).to_le_bytes());
    }
    context.write("hudfx.bin", &out)?;
    export_score(context, &package)
}

/// CokScore.CokScore: winScore's frame bitmap and scoreCount's num0..num9 digit bitmaps (straight alpha).
fn export_score(context: &Context, package: &Package) -> Result<(), String> {
    let movie = movie_of(package, "CokScore.CokScore")?;
    let bitmap = |sprite_char: u16| -> Result<u32, String> {
        let timeline = sprite(&movie, sprite_char)?;
        let shape_char = timeline.frames[0].place[0]
            .character
            .ok_or("score clip without shape")?;
        let Character::Shape(shape) = movie.character(shape_char as u32)? else {
            return Err(format!("character {shape_char} is not a shape"));
        };
        shape
            .fills
            .iter()
            .find_map(|fill| match fill {
                Fill::Bitmap { bitmap, .. } if movie.images.contains_key(&(*bitmap as u32)) => {
                    Some(*bitmap as u32)
                }
                _ => None,
            })
            .ok_or_else(|| format!("shape {shape_char} has no bitmap"))
    };
    let image = |id: u32| -> Result<Image, String> {
        let info = &movie.images[&id];
        texture_rgba(
            package,
            &context.source.cooked,
            &format!("CokScore.{}", stem(&info.file)),
        )
    };
    let score = find_sprite(&movie, |timeline| places_named(timeline, "winScore"))
        .ok_or("no winScore clip")?;
    let place = |name: &str| {
        score
            .frames
            .iter()
            .flat_map(|frame| &frame.place)
            .rfind(|place| place.name.as_deref() == Some(name))
            .and_then(|place| place.character)
            .ok_or_else(|| format!("score clip without {name}"))
    };
    context.write(
        "ui/score-frame.png",
        &image(bitmap(place("winScore")?)?)?.png()?,
    )?;
    let digits = sprite(&movie, place("scoreCount01")?)?;
    let cell = 64 * context.quality.raster_scale() as usize;
    let mut strip = Image::new(cell * 10, cell, 4);
    for n in 0..10 {
        let frame = &digits.frames[label(&digits, &format!("num{n}"))?];
        let sprite_char = frame
            .place
            .iter()
            .find_map(|place| place.character)
            .ok_or("digit frame places nothing")?;
        let digit = image(bitmap(sprite_char)?)?.resize(cell, cell, Filter::Bicubic);
        strip.paste(&digit, cell as i64 * n, 0);
    }
    context.write("ui/score-digits.png", &strip.png()?)
}
