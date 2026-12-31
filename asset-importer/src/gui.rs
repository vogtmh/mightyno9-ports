use std::path::{Path, PathBuf};
use std::sync::mpsc::{self, Receiver};
use std::sync::{Arc, Mutex};
use std::thread::JoinHandle;
use std::time::Duration;
use std::{fs, io};

use ::image::RgbaImage;
use eframe::egui;

use crate::artwork::{self, Choice, GatePos, Slot, Source};
use crate::desktop::Desktop;
use crate::export::{Dlc, Platform};
use crate::macos::INSTALL_FOLDER as MACOS_INSTALL_FOLDER;
use crate::{
    check_folder, discover_steam_roots, source_candidates, validate_source, FolderCheck, Options,
    Target,
};

/// Image, uncropped background, placeholder, note.
type Shown<I> = (I, bool, bool, Option<String>);
type ImageRx = Receiver<Result<Shown<egui::ColorImage>, String>>;

struct Job {
    status: Arc<Mutex<(String, f32)>>,
    handle: JoinHandle<Result<(), String>>,
    output: PathBuf,
    target: Target,
}

struct BuildOutput {
    path: PathBuf,
    target: Target,
    finder_error: Option<String>,
}

impl BuildOutput {
    fn open_in_finder(&mut self) {
        self.finder_error = crate::macos::open_folder(&self.path).err();
    }
}

fn macos_install_output(downloads: &Path) -> Result<PathBuf, String> {
    fs::create_dir_all(downloads)
        .map_err(|error| format!("Cannot use Downloads ({}): {error}", downloads.display()))?;
    for number in 1..=999 {
        let out = if number == 1 {
            downloads.join(MACOS_INSTALL_FOLDER)
        } else {
            downloads.join(format!("{MACOS_INSTALL_FOLDER} {number}"))
        };
        // Dangling symlinks count as occupied; the builder also refuses to overwrite an output.
        match fs::symlink_metadata(&out) {
            Err(error) if error.kind() == io::ErrorKind::NotFound => return Ok(out),
            Err(error) => return Err(format!("Cannot check {}: {error}", out.display())),
            Ok(_) => continue,
        }
    }
    Err(
        "No free install folder name in Downloads. Remove an old install folder and try again."
            .into(),
    )
}

/// Loads a picture on a worker thread so the window stays responsive.
fn spawn_image(
    ctx: &egui::Context,
    load: impl FnOnce() -> Result<Shown<RgbaImage>, String> + Send + 'static,
) -> ImageRx {
    let (tx, rx) = mpsc::channel();
    let ctx = ctx.clone();
    std::thread::spawn(move || {
        let img = load().map(|(i, cover, placeholder, note)| {
            (
                egui::ColorImage::from_rgba_unmultiplied(
                    [i.width() as usize, i.height() as usize],
                    i.as_raw(),
                ),
                cover,
                placeholder,
                note,
            )
        });
        let _ = tx.send(img);
        ctx.request_repaint();
    });
    rx
}

/// What the package will get: the chosen picture, else the default, else the built-in placeholder.
fn load_preview(slot: Slot, source: &Source) -> Result<Shown<RgbaImage>, String> {
    let err = match artwork::preview(slot, source) {
        Ok((img, cover)) => return Ok((img, cover, false, None)),
        Err(e) => e,
    };
    let custom = *source != Source::Default;
    if custom {
        if let Ok((img, cover)) = artwork::preview(slot, &Source::Default) {
            return Ok((
                img,
                cover,
                false,
                Some(format!("{err} — the default will be used")),
            ));
        }
    }
    Ok((
        artwork::placeholder(slot),
        false,
        true,
        custom.then_some(err),
    ))
}

/// A picture that is loading, loaded or failed.
#[derive(Default)]
struct Picture {
    rx: Option<ImageRx>,
    tex: Option<egui::TextureHandle>,
    cover: bool,
    placeholder: bool,
    note: Option<String>,
    error: Option<String>,
}

impl Picture {
    fn loading(rx: ImageRx) -> Self {
        Picture {
            rx: Some(rx),
            ..Default::default()
        }
    }

    fn poll(&mut self, ctx: &egui::Context, name: &str) {
        if let Some(r) = self.rx.as_ref().and_then(|rx| rx.try_recv().ok()) {
            self.rx = None;
            match r {
                Ok((img, cover, placeholder, note)) => {
                    self.tex = Some(ctx.load_texture(name, img, egui::TextureOptions::LINEAR));
                    (self.cover, self.placeholder, self.note) = (cover, placeholder, note);
                }
                Err(e) => self.error = Some(e),
            }
        }
    }

    fn paint(&self, ui: &egui::Ui, rect: egui::Rect, uv: egui::Rect, radius: f32) {
        if let Some(tex) = &self.tex {
            egui::Image::new(tex)
                .uv(uv)
                .corner_radius(radius)
                .paint_at(ui, rect);
        } else {
            let text = if self.rx.is_some() {
                "Loading…"
            } else {
                "Not available"
            };
            let p = ui.painter();
            p.rect_filled(rect, radius, ui.visuals().extreme_bg_color);
            p.rect_stroke(
                rect,
                radius,
                ui.visuals().widgets.noninteractive.bg_stroke,
                egui::StrokeKind::Inside,
            );
            p.text(
                rect.center(),
                egui::Align2::CENTER_CENTER,
                text,
                egui::FontId::proportional(11.0),
                ui.visuals().weak_text_color(),
            );
        }
    }

    /// The part of the background the Vita shows at this crop position.
    fn crop_uv(&self, focus: f32) -> egui::Rect {
        match &self.tex {
            Some(tex) if self.cover => {
                // The preview is half the final size, so the visible part is 420x250 texels.
                let [tw, th] = tex.size();
                let (cw, ch) = ((420.0 / tw as f32).min(1.0), (250.0 / th as f32).min(1.0));
                egui::Rect::from_min_size(
                    egui::pos2((1.0 - cw) * focus, (1.0 - ch) * focus),
                    egui::vec2(cw, ch),
                )
            }
            _ => FULL_UV,
        }
    }
}

const FULL_UV: egui::Rect = egui::Rect::from_min_max(egui::pos2(0.0, 0.0), egui::pos2(1.0, 1.0));

struct App {
    folder: String,
    /// The last checked folder text and its result.
    check: Option<(String, FolderCheck)>,
    check_rx: Option<(String, Receiver<FolderCheck>)>,
    scan_rx: Option<Receiver<Vec<PathBuf>>>,
    /// Other valid game folders found in the Steam locations.
    found: Vec<PathBuf>,
    targets: Vec<Target>,
    target: Target,
    job: Option<Job>,
    result: Option<Result<BuildOutput, String>>,
    art: Choice,
    languages: crate::language::Selection,
    high_quality: bool,
    previews: [Picture; 3],
    previews_started: bool,
}

impl App {
    fn new(options: Options) -> Self {
        let targets = Target::available();
        let mut app = App {
            folder: options
                .source
                .as_ref()
                .map(|p| p.display().to_string())
                .unwrap_or_default(),
            check: None,
            check_rx: None,
            scan_rx: None,
            found: Vec::new(),
            target: targets.first().copied().unwrap_or(Target::Vpk),
            targets,
            job: None,
            result: None,
            art: Choice::default(),
            languages: crate::language::Selection::default(),
            high_quality: false,
            previews: Default::default(),
            previews_started: false,
        };
        if options.source.is_none() {
            let (tx, rx) = mpsc::channel();
            std::thread::spawn(move || {
                let roots = discover_steam_roots(options.steam_root.as_deref());
                let found = source_candidates(&roots)
                    .iter()
                    .filter_map(|c| validate_source(c).ok())
                    .map(|r| r.root)
                    .collect();
                let _ = tx.send(found);
            });
            app.scan_rx = Some(rx);
        }
        app
    }

    fn quality(&self) -> crate::export::Quality {
        match self.target {
            Target::Macos | Target::Desktop(_) => crate::export::Quality::High,
            Target::Apk if self.high_quality => crate::export::Quality::High,
            _ => crate::export::Quality::Standard,
        }
    }

    fn start(&mut self, input: PathBuf, output: PathBuf) {
        let Some(base) = self.target.default_base() else {
            return;
        };
        let status = Arc::new(Mutex::new(("Starting".to_string(), 0.0_f32)));
        let shared = status.clone();
        let (out, art, target) = (output.clone(), self.art.clone(), self.target);
        let languages = self.languages.clone();
        let quality = self.quality();
        let handle = std::thread::spawn(move || {
            let report: crate::export::Report = Arc::new(move |step: &str, done| {
                let mut status = shared.lock().unwrap();
                if !step.is_empty() && !step.starts_with("      ") {
                    status.0 = step.to_string();
                }
                status.1 = status.1.max(done);
            });
            target.build_languages(&input, &base, &out, &art, &languages, quality, &report)
        });
        self.result = None;
        self.job = Some(Job {
            status,
            handle,
            output,
            target,
        });
    }

    fn set_art(&mut self, ctx: &egui::Context, slot: Slot, source: Source) {
        self.art.set(slot, source.clone());
        self.previews[slot as usize] =
            Picture::loading(spawn_image(ctx, move || load_preview(slot, &source)));
    }

    /// Checks the typed folder on a worker thread (it reads every package header).
    fn update_check(&mut self, ctx: &egui::Context) {
        if let Some(rx) = &self.scan_rx {
            match rx.try_recv() {
                Ok(found) => {
                    self.scan_rx = None;
                    if self.folder.trim().is_empty() {
                        if let Some(first) = found.first() {
                            self.folder = first.display().to_string();
                        }
                    }
                    self.found = found;
                }
                Err(mpsc::TryRecvError::Empty) => {
                    ctx.request_repaint_after(Duration::from_millis(100))
                }
                Err(mpsc::TryRecvError::Disconnected) => self.scan_rx = None,
            }
        }
        if let Some(check) = self
            .check_rx
            .as_ref()
            .and_then(|(_, rx)| rx.try_recv().ok())
        {
            let (folder, _) = self.check_rx.take().unwrap();
            self.check = Some((folder, check));
        }
        let folder = self.folder.trim().to_string();
        if folder.is_empty() {
            self.check = None;
        } else if self.check_rx.is_none() && self.check.as_ref().map(|(f, _)| f) != Some(&folder) {
            let (tx, rx) = mpsc::channel();
            let ctx = ctx.clone();
            let path = PathBuf::from(&folder);
            std::thread::spawn(move || {
                let _ = tx.send(check_folder(&path));
                ctx.request_repaint();
            });
            self.check_rx = Some((folder, rx));
        }
    }

    /// The game root of the typed folder, once checked and usable.
    fn root(&self) -> Option<PathBuf> {
        let (folder, check) = self.check.as_ref()?;
        (*folder == self.folder.trim()).then_some(())?;
        check.result.as_ref().ok().map(|report| report.root.clone())
    }

    /// Returns the area the cards cover.
    fn main_panel(&mut self, ui: &mut egui::Ui, ctx: &egui::Context) -> egui::Rect {
        let busy = self.job.is_some();
        let source = card(ui, "Source", |ui| {
            ui.label("Game folder: your Steam copy for Linux, Windows or macOS.");
            ui.add_enabled_ui(!busy, |ui| {
                ui.horizontal(|ui| {
                    let browse = ui.button("Browse…");
                    ui.add(
                        egui::TextEdit::singleline(&mut self.folder)
                            .desired_width(ui.available_width()),
                    );
                    if browse.clicked() {
                        if let Some(dir) = rfd::FileDialog::new().pick_folder() {
                            self.folder = dir.display().to_string();
                            self.result = None;
                        }
                    }
                });
            });
            self.update_check(ctx);
            self.game_info(ui);
        });

        let target = card(ui, "Target", |ui| {
            match self.targets[..] {
                [] => {
                    ui.colored_label(
                        ui.visuals().error_fg_color,
                        "This importer has no available game build template. Use the command line with --base.",
                    );
                }
                [only] => {
                    ui.label(format!(
                        "{} (the only game package in this importer)",
                        target_label(only)
                    ));
                }
                _ => {
                    ui.add_enabled_ui(!busy, |ui| {
                        ui.horizontal_wrapped(|ui| {
                            for &target in &self.targets {
                                ui.selectable_value(&mut self.target, target, target_label(target));
                            }
                        });
                    });
                }
            }
            if self.target == Target::Apk {
                ui.add_enabled_ui(!busy, |ui| {
                    ui.checkbox(&mut self.high_quality, "High Quality (larger assets)")
                        .on_hover_text("Source-resolution 3D textures and 2× rasterized artwork. Uses more storage and memory. Standard is the default.");
                });
            } else if self.target.extension().is_none() {
                ui.label("Always uses High Quality assets.");
            }
        });

        let language = card(ui, "Language", |ui| {
            ui.add_enabled_ui(!busy, |ui| {
                ui.strong("Text languages");
                ui.horizontal_wrapped(|ui| {
                    for language in crate::language::TEXT_LANGUAGES {
                        let mut selected =
                            self.languages.text.iter().any(|code| code == language.code);
                        if ui
                            .add_enabled(
                                language.code != "en",
                                egui::Checkbox::new(&mut selected, language.label),
                            )
                            .changed()
                        {
                            self.languages.text.retain(|code| code != language.code);
                            if selected {
                                self.languages.text.push(language.code.into());
                            }
                        }
                    }
                });
                ui.add_space(6.0);
                ui.strong("Audio languages");
                ui.horizontal(|ui| {
                    for code in crate::language::AUDIO_LANGUAGES {
                        let language = crate::language::TEXT_LANGUAGES
                            .iter()
                            .find(|language| language.code == code)
                            .unwrap();
                        let mut selected = self.languages.audio.iter().any(|known| known == code);
                        if ui
                            .add_enabled(
                                code != "en",
                                egui::Checkbox::new(&mut selected, language.label),
                            )
                            .changed()
                        {
                            self.languages.audio.retain(|known| known != code);
                            if selected {
                                self.languages.audio.push(code.into());
                            }
                        }
                    }
                });
            });
        });
        let design = if self.target.extension().is_none() {
            egui::Rect::NOTHING
        } else {
            card(ui, "Design", |ui| {
                ui.add_enabled_ui(!busy, |ui| self.customization(ui, ctx))
            })
        };

        let root = self.root();
        let can_create = root.is_some() && !self.targets.is_empty();
        let create = card(ui, "Create", |ui| {
            let label = if self.target == Target::Macos {
                ui.label("Creates the install folder in Downloads and opens it in Finder.");
                format!("Create {}", self.target.name())
            } else {
                if matches!(self.target, Target::Desktop(_)) {
                    ui.label("Choose where to create a new folder. Existing installs and saves are not changed.");
                }
                format!("Create {}…", self.target.name())
            };
            let button = egui::Button::new(egui::RichText::new(label).size(17.0).strong())
                .min_size(egui::vec2(ui.available_width(), 40.0));
            let clicked = ui
                .add_enabled(can_create && !busy, button)
                .on_disabled_hover_text("Select a usable game folder first.")
                .clicked();
            if clicked {
                let target = self.target;
                if let Some(extension) = target.extension() {
                    if let Some(output) = rfd::FileDialog::new()
                        .set_file_name(format!("mightyno9.{extension}"))
                        .add_filter(target.name(), &[extension])
                        .save_file()
                    {
                        self.start(root.unwrap(), output);
                    }
                } else if let Target::Desktop(desktop) = target {
                    if let Some(parent) = rfd::FileDialog::new()
                        .set_title("Choose where to create the portable game folder")
                        .pick_folder()
                    {
                        match desktop.available_output(&parent) {
                            Ok(output) => self.start(root.unwrap(), output),
                            Err(error) => self.result = Some(Err(error)),
                        }
                    }
                } else {
                    let output = crate::macos::downloads_dir()
                        .ok_or_else(|| "Could not locate your Downloads folder.".to_owned())
                        .and_then(|downloads| macos_install_output(&downloads));
                    match output {
                        Ok(output) => self.start(root.unwrap(), output),
                        Err(error) => self.result = Some(Err(error)),
                    }
                }
            }

            if let Some(job) = &self.job {
                ui.add_space(6.0);
                let (step, done) = job.status.lock().unwrap().clone();
                ui.add(egui::ProgressBar::new(done).text(step));
                ctx.request_repaint_after(Duration::from_millis(50));
                if job.handle.is_finished() {
                    let job = self.job.take().unwrap();
                    let result = job
                        .handle
                        .join()
                        .unwrap_or_else(|_| Err("The importer crashed.".into()));
                    self.result = Some(result.map(|()| {
                        let mut output = BuildOutput {
                            path: job.output,
                            target: job.target,
                            finder_error: None,
                        };
                        if output.target == Target::Macos {
                            output.open_in_finder();
                        }
                        output
                    }));
                }
            }

            match &mut self.result {
                Some(Ok(output)) => {
                    ui.add_space(6.0);
                    ui.label(format!("Created {}", output.path.display()));
                    ui.label(output.target.done(&output.path));
                    if output.target == Target::Macos {
                        if ui.button("Open install folder in Finder").clicked() {
                            output.open_in_finder();
                        }
                        if let Some(error) = &output.finder_error {
                            ui.colored_label(ui.visuals().error_fg_color, format!(
                                "Could not open the install folder in Finder: {error}. You can open the created folder manually."
                            ));
                        }
                    }
                }
                Some(Err(e)) => {
                    ui.add_space(6.0);
                    ui.colored_label(ui.visuals().error_fg_color, e);
                }
                None => {}
            }
        });
        source
            .union(target)
            .union(language)
            .union(design)
            .union(create)
    }

    /// Which game files the folder holds and which DLCs were found.
    fn game_info(&mut self, ui: &mut egui::Ui) {
        let folder = self.folder.trim().to_string();
        match &self.check {
            _ if folder.is_empty() && self.scan_rx.is_some() => {
                ui.horizontal(|ui| {
                    ui.spinner();
                    ui.label("Looking for the game in the usual Steam locations…");
                });
            }
            _ if folder.is_empty() => {}
            Some((checked, check)) if *checked == folder => match &check.result {
                Ok(report) => {
                    ui.horizontal_wrapped(|ui| {
                        let files = match report.platform {
                            Platform::Linux => "Linux game files",
                            Platform::Windows => "Windows game files",
                            Platform::Mac => "macOS game files",
                        };
                        pill(ui, files, true).on_hover_text(report.root.display().to_string());
                        for dlc in [Dlc::Ray, Dlc::RetroHero] {
                            let found = check.dlc.contains(&dlc);
                            let text = if found {
                                format!("{} DLC", dlc.label())
                            } else {
                                format!("No {} DLC", dlc.label())
                            };
                            pill(ui, &text, found);
                        }
                    });
                    if report.platform == Platform::Windows {
                        ui.small("The Windows files are a slightly different game version (title music, a few textures and tips).");
                    }
                }
                Err(error) => {
                    let first = error.lines().next().unwrap_or(error);
                    let text = match check.platform {
                        Some(platform) => format!(
                            "{} game files, but they can't be used: {first}",
                            platform.label()
                        ),
                        None => first.to_string(),
                    };
                    ui.colored_label(ui.visuals().error_fg_color, text)
                        .on_hover_text(error);
                }
            },
            _ => {
                ui.horizontal(|ui| {
                    ui.spinner();
                    ui.label("Checking the game files…");
                });
            }
        }
        let others: Vec<PathBuf> = self
            .found
            .iter()
            .filter(|p| p.display().to_string() != folder)
            .cloned()
            .collect();
        if !others.is_empty() {
            ui.horizontal_wrapped(|ui| {
                ui.small("Also found:");
                for other in others {
                    if ui.small_button(other.display().to_string()).clicked() {
                        self.folder = other.display().to_string();
                        self.result = None;
                    }
                }
            });
        }
    }

    /// The home screen pictures: the Vita bubble and LiveArea, or Android's launcher icon.
    fn customization(&mut self, ui: &mut egui::Ui, ctx: &egui::Context) {
        ui.label(match self.target {
            Target::Vpk => "Home screen artwork. By default, chosen SteamGridDB images are used; without internet, built-in placeholders.",
            Target::Apk => "Launcher icon. By default, a chosen SteamGridDB image is used; without internet, a built-in placeholder.",
            Target::Macos | Target::Desktop(_) => return,
        });
        if !self.previews_started {
            self.previews_started = true;
            for slot in Slot::ALL {
                self.set_art(ctx, slot, self.art.get(slot).clone());
            }
        }
        ui.add_space(10.0);
        for slot in Slot::ALL {
            self.previews[slot as usize].poll(ctx, slot.label());
        }
        if self.target == Target::Apk {
            ui.horizontal_top(|ui| {
                let (rect, _) =
                    ui.allocate_exact_size(egui::vec2(96.0, 96.0), egui::Sense::hover());
                self.previews[Slot::Bubble as usize].paint(ui, rect, FULL_UV, 18.0);
                ui.add_space(24.0);
                ui.group(|ui| {
                    ui.set_width(250.0);
                    ui.vertical(|ui| self.slot_controls(ui, ctx, Slot::Bubble, "Launcher icon"));
                });
            });
            return;
        }

        let mut anchors = [egui::Pos2::ZERO; 3];
        let mut groups = [egui::Rect::NOTHING; 3];
        ui.horizontal_top(|ui| {
            anchors = self.mockup(ui);
            ui.add_space(36.0);
            ui.vertical(|ui| {
                for slot in Slot::ALL {
                    groups[slot as usize] = ui
                        .group(|ui| {
                            ui.set_width(250.0);
                            self.slot_controls(ui, ctx, slot, slot.label());
                        })
                        .response
                        .rect;
                    ui.add_space(4.0);
                }
            });
        });

        let accent = ui.visuals().selection.bg_fill;
        let p = ui.painter();
        for slot in Slot::ALL {
            let (a, g) = (anchors[slot as usize], groups[slot as usize]);
            let b = egui::pos2(g.left(), g.top() + 16.0);
            p.line_segment(
                [a, b],
                egui::Stroke::new(3.5_f32, egui::Color32::from_black_alpha(70)),
            );
            p.line_segment([a, b], egui::Stroke::new(1.5_f32, accent));
            p.circle(
                a,
                4.0,
                accent,
                egui::Stroke::new(1.5_f32, egui::Color32::WHITE),
            );
            p.circle_filled(b, 3.0, accent);
        }
    }

    /// The Vita home screen: an animated bubble and the LiveArea card with its start button.
    /// Returns where the connector lines start for the bubble, background and start button.
    fn mockup(&self, ui: &mut egui::Ui) -> [egui::Pos2; 3] {
        const CARD_W: f32 = 380.0;
        const BUBBLE_D: f32 = 76.0;
        let s = CARD_W / 840.0;
        let card_size = egui::vec2(CARD_W, 500.0 * s);
        let (area, _) = ui.allocate_exact_size(
            egui::vec2(CARD_W, BUBBLE_D + 24.0 + card_size.y),
            egui::Sense::hover(),
        );

        // Vita bubbles float gently.
        let t = ui.input(|i| i.time) as f32;
        let d = BUBBLE_D * (1.0 + 0.025 * (t * 1.7 + 1.0).sin());
        let c = egui::pos2(
            area.center().x,
            area.top() + BUBBLE_D / 2.0 + 6.0 + (t * 1.7).sin() * 3.0,
        );
        let p = ui.painter();
        p.circle_filled(
            c + egui::vec2(0.0, 5.0),
            d / 2.0,
            egui::Color32::from_black_alpha(50),
        );
        self.previews[Slot::Bubble as usize].paint(
            ui,
            egui::Rect::from_center_size(c, egui::vec2(d, d)),
            FULL_UV,
            d / 2.0,
        );
        p.circle_stroke(
            c,
            d / 2.0,
            egui::Stroke::new(2.0_f32, egui::Color32::from_white_alpha(180)),
        );
        ui.ctx().request_repaint_after(Duration::from_millis(16));

        let card = egui::Rect::from_min_size(
            egui::pos2(area.left(), area.bottom() - card_size.y),
            card_size,
        );
        let bg = &self.previews[Slot::Background as usize];
        bg.paint(ui, card, bg.crop_uv(self.art.focus()), 10.0);
        let (x, y, w, h) = self.art.gate.rect();
        let gate = egui::Rect::from_min_size(
            card.min + egui::vec2(x * s, y * s),
            egui::vec2(w * s, h * s),
        );
        self.previews[Slot::Startup as usize].paint(ui, gate, FULL_UV, 6.0);
        p.rect_stroke(
            gate,
            6.0,
            egui::Stroke::new(1.5_f32, egui::Color32::WHITE),
            egui::StrokeKind::Outside,
        );

        [
            c + egui::vec2(d / 2.0, 0.0),
            egui::pos2(card.right() - 14.0, card.top() + 18.0),
            egui::pos2(gate.right(), gate.center().y),
        ]
    }

    fn slot_controls(&mut self, ui: &mut egui::Ui, ctx: &egui::Context, slot: Slot, title: &str) {
        let (w, h) = slot.size();
        ui.strong(if self.target == Target::Apk {
            title.to_string()
        } else {
            format!("{title} ({w}×{h})")
        });
        let pic = &self.previews[slot as usize];
        if pic.placeholder {
            ui.label("Built-in placeholder (SteamGridDB not reachable)");
        } else {
            ui.label(self.art.get(slot).describe());
            if *self.art.get(slot) == Source::Default {
                ui.hyperlink_to(
                    format!("Original by {}", slot.default_author()),
                    slot.default_url(),
                );
            }
        }
        if let Some(n) = pic.note.as_ref().or(pic.error.as_ref()) {
            ui.colored_label(ui.visuals().warn_fg_color, n);
        }
        ui.horizontal(|ui| {
            if ui.button("Image file…").clicked() {
                if let Some(p) = rfd::FileDialog::new()
                    .add_filter("Images", &["png", "jpg", "jpeg", "webp"])
                    .pick_file()
                {
                    self.set_art(ctx, slot, Source::File(p));
                }
            }
            if ui
                .add_enabled(
                    *self.art.get(slot) != Source::Default,
                    egui::Button::new("Default"),
                )
                .clicked()
            {
                self.set_art(ctx, slot, Source::Default);
            }
        });
        match slot {
            Slot::Background => {
                ui.horizontal(|ui| {
                    ui.label("Position:");
                    let mut auto = self.art.bg_focus.is_none();
                    if ui.checkbox(&mut auto, "Automatic").changed() {
                        self.art.bg_focus = if auto { None } else { Some(self.art.focus()) };
                    }
                    let mut focus = self.art.focus();
                    if ui
                        .add_enabled(
                            !auto,
                            egui::Slider::new(&mut focus, 0.0..=1.0).show_value(false),
                        )
                        .changed()
                    {
                        self.art.bg_focus = Some(focus);
                    }
                });
            }
            Slot::Startup => {
                ui.horizontal(|ui| {
                    ui.label("Place:");
                    for g in GatePos::ALL {
                        ui.radio_value(&mut self.art.gate, g, g.label());
                    }
                });
            }
            Slot::Bubble => {}
        }
    }

    /// Lays out the cards and fits the window to them when switching targets.
    fn show(&mut self, ctx: &egui::Context) {
        let panel = egui::CentralPanel::default().show(ctx, |ui| self.main_panel(ui, ctx));
        let (outer, content) = (panel.response.rect, panel.inner);
        let wanted = (content.max - outer.min + (content.min - outer.min)).round();
        let current = ctx.input(|i| i.viewport().inner_rect.map(|r| r.size()));
        if current.is_some_and(|size| (size - wanted).length() > 1.0) {
            ctx.send_viewport_cmd(egui::ViewportCommand::InnerSize(wanted));
        }
    }
}

/// Width of every card's content: the LiveArea preview plus its three boxes.
const CARD_W: f32 = 690.0;

/// One of the window's sections: its title in a column on the left (vertically centred), the content in a
/// framed box. Returns the section's area.
fn card<R>(ui: &mut egui::Ui, title: &str, add: impl FnOnce(&mut egui::Ui) -> R) -> egui::Rect {
    const TITLE_W: f32 = 64.0;
    let rect = ui
        .horizontal_top(|ui| {
            let (column, _) =
                ui.allocate_exact_size(egui::vec2(TITLE_W, 0.0), egui::Sense::hover());
            let frame = egui::Frame::group(ui.style())
                .corner_radius(8.0)
                .inner_margin(egui::Margin::same(12))
                .show(ui, |ui| {
                    ui.set_width(CARD_W);
                    ui.vertical(add);
                })
                .response
                .rect;
            ui.painter().text(
                egui::pos2(column.left(), frame.center().y),
                egui::Align2::LEFT_CENTER,
                title,
                egui::FontId::proportional(16.0),
                ui.visuals().strong_text_color(),
            );
        })
        .response
        .rect;
    ui.add_space(10.0);
    rect
}

fn target_label(target: Target) -> &'static str {
    match target {
        Target::Vpk => "PS Vita (VPK)",
        Target::Apk => "Android (APK)",
        Target::Macos => "macOS (Apple Silicon)",
        Target::Desktop(Desktop::Windows) => "Windows (x86-64)",
        Target::Desktop(Desktop::Linux) => "Linux (x86-64)",
    }
}

/// A small rounded status label: green when found, grey when not.
fn pill(ui: &mut egui::Ui, text: &str, ok: bool) -> egui::Response {
    let (fill, fg) = if ok {
        (egui::Color32::from_rgb(40, 150, 80), egui::Color32::WHITE)
    } else {
        (ui.visuals().faint_bg_color, ui.visuals().weak_text_color())
    };
    let mark = if ok { "✔" } else { "–" };
    egui::Frame::default()
        .fill(fill)
        .corner_radius(9.0)
        .inner_margin(egui::Margin::symmetric(8, 2))
        .show(ui, |ui| {
            ui.label(egui::RichText::new(format!("{mark} {text}")).color(fg))
        })
        .response
}

impl eframe::App for App {
    fn update(&mut self, ctx: &egui::Context, _frame: &mut eframe::Frame) {
        self.show(ctx);
    }
}

pub(super) fn run(options: Options) -> Result<(), String> {
    const APP_NAME: &str = "Mighty No. 9 Asset Importer";
    let (width, height, rgba) =
        crate::commands::png_pixels(include_bytes!("../../vita-ui/asset-importer/app-icon.png"))?;
    eframe::run_native(
        APP_NAME,
        eframe::NativeOptions {
            viewport: egui::ViewportBuilder::default()
                .with_title(format!("{APP_NAME} — {}", crate::VERSION))
                .with_inner_size([800.0, 820.0])
                .with_min_inner_size([760.0, 640.0])
                .with_resizable(true)
                .with_icon(egui::IconData {
                    rgba,
                    width,
                    height,
                }),
            ..Default::default()
        },
        Box::new(move |_| Ok(Box::new(App::new(options)))),
    )
    .map_err(|error| format!("Cannot open the GUI: {error}. Use --cli from a terminal."))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn render(app: &mut App, size: [f32; 2]) {
        let context = egui::Context::default();
        let output = context.run(
            egui::RawInput {
                screen_rect: Some(egui::Rect::from_min_size(
                    egui::Pos2::ZERO,
                    egui::Vec2::from(size),
                )),
                ..Default::default()
            },
            |context| app.show(context),
        );
        assert!(!output.shapes.is_empty());
    }

    #[test]
    fn window_renders_at_minimum_and_default_sizes() {
        for size in [[760.0, 640.0], [800.0, 820.0]] {
            let mut app = App::new(Options {
                source: Some(PathBuf::from("missing-folder")),
                ..Options::default()
            });
            app.previews_started = true;
            app.result = Some(Err("A long error: ".to_owned() + &"directory/".repeat(40)));
            render(&mut app, size);
            assert!(app.check_rx.is_some() && app.job.is_none());
        }
    }

    #[test]
    fn checked_folder_enables_create_only_when_usable() {
        let mut app = App::new(Options {
            source: Some(PathBuf::from("missing-folder")),
            ..Options::default()
        });
        app.previews_started = true;
        let check = check_folder(std::path::Path::new("missing-folder"));
        app.check = Some(("missing-folder".into(), check));
        assert!(app.root().is_none());
        render(&mut app, [712.0, 620.0]);
        assert!(app.check_rx.is_none());
    }

    #[test]
    fn macos_is_always_hq_and_does_not_start_artwork_previews() {
        let mut app = App::new(Options {
            source: Some(PathBuf::from("missing-folder")),
            ..Options::default()
        });
        app.targets = vec![Target::Vpk, Target::Apk, Target::Macos];
        app.target = Target::Macos;
        assert_eq!(app.quality(), crate::export::Quality::High);
        app.result = Some(Ok(BuildOutput {
            path: PathBuf::from(MACOS_INSTALL_FOLDER),
            target: Target::Macos,
            finder_error: Some("Finder is unavailable".into()),
        }));
        render(&mut app, [760.0, 640.0]);
        assert!(!app.previews_started);
    }

    #[test]
    fn desktop_targets_use_high_quality_without_artwork_previews() {
        let mut app = App::new(Options {
            source: Some(PathBuf::from("missing-folder")),
            ..Options::default()
        });
        app.targets = vec![
            Target::Desktop(Desktop::Windows),
            Target::Desktop(Desktop::Linux),
        ];
        for target in app.targets.clone() {
            app.target = target;
            assert_eq!(app.quality(), crate::export::Quality::High);
            render(&mut app, [760.0, 640.0]);
            assert!(!app.previews_started);
        }
    }

    #[test]
    fn macos_output_uses_downloads_and_keeps_existing_installs() {
        let fixture = crate::export::quality_tests::Fixture::new();
        let downloads = fixture.0.join("Downloads");
        let first = downloads.join(MACOS_INSTALL_FOLDER);
        let second = downloads.join(format!("{MACOS_INSTALL_FOLDER} 2"));
        assert_eq!(macos_install_output(&downloads).unwrap(), first);
        assert!(downloads.is_dir() && !first.exists());

        fs::create_dir(&first).unwrap();
        fs::write(first.join("existing.app"), b"existing output").unwrap();
        assert_eq!(macos_install_output(&downloads).unwrap(), second);
        fs::write(&second, b"occupied").unwrap();
        assert_eq!(
            macos_install_output(&downloads).unwrap(),
            downloads.join(format!("{MACOS_INSTALL_FOLDER} 3"))
        );
        assert_eq!(
            fs::read(first.join("existing.app")).unwrap(),
            b"existing output"
        );
        assert_eq!(fs::read(&second).unwrap(), b"occupied");
        assert!(macos_install_output(&second)
            .unwrap_err()
            .contains("Cannot use Downloads"));
    }

    #[test]
    fn quality_is_opt_in_and_never_applies_to_vita() {
        let mut app = App::new(Options {
            source: Some(PathBuf::from("missing-folder")),
            ..Options::default()
        });
        app.target = Target::Apk;
        assert_eq!(app.quality(), crate::export::Quality::Standard);
        app.high_quality = true;
        assert_eq!(app.quality(), crate::export::Quality::High);
        app.target = Target::Vpk;
        assert_eq!(app.quality(), crate::export::Quality::Standard);
        app.previews_started = true;
        render(&mut app, [760.0, 640.0]);
    }
}
