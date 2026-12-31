use std::collections::{BTreeSet, HashMap};
use super::super::{audio::AudioExporter, exporter::{int_array, name_value, object_value}, message, movie, Context};
use crate::ue3::package::{props_array, read_props, Reader};

// Port layout (larger than the original 24/32 px two-backers-per-row roll): backer numbers, backer names, staff.
const FONT_SCALES: [f64; 3] = [1.25, 1.6, 1.9];
const NUMBER: u32 = 0;
const NAME: u32 = 1;
const STAFF: u32 = 2;
const ALIGN_LEFT: u32 = 1 << 8;
const ALIGN_RIGHT: u32 = 2 << 8;
const CYAN: u32 = 1 << 16;
const DIM: u32 = 2 << 16;
// Staff lines sit as tightly as the original's (28 of 720 px at its smaller font); its 2.6 lines per second.
const STAFF_PITCH: f32 = 32.0;
const BACKER_PITCH: f32 = 32.0;
const STAFF_SPEED: f32 = 83.0;
const BACKER_SPEED: f32 = 120.0;
const WRAP_WIDTH: f32 = 880.0;

struct Row { y: f32, x: f32, width: f32, flags: u32, text: String }

/// Glyph cell heights and advances per font from font_records' output (28-byte records, then 12 bytes per glyph).
fn metrics(records: &[u8], fonts: usize) -> (Vec<f32>, Vec<Vec<f32>>) {
    let mut at = 0;
    let (mut cells, mut result) = (Vec::new(), Vec::new());
    for _ in 0..fonts {
        cells.push(u32::from_le_bytes(records[at + 12..at + 16].try_into().unwrap()) as f32);
        let count = u32::from_le_bytes(records[at + 24..at + 28].try_into().unwrap()) as usize;
        at += 28;
        result.push((0..count).map(|glyph| f32::from_le_bytes(records[at + glyph * 12 + 8..at + glyph * 12 + 12]
            .try_into().unwrap())).collect());
        at += count * 12;
    }
    (cells, result)
}

/// Greedy word wrap of a centred line to WRAP_WIDTH.
fn wrap(text: &str, width: &dyn Fn(&str) -> f32) -> Vec<String> {
    let mut lines: Vec<String> = Vec::new();
    for word in text.split(' ') {
        match lines.last_mut() {
            Some(line) if width(&format!("{line} {word}")) <= WRAP_WIDTH => { line.push(' '); line.push_str(word); }
            _ => lines.push(word.to_owned()),
        }
    }
    lines
}

pub(super) fn export(ctx: &Context) -> Result<(), String> {
    let package = ctx.resolver.package("AfterEv08_Persistent00")?;
    let index = package.lookup("Credit.CreditArchetype").ok_or("missing original credits")?;
    let props = package.read_object(index)?.0;
    let blocks = int_array(props.raw("CreditBlockDataArchetypeArray").ok_or("missing credit blocks")?);
    let mut source = Vec::new();
    let mut alphabet = BTreeSet::new();
    for block in &blocks {
        let block = package.read_object(*block)?.0;
        let mut rows = Vec::new();
        for row in props_array(&package.names, block.raw("CreditDataArray").ok_or("missing credit rows")?)? {
            let raw = row.raw("TextArray").ok_or("missing credit text")?;
            let mut reader = Reader::new(raw, 0);
            let count = reader.i32()?;
            if !(0..=16).contains(&count) { return Err("invalid credit columns".into()); }
            let texts = (0..count).map(|_| reader.fstring()).collect::<Result<Vec<_>, _>>()?;
            let kind = name_value(&row, "Type").unwrap_or_default();
            let kind = kind.rsplit('_').next().unwrap_or_default().to_owned();
            // ECreditDataType_None rows are blank lines; their texts are template placeholders (StaffA000...).
            if kind != "None" { for text in &texts { alphabet.extend(text.chars()); } }
            alphabet.insert(' ');
            rows.push((kind, texts));
        }
        source.push(rows);
    }
    if source.is_empty() || alphabet.len() > 65535 { return Err("invalid original credit repertoire".into()); }
    let characters: Vec<_> = alphabet.into_iter().map(Some).collect();
    let mapping: HashMap<_, _> = characters.iter().enumerate().map(|(index, character)| (character.unwrap(), index as u32)).collect();
    let movie = movie::movie_of(&package, "Credit.Credit")?;
    let mut textures = message::Textures::new(&package, &ctx.source.cooked, &movie, "Credit.");
    textures.quality = ctx.quality;
    let sizes = message::text_sizes(&movie);
    let normal = *sizes.first().ok_or("credits movie without font sizes")?;
    let font_sizes: Vec<f64> = FONT_SCALES.iter().map(|scale| (normal * scale).round()).collect();
    let fonts = message::font_records_for_characters(ctx, &font_sizes, &mut textures, &characters, 0)?;
    if textures.images.iter().any(|image| image.width > 4096 || image.height > 4096) {
        return Err("credit glyph atlas exceeds Vita texture dimensions".into());
    }
    let (cells, advances) = metrics(&fonts, font_sizes.len());
    // The small font's baseline on the larger one's (glyph cells are top-aligned, the baseline ~80% down).
    let number_drop = (cells[NAME as usize] - cells[NUMBER as usize]) * 0.8;
    let role_drop = (cells[STAFF as usize] - cells[NUMBER as usize]) * 0.8;
    let staff_width = |text: &str| -> f32 {
        text.chars().map(|character| advances[STAFF as usize][mapping[&character] as usize]).sum()
    };
    let mut rows = Vec::new();
    let mut ends = Vec::new();
    let mut speeds = Vec::new();
    let mut y = 0.0f32;
    for (index, block) in source.iter().enumerate() {
        let staff = index == 0;
        let pitch = if staff { STAFF_PITCH } else { BACKER_PITCH };
        let centred = |rows: &mut Vec<Row>, y: &mut f32, text: &str, flags: u32| {
            for line in wrap(text, &staff_width) {
                rows.push(Row { y: *y, x: 480.0, width: 920.0, flags: STAFF | flags, text: line });
                *y += STAFF_PITCH;
            }
        };
        for (kind, texts) in block {
            match (kind.as_str(), texts.len()) {
                ("None", _) | (_, 0) => y += pitch,
                ("Job", _) => centred(&mut rows, &mut y, &texts[0], CYAN),
                // The character in small type beside the first voice actor; further actors follow in that column.
                ("CV", 2) => {
                    rows.push(Row { y, x: 497.0, width: 448.0, flags: STAFF | ALIGN_LEFT, text: texts[1].clone() });
                    rows.push(Row { y: y + role_drop, x: 462.0, width: 448.0, flags: NUMBER | ALIGN_RIGHT,
                                    text: texts[0].clone() });
                    y += STAFF_PITCH;
                }
                ("CV", _) => for text in texts {
                    rows.push(Row { y, x: 497.0, width: 448.0, flags: STAFF | ALIGN_LEFT, text: text.clone() });
                    y += STAFF_PITCH;
                },
                // One backer per line: "Mighty No. N" then the name.
                ("Backer", _) => for pair in texts.chunks(2) {
                    if let Some(name) = pair.get(1) {
                        rows.push(Row { y, x: 492.0, width: 448.0, flags: NAME | ALIGN_LEFT, text: name.clone() });
                    }
                    rows.push(Row { y: y + number_drop, x: 468.0, width: 448.0, flags: NUMBER | ALIGN_RIGHT | DIM,
                                    text: pair[0].clone() });
                    y += BACKER_PITCH;
                },
                _ => for text in texts { centred(&mut rows, &mut y, text, 0); },
            }
        }
        ends.push(y);
        speeds.push(if staff { STAFF_SPEED } else { BACKER_SPEED });
    }
    rows.retain(|row| !row.text.is_empty());
    let mut units = Vec::new();
    let mut records = Vec::new();
    for row in &rows {
        for value in [row.y, row.x, row.width] { records.extend(value.to_le_bytes()); }
        for value in [units.len() as u32, row.text.chars().count() as u32, row.flags] { records.extend(value.to_le_bytes()); }
        units.extend(row.text.chars().map(|character| mapping[&character]));
    }
    // Seconds until the last line has left the top, then the original LastStopTime.
    let mut duration = 5.0;
    let mut start = 0.0;
    for (index, end) in ends.iter().enumerate() {
        let end = if index + 1 == ends.len() { end + 544.0 } else { *end };
        duration += (end - start) / speeds[index];
        start = end;
    }
    let mut out = b"MN9R".to_vec();
    for value in [2, rows.len() as u32, units.len() as u32] { out.extend(value.to_le_bytes()); }
    for value in [duration, speeds[0]] { out.extend(value.to_le_bytes()); }
    for value in [font_sizes.len() as u32, ends.len() as u32] { out.extend(value.to_le_bytes()); }
    out.extend(records);
    for end in ends { out.extend(end.to_le_bytes()); }
    for speed in speeds { out.extend(speed.to_le_bytes()); }
    out.extend(fonts);
    for unit in units { out.extend(unit.to_le_bytes()); }
    ctx.write("story/30/scene.bin", &out)?;
    let mut art = b"MN9U".to_vec();
    for value in [1, textures.images.len() as u32, 1, 0] { art.extend(value.to_le_bytes()); }
    art.extend(30.0f32.to_le_bytes());
    message::write_textures(&mut art, &textures.images);
    art.extend([0u8; 12]);
    ctx.write("story/30/art.bin", &art)?;
    let bgm = props.raw("BGM").ok_or("credits without BGM")?;
    let bgm = read_props(&package.names, &mut Reader::new(bgm, 0), bgm.len())?;
    let cue = object_value(&bgm, "TheSoundCue");
    let mut audio = AudioExporter::new(ctx);
    let music = audio.music_entries("laboratory", &format!("AfterEv08_Persistent00.{}", package.full_path(cue)))?;
    ctx.write("story/30/audio.bin", &AudioExporter::new(ctx).write(&[], &[], &[]))?;
    // The same bank as story/music/cue_bgm_staffroll.bin (one copy in data.pak).
    ctx.write("story/30/music.bin", &audio.write(&[], &music, &[]))?;
    println!("      credits: {} text columns, {} Unicode glyphs, source font sizes {sizes:?}", rows.len(), characters.len());
    Ok(())
}