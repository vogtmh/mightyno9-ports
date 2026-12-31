//! The EX Mode screen (EXMode.upk EX.EX, MN9UIEX) -> ex-mode.bin and ex-text.bin.
//!
//! ex-mode.bin is an MN9U movie with one frame per piece, each placed at its screen position (src/ex_mode.h EX_*
//! frames): the tab bar per selected mode, the panels, then the challenge slots and ranking
//! rows (frames sharing one texture each). Static labels are baked in; values are drawn by the game.
//! ex-text.bin: the solo challenges' names and rules (MN9ChallengeContentTextData ChallengeSingleCTD001..).
//! ex-detail.bin: the challenge info box (MN9Game.upk ChallengeDetail.ChallengeDetail, MN9UIChallengeDetail) of the EX
//! screen and the pause menu, an MN9U movie of pieces (src/ex_detail.h EX_DETAIL_*).

use super::frontend::font_labels_at_raster;
use super::menu::{flatten, Item, Source};
use super::message::{encode_message, sorted_placements};
use super::movie::{cx_mul, mat_mul, movie_of, texture_rgba, write_movie, Bitmap, Quad};
use super::stage_select::Renderer;
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{Character, CxForm, Matrix, Movie, Timeline, IDENTITY, NO_CX};

/// The modes kept from MN9UIEX's five tabs (EXGuideData: ChallengeSingle, ChallengeCoop, BossRush, RaceBattle,
/// Ranking) with their original tab number; Co-op and Race Battle need a second player or the online service, and the
/// online leaderboards become this save's records.
const MODES: [(&str, usize); 3] = [("Challenge (Solo)", 1), ("Boss Rush", 3), ("Records", 5)];
/// Original tab count and spacing (textTab x step 336 at tabAll_ani's .88 scale, view px).
const TABS: usize = 5;
const TAB_STEP: f64 = 336.0 * 0.88 / 2.0;
/// The three kept tabs, enlarged to about the width of the original's five, and the top of their plates (view px).
const TAB_ZOOM: f64 = 1.5;
const TAB_TOP: f64 = 20.0;
/// The original grid has 52 slots; the game data defines fewer solo challenges.
const MAX_SLOTS: usize = 52;
const VIEW: (usize, usize) = (960, 540);

/// A text field met while walking: the name of the placement holding it, matrix to stage px, bounds, alignment.
struct Field {
    parent: String,
    matrix: Matrix,
    bounds: [f64; 4],
    center: bool,
}

/// Per placement name: Some(Some(frame)) shows it at that frame, Some(None) hides it, None = frame 0.
type Choose<'a> = &'a dyn Fn(&str) -> Option<Option<usize>>;

/// Items are collected only inside a placement named `target` (all with None).
#[allow(clippy::too_many_arguments)]
fn walk(
    movie: &Movie,
    cid: u16,
    m: &Matrix,
    cx: &CxForm,
    frame: usize,
    parent: &str,
    choose: Choose,
    target: Option<&str>,
    items: &mut Vec<Item>,
    fields: &mut Vec<Field>,
) -> Result<(), String> {
    match movie.character(cid as u32)? {
        Character::Sprite(timeline) => {
            let frame = frame.min(timeline.frames.len().saturating_sub(1));
            for (_, place) in sorted_placements(timeline, frame) {
                let Some(child) = place.character else { continue };
                let name = place.name.clone().unwrap_or_default();
                let child_frame = match choose(&name) {
                    Some(None) => continue,
                    Some(Some(f)) => f,
                    None => 0,
                };
                walk(
                    movie,
                    child,
                    &mat_mul(m, &place.matrix.unwrap_or(IDENTITY)),
                    &cx_mul(cx, &place.cx.unwrap_or(NO_CX)),
                    child_frame,
                    if name.is_empty() || name == "text" { parent } else { &name },
                    choose,
                    if target == Some(name.as_str()) { None } else { target },
                    items,
                    fields,
                )?;
            }
        }
        Character::Text(text) => fields.push(Field {
            parent: parent.to_owned(),
            matrix: *m,
            bounds: text.bounds,
            center: text.initial.as_deref().is_some_and(|html| html.contains("align=\"center\"")),
        }),
        _ if target.is_none() => items.extend(flatten(movie, cid, m, cx, 0, &[])?),
        _ => {}
    }
    Ok(())
}

/// Always hidden: the second player's name plate, the online signal icon, Call's and the random character's card faces, the costume tag (a key hint),
/// the ranking's dark backdrop, filter dials and LB / RB page keys (L / R only switch the mode tabs), the popup and the wait icon.
fn hidden(name: &str) -> bool {
    name == "userName_ani2"
        || name.starts_with("dialAll")
        || matches!(
            name,
            "ping" | "costume" | "charaFaceCall" | "charaFaceRandom" | "charaNameCall" | "charaNameRandom" | "roleSub" | "black"
                | "reconfirm" | "waitIcon" | "headerLB" | "headerRB"
        )
}

fn numbered(name: &str, prefix: &str) -> bool {
    name.strip_prefix(prefix).is_some_and(|rest| rest.parse::<usize>().is_ok())
}

struct Ex<'a> {
    context: &'a Context,
    movie: &'a Movie,
    renderer: Renderer<'a>,
    images: Vec<Image>,
    frames: Vec<Vec<Quad>>,
}

struct Canvas {
    image: Image,
    logical: Image,
}

fn crop_canvas(canvas: &Canvas) -> Option<(Image, (usize, usize, usize, usize))> {
    let bounds @ (x0, y0, x1, y1) = alpha_bbox(&canvas.logical)?;
    let raster = canvas.image.width / canvas.logical.width;
    Some((canvas.image.crop((x0 * raster) as i64, (y0 * raster) as i64,
        (x1 * raster) as i64, (y1 * raster) as i64), bounds))
}

#[test]
fn quality_ex_crop_preserves_logical_fringe_without_upscaling_art() {
    let mut logical = Image::new(12, 12, 4);
    for (x, y) in [(2, 3), (8, 7)] {
        logical.data[(y * 12 + x) * 4 + 3] = 1;
    }
    let mut source = Image::new(24, 24, 4);
    source.data[(10 * 24 + 9) * 4..(10 * 24 + 9) * 4 + 4].copy_from_slice(&[42, 0, 0, 255]);
    let (low, low_bounds) = crop_canvas(&Canvas { image: logical.clone(), logical: logical.clone() }).unwrap();
    let (high, high_bounds) = crop_canvas(&Canvas { image: source, logical }).unwrap();
    assert_eq!(low_bounds, high_bounds);
    assert_eq!((high.width, high.height), (low.width * 2, low.height * 2));
    assert_eq!(&high.data[(4 * high.width + 5) * 4..(4 * high.width + 5) * 4 + 4], &[42, 0, 0, 255]);
}

impl Ex<'_> {
    fn walk_root(&self, choose: Choose, target: Option<&str>) -> Result<(Vec<Item>, Vec<Field>), String> {
        let mut items = Vec::new();
        let mut fields = Vec::new();
        for (_, place) in sorted_placements(&self.movie.root, 0) {
            let Some(cid) = place.character else { continue };
            let name = place.name.clone().unwrap_or_default();
            let frame = match choose(&name) {
                Some(None) => continue,
                Some(Some(f)) => f,
                None => 0,
            };
            walk(
                self.movie,
                cid,
                &place.matrix.unwrap_or(IDENTITY),
                &place.cx.unwrap_or(NO_CX),
                frame,
                &name,
                choose,
                target,
                &mut items,
                &mut fields,
            )?;
        }
        Ok((items, fields))
    }

    /// The root with `choose` applied at view size; `labels` bakes (holder name, text, stage size) into the holder's
    /// text field, or left-aligned onto its artwork when it has none.
    fn render(&self, choose: Choose, labels: &[(&str, &str, f64)]) -> Result<Canvas, String> {
        let (items, _) = self.walk_root(choose, None)?;
        let Canvas { mut image, mut logical } = self.draw(items, &|_| None)?;
        let raster = self.context.quality.raster_scale();
        for (holder, text, size) in labels {
            let (x, y, center) = self.anchor(choose, holder)?;
            self.bake(&mut logical, text, *size, x, y, center, 1)?;
            self.bake(&mut image, text, *size, x, y, center, raster)?;
        }
        Ok(Canvas { image, logical })
    }

    /// Items at stage size (twice the view's).
    fn draw_stage(&self, mut items: Vec<Item>, replace: &dyn Fn(usize) -> Option<Image>) -> Result<Image, String> {
        for item in &mut items {
            item.matrix = item.matrix.map(|value| value * 2.0);
        }
        self.renderer.render_with(&items, (VIEW.0 * 2, VIEW.1 * 2), (0.0, 0.0), replace)
    }

    /// Items at view size, `replace(index)` standing in for an item's bitmap.
    fn draw(&self, items: Vec<Item>, replace: &dyn Fn(usize) -> Option<Image>) -> Result<Canvas, String> {
        // The bicubic transform does not prefilter: rendered at stage size and Lanczos-reduced, or the ~2x
        // downscaled bitmaps alias.
        let native = self.draw_stage(items, replace)?;
        let logical = native.resize(VIEW.0, VIEW.1, Filter::Lanczos);
        let image = if self.context.quality.raster_scale() > 1 { native } else { logical.clone() };
        Ok(Canvas { image, logical })
    }

    /// Where render() puts a holder's label: (x, y of the cap band's middle, centred), view px.
    fn anchor(&self, choose: Choose, holder: &str) -> Result<(f64, f64, bool), String> {
        let (_, fields) = self.walk_root(choose, None)?;
        let Some(field) = fields.iter().find(|field| field.parent == holder) else {
            let (x0, y0, _, y1) = self.bounds(choose, holder)?;
            return Ok((x0 + 16.0, (y0 + y1) / 2.0, false));
        };
        let [x0, x1, y0, y1] = field.bounds;
        let m = field.matrix;
        let (left, top) = ((m[0] * x0 + m[4]) * 0.5, (m[3] * y0 + m[5]) * 0.5);
        let (width, height) = (m[0] * (x1 - x0) * 0.5, m[3] * (y1 - y0) * 0.5);
        Ok((if field.center { left + width / 2.0 } else { left }, top + height / 2.0, field.center))
    }

    /// Draws `text` with its cap band centred on `y`, starting at `x` or centred on it.
    fn bake(&self, canvas: &mut Image, text: &str, size: f64, x: f64, y: f64, center: bool, raster: u32) -> Result<(), String> {
        // Uncropped rows share a baseline; 'M' gives the cap band.
        let rendered = font_labels_at_raster(
            self.context,
            &[(text.to_string(), text.to_string(), size, false), ("M".into(), "M".into(), size, false)],
            raster,
        )?;
        let label = &rendered[0].1;
        let (_, y0, _, y1) = alpha_bbox(&rendered[1].1).ok_or("EX: empty label")?;
        let raster = raster as f64;
        let left = if center { x * raster - label.width as f64 / 2.0 } else { x * raster };
        canvas.composite_at(label, left.round() as i64, (y * raster - (y0 + y1) as f64 / 2.0).round() as i64);
        Ok(())
    }

    /// Top-left corner (view px) of the items inside the placement named `target`.
    fn corner(&self, choose: Choose, target: &str) -> Result<(f64, f64), String> {
        let (x0, y0, _, _) = self.bounds(choose, target)?;
        Ok((x0, y0))
    }

    /// Bounds (x0, y0, x1, y1; view px) of the items inside the placement named `target`.
    fn bounds(&self, choose: Choose, target: &str) -> Result<(f64, f64, f64, f64), String> {
        let (items, _) = self.walk_root(choose, Some(target))?;
        let mut b = (f64::MAX, f64::MAX, f64::MIN, f64::MIN);
        for item in &items {
            let m = item.matrix;
            for (x, y) in [(0.0, 0.0), (item.width, 0.0), (0.0, item.height), (item.width, item.height)] {
                let (vx, vy) = ((m[0] * x + m[2] * y + m[4]) * 0.5, (m[1] * x + m[3] * y + m[5]) * 0.5);
                b = (b.0.min(vx), b.1.min(vy), b.2.max(vx), b.3.max(vy));
            }
        }
        if items.is_empty() {
            return Err(format!("EX: nothing in {target}"));
        }
        Ok(b)
    }

    /// The canvas cropped to its pixels as a new texture, shown in place by a new frame; the texture index.
    fn add(&mut self, canvas: &Canvas) -> Result<usize, String> {
        // Crop both presets to the same logical coverage, including Standard's Lanczos fringe.
        let (image, (x0, y0, x1, y1)) = crop_canvas(canvas).ok_or("EX: empty piece")?;
        self.images.push(image);
        let texture = self.images.len() - 1;
        self.frames.push(vec![placed(texture, x0 as f64, y0 as f64, (x1 - x0) as f64, (y1 - y0) as f64)]);
        Ok(texture)
    }

    /// One more frame showing `texture` at (x, y).
    fn add_at(&mut self, texture: usize, x: f64, y: f64) {
        let (w, h) = (self.images[texture].width, self.images[texture].height);
        let raster = self.context.quality.raster_scale() as f64;
        self.frames.push(vec![placed(texture, x, y, w as f64 / raster, h as f64 / raster)]);
    }
}

fn placed(texture: usize, x: f64, y: f64, w: f64, h: f64) -> Quad {
    Quad {
        bitmap: Bitmap::Id(texture as u32),
        blend: 0,
        matrix: [1.0, 0.0, 0.0, 1.0, x * 2.0, y * 2.0],
        width: w as f64 * 2.0,
        height: h as f64 * 2.0,
        cx: NO_CX,
        projection: None,
        crop: None,
    }
}

/// Bounds (x0, y0, x1, y1) of an RGBA image's visible pixels.
fn alpha_bbox(image: &Image) -> Option<(usize, usize, usize, usize)> {
    let mut found: Option<(usize, usize, usize, usize)> = None;
    for y in 0..image.height {
        for x in 0..image.width {
            if image.data[(y * image.width + x) * 4 + 3] != 0 {
                found = Some(match found {
                    None => (x, y, x + 1, y + 1),
                    Some((x0, y0, x1, _)) => (x0.min(x), y0, x1.max(x + 1), y + 1),
                });
            }
        }
    }
    found
}

/// The pixels where `full` differs from `base` (a piece drawn over the rest of its panel).
fn pixel_difference(full: &Image, base: &Image) -> Image {
    let mut out = Image::new(full.width, full.height, 4);
    for (k, (a, b)) in full.data.chunks_exact(4).zip(base.data.chunks_exact(4)).enumerate() {
        if a != b {
            out.data[k * 4..k * 4 + 4].copy_from_slice(a);
        }
    }
    out
}

fn difference(full: &Canvas, base: &Canvas) -> Canvas {
    Canvas { image: pixel_difference(&full.image, &base.image),
             logical: pixel_difference(&full.logical, &base.logical) }
}

fn label(timeline: &Timeline, name: &str) -> Result<usize, String> {
    timeline.label(name).ok_or_else(|| format!("EX: no label {name}"))
}

fn sprite(movie: &Movie, cid: u16) -> Result<&Timeline, String> {
    match movie.character(cid as u32)? {
        Character::Sprite(timeline) => Ok(timeline),
        _ => Err(format!("EX: character {cid} is not a sprite")),
    }
}

/// The character placed as `name` in `timeline` at `frame`.
fn child_at(timeline: &Timeline, frame: usize, name: &str) -> Result<u16, String> {
    sorted_placements(timeline, frame)
        .into_iter()
        .find_map(|(_, place)| (place.name.as_deref() == Some(name)).then_some(place.character).flatten())
        .ok_or_else(|| format!("EX: no {name}"))
}

/// Shows the mode panel at modeAll `frame`; `hide` and `at` refine single placements.
fn panel<'a>(
    frame: usize,
    hide: &'a dyn Fn(&str) -> bool,
    at: &'a dyn Fn(&str) -> Option<usize>,
) -> impl Fn(&str) -> Option<Option<usize>> + 'a {
    move |name| {
        if name == "modeAll" {
            Some(Some(frame))
        } else if matches!(name, "tabAll_ani" | "title") || hidden(name) || hide(name) {
            Some(None)
        } else {
            at(name).map(Some)
        }
    }
}

/// (ex-mode.bin, ex-text.bin, ranking rows, solo challenges).
pub(super) fn export(context: &Context) -> Result<(Vec<u8>, Vec<u8>, usize, usize), String> {
    let package = context.resolver.package("EXMode")?;
    let movie = movie_of(&package, "EX.EX")?;
    let renderer = Renderer { quality: super::Quality::Standard, cooked: &context.source.cooked, package: &package, movie: &movie, prefix: "EX." };
    let mut ex = Ex { context, movie: &movie, renderer, images: Vec::new(), frames: Vec::new() };
    let tabs = sprite(&movie, child_at(sprite(&movie, child_at(&movie.root, 0, "tabAll_ani")?)?, 0, "tabAll")?)?;
    let modes = sprite(&movie, child_at(&movie.root, 0, "modeAll")?)?;
    let mode_frame = |mode: &str| label(modes, &format!("{mode}_stop"));
    let alone = |piece: &'static str, frame: usize| {
        move |name: &str| -> Option<Option<usize>> {
            if name == piece {
                Some(Some(frame))
            } else if matches!(name, "tabAll_ani" | "title" | "modeAll") || hidden(name) {
                Some(None)
            } else {
                None
            }
        }
    };

    // EX_TAB: the tab bar with tab k lit (its 'over' state). The bar is one shape, so the kept tabs' columns are cut
    // out of the lit bar, joined and centred, with the lit tab's arrow overhang moved along.
    let bar_at = |frame: usize| {
        let root = alone("tabAll_ani", 0);
        move |name: &str| if name == "tabAll" { Some(Some(frame)) } else { root(name) }
    };
    let draw_bar = |ex: &Ex, frame: usize| ex.draw_stage(ex.walk_root(&bar_at(frame), None)?.0, &|_| None);
    let idle = draw_bar(&ex, 0)?;
    let (_, fields) = ex.walk_root(&bar_at(0), None)?;
    let centre = |tab: usize| -> Result<f64, String> {
        let field = fields.iter().find(|f| f.parent == format!("textTab{tab}")).ok_or("EX: no tab field")?;
        Ok((field.matrix[0] * (field.bounds[0] + field.bounds[1]) / 2.0 + field.matrix[4]) * 0.5)
    };
    let first = centre(1)?;
    // The text fields sit below the tab plates: titles go 3 px above the middle of the plate (rim to faded lower
    // edge) through the first tab's centre, where the plate's bright part puts them visually centred.
    let (plate_top, plate) = {
        let small = idle.resize(VIEW.0, VIEW.1, Filter::Lanczos);
        let x = first.round() as usize;
        let solid = |y: usize| small.data[(y * small.width + x) * 4 + 3] > 0;
        let top = (0..small.height).find(|&y| solid(y)).ok_or("EX: no tab plate")?;
        let bottom = (top..small.height).find(|&y| !solid(y)).unwrap_or(small.height);
        (top as f64, (top + bottom) as f64 / 2.0 - 3.0)
    };
    // Per original tab: how far its column moves (removed tabs to its left, then re-centred), or None.
    let removed = TABS - MODES.len();
    let shift = |tab: usize| {
        let before = (1..tab).filter(|t| MODES.iter().all(|(_, kept)| kept != t)).count();
        MODES.iter().any(|(_, kept)| *kept == tab).then(|| ((removed as f64 / 2.0 - before as f64) * TAB_STEP).round() as i64)
    };
    let column = |x: usize| (1..TABS).filter(|t| x as f64 >= first + (*t as f64 - 0.5) * TAB_STEP).count() + 1;
    // The kept tabs' columns of a bar render, joined and centred.
    let join_image = |source: &Image, raster: usize| {
        let mut bar = Image::new(source.width, source.height, 4);
        for x in 0..source.width {
            let Some(dx) = shift(column(x / raster)) else { continue };
            let to = x as i64 + dx * raster as i64;
            if !(0..source.width as i64).contains(&to) {
                continue;
            }
            for y in 0..source.height {
                let (from, to) = ((y * source.width + x) * 4, (y * source.width + to as usize) * 4);
                bar.data[to..to + 4].copy_from_slice(&source.data[from..from + 4]);
            }
        }
        bar
    };
    // A joined stage-size bar enlarged about the screen's centre line, its plates' top moved to TAB_TOP.
    let enlarge = |bar: &Image| {
        let zoomed = |raster: usize| {
            let (w, h) = ((VIEW.0 as f64 * TAB_ZOOM) as usize * raster, (VIEW.1 as f64 * TAB_ZOOM) as usize * raster);
            let (x, y) = ((w - VIEW.0 * raster) as f64 / 2.0, (plate_top * TAB_ZOOM - TAB_TOP).round() * raster as f64);
            bar.resize(w, h, Filter::Lanczos).crop(
                x as i64,
                y as i64,
                x as i64 + (VIEW.0 * raster) as i64,
                y as i64 + (VIEW.1 * raster) as i64,
            )
        };
        Canvas { image: zoomed(context.quality.raster_scale() as usize), logical: zoomed(1) }
    };
    // Labels the game draws in the selected language: (x, y, text size, tab or -1 for the bar, centred, English).
    let mut game_labels: Vec<(f64, f64, f64, i32, bool, &str)> = Vec::new();
    for (text, kept) in MODES {
        let x = centre(kept)? + shift(kept).unwrap() as f64 - VIEW.0 as f64 / 2.0;
        // Labels are view positions, the art's rows sit 2 px lower (movie.rs STAGE_OFFSET_Y).
        let y = TAB_TOP + 2.0 + (plate - 2.0 - plate_top) * TAB_ZOOM;
        game_labels.push((VIEW.0 as f64 / 2.0 + x * TAB_ZOOM, y, 20.0 * TAB_ZOOM, -1, true, text));
    }
    for (_, tab) in MODES {
        let lit = draw_bar(&ex, label(tabs, &format!("over{tab}"))?)?;
        // The lit tab's arrows reach past its column: its changes within a few pixels beyond, moved along.
        let mut overhang = pixel_difference(&lit, &idle);
        for (k, pixel) in overhang.data.chunks_exact_mut(4).enumerate() {
            let x = (k % lit.width) / 2;
            let distance = (x as f64 - (first + (tab - 1) as f64 * TAB_STEP)).abs();
            if column(x) == tab || distance > TAB_STEP / 2.0 + 14.0 {
                pixel.fill(0);
            }
        }
        let mut bar = join_image(&lit, 2);
        bar.composite_at(&overhang, shift(tab).unwrap() * 2, 0);
        ex.add(&enlarge(&bar))?;
    }
    let none = |_: &str| None;
    let slot = |name: &str| numbered(name, "challenge");
    let row = |name: &str| numbered(name, "rankingLayoutAll");
    // EX_PANEL_SOLO: the character card and the grid frame, without slots.
    let solo = mode_frame("ChallengeSolo")?;
    let solo_title: [(&str, &str, f64); 0] = [];
    let (x, y, center) = ex.anchor(&panel(solo, &slot, &none), "userName")?;
    game_labels.push((x, y, 20.0, 0, center, MODES[0].0));
    let canvas = ex.render(&panel(solo, &slot, &none), &solo_title)?;
    ex.add(&canvas)?;
    // EX_PANEL_BOSS: Boss Rush without its start button and record box; EX_BOSS_BUTTON: the button up, then over;
    // EX_BOSS_RECORD: the record box without its digits (the game writes the best time).
    let boss = mode_frame("BossRush")?;
    let boss_title: [(&str, &str, f64); 0] = [];
    let digits = |name: &str| matches!(name, "numAllScore" | "numAllTime");
    let no_button = |name: &str| name == "buttonLsize" || name == "record";
    let (x, y, center) = ex.anchor(&panel(boss, &no_button, &none), "userName")?;
    game_labels.push((x, y, 20.0, 1, center, MODES[1].0));
    let base = ex.render(&panel(boss, &no_button, &none), &boss_title)?;
    ex.add(&base)?;
    for state in [0usize, 10] {
        let at = move |name: &str| (name == "buttonLsize").then_some(state);
        let hide = |name: &str| name == "record";
        if state == 0 {
            let (x, y, center) = ex.anchor(&panel(boss, &hide, &at), "buttonLsize")?;
            game_labels.push((x, y, 28.0, 1, center, "Start"));
        }
        let full = ex.render(&panel(boss, &hide, &at), &boss_title)?;
        ex.add(&difference(&full, &base))?;
    }
    let hide = |name: &str| name == "buttonLsize" || digits(name);
    let full = ex.render(&panel(boss, &hide, &none), &boss_title)?;
    ex.add(&difference(&full, &base))?;
    // EX_PANEL_RANK: the ranking board without rows; EX_RANK_ROW: the row plate at each row (one texture).
    let rank = mode_frame("Ranking")?;
    let rank_title: [(&str, &str, f64); 0] = [];
    let row_values = |name: &str| matches!(name, "numAllScore" | "rankingNumAll" | "text");
    let no_rows = |name: &str| row(name) || name == "buttonLsize" || row_values(name);
    let (x, y, center) = ex.anchor(&panel(rank, &no_rows, &none), "userName")?;
    game_labels.push((x, y, 20.0, 2, center, MODES[2].0));
    let base = ex.render(&panel(rank, &no_rows, &none), &rank_title)?;
    ex.add(&base)?;
    let board = sprite(&movie, child_at(sprite(&movie, child_at(modes, rank, "modeRanking")?)?, 0, "rankingBoard")?)?;
    let active = sprite(&movie, child_at(board, 0, "rankingBoardActive")?)?;
    let rows: Vec<String> = sorted_placements(active, 0)
        .into_iter()
        .filter_map(|(_, place)| place.name.filter(|name| row(name)))
        .collect();
    let only_row = |wanted: &str| {
        let wanted = wanted.to_owned();
        move |name: &str| (row(name) && name != wanted) || name == "buttonLsize" || row_values(name)
    };
    let first_only = only_row(&rows[0]);
    let full = ex.render(&panel(rank, &first_only, &none), &rank_title)?;
    let plate = ex.add(&difference(&full, &base))?;
    let values_hidden = |name: &str| name == "buttonLsize" || row_values(name);
    let shown = panel(rank, &values_hidden, &none);
    let first_corner = ex.corner(&shown, &rows[0])?;
    let plate_frame = ex.frames.last().unwrap()[0].matrix;
    for name in &rows[1..] {
        let corner = ex.corner(&shown, name)?;
        ex.add_at(plate, plate_frame[4] / 2.0 + corner.0 - first_corner.0, plate_frame[5] / 2.0 + corner.1 - first_corner.1);
    }
    // EX_SLOT: each solo challenge's slot, locked; all 'up', then all 'over' (one texture each).
    let text_package = context.resolver.package("MN9Game")?;
    let mut challenges = Vec::new();
    for index in 1.. {
        let Some(object) = text_package.lookup(&format!("ChallengeSingleCTD.ChallengeSingleCTD{index:03}")) else {
            break;
        };
        let (props, _) = text_package.read_object(object)?;
        // Recorded exactly as ex-text.bin stores the English text, so the runtime key matches the catalogue.
        let text = |key: &str| -> Result<String, String> {
            let raw = props.raw(key).ok_or_else(|| format!("ChallengeSingleCTD{index:03}: no {key}"))?;
            crate::language::record_localized_map(raw, |text, _| Ok(text.trim().replace(['\u{2015}', '\u{2014}'], "-")))
        };
        challenges.push([text("ChallengeName")?, text("RuleSuccess")?, text("RuleFailure")?, text("RuleSpecial")?]);
    }
    if challenges.is_empty() || challenges.len() > MAX_SLOTS {
        return Err(format!("EX: {} solo challenges", challenges.len()));
    }
    let base = ex.render(&panel(solo, &slot, &none), &solo_title)?;
    let slot_overlays = |name: &str| matches!(name, "challClear" | "challNumAll" | "challSearch" | "NEW");
    let shown = panel(solo, &slot_overlays, &none);
    let corners: Vec<(f64, f64)> =
        (1..=challenges.len()).map(|index| ex.corner(&shown, &format!("challenge{index}"))).collect::<Result<_, _>>()?;
    for state in [0usize, 10] {
        let at = move |name: &str| (name == "challenge1").then_some(state);
        let hide = |name: &str| (slot(name) && name != "challenge1") || slot_overlays(name);
        let full = ex.render(&panel(solo, &hide, &at), &solo_title)?;
        let texture = ex.add(&difference(&full, &base))?;
        let origin = ex.frames.last().unwrap()[0].matrix;
        for corner in &corners[1..] {
            ex.add_at(texture, origin[4] / 2.0 + corner.0 - corners[0].0, origin[5] / 2.0 + corner.1 - corners[0].1);
        }
    }
    // EX_OPEN: the first slot opened (no lock), up and over; then its number's digits (digit0 0-9, digit1 0-9) and the
    // clear mark. The game moves them to the other slots.
    let others = |name: &str| slot(name) && name != "challenge1";
    for state in [0usize, 10] {
        let at = move |name: &str| (name == "challenge1").then_some(state);
        let hide = |name: &str| others(name) || slot_overlays(name) || name == "challLock";
        let full = ex.render(&panel(solo, &hide, &at), &solo_title)?;
        ex.add(&difference(&full, &base))?;
    }
    let open = ex.render(&panel(solo, &|name| others(name) || slot_overlays(name) || name == "challLock", &none), &solo_title)?;
    let digit_frames = sprite(&movie, child_at(sprite(&movie, child_at(sprite(&movie, 161)?, 0, "challNumAll")?)?, 0, "digit0")?)?;
    for (shown_digit, hidden_digit) in [("digit0", "digit1"), ("digit1", "digit0")] {
        for digit in 0..10 {
            let frame = label(digit_frames, &format!("num{digit}"))?;
            let at = move |name: &str| (name == shown_digit).then_some(frame);
            let hide = |name: &str| {
                others(name) || name == "challLock" || name == hidden_digit
                    || matches!(name, "challClear" | "challSearch" | "NEW")
            };
            let full = ex.render(&panel(solo, &hide, &at), &solo_title)?;
            ex.add(&difference(&full, &open))?;
        }
    }
    let clear_hide = |name: &str| others(name) || name == "challLock" || (slot_overlays(name) && name != "challClear");
    let full = ex.render(&panel(solo, &clear_hide, &none), &solo_title)?;
    ex.add(&difference(&full, &open))?;
    let (row_count, slot_count) = (rows.len(), challenges.len());
    let events = vec![0; ex.frames.len()];
    let images = &ex.images;
    let art = write_movie(movie.rate, &ex.frames, &events, &mut |bitmap| match bitmap {
        Bitmap::Id(index) => Ok(images[*index as usize].clone()),
        Bitmap::Name(name) => Err(format!("unexpected texture {name}")),
    })?;

    // MNEX v2: count, then per challenge its name, success, failure and special rules (u32 size + NUL-ended bytes);
    // then the game-drawn labels: count, per label x, y, text size (f32), tab (i32, -1: tab bar), centred (u32), text.
    let mut text = b"MNEX".to_vec();
    text.extend(2u32.to_le_bytes());
    text.extend((challenges.len() as u32).to_le_bytes());
    for challenge in &challenges {
        for value in challenge {
            let mut encoded = encode_message(value.trim().replace(['\u{2015}', '\u{2014}'], "-").as_str())?;
            encoded.push(0);
            text.extend((encoded.len() as u32).to_le_bytes());
            text.extend(encoded);
        }
    }
    text.extend((game_labels.len() as u32).to_le_bytes());
    for (x, y, size, tab, center, label) in &game_labels {
        for value in [*x as f32, *y as f32, *size as f32] {
            text.extend(value.to_le_bytes());
        }
        text.extend(tab.to_le_bytes());
        text.extend((*center as u32).to_le_bytes());
        let mut encoded = encode_message(label)?;
        encoded.push(0);
        text.extend((encoded.len() as u32).to_le_bytes());
        text.extend(encoded);
    }
    Ok((art, text, row_count, slot_count))
}

/// The info box's shape 3 at stage size (1924 x 260 about its origin): the fill and 2 px rim, the stretched gradient
/// (ChallengeDetail_I2) and the repeating 32 px grid (ChallengeDetail_I1), clipped to its rounded corners.
fn detail_plate(gradient: &Image, grid: &Image) -> Image {
    const HALF: (f64, f64) = (962.0, 130.0);
    const RADIUS: f64 = 16.0;
    // Each corner is one quadratic curve with its control point in the corner.
    let inside = |x: f64, y: f64, half: (f64, f64)| {
        let (u, v) = ((half.0 - x.abs()) / RADIUS, (half.1 - y.abs()) / RADIUS);
        u >= 0.0 && v >= 0.0 && (u >= 1.0 || v >= 1.0 || u.sqrt() + v.sqrt() >= 1.0)
    };
    let (w, h) = ((HALF.0 * 2.0) as usize, (HALF.1 * 2.0) as usize);
    let cover = |px: usize, py: usize, half: (f64, f64)| {
        let hits = (0..16).filter(|k| {
            let (sx, sy) = ((k % 4) as f64, (k / 4) as f64);
            inside(px as f64 + (sx + 0.5) / 4.0 - HALF.0, py as f64 + (sy + 0.5) / 4.0 - HALF.1, half)
        });
        hits.count() as f64 / 16.0
    };
    let gradient = gradient.to_rgba().resize(1920, 256, Filter::Bicubic);
    let grid = grid.to_rgba();
    let mut out = Image::new(w, h, 4);
    for y in 0..h {
        for x in 0..w {
            let outer = cover(x, y, HALF);
            if outer == 0.0 {
                continue;
            }
            let inner = cover(x, y, (HALF.0 - 2.0, HALF.1 - 2.0));
            let mut rgb = [20.0, 145.0, 186.0f64];
            if inner > 0.0 {
                let mut fill = [0.0, 77.0, 118.0f64];
                let (gx, gy) = (x.clamp(2, 1921) - 2, y.clamp(2, 257) - 2);
                // The grid repeats from (-16, -16).
                let (tx, ty) = ((gx + 32 - 960 % 32 + 16) % 32 * grid.width / 32, (gy + 16) % 32 * grid.height / 32);
                for texel in [&gradient.data[(gy * 1920 + gx) * 4..][..4], &grid.data[(ty * grid.width + tx) * 4..][..4]] {
                    let alpha = texel[3] as f64 / 255.0;
                    for (value, &over) in fill.iter_mut().zip(texel) {
                        *value += (over as f64 - *value) * alpha;
                    }
                }
                for (value, fill) in rgb.iter_mut().zip(fill) {
                    *value += (fill - *value) * inner;
                }
            }
            let pixel = &mut out.data[(y * w + x) * 4..][..4];
            for (value, rgb) in pixel.iter_mut().zip(rgb) {
                *value = rgb.round() as u8;
            }
            pixel[3] = (outer * 255.0).round() as u8;
        }
    }
    out
}

/// ex-detail.bin: the box with its title plates, the result's title plate, the alternating plates of a score and time
/// result (score in front, time in front), the challenge number's digits 0-9, the result's digits 0-9, hyphen and
/// colon, then the form symbols 1-8. The box sits where detail_ani opens it; the other pieces are placed at its
/// origin, for the game to move (src/ex_detail.h).
pub(super) fn export_detail(context: &Context) -> Result<Vec<u8>, String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "ChallengeDetail.ChallengeDetail")?;
    let renderer = Renderer { quality: super::Quality::Standard, cooked: &context.source.cooked, package: &package, movie: &movie, prefix: "ChallengeDetail." };
    let mut ex = Ex { context, movie: &movie, renderer, images: Vec::new(), frames: Vec::new() };
    let holder = &movie.root;
    let opening = child_at(holder, 0, "detail_ani")?;
    let place = |timeline: &Timeline, frame: usize, name: &str| {
        sorted_placements(timeline, frame)
            .into_iter()
            .find_map(|(_, place)| (place.name.as_deref() == Some(name)).then_some(place.matrix.unwrap_or(IDENTITY)))
            .ok_or_else(|| format!("ChallengeDetail: no {name}"))
    };
    let opening = sprite(&movie, opening)?;
    let open = label(opening, "out")?.checked_sub(1).ok_or("ChallengeDetail: no open frame")?;
    let origin = mat_mul(&place(holder, 0, "detail_ani")?, &place(opening, open, "detail")?);
    let detail = sprite(&movie, child_at(opening, 0, "detail")?)?;
    let texture = |name: &str| texture_rgba(&package, &context.source.cooked, &format!("ChallengeDetail.ChallengeDetail_{name}"));
    let plate = detail_plate(&texture("I2")?, &texture("I1")?);
    // The unnamed placements: the plate (with its transparency), then the number's and the titles' plates.
    let mut items = Vec::new();
    for (_, place) in sorted_placements(detail, 0).into_iter().filter(|(_, place)| place.name.is_none()) {
        let cid = place.character.ok_or("ChallengeDetail: empty plate")?;
        let m = mat_mul(&origin, &place.matrix.unwrap_or(IDENTITY));
        let cx = place.cx.unwrap_or(NO_CX);
        let is_plate = |item: &Item| matches!(item.source, Source::Solid(_));
        let flat = flatten(&movie, cid, &m, &cx, 0, &[])?;
        // The plate's bitmap fills stretch and repeat: detail_plate draws them.
        let only_plate = flat.iter().any(is_plate);
        items.extend(flat.into_iter().filter(|item| !only_plate || is_plate(item)));
    }
    if items.iter().filter(|item| matches!(item.source, Source::Solid(_))).count() != 1 {
        return Err("ChallengeDetail: unexpected box".into());
    }
    let solid = items.iter().position(|item| matches!(item.source, Source::Solid(_)));
    let canvas = ex.draw(items, &|index| (Some(index) == solid).then(|| plate.clone()))?;
    ex.add(&canvas)?;
    let time = sprite(&movie, child_at(detail, 0, "BestTime")?)?;
    let both = sprite(&movie, child_at(detail, 0, "ScoreAndTime")?)?;
    let unnamed = |timeline: &Timeline| -> Vec<(u16, Matrix)> {
        sorted_placements(timeline, 0)
            .into_iter()
            .filter(|(_, place)| place.name.is_none())
            .filter_map(|(_, place)| Some((place.character?, place.matrix.unwrap_or(IDENTITY))))
            .collect()
    };
    let (result_plate, alternating) = (unnamed(time), unnamed(both));
    let [(plate_shape, plate_at), (colon, _), ..] = result_plate[..] else {
        return Err("ChallengeDetail: no result plate".into());
    };
    let [(front_score, score_at), (front_time, time_at)] = alternating[..] else {
        return Err("ChallengeDetail: no alternating plates".into());
    };
    let number = sprite(&movie, child_at(detail, 0, "challNumAll")?)?;
    let number = child_at(number, 0, "digit0")?;
    let digit = child_at(time, 0, "time0")?;
    let symbol = child_at(detail, 0, "symbol1")?;
    let mut pieces = vec![(plate_shape, plate_at, 0), (front_score, score_at, 0), (front_time, time_at, 0)];
    let numbered = |cid: u16, name: &str| Ok::<_, String>((cid, IDENTITY, label(sprite(&movie, cid)?, name)?));
    for cid in [number, digit] {
        for value in 0..10 {
            pieces.push(numbered(cid, &format!("num{value}"))?);
        }
    }
    pieces.push(numbered(digit, "hyphen")?);
    pieces.push((colon, IDENTITY, 0));
    for form in 1..=8 {
        pieces.push(numbered(symbol, &format!("No{form}"))?);
    }
    for (cid, at, frame) in pieces {
        let items = flatten(&movie, cid, &mat_mul(&origin, &at), &NO_CX, frame, &[])?;
        let canvas = ex.draw(items, &|_| None)?;
        ex.add(&canvas)?;
    }
    let events = vec![0; ex.frames.len()];
    let images = &ex.images;
    write_movie(movie.rate, &ex.frames, &events, &mut |bitmap| match bitmap {
        Bitmap::Id(index) => Ok(images[*index as usize].clone()),
        Bitmap::Name(name) => Err(format!("unexpected texture {name}")),
    })
}
