//! Converts a Mighty No. 9 installation into the game's data layout (the VPK's data/ folder).
//! The GUI, the interactive CLI and the parameter-only `export` command all run these jobs.

use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::Arc;
use std::time::Instant;

use crate::ue3::resolver::Resolver;

mod absorb;
pub mod audio;
mod boss_gauge;
mod boss_movies;
mod bosses;
mod capitol;
mod challenges;
mod colo;
mod colo_opening;
mod colo_wurm_cinema;
pub mod character;
mod effects;
mod enemies;
pub mod exporter;
mod factory;
mod form_tray;
mod frontend;
mod gimmicks;
mod helpinfo;
mod hud_fx;
mod hud_images;
mod pyro_hud;
mod lab;
pub(crate) mod campaign;
mod story_script;
pub(crate) mod picture_stories;
mod level;
pub mod menu;
pub mod message;
pub mod movie;
mod np_random;
mod oil;
mod radio_tower;
pub mod players;
mod prison;
mod result;
pub mod retro_hero;
mod ex_mode;
mod stage_select;
mod stages;
mod start_effect;
mod tutorial;
mod xel;

pub use stages::{RAY_LAYOUT_FILES, RAY_STAGE_FILES};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DlcMode {
    Auto,
    None,
}

/// Standard preserves the Vita export layout; High is intended only for Android.
#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub enum Quality {
    #[default]
    Standard,
    High,
}

pub const QUALITY_FILE: &str = "quality.bin";
pub const HIGH_QUALITY_MARKER: &[u8; 8] = b"MN9HQ001";

impl Quality {
    pub fn texture_limit(self, standard: u32) -> u32 {
        match self {
            Self::Standard => standard,
            Self::High => u32::MAX,
        }
    }

    pub fn artwork_scale(self) -> u32 {
        match self {
            Self::Standard => 1,
            Self::High => 2,
        }
    }

    pub fn raster_scale(self) -> u32 {
        self.artwork_scale()
    }

    pub fn from_assets(assets: &Path) -> Result<Self, String> {
        let path = assets.join(QUALITY_FILE);
        match fs::read(&path) {
            Ok(bytes) if bytes == HIGH_QUALITY_MARKER => Ok(Self::High),
            Ok(_) => Err(format!("{} has invalid quality metadata; export into a new folder.", path.display())),
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => Ok(Self::Standard),
            Err(error) => Err(format!("{}: {error}", path.display())),
        }
    }

    /// Never change the preset of an existing bank folder, even for a full export:
    /// optional/DLC banks left from an earlier run must not be mixed with a new preset.
    fn prepare_output(self, out: &Path) -> Result<(), String> {
        let existing = Self::from_assets(out)?;
        let populated = match fs::read_dir(out) {
            Ok(mut entries) => entries.next().transpose().map_err(|error| error.to_string())?.is_some(),
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => false,
            Err(error) => return Err(format!("{}: {error}", out.display())),
        };
        if populated && existing != self {
            return Err("Cannot mix Standard and High Quality assets. Choose a new or empty output folder (also for --only exports).".into());
        }
        fs::create_dir_all(out).map_err(|error| format!("{}: {error}", out.display()))?;
        if self == Self::High {
            fs::write(out.join(QUALITY_FILE), HIGH_QUALITY_MARKER)
                .map_err(|error| format!("{}: {error}", out.display()))?;
        }
        Ok(())
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Dlc {
    Ray,
    RetroHero,
}

impl Dlc {
    pub fn label(&self) -> &'static str {
        match self {
            Dlc::Ray => "Ray",
            Dlc::RetroHero => "Retro Hero",
        }
    }
}

/// Which Steam build a game folder is: the cooked packages differ per platform.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Platform {
    Linux,
    Windows,
    /// Cooked packages byte-identical to Linux, inside the app bundle; DLC stays next to the bundle.
    Mac,
}

impl Platform {
    pub fn label(self) -> &'static str {
        match self {
            Platform::Linux => "Linux",
            Platform::Windows => "Windows",
            Platform::Mac => "macOS",
        }
    }

    /// The game's MN9Game content folder below the game root.
    pub fn game_dir(self) -> &'static str {
        match self {
            Platform::Linux | Platform::Windows => "MN9Game",
            Platform::Mac => "MN9Game.app/Contents/Resources/MN9Game",
        }
    }

    /// Cooked package folder below the game root.
    pub fn cooked(self) -> &'static str {
        match self {
            Platform::Linux => "MN9Game/CookedLinux",
            Platform::Windows => "MN9Game/CookedPCConsole",
            Platform::Mac => "MN9Game.app/Contents/Resources/MN9Game/CookedMac",
        }
    }

    pub fn shader_cache(self) -> &'static str {
        match self {
            Platform::Linux | Platform::Mac => "RefShaderCache-PC-OpenGL.upk",
            Platform::Windows => "RefShaderCache-PC-D3D-SM3.upk",
        }
    }

    /// Linux and macOS override the packaged tip text with loose localization files.
    pub fn loose_tips(self) -> bool {
        self != Platform::Windows
    }

    /// The platform of a game root (Linux if several cooked folders exist).
    pub fn of(root: &Path) -> Option<Self> {
        [Platform::Linux, Platform::Windows, Platform::Mac]
            .into_iter()
            .find(|platform| root.join(platform.cooked()).is_dir())
    }
}

/// A Linux, Windows or macOS game installation.
pub struct Source {
    pub root: PathBuf,
    pub cooked: PathBuf,
    pub platform: Platform,
    pub dlc: Vec<(Dlc, PathBuf)>,
}

/// Optional DLCs installed below a game root (both registration packages present).
pub fn installed_dlc(root: &Path) -> Vec<(Dlc, PathBuf)> {
    let candidates = [
        (
            Dlc::Ray,
            "DLC/Ray",
            ["dlcdatapl03_SF.upk", "dlcdatast13_SF.upk"],
        ),
        (
            Dlc::RetroHero,
            "DLC/RetroHero",
            ["RetroBeck_Model_SF.upk", "RetroBeck_Archetype_SF.upk"],
        ),
    ];
    candidates
        .into_iter()
        .map(|(kind, folder, markers)| (kind, root.join(folder), markers))
        .filter(|(_, path, markers)| markers.iter().all(|marker| path.join(marker).is_file()))
        .map(|(kind, path, _)| (kind, path))
        .collect()
}

impl Source {
    pub fn open(root: &Path, dlc: DlcMode) -> Result<Self, String> {
        let report = crate::validate_source(root)?;
        let root = report.root;
        let cooked = root.join(report.platform.cooked());
        let found = if dlc == DlcMode::Auto {
            installed_dlc(&root)
        } else {
            Vec::new()
        };
        Ok(Self {
            root,
            cooked,
            platform: report.platform,
            dlc: found,
        })
    }
}

/// Progress sink: a log line (empty for a pure progress update) and the finished fraction 0..1.
pub type Report = Arc<dyn Fn(&str, f32) + Send + Sync>;

/// Maps a sub-task's 0..1 progress onto `[start, end]` of an outer report.
pub fn sub_report(report: &Report, start: f32, end: f32) -> Report {
    let report = report.clone();
    Arc::new(move |line, done| report(line, start + (end - start) * done.clamp(0.0, 1.0)))
}

/// Prints log lines to the terminal (nothing when `quiet`); fractions are not shown.
pub fn console_report(quiet: bool) -> Report {
    Arc::new(move |line, _| {
        if !quiet && !line.is_empty() {
            println!("{line}");
        }
    })
}

pub struct Context {
    pub source: Source,
    pub resolver: Resolver,
    pub out: PathBuf,
    pub languages: crate::language::Selection,
    pub quality: Quality,
    pub ray_reflection: bool,
    report: Report,
    span: [AtomicU32; 2],
}

impl Context {
    pub fn texture_limit(&self, standard: u32) -> u32 {
        self.quality.texture_limit(standard)
    }

    pub fn artwork_scale(&self) -> u32 {
        self.quality.artwork_scale()
    }

    pub fn raster_scale(&self) -> u32 {
        self.quality.raster_scale()
    }

    /// Reports how far the running job is (0..1), for jobs that take long.
    pub fn step(&self, done: f32) {
        let [start, end] = self
            .span
            .each_ref()
            .map(|value| f32::from_bits(value.load(Ordering::Relaxed)));
        (self.report)("", start + (end - start) * done.clamp(0.0, 1.0));
    }

    /// Writes one output file below the output folder, creating parent folders.
    pub fn write(&self, relative: &str, bytes: &[u8]) -> Result<(), String> {
        let path = self.out.join(relative);
        if let Some(parent) = path.parent() {
            fs::create_dir_all(parent).map_err(|error| format!("{}: {error}", parent.display()))?;
        }
        fs::write(&path, bytes).map_err(|error| format!("{}: {error}", path.display()))
    }
}

pub struct Job {
    pub name: &'static str,
    /// Output paths relative to the data folder, for `--only` and reporting.
    pub outputs: &'static [&'static str],
    /// Rough seconds on a reference machine, for the progress bar.
    pub weight: f32,
    pub run: fn(&Context) -> Result<(), String>,
}

pub const JOBS: &[Job] = &[
    Job {
        name: "start-effect",
        outputs: &["start-effect.bin"],
        weight: 0.1,
        run: start_effect::run,
    },
    Job {
        name: "message",
        outputs: &["message.bin"],
        weight: 0.1,
        run: message::run,
    },
    Job {
        name: "helpinfo",
        outputs: &["helpinfo.bin"],
        weight: 0.1,
        run: helpinfo::run,
    },
    Job {
        name: "absorb",
        outputs: &["absorb.bin"],
        weight: 0.1,
        run: absorb::run,
    },
    Job {
        name: "hudfx",
        outputs: &["hudfx.bin", "ui/score-frame.png", "ui/score-digits.png"],
        weight: 0.1,
        run: hud_fx::run,
    },
    Job {
        name: "menu",
        outputs: &["menu.bin", "wallpaper.bin"],
        weight: 0.5,
        run: menu::run,
    },
    Job {
        name: "xel",
        outputs: &["xel.bin"],
        weight: 0.1,
        run: xel::run,
    },
    Job {
        name: "pyrocharge",
        outputs: &["pyrocharge.bin"],
        weight: 0.1,
        run: pyro_hud::run,
    },
    Job {
        name: "formtray",
        outputs: &["formtray.bin"],
        weight: 0.1,
        run: form_tray::run,
    },
    Job {
        name: "result",
        outputs: &["result.bin"],
        weight: 0.1,
        run: result::run,
    },
    Job {
        name: "bossgauge",
        outputs: &[
            "bossgauge.bin",
            "stages/mib/bossgauge.bin",
            "stages/hiw/bossgauge.bin",
            "stages/egp/bossgauge.bin",
            "stages/wwb/bossgauge.bin",
            "stages/wh/bossgauge.bin",
            "stages/rt/bossgauge.bin",
            "stages/oil/bossgauge.bin",
            "stages/mine/bossgauge.bin",
            "stages/prison/bossgauge.bin",
            "stages/factory/bossgauge.bin",
            "stages/colo/bossgauge.bin",
            "stages/factory/bossgauge19.bin",
            "stages/factory/bossgauge18.bin",
        ],
        weight: 0.1,
        run: boss_gauge::run,
    },
    Job {
        name: "bossmovies",
        outputs: &[
            "encounter.bin",
            "clear.bin",
            "stages/mib/encounter.bin",
            "stages/mib/clear.bin",
            "stages/mib/spwimage.bin",
            "stages/mib/spwget.bin",
            "stages/mib/spwimage_ray.bin",
            "stages/mib/spwget_ray.bin",
            "stages/hiw/encounter.bin",
            "stages/hiw/clear.bin",
            "stages/hiw/spwimage.bin",
            "stages/hiw/spwget.bin",
            "stages/hiw/spwimage_ray.bin",
            "stages/hiw/spwget_ray.bin",
            "stages/egp/encounter.bin",
            "stages/egp/clear.bin",
            "stages/egp/spwimage.bin",
            "stages/egp/spwget.bin",
            "stages/egp/spwimage_ray.bin",
            "stages/egp/spwget_ray.bin",
            "stages/wwb/encounter.bin",
            "stages/wwb/clear.bin",
            "stages/wwb/spwimage.bin",
            "stages/wwb/spwget.bin",
            "stages/wwb/spwimage_ray.bin",
            "stages/wwb/spwget_ray.bin",
            "stages/wh/encounter.bin",
            "stages/wh/clear.bin",
            "stages/wh/spwimage.bin",
            "stages/wh/spwget.bin",
            "stages/wh/spwimage_ray.bin",
            "stages/wh/spwget_ray.bin",
            "stages/oil/encounter.bin",
            "stages/oil/clear.bin",
            "stages/oil/spwimage.bin",
            "stages/oil/spwget.bin",
            "stages/oil/spwimage_ray.bin",
            "stages/oil/spwget_ray.bin",
            "stages/rt/encounter.bin",
            "stages/rt/clear.bin",
            "stages/rt/spwimage.bin",
            "stages/rt/spwget.bin",
            "stages/rt/spwimage_ray.bin",
            "stages/rt/spwget_ray.bin",
            "stages/rt/tveff.bin",
            "stages/mine/encounter.bin",
            "stages/mine/clear.bin",
            "stages/mine/spwimage.bin",
            "stages/mine/spwget.bin",
            "stages/mine/spwimage_ray.bin",
            "stages/mine/spwget_ray.bin",
            "stages/prison/encounter.bin",
            "stages/prison/clear.bin",
            "stages/factory/encounter.bin",
            "stages/factory/clear.bin",
            "stages/colo/encounter.bin",
            "stages/colo/clear.bin",
        ],
        weight: 0.2,
        run: boss_movies::run,
    },
    Job {
        name: "frontend",
        outputs: &["frontend.bin", "title.bin"],
        weight: 0.3,
        run: frontend::run,
    },
    Job {
        name: "stageselect",
        outputs: &["stage-select.bin", "stage-dialogue.bin", "select-audio.bin", "ex-mode.bin", "ex-text.bin", "ex-detail.bin"],
        weight: 1.1,
        run: stage_select::run,
    },
    Job {
        name: "audio",
        outputs: &["audio.bin"],
        weight: 0.2,
        run: audio::run,
    },
    Job {
        name: "hudimages",
        outputs: &[
            "ui/I36.png",
            "ui/hp-back.png",
            "ui/hp-alert.png",
            "ui/face-back.png",
            "ui/hp-fill.png",
            "ui/hp-divider.png",
            "ui/beck-face-no09.png",
            "ui/call-face.png",
            "ui/face-frame.png",
            "shot-pattern.rgba",
        ],
        weight: 0.1,
        run: hud_images::run,
    },
    Job {
        name: "character",
        outputs: &["beck.bin", "beck-forms.bin"],
        weight: 0.9,
        run: character::run,
    },
    Job {
        name: "retrohero",
        outputs: &retro_hero::OUTPUTS,
        weight: 0.6,
        run: retro_hero::run,
    },
    Job {
        name: "call",
        outputs: &players::CALL_OUTPUTS,
        weight: 0.4,
        run: players::run_call,
    },
    Job {
        name: "ray",
        outputs: &players::RAY_OUTPUTS,
        weight: 0.6,
        run: players::run_ray,
    },
    Job {
        name: "professor",
        outputs: &["professor.bin"],
        weight: 2.0,
        run: enemies::run_professor,
    },
    Job {
        name: "enemies",
        outputs: &[
            "zk06box.bin",
            "zk06drum.bin",
            "zk07.bin",
            "zk08.bin",
            "zk05.bin",
            "zk06.bin",
            "zk01.bin",
            "zk04.bin",
            "zk09.bin",
            "zk02.bin",
            "zk03.bin",
            "zk22.bin",
            "zk23.bin",
            "zk24.bin",
            "zk28.bin",
            "zk29.bin",
            "zk30.bin",
            "zk17.bin",
            "zk18.bin",
            "zk16.bin",
            "zk25.bin",
            "bs03bit.bin",
            "bs03barrier.bin",
            "spw03bit.bin",
            "zk13.bin",
            "zk14.bin",
            "zk15.bin",
            "bs16p.bin",
            "bs16c.bin",
            "zk31.bin",
            "zk32.bin",
            "zk32bg.bin",
            "zk33.bin",
            "zk10.bin",
            "zk11.bin",
            "zk12.bin",
        ],
        weight: 2.3,
        run: enemies::run,
    },
    Job {
        name: "bs10",
        outputs: &["bs10.bin", "bs10missile.bin", "gm38.bin", "support.bin"],
        weight: 0.6,
        run: bosses::run_bs10,
    },
    Job {
        name: "bs05",
        outputs: &["bs05.bin"],
        weight: 0.3,
        run: bosses::run_bs05,
    },
    Job {
        name: "bs06",
        outputs: &["bs06.bin", "bs06cam.bin", "bs06bomb.bin"],
        weight: 0.4,
        run: bosses::run_bs06,
    },
    Job {
        name: "bs02",
        outputs: &["bs02.bin"],
        weight: 0.2,
        run: bosses::run_bs02,
    },
    Job {
        name: "bs07",
        outputs: &["bs07.bin"],
        weight: 0.2,
        run: bosses::run_bs07,
    },
    Job {
        name: "bs03",
        outputs: &["bs03.bin"],
        weight: 0.2,
        run: bosses::run_bs03,
    },
    Job {
        name: "bs01",
        outputs: &["bs01.bin"],
        weight: 0.2,
        run: bosses::run_bs01,
    },
    Job {
        name: "bs04",
        outputs: &["bs04.bin"],
        weight: 0.2,
        run: bosses::run_bs04,
    },
    Job {
        name: "bs08",
        outputs: &["bs08.bin", "bs08bit.bin"],
        weight: 0.2,
        run: bosses::run_bs08,
    },
    Job {
        name: "factory-cameos",
        outputs: &["stages/factory/cameo_*.bin"],
        weight: 0.4,
        run: bosses::run_factory_cameos,
    },
    Job {
        name: "helper",
        outputs: &["stages/hiw/helper.bin"],
        weight: 0.2,
        run: bosses::run_helper,
    },
    Job {
        name: "cars",
        outputs: &["stages/hiw/cut*.bin"],
        weight: 0.3,
        run: bosses::run_cars,
    },
    Job {
        name: "crates",
        outputs: &["crates.bin"],
        weight: 0.1,
        run: gimmicks::run_crates,
    },
    Job {
        name: "items",
        outputs: &["items.bin"],
        weight: 0.2,
        run: gimmicks::run_items,
    },
    Job {
        name: "gm29",
        outputs: &["gm29.bin", "gm29twin.bin", "gm29event.bin"],
        weight: 0.1,
        run: gimmicks::run_hook,
    },
    Job {
        name: "effects",
        outputs: &["effects.bin"],
        weight: 0.5,
        run: effects::run,
    },
    Job {
        name: "stages",
        outputs: &[
            "stages/*/stage.bin",
            "stages/*/camera.bin",
            "stages/*/routes.bin",
            "routes.bin",
            "camera.bin",
            "stages/*/enemies.bin",
            "stages/*/crates*.bin",
            "stages/*/dialogue.bin",
            "stages/*/audio.bin",
            "stages/hiw/zk30missile.bin",
            "stages/mib/floors.bin",
            "stages/mib/conveyors.bin",
            "stages/mib/cryo.bin",
            "stages/mine/cut0.bin",
            "stages/mine/cut1.bin",
            "stages/mine/cut2.bin",
            "stages/mine/cut4.bin",
            "stages/mine/zk19.bin",
            "stages/mine/zk20.bin",
            "stages/mine/zk21.bin",
            "stages/prison/zk34.bin",
            "stages/prison/zk35.bin",
            "stages/prison/zk36.bin",
            "stages/prison/zk36saw.bin",
            "stages/prison/bs11.bin",
            "stages/prison/doors.bin",
            "stages/prison/cut0.bin",
            "stages/prison/sanda.bin",
            "stages/prison/hooks.bin",
            "stages/prison/visuals.bin",
            "stages/wwb/captures.bin",
            "stages/colo/blocks.bin",
            "stages/colo/updraft.bin",
            "stages/factory/factory.bin",
            "stages/factory/gm52.bin",
            "stages/factory/bs18.bin",
            "stages/factory/bs19.bin",
            "stages/factory/bs12.bin",
            "stages/factory/bs12g.bin",
            "stages/factory/bs12missile.bin",
            "stages/factory/gm51bg.bin",
            "stages/factory/bs12bg_arm.bin",
            "stages/factory/bs12bg_head.bin",
            "stages/factory/bs12bg_waist.bin",
            "stages/factory/iceblock.bin",
            "stages/factory/effects.bin",
            "stages/factory/gm53a.bin",
            "stages/factory/gm53b.bin",
            "stages/factory/floors.bin",
            "stages/factory/footholds.bin",
            "stages/colo/gm46.bin",
            "stages/colo/zk40s.bin",
            "stages/colo/zk40m.bin",
            "stages/colo/zk40l.bin",
            "stages/colo/aviator.bin",
            "stages/colo/bs13a.bin",
            "stages/colo/bs13b.bin",
            "stages/colo/bs13c.bin",
            "stages/colo/bs13bud.bin",
            "stages/colo/bs13wbud.bin",
            "stages/colo/bs13core.bin",
            colo_opening::OUTPUT,
            colo_opening::CAMEO_OUTPUT,
            colo_wurm_cinema::OUTPUT,
            "stages/*/items.bin",
            "stages/rt/gm31.bin",
            "stages/rt/event.bin",
            "stages/rt/gm01.bin",
            "stages/rt/bs15body.bin",
            "stages/rt/bs15core.bin",
            "stages/rt/bs15gun.bin",
            "stages/rt/bs15back.bin",
            "stages/rt/bs15head.bin",
            "stages/rt/bs15lwing.bin",
            "stages/rt/bs15rwing.bin",
            "stages/rt/bs15bwing.bin",
            "stages/rt/bs15cont.bin",
            "stages/rt/bs15prop.bin",
            "stages/rt/bs15side.bin",
        ],
        weight: 9.0,
        run: stages::run,
    },
    Job {
        name: "lab",
        outputs: &[
            "lab-white.bin",
            "lab-sanda.bin",
            "lab-seijiro.bin",
            "lab-call.bin",
            "lab-patch-left.bin",
            "lab-beck.bin",
            "lab-helper0.bin",
            "lab-helper1.bin",
            "lab-helper2.bin",
            "lab-helper3.bin",
            "lab-scene.bin",
        ],
        weight: 1.5,
        run: lab::run,
    },
    Job {
        name: "campaign",
        outputs: campaign::OUTPUTS,
        weight: 9.0,
        run: campaign::run,
    },
    Job {
        name: "picture-stories",
        outputs: picture_stories::BASE_OUTPUTS,
        weight: 2.0,
        run: picture_stories::run,
    },
    Job {
        name: "opdemo",
        outputs: &["opdemo.bin"],
        weight: 7.1,
        run: level::run_opdemo,
    },
    Job {
        name: "stage-levels",
        outputs: &["stages/*/level.bin", "stages/wh/effects.bin"],
        weight: 56.4,
        run: level::run_stage_levels,
    },
    Job {
        name: "color-grading",
        outputs: &["grading.bin"],
        weight: 0.2,
        run: level::run_color_grading,
    },
    Job {
        name: "challenges",
        outputs: &["stages/ch*/level.bin", "stages/ch*/challenge.bin", "stages/ch*/footholds.bin", "stages/ch04/zk43.bin", "stages/ch*/waves.bin", "stages/ch*/nets.bin"],
        weight: 20.0,
        run: challenges::run,
    },
    Job {
        name: "tutorial",
        outputs: &["tutorial.bin", "roof.bin"],
        weight: 6.4,
        run: tutorial::run_tutorial,
    },
    Job {
        name: "laboratory",
        outputs: &["laboratory.bin"],
        weight: 3.6,
        run: level::run_laboratory,
    },
];

pub struct Options {
    pub source: PathBuf,
    pub out: PathBuf,
    pub only: Vec<String>,
    pub dlc: DlcMode,
    pub languages: crate::language::Selection,
    pub quality: Quality,
    /// Include Ray's HQ reflection inputs without changing the Standard preset.
    pub ray_reflection: bool,
}

/// Jobs selected by name or by any of their output paths; all jobs if `only` is empty.
pub fn select(only: &[String]) -> Result<Vec<&'static Job>, String> {
    if only.is_empty() {
        return Ok(JOBS.iter().collect());
    }
    let mut selected: Vec<&Job> = Vec::new();
    for wanted in only {
        let job = JOBS
            .iter()
            .find(|job| job.name == wanted || job.outputs.contains(&wanted.as_str()))
            .ok_or_else(|| format!("unknown export {wanted:?}; see `export --list`"))?;
        if !selected.iter().any(|known| known.name == job.name) {
            selected.push(job);
        }
    }
    Ok(selected)
}

pub fn run(options: &Options, report: &Report) -> Result<(), String> {
    options.languages.validate()?;
    crate::language::reset_catalog();
    let jobs = select(&options.only)?;
    let source = Source::open(&options.source, options.dlc)?;
    let mut resolver = Resolver::new(&source.cooked)?;
    // Ray's packages complete the base maps' RAY sublevels and would change base exports; Retro Hero's are separate.
    for (_, folder) in source
        .dlc
        .iter()
        .filter(|(kind, _)| *kind == Dlc::RetroHero)
    {
        resolver.add_folder(folder)?;
    }

    options.quality.prepare_output(&options.out)?;
    let dlc: Vec<&str> = source.dlc.iter().map(|(kind, _)| kind.label()).collect();
    report(
        &format!(
            "Source: {} (DLC: {})",
            source.root.display(),
            if dlc.is_empty() {
                "none".into()
            } else {
                dlc.join(", ")
            }
        ),
        0.0,
    );
    let context = Context {
        source,
        resolver,
        out: options.out.clone(),
        languages: options.languages.clone(),
        quality: options.quality,
        ray_reflection: options.ray_reflection,
        report: report.clone(),
        span: [AtomicU32::new(0), AtomicU32::new(0)],
    };
    let total: f32 = jobs.iter().map(|job| job.weight).sum();
    let mut finished = 0.0;
    let mut failures = Vec::new();
    for (number, job) in jobs.iter().enumerate() {
        let start = finished / total;
        finished += job.weight;
        let end = finished / total;
        context.span[0].store(start.to_bits(), Ordering::Relaxed);
        context.span[1].store(end.to_bits(), Ordering::Relaxed);
        report(
            &format!("[{}/{}] {}", number + 1, jobs.len(), job.name),
            start,
        );
        let started = Instant::now();
        match (job.run)(&context) {
            Ok(()) => report(
                &format!("      done in {:.1} s", started.elapsed().as_secs_f32()),
                end,
            ),
            Err(error) => {
                report(&format!("      FAILED: {error}"), end);
                failures.push(job.name);
            }
        }
    }
    if failures.is_empty() {
        crate::language::write_catalogs(&context, &options.languages, !options.only.is_empty())?;
        Ok(())
    } else {
        Err(format!(
            "{} export(s) failed: {}",
            failures.len(),
            failures.join(", ")
        ))
    }
}

#[cfg(test)]
pub(crate) mod quality_tests {
    use super::*;
    use std::sync::atomic::AtomicUsize;

    static NEXT: AtomicUsize = AtomicUsize::new(0);

    pub(crate) struct Fixture(pub PathBuf);

    impl Fixture {
        pub(crate) fn new() -> Self {
            let path = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join(format!(
                ".hq-test-{}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }
    }

    impl Drop for Fixture {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn quality_metadata_prevents_mixed_partial_and_full_exports() {
        let fixture = Fixture::new();
        let standard = fixture.0.join("standard");
        Quality::Standard.prepare_output(&standard).unwrap();
        assert!(!standard.join(QUALITY_FILE).exists());
        fs::write(standard.join("beck.bin"), b"standard bank").unwrap();
        Quality::Standard.prepare_output(&standard).unwrap();
        assert!(Quality::High.prepare_output(&standard).is_err());
        assert_eq!(fs::read(standard.join("beck.bin")).unwrap(), b"standard bank");
        assert!(!standard.join(QUALITY_FILE).exists());

        let high = fixture.0.join("high");
        Quality::High.prepare_output(&high).unwrap();
        assert_eq!(fs::read(high.join(QUALITY_FILE)).unwrap(), b"MN9HQ001");
        fs::write(high.join("beck.bin"), b"HQ bank").unwrap();
        Quality::High.prepare_output(&high).unwrap();
        assert!(Quality::Standard.prepare_output(&high).is_err());
        for marker in [&b"MN9HQ001\n"[..], &b"MN9HQ002"[..], &b""[..]] {
            fs::write(high.join(QUALITY_FILE), marker).unwrap();
            assert!(Quality::from_assets(&high).is_err());
            assert!(Quality::High.prepare_output(&high).is_err());
            assert!(Quality::Standard.prepare_output(&high).is_err());
        }
    }

    #[test]
    fn quality_npot_native_and_baked_records_have_complete_base_levels() {
        let fixture = Fixture::new();
        let resolver = Resolver::new(&fixture.0).unwrap();
        for quality in [Quality::Standard, Quality::High] {
            let mut ex = exporter::Exporter::new(&resolver, 512, quality);
            for (format, original_size, base_size) in [(exporter::FMT_DXT5, 1_228_192, 921_600), (exporter::FMT_DXT1, 614_096, 460_800)] {
                let id = ex.add_texture("native NPOT", format, 1280, 720, vec![42; original_size], 8);
                let record = &ex.textures[id as usize];
                assert_eq!(record.mips, if quality == Quality::High { 1 } else { 8 });
                assert_eq!(record.data.len(), if quality == Quality::High { base_size } else { original_size });
            }
            let pixels = vec![[1.0, 1.0, 1.0, 0.5]; 20 * 45];
            let id = ex.add_float_texture("baked NPOT", 20, 45, pixels, true);
            let record = &ex.textures[id as usize];
            if quality == Quality::High {
                assert_eq!(record.mips, 1);
                assert_eq!(record.data.len(), 20usize.div_ceil(4) * 45usize.div_ceil(4) * 16);
                let decoded = crate::ue3::dxt::decode_dxt(&record.data, 20, 45, "PF_DXT5");
                assert!(decoded.chunks_exact(4).all(|p| p == [255, 255, 255, 128]));
            } else {
                assert!(record.mips > 1);
            }
        }
    }

    #[test]
    fn quality_reaches_character_level_and_dlc_exporters() {
        let fixture = Fixture::new();
        let pixels = vec![255; 32 * 16 * 4];
        for quality in [Quality::Standard, Quality::High] {
            let options = Options {
                source: fixture.0.clone(),
                out: fixture.0.clone(),
                only: vec!["beck".into()],
                dlc: DlcMode::Auto,
                languages: Default::default(),
                quality,
                ray_reflection: quality == Quality::Standard,
            };
            let ctx = Context {
                source: Source {
                    root: options.source.clone(),
                    cooked: options.source.clone(),
                    platform: Platform::Linux,
                    dlc: vec![(Dlc::Ray, fixture.0.clone())],
                },
                resolver: Resolver::new(&fixture.0).unwrap(),
                out: options.out,
                languages: options.languages,
                quality: options.quality,
                ray_reflection: options.ray_reflection,
                report: console_report(true),
                span: [AtomicU32::new(0), AtomicU32::new(0)],
            };
            let mut ex = exporter::Exporter::new(&ctx.resolver, 16, ctx.quality);
            let id = character::rgba_texture(&mut ex, "quality test", 32, 16, &pixels, 0);
            let texture = &ex.textures[id as usize];
            assert_eq!((texture.width, texture.height), if quality == Quality::High { (32, 16) } else { (16, 8) });
            let level = level::Level::new(&ctx, level::Options::default());
            assert_eq!(level.ex.diffuse_max, ctx.texture_limit(256));
            let ray = players::ray_context(&ctx).unwrap().unwrap();
            assert_eq!(ray.quality, quality);
            assert_eq!(ray.ray_reflection, options.ray_reflection);
            assert_eq!(ray.artwork_scale(), ctx.artwork_scale());
            assert_eq!(ctx.raster_scale(), if quality == Quality::High { 2 } else { 1 });
        }
    }
}
