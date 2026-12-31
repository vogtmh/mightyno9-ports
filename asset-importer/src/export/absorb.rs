//! Absorb overlays (MN9Game Absorb.Absorb percent / combo / boss score clips, Technical.Technical rewards,
//! CokMain.CokMain's HUD combo counter) -> absorb.bin (MN9X v3).

use std::rc::Rc;

use super::message::{premultiply, timeline_of, xform};
use super::movie::{
    cx_mul, mat_mul, movie_of, shape_quads, stage_texture_quality, stem, texture_rgba, Bitmap, Instance,
    Quad, BLEND_ADD, STAGE_SCALE,
};
use super::Context;
use crate::swf::{Character, CxForm, Matrix, Movie, Timeline, IDENTITY, NO_CX};

const VIEW: Matrix = [STAGE_SCALE, 0.0, 0.0, STAGE_SCALE, 0.0, 0.0];
pub(super) const DIGITS: usize = 3;
/// Bitmap ids of the other movies are offset to keep them apart from Absorb.Absorb's.
const TECHNICAL: u32 = 1 << 16;
const COK_MAIN: u32 = 2 << 16;
/// ETechnicalPlayEffType Good..Sprinter, Amazing, FinePlay.
const TECHNICAL_TYPES: usize = 9;
/// MN9UITechnicalPlayEff.GetInitData ScoreRate (types 0..3 show it); the rest show their fixed reward score
/// (MN9PlayerPawn.PlayForcedBattleTimeClear / KillCount 5000, PlayFastRouteTimer 2000, PlayDifficultRoute 2000,
/// MN9BossPawn.SetFinePlayFlag 3000).
const TECHNICAL_SHOWN: [Shown; TECHNICAL_TYPES] = [
    Shown::Rate(1.5),
    Shown::Rate(2.0),
    Shown::Rate(2.5),
    Shown::Rate(3.0),
    Shown::Score(5000),
    Shown::Score(5000),
    Shown::Score(2000),
    Shown::Score(2000),
    Shown::Score(3000),
];

#[derive(Clone, Copy)]
enum Shown {
    Rate(f64),
    Score(u32),
}

fn ended(sink: &[String], name: &str) -> bool {
    sink.iter().any(|action| action.contains(name))
}

fn root_clip(movie: &Movie, name: &str) -> Result<Rc<Timeline>, String> {
    let place = movie.root.frames[0]
        .place
        .iter()
        .find(|place| place.name.as_deref() == Some(name))
        .ok_or_else(|| format!("root clip {name} not found"))?;
    sprite(movie, place.character.ok_or("root clip without character")?)
}

pub(super) fn sprite(movie: &Movie, character: u16) -> Result<Rc<Timeline>, String> {
    match movie.character(character as u32)? {
        Character::Sprite(timeline) => Ok(timeline.clone()),
        _ => Err(format!("character {character} is not a sprite")),
    }
}

pub(super) fn label(timeline: &Timeline, name: &str) -> Result<usize, String> {
    timeline
        .label(name)
        .ok_or_else(|| format!("label {name} not found"))
}

/// gotoAndPlay forward from a fresh clip: the display-list tags of every frame up to the target, no actions.
pub(super) fn goto(movie: &Movie, inst: &mut Instance, frame: usize) -> Result<(), String> {
    let timeline = inst.timeline.clone();
    let mut sink = Vec::new();
    for k in (inst.frame + 1) as usize..=frame {
        inst.apply_frame(movie, &timeline.frames[k], false, &mut sink)?;
    }
    inst.frame = frame as i64;
    Ok(())
}

pub(super) struct Slots<'a> {
    character: u16,
    depths: &'a [u16],
}

/// Instance.quads, but the digit clips (slot character at slot depths) report their transform instead.
pub(super) fn collect(
    movie: &Movie,
    inst: &Instance,
    matrix: &Matrix,
    cx: &CxForm,
    out: &mut Vec<Quad>,
    slots: Option<&Slots>,
    found: &mut [Option<(Matrix, CxForm)>],
) -> Result<(), String> {
    let start = out.len();
    collect_blend(movie, inst, matrix, cx, 1, out, slots, found)?;
    if out[start..].iter().any(|q| q.blend == BLEND_ADD) {
        return Err("additive blend in the absorb movie".into());
    }
    Ok(())
}

/// collect, keeping additive items (stored as ~texture).
#[allow(clippy::too_many_arguments)]
fn collect_blend(
    movie: &Movie,
    inst: &Instance,
    matrix: &Matrix,
    cx: &CxForm,
    blend: u8,
    out: &mut Vec<Quad>,
    slots: Option<&Slots>,
    found: &mut [Option<(Matrix, CxForm)>],
) -> Result<(), String> {
    for (depth, item) in &inst.items {
        let m = mat_mul(matrix, &item.matrix);
        let c = cx_mul(cx, &item.cx);
        let blend = if item.blend == BLEND_ADD {
            BLEND_ADD
        } else {
            blend
        };
        let character = item
            .character
            .ok_or("display list item without character")?;
        match movie.character(character as u32)? {
            Character::Sprite(_) => {
                let slot = slots
                    .filter(|slots| slots.character == character)
                    .and_then(|slots| slots.depths.iter().position(|d| d == depth));
                if let Some(slot) = slot {
                    found[slot] = Some((m, c));
                } else if let Some(child) = &item.instance {
                    collect_blend(movie, child, &m, &c, blend, out, slots, found)?;
                }
            }
            Character::Shape(shape) => shape_quads(movie, shape, &m, &c, blend, out)?,
            _ => {}
        }
    }
    Ok(())
}

type Frames = Vec<Vec<Quad>>;
type SlotFrames = Vec<Vec<Option<(Matrix, CxForm)>>>;

/// Frames of a playing clip until it calls end_call (that frame shows nothing more).
fn run_clip(
    movie: &Movie,
    inst: &mut Instance,
    sink: &mut Vec<String>,
    end_call: &str,
    slots: Option<&Slots>,
) -> Result<(Frames, SlotFrames), String> {
    let (mut frames, mut slot_frames) = (Vec::new(), Vec::new());
    let count = slots.map_or(0, |slots| slots.depths.len());
    loop {
        let mut out = Vec::new();
        let mut found = vec![None; count];
        collect_blend(movie, inst, &VIEW, &NO_CX, 1, &mut out, slots, &mut found)?;
        if ended(sink, end_call) {
            return Ok((frames, slot_frames));
        }
        frames.push(out);
        slot_frames.push(found);
        sink.clear();
        inst.advance(movie, sink)?;
        if frames.len() > 600 {
            return Err(format!("{end_call} never called"));
        }
    }
}

fn child(inst: &mut Instance, depth: u16) -> Result<&mut Instance, String> {
    inst.items
        .get_mut(&depth)
        .and_then(|item| item.instance.as_mut())
        .ok_or_else(|| format!("no clip at depth {depth}"))
}

/// Technical SetNum: digits prefix<min>..prefix<max>, ones first; the first unused digit shows `head`, the
/// rest are hidden (bFillZero false). Every shown digit stops on its label like gotoAndPlay's 5-frame stop.
fn technical_set_num(
    movie: &Movie,
    clip: &mut Instance,
    prefix: &str,
    min: usize,
    max: usize,
    value: u32,
    head: &str,
) -> Result<(), String> {
    let mut rest = value;
    let mut head_shown = false;
    for k in min..=max {
        let name = format!("{prefix}{k}");
        let depth = *clip
            .items
            .iter()
            .find(|(_, item)| item.name.as_deref() == Some(&name))
            .ok_or_else(|| format!("technical: no {name} clip"))?
            .0;
        let target = if rest == 0 {
            if k == min {
                Some("num0".to_owned())
            } else if !head_shown {
                head_shown = true;
                Some(head.to_owned())
            } else {
                None
            }
        } else {
            let digit = format!("num{}", rest % 10);
            rest /= 10;
            Some(digit)
        };
        match target {
            Some(target) => {
                let digit = child(clip, depth)?;
                let frame = label(&digit.timeline.clone(), &target)?;
                goto(movie, digit, frame)?;
                digit.stopped = true;
            }
            None => {
                clip.items.remove(&depth);
            }
        }
    }
    Ok(())
}

/// Technical.Technical Init: word<EffType + 1>, then SetRate (numMulti, num hidden) or SetScore (num, numMulti
/// hidden); DispTime 0 plays straight to EndTechnicalPlayEff.
fn technical_frames(movie: &Movie, effect_type: usize, shown: Shown) -> Result<Frames, String> {
    let timeline = root_clip(movie, "technical")?;
    let mut sink = Vec::new();
    let mut inst = Instance::new(timeline.clone());
    inst.apply_frame(movie, &timeline.frames[0], false, &mut sink)?;
    let named = |name: &str| {
        timeline.frames[0]
            .place
            .iter()
            .rev()
            .find(|place| place.name.as_deref() == Some(name))
            .map(|place| place.depth)
            .ok_or_else(|| format!("technical: no {name} clip"))
    };
    let word = child(&mut inst, named("word")?)?;
    let target = label(&word.timeline.clone(), &format!("word{}", effect_type + 1))?;
    goto(movie, word, target)?;
    let (multi, number) = (named("numMulti")?, named("num")?);
    let hidden = match shown {
        Shown::Rate(rate) => {
            let clip = child(&mut inst, multi)?;
            technical_set_num(
                movie,
                clip,
                "integer",
                0,
                3,
                rate.floor() as u32,
                "numMulti",
            )?;
            let depth = *clip
                .items
                .iter()
                .find(|(_, item)| item.name.as_deref() == Some("decimal0"))
                .ok_or("technical: no decimal0 clip")?
                .0;
            let digit = child(clip, depth)?;
            let tenths = (rate * 10.0).floor() as u32 % 10;
            let frame = label(&digit.timeline.clone(), &format!("num{tenths}"))?;
            goto(movie, digit, frame)?;
            digit.stopped = true;
            number
        }
        Shown::Score(score) => {
            let clip = child(&mut inst, number)?;
            technical_set_num(movie, clip, "digit", 1, 6, score, "numPlus")?;
            multi
        }
    };
    let mut frames = Vec::new();
    for (index, frame) in timeline.frames[..timeline.frames.len() - 1]
        .iter()
        .enumerate()
    {
        if index > 0 {
            inst.apply_frame(movie, frame, false, &mut sink)?;
            for item in inst.items.values_mut() {
                if let Some(child) = &mut item.instance {
                    child.advance(movie, &mut sink)?;
                }
            }
        }
        inst.items.remove(&hidden);
        let mut out = Vec::new();
        inst.quads(movie, &VIEW, &NO_CX, 1, &mut out)?;
        frames.push(out);
    }
    Ok(frames)
}

pub(super) fn bitmap_id(quad: &Quad) -> u32 {
    match quad.bitmap {
        Bitmap::Id(id) => id,
        Bitmap::Name(_) => unreachable!("absorb quads come from SWF bitmaps"),
    }
}

struct MovieOut {
    frames: Frames,
    slots: SlotFrames,
    slot_count: usize,
    digit_set: u32,
}

impl MovieOut {
    fn plain(frames: Frames) -> Self {
        Self {
            frames,
            slots: Vec::new(),
            slot_count: 0,
            digit_set: 0,
        }
    }
}

/// [digit 0..9][frame]: a digit clip played from its label `prefix<d>` for `frames` frames (it stops itself).
type DigitSet = Vec<Vec<Vec<Quad>>>;

fn digit_set(
    movie: &Movie,
    timeline: &Rc<Timeline>,
    prefix: &str,
    frames: usize,
) -> Result<DigitSet, String> {
    let mut set = Vec::new();
    for d in 0..10 {
        let mut sink = Vec::new();
        let mut inst = Instance::new(timeline.clone());
        inst.advance(movie, &mut sink)?;
        goto(movie, &mut inst, label(timeline, &format!("{prefix}{d}"))?)?;
        let mut digit = Vec::new();
        for f in 0..frames {
            if f > 0 {
                inst.advance(movie, &mut sink)?;
            }
            let mut out = Vec::new();
            collect_blend(movie, &inst, &IDENTITY, &NO_CX, 1, &mut out, None, &mut [])?;
            digit.push(out);
        }
        set.push(digit);
    }
    Ok(set)
}

fn named_place<'a>(
    timeline: &'a Timeline,
    frame: usize,
    name: &str,
) -> Result<&'a crate::swf::Place, String> {
    timeline.frames[frame]
        .place
        .iter()
        .rev()
        .find(|place| place.name.as_deref() == Some(name))
        .ok_or_else(|| format!("no {name} clip"))
}

/// CokMain comboAll (MN9CokMain.ASComboSetCombo): its whole timeline (openCombo .. closeCombo) where
/// MN9CokMain.InitPl puts it (ASComboSetPos(1400, 160) outside race mode), the Perfect digit clips as slots (the
/// plain ones stay hidden: the combo ball sets bPerfect).
fn hud_combo(movie: &Movie) -> Result<(MovieOut, DigitSet), String> {
    let root = named_place(&movie.root, 0, "comboAll")?;
    let mut placement = root.matrix.unwrap_or(IDENTITY);
    placement[4] = 1400.0;
    placement[5] = 160.0;
    let place_matrix = mat_mul(&VIEW, &placement);
    let timeline = sprite(movie, root.character.ok_or("comboAll without character")?)?;
    let open = label(&timeline, "openCombo")?;
    let combo = named_place(&timeline, open, "combo")?;
    let inner = sprite(movie, combo.character.ok_or("combo without character")?)?;
    let names = ["oneDigitPerfect", "twoDigitsPerfect", "threeDigitsPerfect"];
    let mut depths = Vec::new();
    for name in names {
        depths.push(named_place(&inner, 0, name)?.depth);
    }
    let digit_char = named_place(&inner, 0, names[0])?
        .character
        .ok_or("digit without character")?;
    let slots = Slots {
        character: digit_char,
        depths: &depths,
    };
    let mut sink = Vec::new();
    let mut inst = Instance::new(timeline.clone());
    let (mut frames, mut slot_frames) = (Vec::new(), Vec::new());
    for _ in 0..timeline.frames.len() {
        inst.stopped = false;
        inst.advance(movie, &mut sink)?;
        let mut out = Vec::new();
        let mut found = vec![None; DIGITS];
        collect_blend(
            movie,
            &inst,
            &place_matrix,
            &NO_CX,
            1,
            &mut out,
            Some(&slots),
            &mut found,
        )?;
        frames.push(out);
        slot_frames.push(found);
    }
    let digits = digit_set(movie, &sprite(movie, digit_char)?, "count", 9)?;
    Ok((
        MovieOut {
            frames,
            slots: slot_frames,
            slot_count: DIGITS,
            digit_set: 2,
        },
        digits,
    ))
}

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "Absorb.Absorb")?;

    let mut movies: Vec<MovieOut> = Vec::new();
    let percent = root_clip(&movie, "percent")?;
    for level in 0..10 {
        let mut sink = Vec::new();
        let mut inst = Instance::new(percent.clone());
        inst.frame = label(&percent, &format!("{}pct", (10 - level) * 10))? as i64 - 1;
        // InitPercent's gotoAndPlay: the label frame (and the new clip's first frame) at once.
        inst.advance(&movie, &mut sink)?;
        let (frames, _) = run_clip(&movie, &mut inst, &mut sink, "EndPercent", None)?;
        movies.push(MovieOut::plain(frames));
    }

    let combo = root_clip(&movie, "combo_ani")?;
    let mut sink = Vec::new();
    let mut inst = Instance::new(combo.clone());
    inst.advance(&movie, &mut sink)?;
    let inner = timeline_of(
        &movie,
        combo.frames[0].place[0]
            .character
            .ok_or("combo clip without character")?,
    )?;
    let named = |name: &str| {
        inner.frames[0]
            .place
            .iter()
            .rev()
            .find(|place| place.name.as_deref() == Some(name))
            .ok_or_else(|| format!("combo: no {name} clip"))
    };
    let mut depths = Vec::new();
    for k in 0..DIGITS {
        depths.push(named(&format!("digit{k}"))?.depth);
    }
    let digit_char = named("digit0")?
        .character
        .ok_or("digit0 without character")?;
    let slots = Slots {
        character: digit_char,
        depths: &depths,
    };
    let (frames, slot_frames) = run_clip(&movie, &mut inst, &mut sink, "EndCombo", Some(&slots))?;
    if slot_frames.iter().flatten().any(Option::is_none) {
        return Err("combo digit clip missing on a frame".into());
    }
    movies.push(MovieOut {
        frames,
        slots: slot_frames,
        slot_count: DIGITS,
        digit_set: 0,
    });
    let mut digit_sets = vec![digit_set(&movie, &sprite(&movie, digit_char)?, "num", 1)?];

    let technical = movie_of(&package, "Technical.Technical")?;
    for (effect, shown) in TECHNICAL_SHOWN.iter().enumerate() {
        let mut frames = technical_frames(&technical, effect, *shown)?;
        for quad in frames.iter_mut().flatten() {
            quad.bitmap = Bitmap::Id(bitmap_id(quad) + TECHNICAL);
        }
        movies.push(MovieOut::plain(frames));
    }

    // InitScore: SetNum(score_ani.score, Score, 6, false) on digit0..5 (ones first), playing their 30-frame labels.
    let score = root_clip(&movie, "score_ani")?;
    let mut sink = Vec::new();
    let mut inst = Instance::new(score.clone());
    inst.advance(&movie, &mut sink)?;
    let inner = timeline_of(
        &movie,
        named_place(&score, 0, "score")?
            .character
            .ok_or("score clip without character")?,
    )?;
    let mut depths = Vec::new();
    for k in 0..6 {
        depths.push(named_place(inner, 0, &format!("digit{k}"))?.depth);
    }
    let score_digit = named_place(inner, 0, "digit0")?
        .character
        .ok_or("score digit without character")?;
    let slots = Slots {
        character: score_digit,
        depths: &depths,
    };
    let (frames, slot_frames) = run_clip(&movie, &mut inst, &mut sink, "EndScore", Some(&slots))?;
    if slot_frames.iter().flatten().any(Option::is_none) {
        return Err("score digit clip missing on a frame".into());
    }
    movies.push(MovieOut {
        frames,
        slots: slot_frames,
        slot_count: 6,
        digit_set: 1,
    });
    digit_sets.push(digit_set(&movie, &sprite(&movie, score_digit)?, "num", 30)?);

    let cok_main = movie_of(&package, "CokMain.CokMain")?;
    let (mut hud, mut hud_digits) = hud_combo(&cok_main)?;
    for quad in hud
        .frames
        .iter_mut()
        .flatten()
        .chain(hud_digits.iter_mut().flatten().flatten())
    {
        quad.bitmap = Bitmap::Id(bitmap_id(quad) + COK_MAIN);
    }
    movies.push(hud);
    digit_sets.push(hud_digits);
    for rate in [technical.rate, cok_main.rate] {
        if rate != movie.rate {
            return Err(format!(
                "movie rate {rate} differs from Absorb's {}",
                movie.rate
            ));
        }
    }

    let mut bitmaps: Vec<u32> = movies
        .iter()
        .flat_map(|m| m.frames.iter().flatten())
        .chain(digit_sets.iter().flatten().flatten().flatten())
        .map(bitmap_id)
        .collect();
    bitmaps.sort_unstable();
    bitmaps.dedup();
    let mut images = Vec::new();
    for &id in &bitmaps {
        let (owner, prefix, bitmap) = if id >= COK_MAIN {
            (&cok_main, "CokMain.", id - COK_MAIN)
        } else if id >= TECHNICAL {
            (&technical, "Technical.", id - TECHNICAL)
        } else {
            (&movie, "Absorb.", id)
        };
        let info = owner
            .images
            .get(&bitmap)
            .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
        let rgba = texture_rgba(
            &package,
            &context.source.cooked,
            &format!("{prefix}{}", stem(&info.file)),
        )?;
        images.push(premultiply(&stage_texture_quality(
            &rgba,
            info.width as f64,
            info.height as f64,
            context.quality,
        )));
    }

    // Additive quads store ~texture (src/message_window.h).
    let quad = |q: &Quad| -> Vec<u8> {
        let index = bitmaps.binary_search(&bitmap_id(q)).unwrap() as i32;
        let index = if q.blend == BLEND_ADD { !index } else { index };
        let mut out = index.to_le_bytes().to_vec();
        out.extend((q.width as f32).to_le_bytes());
        out.extend((q.height as f32).to_le_bytes());
        out.extend(xform(&q.matrix, &q.cx));
        out
    };
    let hidden = CxForm {
        mul: [1.0, 1.0, 1.0, 0.0],
        add: [0.0; 4],
    };

    let mut out = b"MN9X".to_vec();
    for value in [3, images.len() as u32, movies.len() as u32] {
        out.extend(value.to_le_bytes());
    }
    out.extend((movie.rate as f32).to_le_bytes());
    out.extend((digit_sets.len() as u32).to_le_bytes());
    super::message::write_textures(&mut out, &images);
    for set in &digit_sets {
        let frames = set[0].len();
        let total: usize = set.iter().flatten().map(Vec::len).sum();
        out.extend((frames as u32).to_le_bytes());
        out.extend((total as u32).to_le_bytes());
        let mut first = 0u32;
        for quads in set.iter().flatten() {
            out.extend(first.to_le_bytes());
            out.extend((quads.len() as u32).to_le_bytes());
            first += quads.len() as u32;
        }
        for q in set.iter().flatten().flatten() {
            out.extend(quad(q));
        }
    }
    for m in &movies {
        let mut ranges = Vec::new();
        let mut quads = Vec::new();
        let mut count = 0u32;
        for frame in &m.frames {
            ranges.push((count, frame.len() as u32));
            for q in frame {
                quads.extend(quad(q));
                count += 1;
            }
        }
        for value in [
            m.frames.len() as u32,
            count,
            m.slot_count as u32,
            m.digit_set,
        ] {
            out.extend(value.to_le_bytes());
        }
        for (first, length) in ranges {
            out.extend(first.to_le_bytes());
            out.extend(length.to_le_bytes());
        }
        out.extend(quads);
        for frame in &m.slots {
            for slot in frame {
                let (matrix, cx) = slot.unwrap_or((IDENTITY, hidden));
                out.extend(xform(&matrix, &cx));
            }
        }
    }
    context.write("absorb.bin", &out)
}
