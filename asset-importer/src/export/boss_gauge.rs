//! Boss health gauge (MN9Game CokMain.CokMain 'gaugeBossAll') -> bossgauge.bin for Bs10, Bs05 (stages/mib) and
//! Bs07 (stages/hiw) (export_boss_gauge.py --boss).

use super::absorb::{bitmap_id, collect, goto, label, sprite, DIGITS};
use super::boss_movies::BOSSES;
use super::message::{premultiply, write_textures, xform};
use super::movie::{
    mat_mul, movie_of, py_max, py_min, stage_texture_quality, stem, texture_rgba, Instance,
};
use super::Context;
use crate::image::Image;
use crate::swf::{Character, CxForm, Fill, Matrix, Movie, Place, IDENTITY, NO_CX};

const STRIPE_X0: f64 = -20.0;
const STRIPE_STEP: f64 = -12.0;
const WHITE: i64 = -1;

/// (texture key: bitmap id or WHITE, w, h, matrix, colour transform)
type PartQuad = (i64, f64, f64, Matrix, CxForm);

fn named_place<'m>(movie: &'m Movie, cid: u16, name: &str) -> Result<&'m Place, String> {
    let timeline = if cid == 0 {
        &movie.root
    } else {
        super::message::timeline_of(movie, cid)?
    };
    timeline
        .frames
        .iter()
        .flat_map(|frame| &frame.place)
        .find(|place| place.name.as_deref() == Some(name))
        .ok_or_else(|| format!("no {name} placement"))
}

fn sprite_at(movie: &Movie, cid: u16, frame: usize) -> Result<Instance, String> {
    let mut inst = Instance::new(sprite(movie, cid)?);
    inst.advance(movie, &mut Vec::new())?;
    goto(movie, &mut inst, frame)?;
    Ok(inst)
}

/// White-texture quads for a sprite made of solid-fill rectangles (the bar 232 -> shape 231).
fn solid_quads(movie: &Movie, cid: u16, matrix: &Matrix) -> Result<Vec<PartQuad>, String> {
    let mut out = Vec::new();
    for item in sprite_at(movie, cid, 0)?.items.values() {
        let character = item.character.ok_or("item without character")?;
        let shape = match movie.character(character as u32)? {
            Character::Shape(shape)
                if shape
                    .fills
                    .iter()
                    .all(|fill| matches!(fill, Fill::Solid(_))) =>
            {
                shape
            }
            _ => return Err(format!("char {character} is not a solid shape")),
        };
        let [x0, x1, y0, y1] = shape.bounds;
        let m = mat_mul(
            matrix,
            &mat_mul(&item.matrix, &[x1 - x0, 0.0, 0.0, y1 - y0, x0, y0]),
        );
        let Some(Fill::Solid(c)) = shape.fills.first() else {
            return Err(format!("char {character} has no fill"));
        };
        let cx = CxForm {
            mul: c.map(|v| v as f64 / 255.0),
            add: [0.0; 4],
        };
        out.push((WHITE, 1.0, 1.0, m, cx));
    }
    Ok(out)
}

fn clip_quads(
    movie: &Movie,
    cid: u16,
    matrix: &Matrix,
    frame: usize,
) -> Result<Vec<PartQuad>, String> {
    let mut out = Vec::new();
    collect(
        movie,
        &sprite_at(movie, cid, frame)?,
        matrix,
        &NO_CX,
        &mut out,
        None,
        &mut [None; DIGITS],
    )?;
    Ok(out
        .iter()
        .map(|q| (bitmap_id(q) as i64, q.width, q.height, q.matrix, q.cx))
        .collect())
}

fn item_at(inst: &Instance, depth: u16) -> Result<&super::movie::Item, String> {
    inst.items
        .get(&depth)
        .ok_or_else(|| format!("gaugeBossHp has nothing at depth {depth}"))
}

fn cx_pack(cx: &CxForm) -> Vec<u8> {
    let mut out = Vec::new();
    for value in cx.mul {
        out.extend((value as f32).to_le_bytes());
    }
    for value in &cx.add[..3] {
        out.extend(((value / 255.0) as f32).to_le_bytes());
    }
    out
}

fn export(context: &Context, movie: &Movie, boss: u32) -> Result<Vec<u8>, String> {
    let package = context.resolver.package("MN9Game")?;
    let character = |place: &Place| place.character.ok_or("placement without character");
    let all_char = character(named_place(movie, 0, "gaugeBossAll")?)?;
    let gauge = character(named_place(movie, all_char, "gaugeBoss")?)?;
    let first = &super::message::timeline_of(movie, gauge)?.frames[0].place;
    // {p.get('name') or p['depth']: p}: named placements by name, the rest by depth (last one wins).
    let by_name = |name: &str| {
        first
            .iter()
            .rfind(|p| p.name.as_deref() == Some(name))
            .ok_or_else(|| format!("gaugeBoss has no {name}"))
    };
    let by_depth = |depth: u16| {
        first
            .iter()
            .rfind(|p| p.name.as_deref().is_none_or(str::is_empty) && p.depth == depth)
            .ok_or_else(|| format!("gaugeBoss has nothing unnamed at depth {depth}"))
    };
    let (vital, hp, front) = (
        by_name("gaugeBossVital")?,
        by_name("gaugeBossHp")?,
        by_name("frameBoss")?,
    );
    let matrix = |place: &Place| place.matrix.ok_or("placement without matrix");
    let (vm, hm) = (matrix(vital)?, matrix(hp)?);
    if vm[4..] != hm[4..] {
        return Err("gaugeBossVital and gaugeBossHp are expected at the same place".into());
    }
    let back = by_depth(1)?;
    let front_tl = sprite(movie, character(front)?)?;
    let mut parts = vec![
        clip_quads(movie, character(back)?, &matrix(back)?, 0)?,
        clip_quads(
            movie,
            character(front)?,
            &matrix(front)?,
            label(&front_tl, &format!("bossNo{boss:02}"))? + 4,
        )?,
    ];

    // gaugeBossHp: the bar (depth 1), stripes, end piece (depth 197), cap (depth 199) per frame.
    let hp_tl = sprite(movie, character(hp)?)?;
    let mut inst = Instance::new(hp_tl.clone());
    let mut sink = Vec::new();
    inst.advance(movie, &mut sink)?;
    let item = item_at;
    let char_at = |inst: &Instance, depth: u16| -> Result<u16, String> {
        item(inst, depth)?
            .character
            .ok_or_else(|| format!("depth {depth} has no character"))
    };
    let (bar_char, end_char, cap_char) = (
        char_at(&inst, 1)?,
        char_at(&inst, 197)?,
        char_at(&inst, 199)?,
    );
    let stripe = inst
        .items
        .iter()
        .find(|(depth, _)| ![1, 197, 199].contains(*depth))
        .map(|(_, item)| item)
        .ok_or("gaugeBossHp has no stripes")?;
    let stripe_char = stripe.character.ok_or("stripe without character")?;
    let hp_cx = item(&inst, 1)?.cx;
    let stripe_cx = inst
        .items
        .values()
        .find(|item| item.character == Some(stripe_char))
        .unwrap()
        .cx;
    let (end_cx, end_matrix) = (item(&inst, 197)?.cx, item(&inst, 197)?.matrix);
    parts.push(solid_quads(movie, bar_char, &IDENTITY)?);
    parts.push(clip_quads(movie, stripe_char, &IDENTITY, 0)?);
    parts.push(clip_quads(movie, cap_char, &IDENTITY, 0)?);
    parts.push(clip_quads(movie, end_char, &end_matrix, 0)?);

    let mut frames = Vec::new();
    let mut widths = None;
    loop {
        let mut stripes: Vec<f64> = inst
            .items
            .values()
            .filter(|item| item.character == Some(stripe_char))
            .map(|item| item.matrix[4])
            .collect();
        stripes.sort_by(|a, b| b.partial_cmp(a).unwrap());
        for (k, x) in stripes.iter().enumerate() {
            if (x - (STRIPE_X0 + STRIPE_STEP * k as f64)).abs() > 1e-3 {
                return Err(format!("frame {}: stripe {k} at {x}", inst.frame));
            }
        }
        let bar = inst.items.get(&1);
        let cap = inst.items.get(&199);
        let flags = bar.map_or(0, |_| 1)
            | cap.map_or(0, |_| 2)
            | if inst.items.contains_key(&197) { 4 } else { 0 };
        frames.push((
            bar.map_or(0.0, |bar| bar.matrix[0]),
            cap.map_or(0.0, |cap| cap.matrix[4]),
            cap.map_or(0.0, |cap| cap.matrix[0]),
            stripes.len() as u32,
            flags as u32,
        ));
        if widths.is_none() {
            // UpdateGaugeBoss: hpMaxWidth = gaugeBossHp._width of the full bar.
            let mut out = Vec::new();
            collect(
                movie,
                &inst,
                &IDENTITY,
                &NO_CX,
                &mut out,
                None,
                &mut [None; DIGITS],
            )?;
            let xs: Vec<f64> = out
                .iter()
                .flat_map(|q| {
                    let (m, w, h) = (q.matrix, q.width, q.height);
                    [(0.0, 0.0), (w, 0.0), (w, h), (0.0, h)]
                        .map(|(x, y)| m[0] * x + m[2] * y + m[4])
                })
                .collect();
            let bar_shape = super::message::timeline_of(movie, bar_char)?.frames[0].place[0]
                .character
                .ok_or("bar without shape")?;
            let Character::Shape(shape) = movie.character(bar_shape as u32)? else {
                return Err("bar is not a shape".into());
            };
            let [x0, x1, _, _] = shape.bounds;
            let max = xs.iter().copied().reduce(py_max).ok_or("empty hp bar")?;
            let min = xs.iter().copied().reduce(py_min).ok_or("empty hp bar")?;
            widths = Some((py_max(max, x1) - py_min(min, x0), x1 - x0));
        }
        if (inst.frame + 1) as usize >= hp_tl.frames.len() {
            break;
        }
        inst.advance(movie, &mut sink)?;
    }
    let (hp_max_width, bar_width) = widths.unwrap();

    let vital_char = character(vital)?;
    let vital_frames = sprite(movie, vital_char)?.frames.len();
    let mut vital_cx = Vec::new();
    for f in 0..vital_frames {
        let v = sprite_at(movie, vital_char, f)?;
        vital_cx.push(v.items.get(&1).ok_or("gaugeBossVital has no bar")?.cx);
    }

    let mut bitmaps: Vec<i64> = parts
        .iter()
        .flatten()
        .map(|q| q.0)
        .filter(|&key| key != WHITE)
        .collect();
    bitmaps.sort_unstable();
    bitmaps.dedup();
    let mut images = Vec::new();
    for &bitmap in &bitmaps {
        let info = &movie.images[&(bitmap as u32)];
        // The Ray stage's frame holds dummies that texture_bs20_cokmain_SF (Ray DLC) replaces by name.
        let rgba = match stem(&info.file) {
            dummy @ ("faceBossDummy" | "numberDummy") => {
                let name = format!("texture_bs{boss}_cokmain");
                texture_rgba(
                    &*context.resolver.package(&format!("{name}_SF"))?,
                    &context.source.cooked,
                    &format!("{name}.{}{boss}", dummy.trim_end_matches("Dummy")),
                )?
            }
            file => texture_rgba(&package, &context.source.cooked, &format!("CokMain.{file}"))?,
        };
        images.push(premultiply(&stage_texture_quality(
            &rgba,
            info.width as f64,
            info.height as f64,
            context.quality,
        )));
    }
    images.push(Image::from_rgba(8, 4, vec![255; 8 * 4 * 4]));
    let index = |key: i64| {
        if key == WHITE {
            bitmaps.len() as i32
        } else {
            bitmaps.binary_search(&key).unwrap() as i32
        }
    };

    let mut out = b"MN9B".to_vec();
    out.extend(1u32.to_le_bytes());
    out.extend((images.len() as u32).to_le_bytes());
    out.extend((movie.rate as f32).to_le_bytes());
    for value in [parts.len(), vital_cx.len(), frames.len()] {
        out.extend((value as u32).to_le_bytes());
    }
    for value in [vm[4], vm[5], hp_max_width, bar_width] {
        out.extend((value as f32).to_le_bytes());
    }
    write_textures(&mut out, &images);
    for part in &parts {
        out.extend((part.len() as u32).to_le_bytes());
        for (key, w, h, m, cx) in part {
            out.extend(index(*key).to_le_bytes());
            out.extend((*w as f32).to_le_bytes());
            out.extend((*h as f32).to_le_bytes());
            out.extend(xform(m, cx));
        }
    }
    for cx in &vital_cx {
        out.extend(cx_pack(cx));
    }
    out.extend(cx_pack(&hp_cx));
    out.extend(cx_pack(&stripe_cx));
    out.extend(cx_pack(&end_cx));
    for (bar, cap_x, cap_scale, stripes, flags) in frames {
        for value in [bar, cap_x, cap_scale] {
            out.extend((value as f32).to_le_bytes());
        }
        out.extend(stripes.to_le_bytes());
        out.extend(flags.to_le_bytes());
    }
    Ok(out)
}

/// The Ray stage's gauge.
pub const RAY_OUTPUT: &str = "stages/ray/bossgauge.bin";
pub const FACTORY19_OUTPUT: &str = "stages/factory/bossgauge19.bin";
/// The Robot Factory's mid boss Bs18 ("CDN. 502-D").
pub const FACTORY18_OUTPUT: &str = "stages/factory/bossgauge18.bin";

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "CokMain.CokMain")?;
    for (boss, _, folder) in BOSSES {
        context.write(
            &format!("{folder}bossgauge.bin"),
            &export(context, &movie, boss)?,
        )?;
    }
    // The Robot Factory's Bs19 and Bs12's management system (BossNo EBN_19): its gauge once the guardian breaks down.
    context.write(FACTORY19_OUTPUT, &export(context, &movie, 19)?)?;
    context.write(FACTORY18_OUTPUT, &export(context, &movie, 18)?)?;
    // The Ray stage's boss Bs20 (BossNo EBN_20), with the Ray DLC only.
    match super::players::ray_context(context)? {
        Some(ray) => ray.write(RAY_OUTPUT, &export(&ray, &movie, 20)?)?,
        None => {
            let _ = std::fs::remove_file(context.out.join(RAY_OUTPUT));
        }
    }
    Ok(())
}
