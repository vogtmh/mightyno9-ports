//! Help pop-ups (MN9Game CokInfo.CokInfo) -> helpinfo.bin (export_helpinfo.py).

use std::collections::HashMap;

use super::message::{
    bitmaps, font_records, single_bitmap, timeline_of, track, write_textures, xform, Textures,
};
use super::movie::{mat_mul, movie_of, py_round, STAGE_OFFSET_Y, STAGE_SCALE};
use super::Context;
use crate::draw;
use crate::image::{Filter, Image};
use crate::swf::{Character, Matrix, Movie, IDENTITY, NO_CX};

/// RichTextGamepadMCNameArray as the AS2 initArray builds it (index = gamepad id).
const GAMEPAD: [&str; 31] = [
    "DpadNeutral",
    "Dpad_left",
    "Dpad_right",
    "Dpad_LeftRight",
    "Dpad_up",
    "Dpad_down",
    "Dpad_UpDown",
    "A",
    "B",
    "X",
    "Y",
    "LB",
    "LT",
    "RB",
    "RT",
    "START",
    "BACK",
    "LS",
    "LSB",
    "LS_left",
    "LS_right",
    "LS_LeftRight",
    "LS_up",
    "LS_down",
    "LS_UpDown",
    "RS",
    "RSB",
    "RS_left",
    "RS_right",
    "RS_up",
    "RS_down",
];
/// PlayStation symbol colours on the dark button face.
const VITA_BUTTONS: [(&str, [u8; 3]); 3] = [
    ("cross", [124, 178, 232]),
    ("circle", [255, 102, 102]),
    ("square", [227, 155, 203]),
];
const INFO: &str = "info";
const TEXT_CLIP: &str = "text";
const BAND_DEPTH: u16 = 1;
const TEXT_DEPTH: u16 = 5;
const LABELS: [(&str, usize); 2] = [("open", 0), ("close", 10)];
const CLOSE_FRAME: usize = 10;
const FRAMES: usize = 20;
/// CokInfo Init(): DefaultHeight when unset.
const DEFAULT_HEIGHT: f64 = 64.0;
/// Supersampling of the drawn symbols.
const SS: usize = 4;

/// gamepad_A's outer ring and glow, its face filled with the ring's dark gap colour, and a PlayStation symbol.
fn vita_button(base: &Image, symbol: &str, colour: [u8; 3]) -> Image {
    let base = base.to_rgba();
    let (w, h) = (base.width, base.height);
    // Centre and radius inside the white ring (measured on CokInfo_I4B).
    let (cx, cy, face) = (32.0f64, 31.0f64, 18.5f64);
    let distance = |x: usize, y: usize| (x as f64 - cx).powi(2) + (y as f64 - cy).powi(2);
    let mut img = base.clone();
    for y in 0..h {
        for x in 0..w {
            if distance(x, y) <= face * face {
                let at = (y * w + x) * 4;
                img.data[at..at + 4].copy_from_slice(&[38, 38, 38, 255]);
            }
        }
    }
    let mut big = Image::new(w * SS, h * SS, 4);
    for y in 0..h * SS {
        for x in 0..w * SS {
            let from = ((y / SS) * w + x / SS) * 4;
            let to = (y * w * SS + x) * 4;
            big.data[to..to + 4].copy_from_slice(&img.data[from..from + 4]);
        }
    }
    let ink = [colour[0], colour[1], colour[2], 255];
    let ss = SS as f64;
    let (c0, c1) = (cx * ss + ss / 2.0, cy * ss + ss / 2.0);
    let r = 8.5 * ss;
    let width = py_round(3.2 * ss) as i32;
    match symbol {
        "cross" => {
            for (dx, dy) in [(r, r), (r, -r)] {
                draw::wide_line(
                    &mut big,
                    (c0 - dx) as i32,
                    (c1 - dy) as i32,
                    (c0 + dx) as i32,
                    (c1 + dy) as i32,
                    &ink,
                    width,
                );
            }
        }
        "circle" => draw::ellipse_outline(
            &mut big,
            (c0 - r) as i32,
            (c1 - r) as i32,
            (c0 + r) as i32,
            (c1 + r) as i32,
            &ink,
            width,
        ),
        _ => {
            let s = r * 0.9;
            draw::rectangle_outline(
                &mut big,
                (c0 - s) as i32,
                (c1 - s) as i32,
                (c0 + s) as i32,
                (c1 + s) as i32,
                &ink,
                width,
            );
        }
    }
    let mut out = big.resize(w, h, Filter::Lanczos);
    // Keep the original's untouched pixels (glow) exact outside the redrawn face.
    for y in 0..h {
        for x in 0..w {
            if distance(x, y) > (face + 1.0) * (face + 1.0) {
                let at = (y * w + x) * 4;
                out.data[at..at + 4].copy_from_slice(&base.data[at..at + 4]);
            }
        }
    }
    out
}

/// A stage-pixel matrix inside the 'info' clip, in view pixels.
fn view(m: &Matrix) -> Matrix {
    [
        m[0],
        m[1],
        m[2],
        m[3],
        m[4] * STAGE_SCALE,
        m[5] * STAGE_SCALE,
    ]
}

/// Bitmaps at their own size (they are drawn at half size), not the message exporter's view-size copies.
fn bitmap_texture(
    textures: &mut Textures,
    images: &mut HashMap<u32, Image>,
    bitmap: u32,
) -> Result<usize, String> {
    if let std::collections::hash_map::Entry::Vacant(slot) = images.entry(bitmap) {
        let image = textures.source(bitmap)?;
        let index = textures.add_image(&image);
        textures.index.insert(bitmap, index);
        slot.insert(image);
    }
    Ok(textures.index[&bitmap])
}

fn first_place_char(movie: &Movie, sprite: u16) -> Result<u16, String> {
    timeline_of(movie, sprite)?
        .frames
        .first()
        .and_then(|frame| frame.place.first())
        .and_then(|place| place.character)
        .ok_or_else(|| format!("sprite {sprite} places nothing on its first frame"))
}

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "CokInfo.CokInfo")?;
    let mut textures = Textures::new(&package, &context.source.cooked, &movie, "CokInfo.");
    textures.quality = context.quality;
    let mut images: HashMap<u32, Image> = HashMap::new();

    let root = movie.root.frames[0]
        .place
        .iter()
        .find(|place| place.name.as_deref() == Some(INFO))
        .ok_or("root instance info not found")?;
    let root_matrix = root.matrix.ok_or("info without matrix")?;
    let info = timeline_of(&movie, root.character.ok_or("info without character")?)?;
    let labels_match = info.labels.len() == LABELS.len()
        && LABELS
            .iter()
            .all(|(name, frame)| info.label(name) == Some(*frame));
    if !labels_match || info.frames.len() != FRAMES {
        return Err(format!(
            "info: unexpected timeline {:?} / {} frames",
            info.labels,
            info.frames.len()
        ));
    }
    let (text_frame, text_place) = info
        .frames
        .iter()
        .enumerate()
        .find_map(|(k, frame)| {
            frame
                .place
                .iter()
                .find(|place| place.name.as_deref() == Some(TEXT_CLIP))
                .map(|place| (k, place))
        })
        .ok_or("info: no text clip")?;
    if text_place.depth != TEXT_DEPTH || text_frame != CLOSE_FRAME - 1 {
        return Err(format!(
            "info: text clip at frame {text_frame}, depth {}",
            text_place.depth
        ));
    }
    let rich = timeline_of(
        &movie,
        movie.export("RichText").ok_or("RichText not exported")?,
    )?;
    let field_place = rich.frames[0]
        .place
        .iter()
        .find(|place| place.name.as_deref() == Some("text"))
        .ok_or("RichText has no text field")?;
    let Character::Text(field) = movie.character(
        field_place
            .character
            .ok_or("text field without character")? as u32,
    )?
    else {
        return Err("RichText.text is not a text field".into());
    };
    let [x0, x1, y0, _] = field.bounds;
    let field_matrix = field_place.matrix.ok_or("text field without matrix")?;
    // Flash insets text 2 px inside the field.
    let glyph = (field_matrix[4] + x0 + 2.0, field_matrix[5] + y0 + 2.0);
    // The clip's _width: just its text field.
    let text_width = x1 - x0;
    let align: u32 = match field.align {
        Some(0) => 0,
        Some(2) => 1,
        Some(1) => 2,
        other => return Err(format!("unsupported text align {other:?}")),
    };
    let field_height = field.height.ok_or("text field without height")?;

    // The band: its clip's transform per frame, its bitmap fills.
    let frames = track(info, BAND_DEPTH, FRAMES);
    let band = frames[0].0.ok_or("info has no band")?;
    let mut parts = Vec::new();
    for (bitmap, fill) in bitmaps(&movie, band, &IDENTITY)? {
        parts.push((
            bitmap_texture(&mut textures, &mut images, bitmap)? as i32,
            bitmap,
            fill,
        ));
    }
    let s: Matrix = [STAGE_SCALE, 0.0, 0.0, STAGE_SCALE, 0.0, 0.0];

    // (texture, clip width, bitmap w, h, fill)
    let mut icons: Vec<(i32, f64, f64, f64, Matrix)> = Vec::new();
    for name in GAMEPAD {
        // gamepad_RS_left/right/up/down are named but not in the movie.
        let Some(sprite) = movie.export(&format!("gamepad_{name}")) else {
            icons.push((-1, 0.0, 0.0, 0.0, IDENTITY));
            continue;
        };
        let character = first_place_char(&movie, sprite)?;
        let Character::Shape(shape) = movie.character(character as u32)? else {
            return Err(format!("gamepad_{name} does not place a shape"));
        };
        let (bitmap, fill) = single_bitmap(&movie, character)?;
        let image = textures.image_info(bitmap)?;
        let (bw, bh) = (image.width as f64, image.height as f64);
        icons.push((
            bitmap_texture(&mut textures, &mut images, bitmap)? as i32,
            shape.bounds[1] - shape.bounds[0],
            bw,
            bh,
            fill,
        ));
    }
    let a = GAMEPAD.iter().position(|name| *name == "A").unwrap();
    let (_, a_width, a_w, a_h, a_fill) = icons[a];
    let a_sprite = movie.export("gamepad_A").ok_or("gamepad_A not exported")?;
    let (a_bitmap, _) = single_bitmap(&movie, first_place_char(&movie, a_sprite)?)?;
    for (symbol, colour) in VITA_BUTTONS {
        let button = vita_button(&images[&a_bitmap], symbol, colour);
        icons.push((
            textures.add_image(&button) as i32,
            a_width,
            a_w,
            a_h,
            a_fill,
        ));
    }

    let font = font_records(context, &[field_height], &mut textures)?;
    let info_x = root_matrix[4] * STAGE_SCALE;
    let info_y = root_matrix[5] * STAGE_SCALE + STAGE_OFFSET_Y;
    let text_matrix = text_place.matrix.ok_or("text clip without matrix")?;
    let (tx, ty) = (text_matrix[4], text_matrix[5]);

    let mut out = b"MN9H".to_vec();
    for value in [1, textures.images.len(), FRAMES, parts.len(), icons.len()] {
        out.extend((value as u32).to_le_bytes());
    }
    write_textures(&mut out, &textures.images);
    for value in [
        info_x,
        info_y,
        DEFAULT_HEIGHT * STAGE_SCALE,
        tx * STAGE_SCALE,
        ty * STAGE_SCALE,
        text_width * STAGE_SCALE,
        glyph.0 * STAGE_SCALE,
        glyph.1 * STAGE_SCALE,
        field_height * STAGE_SCALE,
    ] {
        out.extend((value as f32).to_le_bytes());
    }
    for value in [align, text_frame as u32, CLOSE_FRAME as u32] {
        out.extend(value.to_le_bytes());
    }
    for (_, m, cx) in &frames {
        out.extend(xform(&view(m), cx));
    }
    for (texture, bitmap, fill) in &parts {
        let image = textures.image_info(*bitmap)?;
        out.extend(texture.to_le_bytes());
        out.extend((image.width as f32).to_le_bytes());
        out.extend((image.height as f32).to_le_bytes());
        out.extend(xform(&mat_mul(&s, fill), &NO_CX));
    }
    for (texture, width, w, h, fill) in &icons {
        out.extend(texture.to_le_bytes());
        for value in [width * STAGE_SCALE, *w, *h] {
            out.extend((value as f32).to_le_bytes());
        }
        for value in mat_mul(&s, fill) {
            out.extend((value as f32).to_le_bytes());
        }
    }
    out.extend(font);
    context.write("helpinfo.bin", &out)
}
