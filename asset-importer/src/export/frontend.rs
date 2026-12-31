//! Title menu artwork and runtime labels -> frontend.bin (MN9T v7, HQ v8 with logical sizes), the title background loop -> title.bin
//! (export_frontend.py).

use std::rc::Rc;

use super::movie::{
    movie_of, py_round, stage_texture_quality, stem, texture_rgba, write_movie, Bitmap, Instance,
};
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{Matrix, NO_CX};
use crate::ue3::assets::Texture;
use crate::ue3::package::props_array;
use crate::ue3::Package;

const TEXTURES: [(&str, &str, &str, f64); 6] = [
    ("button", "TitleMenu", "Title.Title_I28", 0.5),
    ("button_selected", "TitleMenu", "Title.Title_I2E", 0.5),
    ("shine", "TitleMenu", "Title.Title_I31", 1.0),
    ("loading_icon", "Loading", "Loading_I1", 1.0),
    ("loading_arc", "Loading", "Loading_I3", 1.0),
    ("cross", "TitleMenu", "Title.Title_I47", 0.5),
];
/// Drawn through a colour transform that replaces RGB (Flash mul 0 + add).
const SILHOUETTES: [&str; 1] = ["shine"];
/// Title.swf button EditText size, stage pixels.
const BUTTON_TEXT: f64 = 28.0;
const GUIDE_TEXT: f64 = 26.0;
const LABELS: [(&str, &str, f64, bool); 14] = [
    ("label_main", "NEW GAME", BUTTON_TEXT, true),
    ("label_load", "LOAD GAME", BUTTON_TEXT, true),
    ("label_stage_select", "STAGE SELECT", BUTTON_TEXT, true),
    ("label_options", "GENERAL OPTIONS", BUTTON_TEXT, true),
    ("label_credits", "CREDITS", BUTTON_TEXT, true),
    ("label_exit", "EXIT GAME", BUTTON_TEXT, true),
    ("label_confirm", "Confirm", GUIDE_TEXT, false),
    ("label_back", "Back", GUIDE_TEXT, false),
    // TitleGuideData*.int, one line per title button (LOAD GAME is the port's own).
    ("guide_main", "Start the game.", GUIDE_TEXT, false),
    (
        "guide_load",
        "Continue from a save file.",
        GUIDE_TEXT,
        false,
    ),
    ("guide_stage_select", "Select a stage.", GUIDE_TEXT, false),
    (
        "guide_options",
        "You can customize your common settings.",
        GUIDE_TEXT,
        false,
    ),
    (
        "guide_credits",
        "Meet the people behind Mighty No. 9.",
        GUIDE_TEXT,
        false,
    ),
    ("guide_exit", "End the game.", GUIDE_TEXT, false),
];
/// Title.swf root depth 1: the 160-frame background loop.
const BACKGROUND_SPRITE: u16 = 36;
const LOGO_SPRITE: u16 = 39;
const LOGO_AT: (f64, f64) = (1000.0, 280.0);
/// Rodin capital height per em.
const CAP_HEIGHT: f64 = 0.73;
const STORY_PICTURES: [&str; 2] = [
    "PictureDemo01.PictureDemo01_I3",
    "PictureDemo01.PictureDemo01_I6",
];
/// PictureDemo01 textSub EditText size and layout leading, stage pixels.
const STORY_TEXT: f64 = 32.0;
const STORY_LEADING: f64 = 2.0;

/// English subtitle of each UIDemo01_Archetype message ('/n' breaks lines).
fn story_messages(context: &Context) -> Result<Vec<String>, String> {
    let package = context.resolver.package("OpDemo_Persistent00")?;
    let index = (1..=package.exports.len() as i32)
        .find(|&i| package.class_of(package.export(i)) == "MN9UIDemo")
        .ok_or("OpDemo has no MN9UIDemo")?;
    let (props, _) = package.read_object(index)?;
    let array = props
        .raw("MessageDataArray")
        .ok_or("MN9UIDemo without MessageDataArray")?;
    let mut texts = Vec::new();
    for message in props_array(&package.names, array)? {
        let raw = message
            .raw("Message")
            .ok_or("demo message without Message")?;
        texts.push(crate::language::record_localized(raw)?);
    }
    Ok(texts)
}

fn title_guides(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("TitleMenu")?;
    let index = (1..=package.exports.len() as i32)
        .find(|&index| package.full_path(index) == "TitleGuideData.TitleGuideData")
        .ok_or("TitleMenu has no TitleGuideData")?;
    let (props, _) = package.read_object(index)?;
    let guides = props_array(&package.names, props.raw("GuideDataArray").ok_or("Missing title guides")?)?;
    let suffixes = ["", "FRA", "ITA", "DEU", "ESN", "POL", "RUS", "JPN", "POR", "KOR", "CHNS", "CHNT"];
    for guide in guides {
        let mut starts = [0_usize; 12];
        for (slot, suffix) in suffixes.iter().enumerate() {
            let formats = props_array(&package.names, guide.raw(&format!("TFArray{suffix}")).ok_or("Missing guide format")?)?;
            starts[slot] = formats.first().and_then(|format| format.number("Start")).unwrap_or(0.0) as usize;
        }
        crate::language::record_localized_map(guide.raw("Text").ok_or("Missing guide text")?, |text, slot| {
            let units: Vec<u16> = text.encode_utf16().collect();
            let description = units.get(starts[slot]..).ok_or("Invalid title guide text range")?;
            String::from_utf16(description).map_err(|error| error.to_string())
        })?;
    }
    Ok(())
}

fn story_pictures(context: &Context) -> Result<Vec<(String, Image)>, String> {
    let package = context.resolver.package("OpDemo_Persistent00")?;
    STORY_PICTURES
        .iter()
        .enumerate()
        .map(|(k, name)| {
            let rgba = texture_rgba(&package, &context.source.cooked, name)?;
            Ok((
                format!("story_picture_{k}"),
                rgba.resize(960 * context.quality.raster_scale() as usize, 400 * context.quality.raster_scale() as usize, Filter::Lanczos),
            ))
        })
        .collect()
}

/// White RGBA from an alpha image (Image.new('RGBA', size, (255, 255, 255, 0)).putalpha(alpha)).
fn white(alpha: &Image) -> Image {
    Image::from_rgba(
        alpha.width,
        alpha.height,
        alpha
            .data
            .iter()
            .flat_map(|&a| [255, 255, 255, a])
            .collect(),
    )
}

struct Glyphs {
    package: Rc<Package>,
    characters: Vec<u8>,
    remap: std::collections::HashMap<u32, usize>,
    refs: Vec<u8>,
    kerning: i32,
    line: i64,
    pages: std::collections::HashMap<u8, Image>,
}

impl Glyphs {
    fn glyph(&self, code: u32) -> Result<(i32, i32, i32, i32, u8, i32), String> {
        let index = self
            .remap
            .get(&code)
            .ok_or_else(|| format!("no glyph for U+{code:04X}"))?;
        let at = 4 + index * 21;
        let c = self
            .characters
            .get(at..at + 21)
            .ok_or("truncated font characters")?;
        let int = |o: usize| i32::from_le_bytes(c[o..o + 4].try_into().unwrap());
        Ok((int(0), int(4), int(8), int(12), c[16], int(17)))
    }

    fn page(&mut self, index: u8, context: &Context) -> Result<&Image, String> {
        if let std::collections::hash_map::Entry::Vacant(slot) = self.pages.entry(index) {
            let at = 4 + index as usize * 4;
            let bytes = self.refs.get(at..at + 4).ok_or("truncated font textures")?;
            let texture = Texture::read(
                &self.package,
                i32::from_le_bytes(bytes.try_into().unwrap()),
                &context.source.cooked,
            )?;
            if texture.format != "PF_G8" {
                return Err(format!(
                    "{}: expected PF_G8 font atlas, got {}",
                    texture.name, texture.format
                ));
            }
            let mip = texture
                .mip(&self.package, 4096)?
                .ok_or_else(|| format!("{}: no data", texture.name))?;
            slot.insert(Image {
                width: mip.width as usize,
                height: mip.height as usize,
                channels: 1,
                data: mip.data,
            });
        }
        Ok(&self.pages[&index])
    }

    fn rasterize(&mut self, text: &str, context: &Context) -> Result<Image, String> {
        let metrics = text
            .chars()
            .map(|c| self.glyph(c as u32))
            .collect::<Result<Vec<_>, _>>()?;
        let width: i32 = metrics.iter().map(|m| m.2 + self.kerning).sum::<i32>() - self.kerning;
        let mut alpha = Image::new(width.max(1) as usize, self.line as usize, 1);
        let mut x = 0i64;
        for (u, v, w, h, index, offset) in metrics {
            let source =
                self.page(index, context)?
                    .crop(u as i64, v as i64, (u + w) as i64, (v + h) as i64);
            alpha.paste(&source, x, offset as i64);
            x += (w + self.kerning) as i64;
        }
        Ok(alpha)
    }
}

/// (name, text, stage size, crop rows) -> white RGBA images; lines split at newlines are centred.
pub(super) fn font_labels(
    context: &Context,
    labels: &[(String, String, f64, bool)],
) -> Result<Vec<(String, Image)>, String> {
    font_labels_at_raster(context, labels, context.quality.raster_scale())
}

pub(super) fn font_labels_at_raster(
    context: &Context,
    labels: &[(String, String, f64, bool)],
    raster: u32,
) -> Result<Vec<(String, Image)>, String> {
    let package = context.resolver.package("Startup_LOC_INT")?;
    let index = package
        .lookup("mn9fonts.MN9FontTest000")
        .ok_or("font mn9fonts.MN9FontTest000 not found")?;
    let (props, tail) = package.read_object(index)?;
    let number = |key: &str| {
        props
            .number(key)
            .ok_or_else(|| format!("font without {key}"))
    };
    let mut glyphs = Glyphs {
        remap: super::message::font_char_remap(&package, &props, tail)?,
        characters: props
            .raw("Characters")
            .ok_or("font without Characters")?
            .to_vec(),
        refs: props
            .raw("Textures")
            .ok_or("font without Textures")?
            .to_vec(),
        kerning: props.number("Kerning").unwrap_or(0.0) as i32,
        line: py_round((number("Ascent")? + number("Descent")?) / number("EmScale")?),
        pages: Default::default(),
        package: package.clone(),
    };
    let line = glyphs.line as usize;
    let cap = glyphs.glyph('M' as u32)?.3 as f64;
    let em = cap / CAP_HEIGHT;
    let mut records = Vec::new();
    for (name, text, size, crop_rows) in labels {
        let mut rows = Vec::new();
        for row in text.split('\n') {
            let image = glyphs.rasterize(row, context)?;
            let (x0, _, x1, _) = image
                .bbox()
                .ok_or_else(|| format!("{name}: empty text row"))?;
            rows.push(image.crop(x0 as i64, 0, x1 as i64, line as i64));
        }
        let pitch = line as i64 + py_round(STORY_LEADING * em / size);
        let width = rows.iter().map(|row| row.width).max().unwrap();
        let height = line as i64 + pitch * (rows.len() as i64 - 1);
        let mut alpha = Image::new(width, height as usize, 1);
        for (k, row) in rows.iter().enumerate() {
            alpha.paste(
                row,
                (width as i64 - row.width as i64).div_euclid(2),
                k as i64 * pitch,
            );
        }
        if *crop_rows {
            if let Some((x0, y0, x1, y1)) = alpha.bbox() {
                alpha = alpha.crop(x0 as i64, y0 as i64, x1 as i64, y1 as i64);
            }
        }
        let scale = CAP_HEIGHT * size * 0.5 / cap;
        let w = py_round(alpha.width as f64 * scale).max(1) as usize;
        let h = py_round(alpha.height as f64 * scale).max(4) as usize;
        let raster = raster as usize;
        records.push((name.clone(), white(&alpha.resize(w * raster, h * raster, Filter::Lanczos))));
    }
    Ok(records)
}

fn title_movie(context: &Context) -> Result<Vec<u8>, String> {
    let package = context.resolver.package("TitleMenu")?;
    let movie = movie_of(&package, "Title.Title")?;
    // Solid fills are skipped: the loop's 75% blue disc over the rings is not visible in the shipped game.
    let background_tl = super::absorb::sprite(&movie, BACKGROUND_SPRITE)?;
    let mut background = Instance::new(background_tl.clone());
    let mut logo = Instance::new(super::absorb::sprite(&movie, LOGO_SPRITE)?);
    let mut sink = Vec::new();
    logo.advance(&movie, &mut sink)?;
    let stage_centre: Matrix = [1.0, 0.0, 0.0, 1.0, 960.0, 540.0];
    let logo_at: Matrix = [1.0, 0.0, 0.0, 1.0, LOGO_AT.0, LOGO_AT.1];
    let mut frames = Vec::new();
    for _ in 0..background_tl.frames.len() {
        background.advance(&movie, &mut sink)?;
        let mut quads = Vec::new();
        background.quads(&movie, &stage_centre, &NO_CX, 1, &mut quads)?;
        logo.quads(&movie, &logo_at, &NO_CX, 1, &mut quads)?;
        frames.push(quads);
    }
    let events = vec![0; frames.len()];
    write_movie(movie.rate, &frames, &events, &mut |bitmap| {
        let Bitmap::Id(id) = bitmap else {
            return Err("unexpected named texture".into());
        };
        let info = movie.images.get(id).ok_or("missing bitmap")?;
        let rgba = texture_rgba(
            &package,
            &context.source.cooked,
            &format!("Title.{}", stem(&info.file)),
        )?;
        Ok(stage_texture_quality(&rgba, info.width as f64, info.height as f64, context.quality))
    })
}

pub fn run(context: &Context) -> Result<(), String> {
    title_guides(context)?;
    let mut records: Vec<(String, Image)> = Vec::new();
    for (name, package_name, object_name, scale) in TEXTURES {
        let package = context.resolver.package(package_name)?;
        let mut image = texture_rgba(&package, &context.source.cooked, object_name)?;
        let scale = if context.quality.raster_scale() > 1 { (scale * 2.0).min(1.0) } else { scale };
        if scale != 1.0 {
            let w = py_round(image.width as f64 * scale) as usize;
            let h = py_round(image.height as f64 * scale) as usize;
            image = image.resize(w, h, Filter::Lanczos);
        }
        if SILHOUETTES.contains(&name) {
            let alpha = Image {
                width: image.width,
                height: image.height,
                channels: 1,
                data: image.data.chunks_exact(4).map(|p| p[3]).collect(),
            };
            image = white(&alpha);
        }
        records.push((name.to_owned(), image));
    }
    let labels: Vec<_> = LABELS
        .iter()
        .map(|(name, text, size, crop)| (name.to_string(), text.to_string(), *size, *crop))
        .collect();
    records.extend(font_labels(context, &labels)?);
    records.extend(story_pictures(context)?);
    let story: Vec<_> = story_messages(context)?
        .into_iter()
        .enumerate()
        .map(|(k, text)| (format!("story_text_{k}"), text, STORY_TEXT, false))
        .collect();
    records.extend(font_labels(context, &story)?);

    let mut out = b"MN9T".to_vec();
    let high = context.quality.raster_scale() > 1;
    out.extend((if high { 8u32 } else { 7u32 }).to_le_bytes());
    out.extend((records.len() as u32).to_le_bytes());
    for (name, image) in &records {
        let mut fixed = [0u8; 32];
        let count = name.len().min(32);
        fixed[..count].copy_from_slice(&name.as_bytes()[..count]);
        out.extend(fixed);
        out.extend((image.width as u32).to_le_bytes());
        out.extend((image.height as u32).to_le_bytes());
        out.extend((image.data.len() as u32).to_le_bytes());
        if high {
            let scale = TEXTURES.iter().find(|(key, _, _, _)| key == name).map(|(_, _, _, scale)| {
                (scale * 2.0).min(1.0) / scale
            }).unwrap_or(2.0);
            out.extend((py_round(image.width as f64 / scale) as u32).to_le_bytes());
            out.extend((py_round(image.height as f64 / scale) as u32).to_le_bytes());
        }
        out.extend(&image.data);
    }
    for (_, text, _, _) in &story {
        let mut encoded = super::message::encode_message(text)?;
        encoded.push(0);
        out.extend((encoded.len() as u32).to_le_bytes());
        out.extend(encoded);
    }
    for (_, text, _, _) in LABELS {
        let mut encoded = super::message::encode_message(text)?;
        encoded.push(0);
        out.extend((encoded.len() as u32).to_le_bytes());
        out.extend(encoded);
    }
    context.write("frontend.bin", &out)?;
    context.write("title.bin", &title_movie(context)?)
}
