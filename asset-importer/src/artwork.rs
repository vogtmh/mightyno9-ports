//! Launcher artwork: chosen SteamGridDB images by default, the player's own picks, or the base packages' AI-made
//! placeholders when neither can be loaded (offline). Nothing from the game is stored in the repository.

use std::fs;
use std::path::PathBuf;
use std::sync::OnceLock;
use std::time::Duration;

use ::image::imageops::{self, FilterType};
use ::image::{Rgba, RgbaImage};

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Slot {
    Bubble,
    Background,
    Startup,
}

impl Slot {
    pub const ALL: [Slot; 3] = [Slot::Bubble, Slot::Background, Slot::Startup];

    pub fn label(self) -> &'static str {
        match self {
            Slot::Bubble => "Bubble icon",
            Slot::Background => "LiveArea background",
            Slot::Startup => "Start button",
        }
    }

    pub fn size(self) -> (u32, u32) {
        match self {
            Slot::Bubble => (128, 128),
            Slot::Background => (840, 500),
            Slot::Startup => (280, 158),
        }
    }

    pub fn vpk_path(self) -> &'static str {
        match self {
            Slot::Bubble => "sce_sys/icon0.png",
            Slot::Background => "sce_sys/livearea/contents/bg.png",
            Slot::Startup => "sce_sys/livearea/contents/startup.png",
        }
    }

    /// Default image (SteamGridDB game 5145): icon 58330, hero 34614, logo 1876.
    pub fn default_url(self) -> &'static str {
        match self {
            Slot::Bubble => {
                "https://cdn2.steamgriddb.com/icon/0982077970c3ad1bd00fe0c950decc36.png"
            }
            Slot::Background => {
                "https://cdn2.steamgriddb.com/hero/b5b236b0397d625da2a23cacae4114fc.png"
            }
            Slot::Startup => {
                "https://cdn2.steamgriddb.com/logo/ba9a56ce0a9bfa26e8ed9e10b2cc8f46.png"
            }
        }
    }

    pub fn default_author(self) -> &'static str {
        match self {
            Slot::Bubble => "TheWaslijn",
            Slot::Background => "flamepanther",
            Slot::Startup => "AmethystViper",
        }
    }

    /// What the base packages ship (built by tools/prepare_vita_ui.js from vita-ui/placeholder).
    fn placeholder(self) -> &'static [u8] {
        match self {
            Slot::Bubble => include_bytes!("../../sce_sys/icon0.png"),
            Slot::Background => include_bytes!("../../sce_sys/livearea/contents/bg.png"),
            Slot::Startup => include_bytes!("../../sce_sys/livearea/contents/startup.png"),
        }
    }

    // Transparent images (logos, icons) are placed on this colour; opaque ones fill the whole area.
    fn backdrop(self) -> Rgba<u8> {
        match self {
            Slot::Bubble => Rgba([48, 48, 48, 255]),
            Slot::Background => Rgba([0, 0, 0, 255]),
            Slot::Startup => Rgba([18, 24, 40, 255]),
        }
    }

    // Free border around transparent images; the bubble's round mask already hides its corners.
    fn margin(self) -> f32 {
        match self {
            Slot::Bubble => 0.0,
            Slot::Background | Slot::Startup => 0.04,
        }
    }
}

#[derive(Clone, PartialEq, Eq)]
pub enum Source {
    Default,
    File(PathBuf),
    Url(String),
}

impl Source {
    pub fn describe(&self) -> String {
        match self {
            Source::Default => "Default (SteamGridDB)".into(),
            Source::File(p) => format!(
                "File: {}",
                p.file_name()
                    .map_or_else(|| p.display().to_string(), |n| n.to_string_lossy().into())
            ),
            Source::Url(u) => format!("Link: {}", u.rsplit('/').next().unwrap_or(u)),
        }
    }
}

#[derive(Clone)]
pub struct Choice {
    pub sources: [Source; 3],
    pub gate: GatePos,
    /// Horizontal position of the background crop (0 = left edge, 1 = right edge); None = automatic.
    pub bg_focus: Option<f32>,
}

impl Default for Choice {
    fn default() -> Self {
        Choice {
            sources: [Source::Default, Source::Default, Source::Default],
            gate: GatePos::Right,
            bg_focus: None,
        }
    }
}

impl Choice {
    pub fn get(&self, slot: Slot) -> &Source {
        &self.sources[slot as usize]
    }

    pub fn set(&mut self, slot: Slot, source: Source) {
        self.sources[slot as usize] = source;
    }

    pub fn focus(&self) -> f32 {
        self.bg_focus
            .unwrap_or_else(|| auto_focus(self.get(Slot::Background)))
    }
}

/// Where the LiveArea shows the start button. The Vita only offers these through the template styles.
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum GatePos {
    Center,
    Right,
}

impl GatePos {
    pub const ALL: [GatePos; 2] = [GatePos::Center, GatePos::Right];

    pub fn label(self) -> &'static str {
        match self {
            GatePos::Center => "Centre",
            GatePos::Right => "Right",
        }
    }

    fn style(self) -> &'static str {
        match self {
            GatePos::Center => "a1",
            GatePos::Right => "a5",
        }
    }

    /// Start button (280x158) in background coordinates; the 840x500 background sits at (60, 44) on screen.
    pub fn rect(self) -> (f32, f32, f32, f32) {
        match self {
            GatePos::Center => (280.0, 139.0, 280.0, 158.0),
            GatePos::Right => (520.0, 105.0, 280.0, 158.0),
        }
    }
}

pub fn template_xml(gate: GatePos) -> String {
    format!(
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<livearea style=\"{}\" format-ver=\"01.00\" content-rev=\"2\">\n  \
         <livearea-background>\n    <image>bg.png</image>\n  </livearea-background>\n  \
         <gate>\n    <startup-image>startup.png</startup-image>\n  </gate>\n</livearea>\n",
        gate.style()
    )
}

/// Background crop position: the default hero has Beck and Call on its left; the player's own images are centred.
pub fn auto_focus(source: &Source) -> f32 {
    if *source == Source::Default {
        0.0
    } else {
        0.5
    }
}

fn agent() -> &'static ureq::Agent {
    static AGENT: OnceLock<ureq::Agent> = OnceLock::new();
    AGENT.get_or_init(|| {
        ureq::Agent::config_builder()
            .timeout_connect(Some(Duration::from_secs(5)))
            .timeout_global(Some(Duration::from_secs(30)))
            .build()
            .into()
    })
}

/// HTTPS GET; downloaded images are cached so repeated builds work offline.
fn fetch(url: &str) -> Result<Vec<u8>, String> {
    if !url.starts_with("https://") {
        return Err("only https links are supported".into());
    }
    let cache = cache_path(url);
    if let Some(data) = cache.as_ref().and_then(|p| fs::read(p).ok()) {
        return Ok(data);
    }
    let data = agent()
        .get(url)
        .call()
        .and_then(|mut r| r.body_mut().with_config().limit(32 << 20).read_to_vec())
        .map_err(|e| e.to_string())?;
    decode(&data)?;
    if let Some(path) = cache {
        let partial = path.with_extension("partial");
        let _ = fs::create_dir_all(path.parent().unwrap())
            .and_then(|()| fs::write(&partial, &data))
            .and_then(|()| fs::rename(&partial, &path));
    }
    Ok(data)
}

fn cache_path(url: &str) -> Option<PathBuf> {
    let dir = if cfg!(windows) {
        PathBuf::from(std::env::var_os("LOCALAPPDATA")?)
    } else {
        let home = PathBuf::from(std::env::var_os("HOME")?);
        if cfg!(target_os = "macos") {
            home.join("Library/Caches")
        } else {
            std::env::var_os("XDG_CACHE_HOME")
                .map(PathBuf::from)
                .filter(|path| path.is_absolute())
                .unwrap_or_else(|| home.join(".cache"))
        }
    };
    let name: String = url
        .rsplit('/')
        .next()?
        .chars()
        .filter(|c| c.is_ascii_alphanumeric() || matches!(c, '.' | '-' | '_'))
        .collect();
    let kind = url.split('/').rev().nth(1)?;
    (!name.is_empty()).then(|| {
        dir.join("mn9-asset-importer")
            .join(format!("{kind}-{name}"))
    })
}

pub fn decode(data: &[u8]) -> Result<RgbaImage, String> {
    let mut reader = ::image::ImageReader::new(std::io::Cursor::new(data))
        .with_guessed_format()
        .map_err(|e| e.to_string())?;
    let mut limits = ::image::Limits::default();
    limits.max_image_width = Some(8192);
    limits.max_image_height = Some(8192);
    reader.limits(limits);
    Ok(reader.decode().map_err(|e| e.to_string())?.to_rgba8())
}

pub fn load(slot: Slot, source: &Source) -> Result<RgbaImage, String> {
    let data = match source {
        Source::Default => fetch(slot.default_url())?,
        Source::Url(u) => fetch(u)?,
        Source::File(p) => fs::read(p).map_err(|e| format!("{}: {e}", p.display()))?,
    };
    decode(&data)
}

fn is_transparent(img: &RgbaImage) -> bool {
    img.pixels().any(|p| p[3] < 250)
}

fn cover_scale(slot: Slot, src: &RgbaImage) -> f32 {
    let (w, h) = slot.size();
    (w as f32 / src.width() as f32).max(h as f32 / src.height() as f32)
}

fn resized(src: &RgbaImage, scale: f32) -> RgbaImage {
    let (w, h) = (
        ((src.width() as f32 * scale).round() as u32).max(1),
        ((src.height() as f32 * scale).round() as u32).max(1),
    );
    imageops::resize(src, w, h, FilterType::Lanczos3)
}

/// `src` fitted into `w` x `h` with `margin` free on each side, centred on `out`.
fn fit_onto(out: &mut RgbaImage, src: &RgbaImage, margin: f32) {
    let (w, h) = (out.width() as f32, out.height() as f32);
    let fill = 1.0 - 2.0 * margin;
    let scaled = resized(
        src,
        (w * fill / src.width() as f32).min(h * fill / src.height() as f32),
    );
    imageops::overlay(
        out,
        &scaled,
        (out.width() as i64 - scaled.width() as i64) / 2,
        (out.height() as i64 - scaled.height() as i64) / 2,
    );
}

/// Scales any picture to the slot: transparent ones are fitted onto the backdrop, opaque ones fill the slot and
/// are cropped, `focus` choosing the part that stays (0 = left/top, 1 = right/bottom).
pub fn compose(slot: Slot, src: &RgbaImage, focus: f32) -> RgbaImage {
    let (w, h) = slot.size();
    let mut out = RgbaImage::from_pixel(w, h, slot.backdrop());
    if is_transparent(src) {
        fit_onto(&mut out, src, slot.margin());
    } else {
        let scaled = resized(src, cover_scale(slot, src));
        let x = ((scaled.width().saturating_sub(w)) as f32 * focus).round() as i64;
        let y = ((scaled.height().saturating_sub(h)) as f32 * focus).round() as i64;
        imageops::overlay(&mut out, &scaled, -x, -y);
    }
    out
}

/// Picture for the importer window. For an opaque background it returns the whole picture at half the final
/// size (`true`), so the window can show any crop position without recomputing.
pub fn preview(slot: Slot, source: &Source) -> Result<(RgbaImage, bool), String> {
    let src = load(slot, source)?;
    if slot == Slot::Background && !is_transparent(&src) {
        Ok((resized(&src, cover_scale(slot, &src) * 0.5), true))
    } else {
        Ok((compose(slot, &src, 0.5), false))
    }
}

/// The placeholder the packages keep when no picture can be loaded.
pub fn placeholder(slot: Slot) -> RgbaImage {
    decode(slot.placeholder()).expect("bundled placeholder")
}

/// The Vita shell needs 8-bit palette PNGs.
pub fn encode_indexed(img: &RgbaImage) -> Result<Vec<u8>, String> {
    let rgb: Vec<[u8; 3]> = img.pixels().map(|p| [p[0], p[1], p[2]]).collect();
    let mut palette: Vec<[u8; 3]> = rgb.clone();
    palette.sort_unstable();
    palette.dedup();
    let indices: Vec<u8> = if palette.len() <= 256 {
        rgb.iter()
            .map(|c| palette.binary_search(c).unwrap() as u8)
            .collect()
    } else {
        let rgba: Vec<u8> = rgb.iter().flat_map(|c| [c[0], c[1], c[2], 255]).collect();
        let nq = color_quant::NeuQuant::new(10, 256, &rgba);
        palette = nq
            .color_map_rgb()
            .chunks(3)
            .map(|c| [c[0], c[1], c[2]])
            .collect();
        rgba.chunks(4).map(|p| nq.index_of(p) as u8).collect()
    };
    let mut out = Vec::new();
    let mut enc = png::Encoder::new(&mut out, img.width(), img.height());
    enc.set_color(png::ColorType::Indexed);
    enc.set_depth(png::BitDepth::Eight);
    enc.set_palette(palette.concat());
    let mut writer = enc.write_header().map_err(|e| e.to_string())?;
    writer
        .write_image_data(&indices)
        .map_err(|e| e.to_string())?;
    writer.finish().map_err(|e| e.to_string())?;
    Ok(out)
}

/// The artwork for one build: composed slot pictures (`None` keeps the package's placeholder) and the bubble
/// picture for the Android launcher icon.
pub struct Artwork {
    slots: [Option<RgbaImage>; 3],
    icon: Option<RgbaImage>,
    gate: GatePos,
}

impl Artwork {
    #[cfg(test)]
    pub fn none() -> Self {
        Artwork {
            slots: [None, None, None],
            icon: None,
            gate: GatePos::Right,
        }
    }

    /// Loads the chosen pictures; a failed pick falls back to the default, and a failed default (offline) keeps
    /// the placeholder. Stops asking the network for defaults after the first failure.
    pub fn render(choice: &Choice, log: &dyn Fn(&str)) -> Self {
        let mut offline = false;
        let mut art = Artwork {
            slots: [None, None, None],
            icon: None,
            gate: choice.gate,
        };
        for slot in Slot::ALL {
            let source = choice.get(slot);
            let mut picked = if offline && *source == Source::Default {
                Err("offline".into())
            } else {
                load(slot, source)
            };
            if let (Err(e), false) = (&picked, *source == Source::Default) {
                log(&format!("{}: {e}; using the default", slot.label()));
                picked = if offline {
                    Err("offline".into())
                } else {
                    load(slot, &Source::Default)
                };
            }
            let used = if picked.is_ok() {
                source.clone()
            } else {
                Source::Default
            };
            match picked {
                Ok(img) => {
                    let focus = choice.bg_focus.unwrap_or_else(|| auto_focus(&used));
                    if slot == Slot::Bubble {
                        art.icon = Some(img.clone());
                    }
                    if used == Source::Default {
                        log(&format!(
                            "{}: SteamGridDB, by {}",
                            slot.label(),
                            slot.default_author()
                        ));
                    }
                    art.slots[slot as usize] = Some(compose(slot, &img, focus));
                }
                Err(_) => {
                    offline = true;
                    log(&format!(
                        "{}: SteamGridDB not reachable, keeping the placeholder",
                        slot.label()
                    ));
                }
            }
        }
        art
    }

    /// Replacements for the VPK's LiveArea files.
    pub fn vita(&self) -> Result<Vec<(String, Vec<u8>)>, String> {
        let mut out = Vec::new();
        for (slot, img) in Slot::ALL.iter().zip(&self.slots) {
            if let Some(img) = img {
                out.push((slot.vpk_path().to_string(), encode_indexed(img)?));
            }
        }
        out.push((
            "sce_sys/livearea/contents/template.xml".into(),
            template_xml(self.gate).into_bytes(),
        ));
        Ok(out)
    }

    /// The Android launcher icon at `size` px, from the bubble picture (transparency kept).
    pub fn launcher_icon(&self, size: u32) -> Option<Result<Vec<u8>, String>> {
        self.icon.as_ref().map(|img| launcher_icon_png(img, size))
    }
}

/// Renders a square launcher icon without flattening transparency.
pub fn launcher_icon_png(img: &RgbaImage, size: u32) -> Result<Vec<u8>, String> {
    let mut out = RgbaImage::new(size, size);
    if is_transparent(img) {
        fit_onto(&mut out, img, 0.0);
    } else {
        let scaled = resized(
            img,
            (size as f32 / img.width() as f32).max(size as f32 / img.height() as f32),
        );
        let (x, y) = ((scaled.width() - size) / 2, (scaled.height() - size) / 2);
        imageops::overlay(&mut out, &scaled, -(x as i64), -(y as i64));
    }
    let mut bytes = Vec::new();
    out.write_to(
        &mut std::io::Cursor::new(&mut bytes),
        ::image::ImageFormat::Png,
    )
    .map_err(|e| e.to_string())?;
    Ok(bytes)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn gradient(width: u32, height: u32, alpha: u8) -> RgbaImage {
        RgbaImage::from_fn(width, height, |x, y| {
            Rgba([x as u8, y as u8, (x * 7 + y) as u8, alpha])
        })
    }

    #[test]
    fn slots_get_vita_sized_palette_pngs() {
        let mut art = Artwork::none();
        for (slot, src) in Slot::ALL.into_iter().zip([
            gradient(512, 512, 200),
            gradient(1920, 620, 255),
            gradient(2010, 567, 0),
        ]) {
            art.slots[slot as usize] = Some(compose(slot, &src, 0.0));
        }
        art.icon = Some(gradient(512, 512, 200));
        let entries = art.vita().unwrap();
        assert_eq!(entries.len(), 4);
        for ((path, bytes), slot) in entries.iter().zip(Slot::ALL) {
            assert_eq!(path, slot.vpk_path());
            let info = png::Decoder::new(std::io::Cursor::new(bytes))
                .read_info()
                .unwrap()
                .info()
                .clone();
            assert_eq!((info.width, info.height), slot.size());
            assert_eq!(info.color_type, png::ColorType::Indexed);
        }
        // A fully transparent logo leaves only the start button's backdrop.
        assert!(decode(&entries[2].1)
            .unwrap()
            .pixels()
            .all(|p| *p == Slot::Startup.backdrop()));
        assert!(String::from_utf8_lossy(&entries[3].1).contains("style=\"a5\""));
        let icon = decode(&art.launcher_icon(192).unwrap().unwrap()).unwrap();
        assert_eq!(icon.dimensions(), (192, 192));
        assert_eq!(Artwork::none().vita().unwrap().len(), 1);
        assert!(Artwork::none().launcher_icon(48).is_none());
    }

    #[test]
    fn placeholders_match_the_slots() {
        for slot in Slot::ALL {
            assert_eq!(placeholder(slot).dimensions(), slot.size());
        }
    }
}
