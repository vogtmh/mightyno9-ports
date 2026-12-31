//! Form selection tray (CokMain gaugePl.frameFace: portrait, winTransform panels, transform flash) -> formtray.bin
//! (export_form_tray.py). Ray's CokRay has the same timeline with her code icons -> dlc/ray/formtray.bin.

use super::message::premultiply;
use super::movie::{
    mat_mul, movie_of, py_max, py_min, stage_texture_quality, stem, texture_rgba, Bitmap, Instance,
    Quad, BLEND_ADD, STAGE_SCALE,
};
use super::Context;
use crate::swf::{Matrix, Movie, Timeline, NO_CX};
use crate::ue3::Package;

const FACE_FRAMES: usize = 85;
const VARIANTS: usize = 10;
const SLOTS: usize = 10;
/// panelTransform labels up / over / current.
const STATES: [usize; 3] = [0, 10, 30];
const ICONS: usize = 11;
/// Root placement; gaugePl rests at (0, 0) inside it.
const GAUGE_PL_ALL: Matrix = [1.0, 0.0, 0.0, 1.0, 176.0, 16.0];

/// The (depth, character) a timeline places under an instance name.
fn named(timeline: &Timeline, name: &str) -> Result<(u16, u16), String> {
    timeline
        .frames
        .iter()
        .flat_map(|frame| &frame.place)
        .find(|place| place.name.as_deref() == Some(name) && place.character.is_some())
        .map(|place| (place.depth, place.character.unwrap()))
        .ok_or_else(|| format!("no instance {name}"))
}

/// frameFace: the sprite some timeline places as "frameFace" (CokMain 190, CokRay 210).
fn frame_face_id(movie: &Movie) -> Result<u16, String> {
    movie
        .characters()
        .find_map(|(_, character)| match character {
            crate::swf::Character::Sprite(timeline) => named(timeline, "frameFace").ok(),
            _ => None,
        })
        .map(|(_, id)| id)
        .ok_or_else(|| "no frameFace".into())
}

/// Rebuilds a sprite's display list at a frame (gotoAndStop).
fn goto(movie: &Movie, inst: &mut Instance, frame: usize) -> Result<(), String> {
    inst.frame = -1;
    inst.items.clear();
    inst.stopped = false;
    let timeline = inst.timeline.clone();
    let mut sink = Vec::new();
    for _ in 0..=frame {
        inst.frame += 1;
        inst.apply_frame(
            movie,
            &timeline.frames[inst.frame as usize],
            true,
            &mut sink,
        )?;
    }
    inst.stopped = true;
    Ok(())
}

fn label(movie: &Movie, character: u16, name: &str) -> Result<usize, String> {
    super::absorb::label(&super::absorb::sprite(movie, character)?.clone(), name)
}

fn select(
    movie: &Movie,
    item: &mut super::movie::Item,
    character: u16,
    name: &str,
) -> Result<(), String> {
    let target = label(movie, character, name)?;
    let instance = item
        .instance
        .as_mut()
        .ok_or_else(|| format!("{name} is not a sprite"))?;
    goto(movie, instance, target)
}

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    export(context, &package, "CokMain", false, "formtray.bin")
}

/// CokRay keeps a single gauge identity throughout the tray animation: the equipped code's mark, or Ray's face in base form.
pub fn export(
    context: &Context,
    package: &Package,
    name: &str,
    ray_identity: bool,
    output: &str,
) -> Result<(), String> {
    let movie = movie_of(package, &format!("{name}.{name}"))?;
    let sprite = |character| super::absorb::sprite(&movie, character);
    let frame_face_timeline = sprite(frame_face_id(&movie)?)?;
    let (face_depth, face_id) = named(&frame_face_timeline, "facePl")?;
    let (mark_depth, mark_id) = named(&frame_face_timeline, "markPl")?;
    let (window_depth, window_id) = named(&frame_face_timeline, "winTransform")?;
    let window_timeline = sprite(window_id)?;
    let (_, back_id) = named(&window_timeline, "window")?;
    let (_, panel_id) = named(&window_timeline, "panelTransform01")?;
    let (_, icon_id) = named(&*sprite(panel_id)?, "iconTransform")?;
    let mut identity_sources = if ray_identity {
        let mut scratch = Instance::new_cropped(frame_face_timeline.clone());
        let neutral = frame_face_timeline
            .label("neutral")
            .ok_or("frameFace without neutral")?;
        goto(&movie, &mut scratch, neutral)?;
        let face = scratch
            .items
            .remove(&face_depth)
            .ok_or("neutral without facePl")?;
        let open = frame_face_timeline
            .label("transform01")
            .ok_or("frameFace without transform01")?;
        goto(&movie, &mut scratch, open - 1)?;
        let mark = scratch
            .items
            .remove(&mark_depth)
            .ok_or("open tray without markPl")?;
        Some((Some(face), Some(mark)))
    } else {
        None
    };
    let mut frame_face = Instance::new_cropped(frame_face_timeline);
    let mut sink = Vec::new();

    let mut frames: Vec<Vec<Quad>> = Vec::new();
    let mut track = Vec::new();
    let mut open_matrix: Option<Matrix> = None;
    for _ in 0..FACE_FRAMES {
        frame_face.stopped = false;
        frame_face.advance(&movie, &mut sink)?;
        let window = frame_face.items.remove(&window_depth);
        if let Some(window) = &window {
            if window.matrix[3] >= 0.999 && window.matrix[0] >= 0.99 && open_matrix.is_none() {
                open_matrix = Some(window.matrix);
            }
        }
        track.push(window.as_ref().map(|window| (window.matrix, window.cx)));
        for n in 1..=VARIANTS {
            // CokRay stops at No. 09 (her own face): its No. 10 repeats it
            let n = if label(&movie, face_id, &format!("facePlNo{n:02}")).is_ok() {
                n
            } else {
                n - 1
            };
            if let Some((face, mark)) = &mut identity_sources {
                let (depth, character, name, source, other) = if n <= 8 {
                    (
                        mark_depth,
                        mark_id,
                        format!("markNo{n:02}"),
                        mark,
                        face_depth,
                    )
                } else {
                    (
                        face_depth,
                        face_id,
                        format!("facePlNo{n:02}"),
                        face,
                        mark_depth,
                    )
                };
                let hidden = frame_face.items.remove(&other);
                // Keep the authored placement unless the timeline has hidden it.
                let borrow = !frame_face
                    .items
                    .get(&depth)
                    .is_some_and(|item| item.cx.mul[3] > 0.0 || item.cx.add[3] > 0.0);
                let old = if borrow {
                    frame_face.items.insert(depth, source.take().unwrap())
                } else {
                    None
                };
                select(
                    &movie,
                    frame_face.items.get_mut(&depth).unwrap(),
                    character,
                    &name,
                )?;
                let mut quads = Vec::new();
                frame_face.quads(&movie, &GAUGE_PL_ALL, &NO_CX, 1, &mut quads)?;
                if borrow {
                    *source = frame_face.items.remove(&depth);
                    if let Some(item) = old {
                        frame_face.items.insert(depth, item);
                    }
                }
                if let Some(item) = hidden {
                    frame_face.items.insert(other, item);
                }
                frames.push(quads);
                continue;
            }
            for (depth, character, name) in [
                (face_depth, face_id, format!("facePlNo{n:02}")),
                (mark_depth, mark_id, format!("markNo{n:02}")),
            ] {
                if let Some(item) = frame_face.items.get_mut(&depth) {
                    select(&movie, item, character, &name)?
                }
            }
            let mut quads = Vec::new();
            frame_face.quads(&movie, &GAUGE_PL_ALL, &NO_CX, 1, &mut quads)?;
            frames.push(quads);
        }

        if let Some(window) = window {
            frame_face.items.insert(window_depth, window);
        }
    }
    let open_matrix = open_matrix.ok_or("winTransform never opens")?;
    let base = mat_mul(
        &GAUGE_PL_ALL,
        &[1.0, 0.0, 0.0, 1.0, open_matrix[4], open_matrix[5]],
    );
    let placed = |name: &str| -> Result<Matrix, String> {
        window_timeline
            .frames
            .iter()
            .flat_map(|frame| &frame.place)
            .rfind(|place| place.name.as_deref() == Some(name))
            .ok_or_else(|| format!("winTransform has no {name}"))?
            .matrix
            .ok_or_else(|| format!("{name} without matrix"))
    };

    let mut back = Instance::new_cropped(sprite(back_id)?);
    back.advance(&movie, &mut sink)?;
    let mut quads = Vec::new();
    back.quads(
        &movie,
        &mat_mul(&base, &placed("window")?),
        &NO_CX,
        1,
        &mut quads,
    )?;
    frames.push(quads);
    let mut panel = Instance::new_cropped(sprite(panel_id)?);
    for slot in 1..=SLOTS {
        let matrix = mat_mul(&base, &placed(&format!("panelTransform{slot:02}"))?);
        for state in STATES {
            for icon in 0..ICONS {
                goto(&movie, &mut panel, state)?;
                let name = if icon > 0 {
                    format!("iconNo{icon}")
                } else {
                    "null".into()
                };
                let target =
                    label(&movie, icon_id, &name).or_else(|_| label(&movie, icon_id, "null"))?;
                let child = panel
                    .items
                    .values_mut()
                    .find(|item| item.character == Some(icon_id))
                    .and_then(|item| item.instance.as_mut())
                    .ok_or("panel without iconTransform")?;
                goto(&movie, child, target)?;
                let mut quads = Vec::new();
                panel.quads(&movie, &matrix, &NO_CX, 1, &mut quads)?;
                frames.push(quads);
            }
        }
    }

    let id = |quad: &Quad| match quad.bitmap {
        Bitmap::Id(id) => id,
        Bitmap::Name(_) => unreachable!("tray quads come from SWF bitmaps"),
    };
    let mut bitmaps: Vec<u32> = frames.iter().flatten().map(id).collect();
    bitmaps.sort_unstable();
    bitmaps.dedup();
    let mut records = Vec::new();
    let mut ranges = Vec::new();
    let mut count = 0u32;
    for frame in &frames {
        let first = count;
        for q in frame {
            let (mul, add) = (q.cx.mul, q.cx.add);
            if mul[3] <= 0.0 && py_max(add[3], 0.0) <= 0.0 {
                continue;
            }
            let [u0, v0, u1, v1] = q.crop.ok_or("uncropped tray quad")?;
            let info = &movie.images[&id(q)];
            let (iw, ih) = (info.width as f64, info.height as f64);
            let m = q.matrix;
            records.push(bitmaps.binary_search(&id(q)).unwrap() as u8);
            records.push(if q.blend == BLEND_ADD { 1 } else { 0 });
            records.extend([0, 0]);
            let (w, h) = (q.width, q.height);
            for (x, y) in [(0.0, 0.0), (w, 0.0), (w, h), (0.0, h)] {
                records.extend((((m[0] * x + m[2] * y + m[4]) * STAGE_SCALE) as f32).to_le_bytes());
                records.extend((((m[1] * x + m[3] * y + m[5]) * STAGE_SCALE) as f32).to_le_bytes());
            }
            for value in [
                u0 as f64 / iw,
                v0 as f64 / ih,
                u1 as f64 / iw,
                v1 as f64 / ih,
            ] {
                records.extend((value as f32).to_le_bytes());
            }
            for value in mul {
                records.extend((py_min(py_max(value, 0.0), 4.0) as f32).to_le_bytes());
            }
            for value in &add[..3] {
                records.extend((py_min(py_max(value / 255.0, 0.0), 1.0) as f32).to_le_bytes());
            }
            count += 1;
        }
        ranges.push((first, count - first));
    }

    let mut out = b"MN9Y".to_vec();
    for value in [1, bitmaps.len() as u32, frames.len() as u32, count] {
        out.extend(value.to_le_bytes());
    }
    out.extend(((base[4] * STAGE_SCALE) as f32).to_le_bytes());
    out.extend(((base[5] * STAGE_SCALE) as f32).to_le_bytes());
    for &bitmap in &bitmaps {
        let info = &movie.images[&bitmap];
        let rgba = texture_rgba(
            package,
            &context.source.cooked,
            &format!("{name}.{}", stem(&info.file)),
        )?;
        let image = premultiply(&stage_texture_quality(
            &rgba,
            info.width as f64,
            info.height as f64,
            context.quality,
        ));
        out.extend((image.width as u16).to_le_bytes());
        out.extend((image.height as u16).to_le_bytes());
        out.extend(&image.data);
    }
    for (first, length) in ranges {
        out.extend(first.to_le_bytes());
        out.extend(length.to_le_bytes());
    }
    out.extend(records);
    for window in track {
        match window {
            None => out.extend([0u8; 16]),
            Some((m, cx)) => {
                out.extend(1u32.to_le_bytes());
                for value in [m[0] / open_matrix[0], m[3] / open_matrix[3], cx.mul[3]] {
                    out.extend((value as f32).to_le_bytes());
                }
            }
        }
    }
    context.write(output, &out)
}
