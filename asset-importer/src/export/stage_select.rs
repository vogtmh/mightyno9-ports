//! Stage select artwork (panels, buttons, boss notices, hub menus, ranks) -> stage-select.bin (MN9U) and the
//! Explain and Advice dialogue -> stage-dialogue.bin (export_stage_select.py; select-audio.bin comes with the audio port).

use super::audio::{main_cue, AudioExporter};
use super::frontend::font_labels;
use super::menu::{flatten, placed, rasterize_solids, ChildFrames, Item, Source};
use super::message::{placements, sorted_placements, timeline_of};
use super::movie::{mat_mul, movie_of, py_round, stem, texture_rgba, write_movie, Bitmap, Quad};
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{Character, EditText, Fill, Matrix, Movie, IDENTITY, NO_CX};
use crate::ue3::package::props_array;
use crate::ue3::{Package, Value};

const STAGES: [(&str, &str); 12] = [
    ("City", "TutorialStage"),
    ("Oil Platform", "OilPlant"),
    ("Water Works Bureau", "WaterWorksBureau"),
    ("Power Plant", "PowerPlant"),
    ("Mine", "XelMine"),
    ("Military Base", "MilitaryBase"),
    ("Radio Tower", "RadioTower"),
    ("Highway", "Highway"),
    ("Capitol Building", "OfficialResidence"),
    ("Prison", "Prison"),
    ("Robot Factory", "RobotFactory"),
    ("Battle Colosseum", "LastStage"),
];

/// Character start buttons: the icon size in view pixels (the Ray DLC fills the reserved Ray slot).
pub(super) const CHARA_ICON: (usize, usize) = (56, 56);
/// The effects texture after the scanline and accent: the character start pieces (x, y, w, h); keep in step
/// with src/post_tutorial.h POST_CHARA_RECTS. Three or two buttons share Start!'s frame (250 px wide).
const CHARA_RECTS: [(i64, i64, usize, usize); 7] = [
    (0, 32, 86, 96),    // Start! background for three, up
    (86, 32, 86, 96),   // for three, over
    (172, 32, 129, 96), // for two, up
    (301, 32, 129, 96), // for two, over
    (0, 152, 56, 56),   // iconPl01
    (56, 152, 56, 56),  // Call (the CharacterSelect Pl02 badge, bitmap 246)
    (112, 152, 56, 56), // iconPl03 (dlc/ray/select.bin)
];
/// The button strip (352x576, in the City's empty boss-notice texture slot): pieces (x, y, w, h) after the character
/// start frames; keep in step with src/post_tutorial.h POST_STRIP_RECTS.
const STRIP_RECTS: [(i64, i64, usize, usize); 7] = [
    (0, 0, 352, 96),    // Start! over, glow .1
    (0, 96, 352, 96),   // Explain over, glow .1
    (0, 192, 352, 96),  // Advice up
    (0, 288, 352, 96),  // Advice over
    (0, 384, 352, 96),  // Advice over, glow .1
    (0, 480, 86, 96),   // character start background for three, over, glow .1
    (86, 480, 129, 96), // for two
];
/// At most this many Advice pages per stage (src/post_tutorial.h POST_ADVICE_PAGES).
const ADVICE_PAGES: usize = 2;
/// The image (and texture) of the button strip: the City's boss-notice slot.
const SELECT_BUTTON_STRIP: usize = 16;
/// Sanda's map-page lines, then White's EX-page line (Map_StageSelect BaseMessage).
const HUB_TALK: [&str; 4] = ["MS_Sanda_0001", "MS_Sanda_0002", "MS_Sanda_0003", "MS_White_0001"];
/// A message page: chara type, chara number, window type, speaker, text, voice cue.
type Page = (String, u32, String, String, String, String);

/// An MN9UIMessageArchetype's TMDA pages (chara type, number, window, speaker, text) with cue names `{cue}_{n}`;
/// the voices (SoundCue paths in `package`) come back alongside.
pub(super) fn archetype_pages(
    package: &crate::ue3::package::Package,
    index: i32,
    archetype: &str,
    cue: &str,
) -> Result<(Vec<Page>, Vec<String>), String> {
    let (props, _) = package.read_object(index)?;
    let Some(raw) = props.raw("TMDA") else {
        return Ok((Vec::new(), Vec::new()));
    };
    let mut entries = Vec::new();
    let mut voices = Vec::new();
    for (n, page) in props_array(&package.names, raw)?.iter().enumerate() {
        let enumeration = |field: &str| match page.get(field) {
            Some(Value::Enum(value) | Value::Name(value)) => Ok(value.clone()),
            other => Err(format!("{archetype}: unexpected {field} {other:?}")),
        };
        voices.push(match page.get("Voice") {
            Some(Value::Object(voice)) => package.full_path(*voice),
            _ => String::new(),
        });
        entries.push((
            enumeration("CharaType")?,
            page.number("CharaNo").unwrap_or(0.0) as u32,
            enumeration("WindowType")?,
            localized(page.raw("Name").ok_or("page without Name")?)?,
            localized(page.raw("Message").ok_or("page without Message")?)?,
            format!("{cue}_{n}"),
        ));
    }
    Ok((entries, voices))
}

/// MN9D pages: the count, then per page chara type (Player 0, NPC 1, Boss 2, Other 3), number, window (2 for
/// Connection, else 1) and the speaker, text and cue strings (message encoding, NUL-terminated, length-prefixed).
pub(super) fn write_pages(out: &mut Vec<u8>, entries: &[Page]) -> Result<(), String> {
    out.extend((entries.len() as u32).to_le_bytes());
    for (kind, number, window, speaker, text, cue) in entries {
        let kind = match kind.as_str() {
            "ECharaType_Player" => 0u32,
            "ECharaType_NPC" => 1,
            "ECharaType_Boss" => 2,
            "ECharaType_Other" => 3,
            other => return Err(format!("unknown chara type {other}")),
        };
        out.extend(kind.to_le_bytes());
        out.extend(number.to_le_bytes());
        out.extend((if window == "EWindowType_Connection" { 2u32 } else { 1 }).to_le_bytes());
        for value in [speaker, text, cue] {
            let mut encoded = super::message::encode_message(value)?;
            encoded.push(0);
            out.extend((encoded.len() as u32).to_le_bytes());
            out.extend(encoded);
        }
    }
    Ok(())
}

/// The Start! background (352x96, frame x 51..301 plus 4 px glow) narrowed to `width` by dropping middle columns.
fn narrow_button(button: &Image, width: usize) -> Image {
    let raster = button.width / 352;
    let width = width * raster;
    let (left, right) = (47i64 * raster as i64, 305i64 * raster as i64);
    let half = (width as i64 / 2).min(40 * raster as i64);
    let middle = width as i64 - 2 * half;
    let center = (left + right) / 2;
    let h = button.height as i64;
    let mut out = Image::new(width, button.height, 4);
    out.paste(&button.crop(left, 0, left + half, h), 0, 0);
    out.paste(
        &button.crop(center - middle / 2, 0, center - middle / 2 + middle, h),
        half,
        0,
    );
    out.paste(&button.crop(right - half, 0, right, h), half + middle, 0);
    out
}

/// RGBA premultiplied as write_movie stores movie textures.
pub(super) fn premultiplied(image: &Image) -> Vec<u8> {
    image
        .to_rgba()
        .data
        .chunks_exact(4)
        .flat_map(|p| {
            let alpha = p[3] as f32 / 255.0;
            [
                (p[0] as f32 * alpha + 0.5) as u8,
                (p[1] as f32 * alpha + 0.5) as u8,
                (p[2] as f32 * alpha + 0.5) as u8,
                p[3],
            ]
        })
        .collect()
}

/// numpy.linalg.inv of a 3x3 matrix as macOS Accelerate computes it: LU with partial pivoting (reciprocal pivot
/// scaling), then forward / back substitution with reciprocal division, no fused multiply-adds.
#[allow(clippy::needless_range_loop)] // LAPACK's row/column indexing, kept for the exact operation order.
pub(super) fn inv3(m: [[f64; 3]; 3]) -> [[f64; 3]; 3] {
    let mut a = m;
    let mut piv = [0, 1, 2];
    for j in 0..3 {
        let mut p = j;
        for i in j + 1..3 {
            if a[i][j].abs() > a[p][j].abs() {
                p = i;
            }
        }
        piv[j] = p;
        a.swap(p, j);
        let r = 1.0 / a[j][j];
        for row in a.iter_mut().skip(j + 1) {
            row[j] *= r;
        }
        for k in j + 1..3 {
            for i in j + 1..3 {
                a[i][k] -= a[i][j] * a[j][k];
            }
        }
    }
    let mut b = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]];
    for (j, &p) in piv.iter().enumerate() {
        b.swap(j, p);
    }
    for col in 0..3 {
        for k in 0..3 {
            for i in k + 1..3 {
                b[i][col] -= b[k][col] * a[i][k];
            }
        }
        for k in (0..3).rev() {
            b[k][col] *= 1.0 / a[k][k];
            for i in 0..k {
                b[i][col] -= b[k][col] * a[i][k];
            }
        }
    }
    b
}

/// np.interp as compiled for arm64 (the slope step is a fused multiply-add).
fn interp(x: f64, xp: &[f64], fp: &[f64]) -> f64 {
    if x < xp[0] {
        return fp[0];
    }
    if x >= xp[xp.len() - 1] {
        return fp[fp.len() - 1];
    }
    let j = xp.partition_point(|&v| v <= x) - 1;
    let slope = (fp[j + 1] - fp[j]) / (xp[j + 1] - xp[j]);
    slope.mul_add(x - xp[j], fp[j])
}

pub(super) fn localized(raw: &[u8]) -> Result<String, String> {
    crate::language::record_localized(raw)
}

pub(super) struct Renderer<'a> {
    pub(super) quality: super::Quality,
    pub(super) cooked: &'a std::path::Path,
    pub(super) package: &'a Package,
    pub(super) movie: &'a Movie,
    pub(super) prefix: &'a str,
}

impl Renderer<'_> {
    /// Items drawn with Pillow's bicubic affine transform onto a canvas (origin = registration point in view px).
    pub(super) fn render(
        &self,
        items: &[Item],
        size: (usize, usize),
        origin: (f64, f64),
    ) -> Result<Image, String> {
        self.render_with(items, size, origin, &|_| None)
    }

    /// render() with `replace(index)` standing in for an item's bitmap.
    pub(super) fn render_with(
        &self,
        items: &[Item],
        size: (usize, usize),
        origin: (f64, f64),
        replace: &dyn Fn(usize) -> Option<Image>,
    ) -> Result<Image, String> {
        let raster = self.quality.raster_scale() as usize;
        let size = (size.0 * raster, size.1 * raster);
        let origin = (origin.0 * raster as f64, origin.1 * raster as f64);
        let mut canvas = Image::new(size.0, size.1, 4);
        for (index, item) in items.iter().enumerate() {
            let image = match (replace(index), item.source) {
                (Some(image), _) => image,
                (None, Source::Solid(cid)) => rasterize_solids(self.movie, cid)?,
                (None, Source::Bitmap(bitmap)) => {
                    let info = self
                        .movie
                        .images
                        .get(&bitmap)
                        .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
                    texture_rgba(
                        self.package,
                        self.cooked,
                        &format!("{}{}", self.prefix, stem(&info.file)),
                    )?
                }
            }
            .to_rgba();
            let (mul, add) = (item.cx.mul, item.cx.add);
            let mut tinted = image.clone();
            for (k, value) in tinted.data.iter_mut().enumerate() {
                let c = k % 4;
                *value = (*value as f32 as f64 * mul[c] + add[c]).clamp(0.0, 255.0) as u8;
            }
            let m = item.matrix.map(|value| value * raster as f64);
            let (iw, ih) = (tinted.width as f64, tinted.height as f64);
            let t = [
                [
                    m[0] * item.width / iw * 0.5,
                    m[2] * item.height / ih * 0.5,
                    m[4] * 0.5 + origin.0,
                ],
                [
                    m[1] * item.width / iw * 0.5,
                    m[3] * item.height / ih * 0.5,
                    m[5] * 0.5 + origin.1,
                ],
                [0.0, 0.0, 1.0],
            ];
            if (t[0][0] * t[1][1] - t[0][1] * t[1][0]).abs() < 1e-8 {
                continue;
            }
            let inverse = inv3(t);
            let data = [
                inverse[0][0],
                inverse[0][1],
                inverse[0][2],
                inverse[1][0],
                inverse[1][1],
                inverse[1][2],
            ];
            canvas = canvas.composite(&tinted.transform_bicubic(size.0, size.1, &data));
        }
        Ok(canvas)
    }

    fn flat(&self, cid: u16, frame: usize, frames: ChildFrames) -> Result<Vec<Item>, String> {
        flatten(self.movie, cid, &IDENTITY, &NO_CX, frame, frames)
    }
}

/// Text of an HTML text field: data, with a line break for each <p> / <br> start tag.
fn notice_text(html: &str) -> String {
    let mut out = String::new();
    let mut rest = html;
    while let Some(open) = rest.find('<') {
        out.push_str(&rest[..open]);
        let Some(close) = rest[open..].find('>') else {
            out.push_str(&rest[open..]);
            return out;
        };
        let tag = &rest[open + 1..open + close];
        if !tag.starts_with('/') {
            let name: String = tag
                .chars()
                .take_while(|c| c.is_ascii_alphanumeric())
                .collect::<String>()
                .to_ascii_lowercase();
            if name == "p" || name == "br" {
                out.push('\n');
            }
        }
        rest = &rest[open + close + 1..];
    }
    out.push_str(rest);
    out
}

fn notice_fields<'m>(
    movie: &'m Movie,
    character: u16,
    frame: usize,
    matrix: Matrix,
    out: &mut Vec<(&'m EditText, Matrix, String)>,
) -> Result<(), String> {
    match movie.character(character as u32)? {
        Character::Text(text) if text.initial.as_deref().is_some_and(|s| !s.is_empty()) => {
            let html = text.initial.as_deref().unwrap();
            out.push((text, matrix, notice_text(html).trim().to_owned()));
        }
        Character::Sprite(timeline) => {
            for (_, place) in placements(timeline, frame) {
                if let Some(child) = place.character {
                    notice_fields(
                        movie,
                        child,
                        0,
                        mat_mul(&matrix, &place.matrix.unwrap_or(IDENTITY)),
                        out,
                    )?;
                }
            }
        }
        _ => {}
    }
    Ok(())
}

fn render_notice(context: &Context, r: &Renderer, stage: usize) -> Result<Image, String> {
    let raster = context.quality.raster_scale() as f64;
    let frame = stage * 5 + 4;
    let mut canvas = r.render(&r.flat(145, frame, &[])?, (384, 128), (192.0, 64.0))?;
    let mut fields = Vec::new();
    notice_fields(r.movie, 145, frame, IDENTITY, &mut fields)?;
    if fields.is_empty() {
        return Err(format!("stage {stage}: missing boss description"));
    }
    for (source, matrix, text) in fields {
        let size = source.height.ok_or("notice without text height")?;
        let color = source.color.ok_or("notice without colour")?;
        let mut words: Vec<String> = text.split_whitespace().map(str::to_owned).collect();
        words.sort();
        words.dedup();
        let labels: Vec<_> = words
            .iter()
            .map(|w| (w.clone(), w.clone(), size, false))
            .collect();
        let mut scaled = Vec::new();
        for (word, image) in font_labels(context, &labels)? {
            let w = py_round(image.width as f64 * matrix[0]).max(1) as usize;
            let h = py_round(image.height as f64 * matrix[3]).max(1) as usize;
            let image = image.resize(w, h, Filter::Lanczos);
            let colored = Image::from_rgba(
                w,
                h,
                image
                    .data
                    .chunks_exact(4)
                    .flat_map(|p| [color[0], color[1], color[2], p[3]])
                    .collect(),
            );
            scaled.push((word, colored));
        }
        let find = |word: &str| &scaled.iter().find(|(known, _)| known == word).unwrap().1;
        let left = py_round((192.0 + matrix[4] * 0.5) * raster);
        let mut top = py_round((64.0 + matrix[5] * 0.5) * raster);
        let width = (source.bounds[1] - source.bounds[0]) * matrix[0] * 0.5 * raster;
        let gap = py_round(size * matrix[0] * 0.14).max(1) * raster as i64;
        let pitch = scaled.iter().map(|(_, image)| image.height).max().unwrap() as i64
            + py_round(source.layout.unwrap_or([0.0; 4])[3] * 0.5) * raster as i64;
        for paragraph in text.lines() {
            let mut cursor = left;
            for word in paragraph.split_whitespace() {
                let image = find(word);
                let iw = image.width as i64;
                if cursor > left && (cursor + iw) as f64 > left as f64 + width {
                    cursor = left;
                    top += pitch;
                }
                if cursor + iw > canvas.width as i64
                    || top + image.height as i64 > canvas.height as i64
                {
                    return Err(format!("stage {stage}: description outside info panel"));
                }
                canvas.composite_at(image, cursor, top);
                cursor += iw + gap;
            }
            top += pitch;
        }
    }
    Ok(canvas)
}

fn render_scanline(movie: &Movie, raster: usize) -> Result<Image, String> {
    let line = placed(movie, 231, 0)?
        .into_iter()
        .map(|(_, p)| p)
        .find(|p| p.name.as_deref() == Some("scanningLine"))
        .ok_or("no scanningLine")?;
    let child = placed(
        movie,
        line.character.ok_or("scanningLine without character")?,
        0,
    )?
    .into_iter()
    .next()
    .ok_or("empty scanningLine")?
    .1;
    let Character::Shape(shape) =
        movie.character(child.character.ok_or("scanline without shape")? as u32)?
    else {
        return Err("scanline is not a shape".into());
    };
    let Some(Fill::Gradient {
        kind: 0x10,
        matrix,
        stops,
        spread: 0,
        interpolation: 0,
    }) = shape.fills.first()
    else {
        return Err("unsupported stage scanline gradient".into());
    };
    let inverse = inv3([
        [matrix[0] / 20.0, matrix[2] / 20.0, matrix[4]],
        [matrix[1] / 20.0, matrix[3] / 20.0, matrix[5]],
        [0.0, 0.0, 1.0],
    ]);
    let scale_x = line.matrix.ok_or("scanningLine without matrix")?[0];
    let xp: Vec<f64> = stops.iter().map(|(ratio, _)| *ratio as f64).collect();
    let channels: Vec<Vec<f64>> = (0..4)
        .map(|c| stops.iter().map(|(_, color)| color[c] as f64).collect())
        .collect();
    let mut data = Vec::with_capacity(384 * 24 * 4);
    for row in 0..24 * raster {
        for column in 0..384 * raster {
            let source_x = ((column as f64 + 0.5) / raster as f64 - 192.0) * 2.0 / scale_x;
            let source_y = ((row as f64 + 0.5) / raster as f64 - 12.0) * 2.0;
            let ratio =
                (inverse[0][0] * source_x + inverse[0][1] * source_y + inverse[0][2] + 16384.0)
                    / 32768.0
                    * 255.0;
            for fp in &channels {
                data.push(interp(ratio, &xp, fp).round_ties_even() as u8);
            }
        }
    }
    Ok(Image::from_rgba(384 * raster, 24 * raster, data))
}

fn quad(index: usize, w: usize, h: usize) -> Vec<Quad> {
    vec![Quad {
        bitmap: Bitmap::Id(index as u32),
        blend: 1,
        matrix: [1.0, 0.0, 0.0, 1.0, -(w as f64), -(h as f64)],
        width: (w * 2) as f64,
        height: (h * 2) as f64,
        cx: NO_CX,
        projection: None,
        crop: None,
    }]
}

fn hub_items(hub: &Movie, character: u16, states: &[(String, Option<usize>)]) -> Result<Vec<Item>, String> {
    let state = |name: &str| states.iter().find(|(known, _)| known == name).map(|(_, f)| *f);
    let mut items = Vec::new();
    for (_, place) in sorted_placements(timeline_of(hub, character)?, 0) {
        let name = place.name.clone().unwrap_or_default();
        let Some(cid) = place.character else { continue };
        if name == "buttonGameOption" || name == "NEW" {
            continue;
        }
        let mut matrix = place.matrix.unwrap_or(IDENTITY);
        match state(&name) {
            Some(_) => matrix[5] -= 100.0,
            None => matrix[3] *= 0.8,
        }
        let frame = match (state(&name).unwrap_or(Some(0)), hub.character(cid as u32)?) {
            (Some(frame), _) => frame,
            (None, Character::Sprite(_)) => return Err("hidden hub button flattened".into()),
            (None, _) => 0,
        };
        items.extend(flatten(hub, cid, &matrix, &place.cx.unwrap_or(NO_CX), frame, &[])?);
    }
    Ok(items)
}

/// Card size (view pixels) of every stage; src/post_tutorial.h POST_CARD_W/H.
pub(super) const CARD: (usize, usize) = (440, 316);

/// A DLC stage's card like run()'s: the card sprite with `screen` (MN9DLCData_Stage StageImage, the runtime swap
/// of imageScreen); the game draws the stage name.
pub(super) fn dlc_stage_card(context: &Context, screen: &Image) -> Result<Image, String> {
    let package = context.resolver.package("Map_StageSelect")?;
    let movie = movie_of(&package, "stageSelect.stageSelect")?;
    let r = Renderer {
        quality: context.quality,
        cooked: &context.source.cooked,
        package: &package,
        movie: &movie,
        prefix: "stageSelect.",
    };
    // The imageScreen items: those that differ between two stages' frames.
    let items = r.flat(52, 0, &[("imageScreen", Some(5)), ("stageName", None)])?;
    let other = r.flat(52, 0, &[("imageScreen", Some(10)), ("stageName", None)])?;
    if items.len() != other.len() {
        return Err("stage card: imageScreen frames differ in layout".into());
    }
    let screens: Vec<usize> = (0..items.len())
        .filter(|&k| items[k].source != other[k].source)
        .collect();
    if screens.len() != 1 {
        return Err(format!("stage card: {} imageScreen bitmaps", screens.len()));
    }
    r.render_with(
        &items,
        CARD,
        (CARD.0 as f64 / 2.0, CARD.1 as f64 / 2.0),
        &|k| (k == screens[0]).then(|| screen.clone()),
    )
}

pub fn run(context: &Context) -> Result<(), String> {
    let raster = context.quality.raster_scale() as usize;
    let ri = raster as i64;
    let package = context.resolver.package("Map_StageSelect")?;
    let movie = movie_of(&package, "stageSelect.stageSelect")?;
    let defaults_index = package
        .lookup("MN9GameContent.Default__MN9UISelectStageContent")
        .ok_or("no Default__MN9UISelectStageContent")?;
    let (defaults, _) = package.read_object(defaults_index)?;
    let r = Renderer {
        quality: context.quality,
        cooked: &context.source.cooked,
        package: &package,
        movie: &movie,
        prefix: "stageSelect.",
    };
    let mut voices: Vec<(String, Vec<String>)> = Vec::new();
    // A message archetype's pages (MN9UIMessageArchetype TMDA); the City's Advice archetype has none.
    let mut message = |archetype_index: i32, archetype: &str, cue: &str| -> Result<Vec<Page>, String> {
        let (props, _) = package.read_object(archetype_index)?;
        let Some(raw) = props.raw("TMDA") else {
            return Ok(Vec::new());
        };
        let mut entries = Vec::new();
        for (index, page) in props_array(&package.names, raw)?.iter().enumerate() {
            let enumeration = |field: &str| match page.get(field) {
                Some(Value::Enum(value) | Value::Name(value)) => Ok(value.clone()),
                other => Err(format!("{archetype}: unexpected {field} {other:?}")),
            };
            let voice = match page.get("Voice") {
                Some(Value::Object(voice)) => *voice,
                _ => return Err(format!("{archetype}: page without Voice")),
            };
            voices.push((
                format!("{cue}_{index}"),
                vec![format!("Map_StageSelect.{}", package.full_path(voice))],
            ));
            entries.push((
                enumeration("CharaType")?,
                page.number("CharaNo").unwrap_or(0.0) as u32,
                enumeration("WindowType")?,
                localized(page.raw("Name").ok_or("page without Name")?)?,
                localized(page.raw("Message").ok_or("page without Message")?)?,
                format!("{cue}_{index}"),
            ));
        }
        Ok(entries)
    };
    let mut dialogue = |archetype: &str, cue: &str| -> Result<Vec<Page>, String> {
        let Some(Value::Object(archetype_index)) = defaults.get(archetype) else {
            return Err(format!("no {archetype}"));
        };
        message(*archetype_index, archetype, cue)
    };

    let mut images: Vec<Image> = Vec::new();
    let mut pages = Vec::new();
    for (stage, (name, key)) in STAGES.iter().enumerate() {
        let frames: ChildFrames = &[("imageScreen", Some((stage + 1) * 5)), ("stageName", None)];
        // The title (stageName) is drawn by the game in the selected language.
        let panel = r.render(&r.flat(52, 0, frames)?, (440, 316), (220.0, 158.0))?;
        images.push(panel);
        let explain = dialogue(
            &format!("ExplainArchetype{key}"),
            &format!("explain_{stage}"),
        )?;
        if explain.len() != 1 {
            return Err(format!("{name}: expected one Explain page"));
        }
        let advice = dialogue(&format!("AdviceArchetype{key}"), &format!("advice_{stage}"))?;
        if advice.len() > ADVICE_PAGES || advice.is_empty() != (stage == 0) {
            return Err(format!("{name}: unexpected Advice pages"));
        }
        pages.push((explain, advice));
    }
    // The hub's talk: Message_BaseStage picks one of Sanda's three lines (SeqAct_RandomSwitch_0), Message_Challenge
    // White's training line.
    let mut hub_talk = Vec::new();
    for (index, archetype) in HUB_TALK.iter().enumerate() {
        let object = package
            .lookup(&format!("BaseMessage.{archetype}"))
            .ok_or_else(|| format!("no {archetype}"))?;
        let entries = message(object, archetype, &format!("hub_{index}"))?;
        if entries.len() != 1 {
            return Err(format!("{archetype}: expected one page"));
        }
        hub_talk.extend(entries);
    }
    // buttonLarge / button1 (Start!, Explain, Advice): up (frame 0) and over (frame 10, the orange glow bitmap 162 at
    // alpha .5); the over glow pulses between .5 and .1 (frames 25..55), drawn as 'over' faded over a .1 copy.
    let button = |cid: u16, glow: Option<f64>| -> Result<Image, String> {
        let mut items = r.flat(cid, if glow.is_some() { 10 } else { 0 }, &[])?;
        let mut glows = 0;
        for item in items
            .iter_mut()
            .filter(|item| item.source == Source::Bitmap(162))
        {
            if item.cx.mul[3] != 0.5 {
                return Err(format!("stage select button {cid}: unexpected glow"));
            }
            item.cx.mul[3] = glow.unwrap_or(0.0);
            glows += 1;
        }
        if glows != glow.is_some() as usize {
            return Err(format!("stage select button {cid}: unexpected glow"));
        }
        let image = r.render(&items, (352, 96), (176.0, 48.0))?;
        Ok(image)
    };
    // Button captions (Start!, Explain, Advice) are drawn by the game in the selected language.
    for cid in [165, 173] {
        for glow in [None, Some(0.5)] {
            images.push(button(cid, glow)?);
        }
    }
    let dim_start = button(165, Some(0.1))?;
    let mut strip = Image::new(352 * raster, 576 * raster, 4);
    let strip_pieces = [
        button(165, Some(0.1))?,
        button(173, Some(0.1))?,
        button(173, None)?,
        button(173, Some(0.5))?,
        button(173, Some(0.1))?,
        narrow_button(&dim_start, CHARA_RECTS[0].2),
        narrow_button(&dim_start, CHARA_RECTS[2].2),
    ];
    for (piece, (x, y, _, _)) in strip_pieces.iter().zip(STRIP_RECTS) {
        strip.composite_at(piece, x * ri, y * ri);
    }
    for stage in 0..STAGES.len() {
        images.push(if (1..=8).contains(&stage) {
            render_notice(context, &r, stage)?
        } else if stage == 0 {
            // The City has no boss notice: its texture slot holds the button strip.
            strip.clone()
        } else {
            Image::new(384 * raster, 128 * raster, 4)
        });
    }
    // Opaque black: the submenu's dimming rectangle (sprite 147).
    images.push(Image::from_rgba(raster, raster, [0, 0, 0, 255].repeat(raster * raster)));
    let demo_package = context.resolver.package("AfterEv01_Persistent00")?;
    let demo = movie_of(&demo_package, "DemoFrame.DemoFrame")?;
    let demo_r = Renderer {
        quality: context.quality,
        cooked: &context.source.cooked,
        package: &demo_package,
        movie: &demo,
        prefix: "DemoFrame.",
    };
    images.push(demo_r.render(&demo_r.flat(18, 15, &[])?, (960, 544), (480.0, 272.0))?);

    let hub_labels = ["buttonSystemOption", "buttonTitle", "buttonExit"];
    let hub = movie_of(&package, "Base.BaseOption")?;
    let hub_r = Renderer {
        quality: context.quality,
        cooked: &context.source.cooked,
        package: &package,
        movie: &hub,
        prefix: "Base.",
    };
    // The labels (Options, Back to Title, Exit Game) are drawn by the game in the selected language.
    for selected in 0..4 {
        let mut states: Vec<(String, Option<usize>)> = hub_labels
            .iter()
            .enumerate()
            .map(|(index, name)| (name.to_string(), Some(if selected.min(2) == index { 10 } else { 0 })))
            .collect();
        states.push(("NEW".into(), None));
        let items = hub_items(&hub, 47, &states)?;
        images.push(hub_r.render(&items, (640, 480), (320.0, 240.0))?);
    }
    for glow in [None, Some(0.5), Some(0.1)] {
        images.push(button(165, glow)?);
    }
    let ex_hub = movie_of(&package, "Base.BaseEx")?;
    let ex_r = Renderer {
        quality: context.quality,
        cooked: &context.source.cooked,
        package: &package,
        movie: &ex_hub,
        prefix: "Base.",
    };
    let mut tile = Vec::new();
    for (_, place) in sorted_placements(timeline_of(&ex_hub, 31)?, 0) {
        let name = place.name.clone().unwrap_or_default();
        let Some(cid) = place.character else { continue };
        if name.starts_with("button") || name.starts_with("NEW") {
            continue;
        }
        tile.extend(flatten(&ex_hub, cid, &place.matrix.unwrap_or(IDENTITY), &place.cx.unwrap_or(NO_CX), 0, &[])?);
    }
    images.push(ex_r.render(&tile, (640, 480), (320.0, 240.0))?);
    images.push(Image::new(raster, raster, 4));
    // The Windows build cooks the same movie without the console suffix.
    let jump_name = match context.source.platform {
        super::Platform::Linux | super::Platform::Mac => "BaseJump_PS3",
        super::Platform::Windows => "BaseJump",
    };
    let jump = movie_of(&package, &format!("{jump_name}.{jump_name}"))?;
    let jump_prefix = format!("{jump_name}.");
    let jump_r = Renderer {
        quality: context.quality,
        cooked: &context.source.cooked,
        package: &package,
        movie: &jump,
        prefix: &jump_prefix,
    };
    for character in [11, 15] {
        let items = jump_r.flat(character, 15, &[("NEW", None)])?;
        images.push(jump_r.render(&items, (96, 128), (48.0, 64.0))?);
    }
    images.push(r.render(&r.flat(181, 0, &[])?, (40, 32), (20.0, 16.0))?);
    images.push(r.render(&r.flat(183, 0, &[])?, (128, 40), (116.0, 20.0))?);
    for rank in 0..21 {
        images.push(r.render(&r.flat(204, rank * 5, &[])?, (64, 64), (32.0, 32.0))?);
    }
    for digit in 0..10 {
        images.push(r.render(&r.flat(225, digit * 5, &[])?, (64, 64), (32.0, 32.0))?);
    }

    let mut frames: Vec<Vec<Quad>> = images
        .iter()
        .enumerate()
        .map(|(index, image)| quad(index, image.width / raster, image.height / raster))
        .collect();
    let mut atlas = Image::new(2048 * raster, 1024 * raster, 4);
    for index in 29..images.len() {
        let i = index as i64;
        let position = if index >= 41 {
            (960 + (i - 41) % 8 * 128, 600 + (i - 41) / 8 * 64)
        } else if index == 29 {
            (0, 600)
        } else if (34..37).contains(&index) {
            (1600, (i - 34) * 96)
        } else if index < 39 {
            ((i - 30) % 5 * 400, (i - 30) / 5 * 300)
        } else {
            (720 + (i - 39) * 96, 600)
        };
        let size = if index >= 41 || (34..37).contains(&index) {
            (images[index].width, images[index].height)
        } else if index == 29 {
            (720 * raster, 408 * raster)
        } else if index < 39 {
            (400 * raster, 300 * raster)
        } else {
            (96 * raster, 128 * raster)
        };
        atlas.composite_at(
            &images[index].resize(size.0, size.1, Filter::Lanczos),
            position.0 * ri,
            position.1 * ri,
        );
        frames[index][0].bitmap = Bitmap::Id(29);
    }
    let glow = r.render(&r.flat(14, 0, &[])?, (480, 360), (240.0, 180.0))?;
    frames.push(quad(images.len(), glow.width / raster, glow.height / raster));
    images.push(glow);
    let warning = r.render(&r.flat(178, 0, &[])?, (320, 64), (160.0, 32.0))?;
    atlas.composite_at(&warning, 960 * ri, 944 * ri);
    frames.push(quad(29, warning.width / raster, warning.height / raster));
    images[29] = atlas;
    let mut effects = Image::new(512 * raster, 256 * raster, 4);
    effects.composite_at(&render_scanline(&movie, raster)?, 0, 0);
    let accent_info = movie
        .images
        .get(&148)
        .ok_or("no stage select accent bitmap")?;
    let accent = texture_rgba(
        &package,
        &context.source.cooked,
        &format!("stageSelect.{}", stem(&accent_info.file)),
    )?;
    effects.composite_at(&accent.resize(512 * raster, 4 * raster, Filter::Lanczos), 0, 24 * ri);
    // Character start buttons: the Start! background narrowed; the icons are CharacterSelect's (c245 bitmaps).
    let swf_image = |bitmap: u32| -> Result<Image, String> {
        let info = movie
            .images
            .get(&bitmap)
            .ok_or_else(|| format!("no stage select bitmap {bitmap}"))?;
        texture_rgba(
            &package,
            &context.source.cooked,
            &format!("stageSelect.{}", stem(&info.file)),
        )
    };
    let up = r.render(&r.flat(165, 0, &[])?, (352, 96), (176.0, 48.0))?;
    let over = r.render(&r.flat(165, 10, &[])?, (352, 96), (176.0, 48.0))?;
    let pieces = [
        narrow_button(&up, CHARA_RECTS[0].2),
        narrow_button(&over, CHARA_RECTS[1].2),
        narrow_button(&up, CHARA_RECTS[2].2),
        narrow_button(&over, CHARA_RECTS[3].2),
        swf_image(232)?.resize(CHARA_ICON.0 * raster, CHARA_ICON.1 * raster, Filter::Lanczos),
        swf_image(246)?.resize(CHARA_ICON.0 * raster, CHARA_ICON.1 * raster, Filter::Lanczos),
        Image::new(1, 1, 4),
    ];
    for (piece, (x, y, _, _)) in pieces.iter().zip(CHARA_RECTS) {
        effects.composite_at(piece, x * ri, y * ri);
    }
    let effects_index = images.len();
    images.push(effects);
    frames.push(vec![Quad {
        bitmap: Bitmap::Id(effects_index as u32),
        blend: 1,
        matrix: [1.0, 0.0, 0.0, 1.0, -384.0, -24.0],
        width: 768.0,
        height: 48.0,
        cx: NO_CX,
        projection: None,
        crop: None,
    }]);
    let timeline = timeline_of(&movie, 151)?;
    if timeline.frames.len() != 150 || timeline.label("loop") != Some(45) || movie.rate != 60.0 {
        return Err("unexpected submenu accent timeline".into());
    }
    for frame in 0..150 {
        frames.push(
            r.flat(151, frame, &[])?
                .into_iter()
                .filter(|item| item.source == Source::Bitmap(148))
                .map(|item| Quad {
                    bitmap: Bitmap::Id(effects_index as u32),
                    blend: 1,
                    matrix: item.matrix,
                    width: item.width,
                    height: item.height,
                    cx: item.cx,
                    projection: None,
                    crop: None,
                })
                .collect(),
        );
    }
    for (_, _, w, h) in CHARA_RECTS {
        frames.push(quad(effects_index, w, h));
    }
    for (_, _, w, h) in STRIP_RECTS {
        frames.push(quad(SELECT_BUTTON_STRIP, w, h));
    }
    // Two empty trailing frames: the EX caption and the stage titles / button and hub labels are game-drawn text.
    frames.push(Vec::new());
    frames.push(Vec::new());
    let events = vec![0; frames.len()];
    let bytes = write_movie(movie.rate, &frames, &events, &mut |bitmap| match bitmap {
        Bitmap::Id(index) => Ok(images[*index as usize].clone()),
        Bitmap::Name(name) => Err(format!("unexpected texture {name}")),
    })?;
    context.write("stage-select.bin", &bytes)?;

    // MN9D: per stage its name, then the Explain pages and the Advice pages (count + pages each); then the hub talk.
    let mut out = b"MN9D".to_vec();
    out.extend((STAGES.len() as u32).to_le_bytes());
    let mut groups: Vec<(Option<&str>, &Vec<Page>)> = Vec::new();
    for ((name, _), (explain, advice)) in STAGES.iter().zip(&pages) {
        groups.push((Some(name), explain));
        groups.push((None, advice));
    }
    groups.push((None, &hub_talk));
    for (name, entries) in groups {
        if let Some(name) = name {
            let mut fixed = [0u8; 64];
            fixed[..name.len()].copy_from_slice(name.as_bytes());
            out.extend(fixed);
        }
        write_pages(&mut out, entries)?;
    }
    context.write("stage-dialogue.bin", &out)?;

    let (ex_art, ex_text, _, _) = super::ex_mode::export(context)?;
    context.write("ex-mode.bin", &ex_art)?;
    context.write("ex-text.bin", &ex_text)?;
    context.write("ex-detail.bin", &super::ex_mode::export_detail(context)?)?;

    let mut audio = AudioExporter::new(context);
    let mut cues = Vec::new();
    for key in [
        "sys_cursor",
        "sys_select",
        "sys_cancel",
        "message_open",
        "message_close",
    ] {
        cues.push((key.to_owned(), audio.cue(&main_cue(key)?)?));
    }
    for (name, paths) in &voices {
        cues.push((name.clone(), audio.cue(paths)?));
    }
    let mut music = audio.music_entries(
        "stage_select",
        "bgm_stageselect_SF.bgm_stageselect.Cue_BGM_STAGESELECT",
    )?;
    music.extend(audio.music_entries("ex_mode", "EXMode.bgm_exmode.Cue_BGM_EXmode")?);
    context.write("select-audio.bin", &audio.write(&cues, &music, &[]))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn quality_button_crop_keeps_logical_source_regions() {
        for raster in [1, 2] {
            let source = Image::from_rgba(352 * raster, 96 * raster,
                (0..352 * raster * 96 * raster).flat_map(|i| {
                    [((i % (352 * raster)) / raster) as u8, 0, 0, 255]
                }).collect());
            for width in [86, 129] {
                let cropped = narrow_button(&source, width);
                assert_eq!((cropped.width, cropped.height), (width * raster, 96 * raster));
                assert_eq!(cropped.data[0], 47);
                assert_eq!(cropped.data[(cropped.width - 1) * 4], (305 - 1) as u8);
                assert_eq!(cropped.data[(cropped.width / 2) * 4], 176);
            }
        }
    }

    #[test]
    fn inverse_and_interp_match_numpy_samples() {
        // np.linalg.inv on macOS Accelerate (see the note on inv3).
        let m = [
            [-2.1938145353255925, 0.0, 347.43373693723265],
            [0.0, 1.582647713859684, -244.9309742605783],
            [0.0, 0.0, 1.0],
        ];
        let inv = inv3(m);
        assert_eq!(inv[0][2], 158.36969412989538);
        assert_eq!(inv[1][2], 154.76026162717704);
        assert_eq!(interp(127.5, &[0.0, 255.0], &[255.0, 0.0]), 127.5);
    }
}
