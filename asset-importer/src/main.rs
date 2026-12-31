#![allow(clippy::chunks_exact_to_as_chunks)]

use std::env;
use std::ffi::OsString;
use std::fs::{self, File};
use std::io::{self, IsTerminal, Read, Write};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode, Stdio};
use std::thread;
use std::time::Duration;

mod apk;
mod artwork;
mod commands;
mod desktop;
mod draw;
mod engine_intro;
mod export;
mod gui;
mod image;
mod language;
mod macos;
mod steam;
mod swf;
mod ue3;
mod vpk;
#[cfg(windows)]
mod windows;
mod windows_icon;

use desktop::Desktop;
use export::Platform;

const VERSION: &str = env!("MN9_IMPORTER_VERSION");
const DOWNLOAD_COMMAND: &str = "download_depot 314710 314717 8908205257485975639";
const DEPOT_PATH: &str = "steamapps/content/app_314710/depot_314717";
const CONSOLE_URI: &str = "steam://open/console";
const HELP: &str =
    "Mighty No. 9 asset importer - builds PS Vita, Android, macOS, Windows or Linux packages from your game files

Usage: mn9-asset-importer [OPTIONS]
       mn9-asset-importer vpk --base GAME.vpk --out OUT.vpk --source PATH
       mn9-asset-importer apk --base GAME.apk --out OUT.apk --source PATH
       mn9-asset-importer macos [--base GAME.zip] --source PATH --out NEW_FOLDER
       mn9-asset-importer windows [--base GAME.zip] --source PATH --out NEW_FOLDER
       mn9-asset-importer linux [--base GAME.zip] --source PATH --out NEW_FOLDER
       mn9-asset-importer export --source PATH --out DIR

Without options, open the graphical asset importer.
On SteamOS, run this in Desktop Mode.

Options:
  --cli              Use the guided terminal workflow instead of the GUI
  --command          Print the verified base-game depot command and exit
  --source PATH      Check an existing game root, MN9Game, MN9Game.app or cooked package folder
  --steam-root PATH  Use a particular Steam installation for discovery
  --download         Go directly to the guided Steam download
  --version          Print the importer version and exit
  -h, --help         Print help

Commands (no prompts; `COMMAND --help` for details):
  vpk                Export the game data and add it to the game VPK
  apk                Export the game data and add it to the Android game APK
  macos              Create an install folder for the Apple Silicon macOS game
  windows            Create a portable folder for the x86-64 Windows game
  linux              Create a portable folder for the x86-64 Linux game
  export             Export the game data into a folder

The apk/export commands accept --high-quality; Standard is the default.
The macos/windows/linux commands always use High Quality; vpk rejects High Quality assets.
The export command accepts --no-ray-reflection to leave Ray's water reflections out of a Standard export.

No Steam credentials are collected. No downloads are started automatically.
Steam is never started, restarted, or stopped by this tool.
Existing game files and build templates are never modified.
";

#[derive(Default, Debug)]
struct Options {
    cli: bool,
    command: bool,
    help: bool,
    version: bool,
    download: bool,
    source: Option<PathBuf>,
    steam_root: Option<PathBuf>,
}

fn parse_options(arguments: impl IntoIterator<Item = OsString>) -> Result<Options, String> {
    let mut arguments = arguments.into_iter();
    let mut options = Options::default();
    while let Some(argument) = arguments.next() {
        match argument.to_str() {
            Some("--cli") => options.cli = true,
            Some("--command") => options.command = true,
            Some("--download" | "--restart-steam") => options.download = true,
            Some("-h" | "--help") => options.help = true,
            Some("--version") => options.version = true,
            Some("--source" | "--steam-root") => {
                let value = arguments
                    .next()
                    .ok_or_else(|| format!("{} requires a path", argument.to_string_lossy()))?;
                if value.is_empty() || value.to_string_lossy().starts_with("--") {
                    return Err(format!("{} requires a path", argument.to_string_lossy()));
                }
                if argument == "--source" {
                    options.source = Some(PathBuf::from(value));
                } else {
                    options.steam_root = Some(PathBuf::from(value));
                }
            }
            _ => return Err(format!("Unknown option: {}", argument.to_string_lossy())),
        }
    }
    if options.source.is_some() && options.download {
        return Err("Use --source or --download, not both.".into());
    }
    if options.command && (options.download || options.source.is_some()) {
        return Err("--command cannot be combined with --source or --download.".into());
    }
    Ok(options)
}

fn discover_steam_roots(explicit: Option<&Path>) -> Vec<PathBuf> {
    if let Some(root) = explicit {
        return vec![root.to_path_buf()];
    }
    #[cfg(windows)]
    return unique_steam_roots(windows::steam_roots());
    #[cfg(not(windows))]
    {
        let home = env::var_os("HOME").map(PathBuf::from).unwrap_or_default();
        let data_home = env::var_os("XDG_DATA_HOME").map(PathBuf::from);
        steam_roots(&home, data_home.as_deref())
    }
}

#[cfg(any(not(windows), test))]
fn steam_roots(home: &Path, data_home: Option<&Path>) -> Vec<PathBuf> {
    let mut roots = vec![
        home.join(".steam/steam"),
        home.join(".steam/root"),
        home.join(".local/share/Steam"),
        home.join(".var/app/com.valvesoftware.Steam/.local/share/Steam"),
        home.join("Library/Application Support/Steam"),
    ];
    if let Some(data_home) = data_home {
        roots.push(data_home.join("Steam"));
    }
    unique_steam_roots(roots)
}

fn unique_steam_roots(roots: Vec<PathBuf>) -> Vec<PathBuf> {
    let mut unique = Vec::new();
    for root in roots {
        if let Ok(root) = root.canonicalize() {
            if !unique.contains(&root) {
                unique.push(root);
            }
        }
    }
    unique
}

fn depot_candidates(root: &Path) -> [PathBuf; 2] {
    [
        root.join(DEPOT_PATH),
        root.join("ubuntu12_32").join(DEPOT_PATH),
    ]
}

fn source_candidates(roots: &[PathBuf]) -> Vec<PathBuf> {
    let mut libraries = roots.to_vec();
    for root in roots {
        if let Ok(vdf) = fs::read_to_string(root.join("steamapps/libraryfolders.vdf")) {
            for path in steam::library_paths(&vdf)
                .into_iter()
                .filter(|path| path.is_absolute())
            {
                if let Ok(path) = path.canonicalize() {
                    if !libraries.contains(&path) {
                        libraries.push(path);
                    }
                }
            }
        }
    }
    let mut candidates = Vec::new();
    for root in &libraries {
        for source in depot_candidates(root)
            .into_iter()
            .chain([root.join("steamapps/common/Mighty No. 9")])
        {
            if source.is_dir() && !candidates.contains(&source) {
                candidates.push(source);
            }
        }
    }
    candidates
}

/// How far above the game root a chosen folder may be (macOS: .../MN9Game.app/Contents/Resources/MN9Game/CookedMac).
const SOURCE_DEPTH: usize = 6;

fn normalize_source(source: &Path) -> Result<(PathBuf, Platform), String> {
    let source = source
        .canonicalize()
        .map_err(|error| format!("Cannot open {}: {error}", source.display()))?;
    for root in source.ancestors().take(SOURCE_DEPTH) {
        if let Some(platform) = Platform::of(root) {
            return Ok((root.to_path_buf(), platform));
        }
    }
    Err(format!(
        "{} is not a Mighty No. 9 game folder (or its MN9Game / cooked package folder).",
        source.display()
    ))
}

#[derive(Clone, Debug)]
struct SourceReport {
    root: PathBuf,
    platform: Platform,
    package_count: usize,
    dlc: Vec<export::Dlc>,
}

/// What the GUI shows for a chosen folder: its platform, whether it can be used, installed DLCs.
#[derive(Clone, Debug)]
struct FolderCheck {
    platform: Option<Platform>,
    result: Result<SourceReport, String>,
    dlc: Vec<export::Dlc>,
}

fn check_folder(source: &Path) -> FolderCheck {
    let root = source.canonicalize().ok().and_then(|source| {
        source
            .ancestors()
            .take(SOURCE_DEPTH)
            .find(|root| Platform::of(root).is_some())
            .map(Path::to_path_buf)
    });
    let dlc = root
        .as_deref()
        .map(|root| {
            export::installed_dlc(root)
                .into_iter()
                .map(|(kind, _)| kind)
                .collect()
        })
        .unwrap_or_default();
    FolderCheck {
        platform: root.as_deref().and_then(Platform::of),
        result: validate_source(source),
        dlc,
    }
}

fn validate_source(source: &Path) -> Result<SourceReport, String> {
    let (root, platform) = normalize_source(source)?;
    let cooked = root.join(platform.cooked());
    let mut required: Vec<String> = [
        "MN9Game.upk",
        "Engine.upk",
        "Map10_Tutorial_Persistent00.upk",
        platform.shader_cache(),
        "Textures.tfc",
        "CharTextures.tfc",
        "Lighting.tfc",
    ]
    .iter()
    .map(|name| format!("{}/{name}", platform.cooked()))
    .collect();
    if platform.loose_tips() {
        // Linux and macOS read their tips from loose localization files; Windows keeps them in packages.
        for name in ["GameTips", "SystemTips"] {
            required.push(format!(
                "{}/Localization/INT/{name}.int",
                platform.game_dir()
            ));
        }
    }
    let mut problems = Vec::new();
    for relative in &required {
        match fs::metadata(root.join(relative)) {
            Ok(metadata) if metadata.is_file() && metadata.len() > 0 => {}
            _ => problems.push(format!("missing or empty: {relative}")),
        }
    }
    let entries = fs::read_dir(&cooked)
        .map_err(|error| format!("Cannot read {}: {error}", cooked.display()))?;
    let mut package_count = 0;
    for entry in entries {
        let entry = entry.map_err(|error| format!("Cannot list cooked packages: {error}"))?;
        let path = entry.path();
        if path.extension().and_then(|value| value.to_str()) != Some("upk") {
            continue;
        }
        package_count += 1;
        let mut header = [0; 8];
        match File::open(&path).and_then(|mut file| file.read_exact(&mut header)) {
            Ok(())
                if header[..4] == [0xc1, 0x83, 0x2a, 0x9e]
                    && u16::from_le_bytes([header[4], header[5]]) == 869
                    && u16::from_le_bytes([header[6], header[7]]) == 0 => {}
            Ok(()) => problems.push(format!("unsupported package header: {}", path.display())),
            Err(error) => {
                problems.push(format!("unreadable package: {} ({error})", path.display()))
            }
        }
    }
    if !problems.is_empty() {
        return Err(format!(
            "Source checks failed:\n  {}\nWait for Steam to report download completion, or choose another folder.",
            problems.join("\n  ")
        ));
    }
    let dlc = export::installed_dlc(&root)
        .into_iter()
        .map(|(kind, _)| kind)
        .collect();
    Ok(SourceReport {
        root,
        platform,
        package_count,
        dlc,
    })
}

fn print_report(report: &SourceReport) {
    println!("\nSelected source: {}", report.root.display());
    println!(
        "Basic {} source checks passed ({} package headers).",
        report.platform.label(),
        report.package_count
    );
    let dlc: Vec<&str> = report.dlc.iter().map(export::Dlc::label).collect();
    println!(
        "Optional DLC found: {}.",
        if dlc.is_empty() {
            "none".to_owned()
        } else {
            dlc.join(", ")
        }
    );
    println!("These checks do not verify complete file contents or Steam manifest hashes.");
}

fn select_target(
    available: &[Target],
    ask: &mut impl FnMut(&str) -> Result<String, String>,
) -> Result<Target, String> {
    if let [only] = available {
        return Ok(*only);
    }
    // A development importer with no bundled templates can still prompt for one.
    let choices = [
        (Target::Vpk, "v", "(v)ita"),
        (Target::Apk, "a", "(a)ndroid"),
        (Target::Macos, "m", "(m)acOS (Apple Silicon)"),
        (Target::Desktop(Desktop::Windows), "w", "(w)indows x86-64"),
        (Target::Desktop(Desktop::Linux), "l", "(l)inux x86-64"),
    ];
    let choices: Vec<_> = choices
        .into_iter()
        .filter(|(target, _, _)| {
            if available.is_empty() {
                *target != Target::Macos || cfg!(all(target_os = "macos", target_arch = "aarch64"))
            } else {
                available.contains(target)
            }
        })
        .collect();
    let mut labels: Vec<_> = choices.iter().map(|(_, _, label)| *label).collect();
    let last = labels.pop().unwrap();
    let question = format!("Build for {} or {last}? (q quits): ", labels.join(", "));
    loop {
        let answer = ask(&question)?;
        if answer == "q" {
            return Err("Setup canceled.".into());
        }
        if let Some((target, _, _)) = choices.iter().find(|(_, key, _)| *key == answer) {
            return Ok(*target);
        }
    }
}

fn offer_build(
    report: &SourceReport,
    ask: &mut impl FnMut(&str) -> Result<String, String>,
) -> Result<(), String> {
    let target = select_target(&Target::available(), ask)?;
    let kind = target.name();
    if target.extension().is_none() {
        println!("\nBuild the {kind} with High Quality assets.");
    } else {
        println!("\nBuild the {kind}: the game data is converted and added to the game {kind}.");
    }
    let default_base = target.default_base();
    let base = loop {
        let hint = default_base
            .as_ref()
            .map(|base| format!(" [{}]", base.describe()))
            .unwrap_or_default();
        let template = if target.extension().is_none() {
            format!("{kind} template ZIP")
        } else {
            format!("Game {kind} without data")
        };
        let answer = ask(&format!("{template}{hint} (q quits): "))?;
        let path = match answer.as_str() {
            "q" => return Err("Setup canceled.".into()),
            "" => match &default_base {
                Some(base) => break base.clone(),
                None => continue,
            },
            _ => PathBuf::from(answer),
        };
        if path.is_file() {
            break vpk::Base::File(path);
        }
        eprintln!("{} not found.", path.display());
    };
    let default_out = target.default_output(&base)?;
    let destination = match target {
        Target::Desktop(_) => {
            println!("{}", desktop::RESTORE);
            "New portable folder to create".to_owned()
        }
        Target::Macos => {
            "New install folder to create (choose another location or move any old folder first)"
                .to_owned()
        }
        _ => format!("Installable {kind} to write"),
    };
    let answer = ask(&format!("{destination} [{}]: ", default_out.display()))?;
    let out = if answer.is_empty() {
        default_out
    } else {
        PathBuf::from(answer)
    };
    let languages = ask_languages(ask)?;
    let quality = ask_quality(target, ask)?;
    target.build_languages(
        &report.root,
        &base,
        &out,
        &artwork::Choice::default(),
        &languages,
        quality,
        &export::console_report(false),
    )?;
    println!("\nDone. {}", target.done(&out));
    Ok(())
}

fn ask_quality(
    target: Target,
    ask: &mut impl FnMut(&str) -> Result<String, String>,
) -> Result<export::Quality, String> {
    match target {
        Target::Vpk => return Ok(export::Quality::Standard),
        Target::Macos | Target::Desktop(_) => return Ok(export::Quality::High),
        Target::Apk => {}
    }
    loop {
        match ask("High Quality Android assets? Larger download/install and memory use [y/N]: ")?
            .to_ascii_lowercase()
            .as_str()
        {
            "y" | "yes" => return Ok(export::Quality::High),
            "" | "n" | "no" => return Ok(export::Quality::Standard),
            _ => {}
        }
    }
}

/// The guided build's language step (the GUI's Language card, the commands' --text/--audio-languages).
fn ask_languages(
    ask: &mut impl FnMut(&str) -> Result<String, String>,
) -> Result<language::Selection, String> {
    let defaults = language::Selection::default();
    let names: Vec<_> = language::TEXT_LANGUAGES
        .iter()
        .map(|language| format!("{} {}", language.code, language.label))
        .collect();
    println!(
        "\nText languages: {}. English is always included.",
        names.join(", ")
    );
    let mut selection = defaults.clone();
    for audio in [false, true] {
        let (label, fallback) = if audio {
            ("Audio languages (en, fr, ja)", defaults.audio.join(","))
        } else {
            ("Text languages", defaults.text.join(","))
        };
        let codes = loop {
            let answer = ask(&format!(
                "{label}, comma-separated [{fallback}] (q quits): "
            ))?;
            match answer.as_str() {
                "q" => return Err("Setup canceled.".into()),
                "" => break fallback.split(',').map(str::to_owned).collect(),
                _ => match language::Selection::parse_list(&answer, audio) {
                    Ok(codes) => break codes,
                    Err(error) => eprintln!("{error}"),
                },
            }
        };
        if audio {
            selection.audio = codes
        } else {
            selection.text = codes
        }
    }
    Ok(selection)
}

/// What the importer builds: a Vita VPK, Android APK or desktop install folder.
#[derive(Clone, Copy, PartialEq, Debug)]
pub(crate) enum Target {
    Vpk,
    Apk,
    Macos,
    Desktop(Desktop),
}

impl Target {
    /// Targets with a usable default template. macOS availability is checked by its backend.
    pub(crate) fn available() -> Vec<Self> {
        [
            Self::Vpk,
            Self::Apk,
            Self::Macos,
            Self::Desktop(Desktop::Windows),
            Self::Desktop(Desktop::Linux),
        ]
        .into_iter()
        .filter(|target| target.default_base().is_some())
        .collect()
    }

    pub(crate) fn name(self) -> &'static str {
        match self {
            Self::Vpk => "VPK",
            Self::Apk => "APK",
            Self::Macos => "macOS install folder",
            Self::Desktop(Desktop::Windows) => "Windows portable folder",
            Self::Desktop(Desktop::Linux) => "Linux portable folder",
        }
    }

    pub(crate) fn default_base(self) -> Option<vpk::Base> {
        match self {
            Self::Vpk => vpk::default_base(),
            Self::Apk => apk::default_base(),
            Self::Macos => macos::default_base(),
            Self::Desktop(target) => target.default_base(),
        }
    }

    pub(crate) fn default_output(self, base: &vpk::Base) -> Result<PathBuf, String> {
        Ok(match self {
            Self::Vpk => vpk::default_output(base),
            Self::Apk => apk::default_output(base),
            Self::Macos => macos::default_output(),
            Self::Desktop(target) => target.available_output(Path::new("."))?,
        })
    }

    pub(crate) fn extension(self) -> Option<&'static str> {
        match self {
            Self::Vpk => Some("vpk"),
            Self::Apk => Some("apk"),
            Self::Macos | Self::Desktop(_) => None,
        }
    }

    pub(crate) fn build_languages(
        self,
        source: &Path,
        base: &vpk::Base,
        out: &Path,
        choice: &artwork::Choice,
        languages: &language::Selection,
        quality: export::Quality,
        report: &export::Report,
    ) -> Result<(), String> {
        let dlc = export::DlcMode::Auto;
        match self {
            Self::Vpk if quality == export::Quality::High => {
                Err("Vita does not support High Quality assets.".into())
            }
            Self::Vpk => vpk::build(source, dlc, base, out, choice, languages, report),
            Self::Apk => apk::build(
                source,
                dlc,
                quality,
                base,
                out,
                &apk::default_key()?,
                choice,
                languages,
                report,
            ),
            Self::Macos => macos::build(source, dlc, base, out, languages, report),
            Self::Desktop(target) => target.build(source, dlc, base, out, languages, report),
        }
    }

    pub(crate) fn done(self, out: &Path) -> String {
        match self {
            Self::Vpk => format!(
                "Copy {} to your Vita and install it with VitaShell.",
                out.display()
            ),
            Self::Apk => format!(
                "Copy {} to your Android device and install it. Keep {}: updates must be signed with it.",
                out.display(),
                apk::default_key().map_or_else(|_| "your APK signing key".into(), |key| key.display().to_string())
            ),
            Self::Macos => format!(
                "In Finder, open {} and drag the Mighty No. 9 app into Applications.",
                out.display()
            ),
            Self::Desktop(target) => target.done(out),
        }
    }
}

fn finish_setup(report: &SourceReport) -> Result<(), String> {
    print_report(report);
    if !io::stdin().is_terminal() {
        println!("Build without prompts: mn9-asset-importer vpk --base GAME.vpk --out OUT.vpk --source PATH");
        println!("                   or: mn9-asset-importer apk --base GAME.apk --out OUT.apk --source PATH");
        if cfg!(all(target_os = "macos", target_arch = "aarch64")) {
            println!("                   or: mn9-asset-importer macos [--base GAME.zip] --source PATH --out NEW_FOLDER");
        }
        println!("                   or: mn9-asset-importer windows|linux [--base GAME.zip] --source PATH --out NEW_FOLDER");
        return Ok(());
    }
    offer_build(report, &mut prompt)
}

fn prompt(message: &str) -> Result<String, String> {
    if !io::stdin().is_terminal() {
        return Err(
            "Interactive mode needs a terminal. Use --cli --command or --cli --source PATH.".into(),
        );
    }
    print!("{message}");
    io::stdout().flush().map_err(|error| error.to_string())?;
    let mut answer = String::new();
    if io::stdin()
        .read_line(&mut answer)
        .map_err(|error| error.to_string())?
        == 0
    {
        return Err("Input closed; setup canceled.".into());
    }
    Ok(answer.trim().to_owned())
}

#[derive(Debug)]
struct Launcher {
    program: PathBuf,
    prefix: Vec<OsString>,
}

#[cfg(windows)]
fn find_launcher(roots: &[PathBuf]) -> Result<Launcher, String> {
    roots
        .iter()
        .map(|root| root.join("steam.exe"))
        .find(|path| path.is_file())
        .map(|program| Launcher {
            program,
            prefix: Vec::new(),
        })
        .ok_or_else(|| format!("Steam launcher not found. Open {CONSOLE_URI} manually in Steam."))
}

#[cfg(not(windows))]
fn find_launcher(roots: &[PathBuf]) -> Result<Launcher, String> {
    for root in roots {
        if root.to_string_lossy().contains("/com.valvesoftware.Steam/") {
            if let Some(program) = find_executable("flatpak") {
                return Ok(Launcher {
                    program,
                    prefix: vec!["run".into(), "com.valvesoftware.Steam".into()],
                });
            }
        }
    }
    find_executable("steam")
        .map(|program| Launcher {
            program,
            prefix: Vec::new(),
        })
        .ok_or_else(|| {
            "Steam launcher not found. Open steam://open/console manually in Steam.".into()
        })
}

#[cfg(not(windows))]
fn find_executable(name: &str) -> Option<PathBuf> {
    let search = env::var_os("PATH")?;
    env::split_paths(&search)
        .map(|directory| directory.join(name))
        .find(|path| {
            #[cfg(unix)]
            {
                use std::os::unix::fs::PermissionsExt;
                fs::metadata(path).is_ok_and(|metadata| {
                    metadata.is_file() && metadata.permissions().mode() & 0o111 != 0
                })
            }
            #[cfg(not(unix))]
            {
                path.is_file()
            }
        })
}

#[cfg(target_os = "linux")]
fn steam_processes() -> Result<Vec<u32>, String> {
    use std::os::unix::fs::MetadataExt;
    let owner = fs::metadata("/proc/self")
        .map_err(|error| error.to_string())?
        .uid();
    let mut processes = Vec::new();
    for entry in fs::read_dir("/proc").map_err(|error| error.to_string())? {
        let entry = entry.map_err(|error| error.to_string())?;
        let Ok(pid) = entry.file_name().to_string_lossy().parse::<u32>() else {
            continue;
        };
        let path = entry.path();
        if !fs::metadata(&path).is_ok_and(|metadata| metadata.uid() == owner) {
            continue;
        }
        if fs::read_to_string(path.join("comm")).is_ok_and(|name| name.trim() == "steam") {
            processes.push(pid);
        }
    }
    Ok(processes)
}

#[cfg(windows)]
fn steam_processes() -> Result<Vec<u32>, String> {
    windows::steam_processes().map_err(|error| error.to_string())
}

#[cfg(not(any(target_os = "linux", windows)))]
fn steam_processes() -> Result<Vec<u32>, String> {
    Err("Automatic Steam process detection is supported on Windows and Linux.".into())
}

fn wait_for_steam(
    running: &mut impl FnMut() -> Result<bool, String>,
    pause: &mut impl FnMut(),
) -> Result<(), String> {
    if running()? {
        println!("Steam is running.");
        return Ok(());
    }
    println!("Steam is not running. Please start Steam and sign in to your account.");
    println!("Waiting for Steam to start; checking once per second. Ctrl+C cancels setup.");
    loop {
        pause();
        if running()? {
            println!("Steam detected.");
            return Ok(());
        }
    }
}

fn steam_command(launcher: &Launcher, argument: &str) -> Command {
    let mut command = Command::new(&launcher.program);
    command
        .args(&launcher.prefix)
        .arg(argument)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null());
    command
}

fn open_steam_console(roots: &[PathBuf]) -> Result<(), String> {
    wait_for_steam(
        &mut || steam_processes().map(|processes| !processes.is_empty()),
        &mut || thread::sleep(Duration::from_secs(1)),
    )?;
    request_steam_console(roots)?;
    println!("Console tab requested in the running Steam client.");
    Ok(())
}

fn request_steam_console(roots: &[PathBuf]) -> Result<(), String> {
    if steam_processes()?.is_empty() {
        return Err("Steam is not running. Please start Steam and sign in first.".into());
    }
    let launcher = find_launcher(roots)?;
    let result = steam_command(&launcher, CONSOLE_URI)
        .status()
        .map_err(|error| format!("Cannot open Steam's Console tab: {error}"))?;
    if !result.success() {
        return Err(format!(
            "Steam rejected the Console-tab request ({result})."
        ));
    }
    Ok(())
}

fn select_source(
    roots: &[PathBuf],
    ask: &mut impl FnMut(&str) -> Result<String, String>,
) -> Result<SourceReport, String> {
    loop {
        let candidates = source_candidates(roots);
        let mut reports = Vec::new();
        for candidate in candidates {
            match validate_source(&candidate) {
                Ok(report) => reports.push(report),
                Err(error) => eprintln!("\n{}\n{error}", candidate.display()),
            }
        }
        if reports.len() == 1 {
            return Ok(reports.remove(0));
        }
        if reports.is_empty() {
            println!("No valid game folder found in the known Steam locations.");
        }
        for (index, report) in reports.iter().enumerate() {
            println!("  {}: {}", index + 1, report.root.display());
        }
        println!("r. Rescan known Steam locations (default)");
        println!("m. Enter the path manually");
        println!("q. Quit");
        let answer = ask("Choose an asset folder number or action [r]: ")?;
        let answer = match answer.as_str() {
            "q" | "quit" => return Err("Setup canceled.".into()),
            "" | "r" | "rescan" => continue,
            "m" | "manual" => {
                let path = ask("Enter a source folder (Enter returns to menu, q quits): ")?;
                if path == "q" {
                    return Err("Setup canceled.".into());
                }
                if path.is_empty() {
                    continue;
                }
                path
            }
            _ => answer,
        };
        if let Ok(number) = answer.parse::<usize>() {
            if number > 0 && number <= reports.len() {
                return Ok(reports.remove(number - 1));
            }
        }
        match validate_source(Path::new(&answer)) {
            Ok(report) => return Ok(report),
            Err(error) => eprintln!("{error}"),
        }
    }
}

fn guided_setup<Input, OpenConsole>(
    roots: &[PathBuf],
    download_only: bool,
    ask: &mut Input,
    open_console: &mut OpenConsole,
) -> Result<SourceReport, String>
where
    Input: FnMut(&str) -> Result<String, String>,
    OpenConsole: FnMut(&[PathBuf]) -> Result<(), String>,
{
    println!("Mighty No. 9 asset setup\n");
    if !download_only {
        loop {
            println!("1. Download Linux assets through Steam");
            println!("2. Use an existing asset folder");
            println!("q. Quit");
            match ask("Choose an option [1]: ")?.as_str() {
                "" | "1" => break,
                "2" => return select_source(roots, ask),
                "q" => return Err("Setup canceled.".into()),
                _ => println!("Please enter 1, 2, or q.\n"),
            }
        }
    }
    println!("\nStep 1: Open Steam with its Console tab.");
    if let Err(error) = open_console(roots) {
        eprintln!("Automatic Console-tab opening unavailable: {error}");
        println!("Start Steam and open its Console tab manually with:");
        println!("{CONSOLE_URI}");
    }
    println!("\nStep 2: Paste this command into Steam's Console tab:\n\n{DOWNLOAD_COMMAND}\n");
    println!("This downloads the Linux base-game assets into a separate Steam depot folder.");
    println!("It does not replace your installed game or download DLC.");
    println!("Allow about 1.3 GB of downloads and 1.7 GB of disk space.");
    println!("Use a Steam account that owns the game. No DLC is required.");
    for root in roots {
        for candidate in depot_candidates(root) {
            println!("Possible depot folder: {}", candidate.display());
        }
    }
    println!(
        "This tool does not track Steam's download progress. Keep it open while Steam downloads."
    );
    ask("When Steam reports download completion, press Enter here: ")?;
    println!("\nStep 3: Select and check the asset folder.");
    select_source(roots, ask)
}

fn run(options: Options) -> Result<(), String> {
    if options.help {
        print!("{HELP}");
        return Ok(());
    }
    if options.version {
        println!("{} {VERSION}", env!("CARGO_PKG_NAME"));
        return Ok(());
    }
    if !options.cli {
        return gui::run(options);
    }
    if let Some(source) = options.source {
        return finish_setup(&validate_source(&source)?);
    }
    if options.command {
        println!("Mighty No. 9 Linux base-game download:\n\n{DOWNLOAD_COMMAND}\n");
        println!("Use a Steam account that owns the game. No DLC is required.");
        for candidate in depot_candidates(Path::new("<Steam>")) {
            println!("Possible depot folder: {}", candidate.display());
        }
        return Ok(());
    }
    let roots = discover_steam_roots(options.steam_root.as_deref());
    finish_setup(&guided_setup(
        &roots,
        options.download,
        &mut prompt,
        &mut open_steam_console,
    )?)
}

fn main() -> ExitCode {
    let mut arguments: Vec<OsString> = env::args_os().skip(1).collect();
    let command = arguments
        .first()
        .and_then(|first| first.to_str())
        .filter(|first| commands::COMMANDS.contains(first))
        .map(str::to_owned);
    let result = match command {
        Some(command) => commands::run(&command, arguments.split_off(1)),
        None => parse_options(arguments).and_then(run),
    };
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("Error: {error}");
            ExitCode::FAILURE
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicUsize, Ordering};

    static NEXT_FIXTURE: AtomicUsize = AtomicUsize::new(0);

    #[test]
    fn guided_quality_is_fixed_for_vita_and_macos_and_opt_in_for_android() {
        let mut calls = 0;
        assert_eq!(
            ask_quality(Target::Vpk, &mut |_| {
                calls += 1;
                Ok("yes".into())
            })
            .unwrap(),
            export::Quality::Standard
        );
        assert_eq!(calls, 0);
        assert_eq!(
            ask_quality(Target::Macos, &mut |_| panic!("macOS is always HQ")).unwrap(),
            export::Quality::High
        );
        assert_eq!(
            ask_quality(Target::Apk, &mut |_| Ok(String::new())).unwrap(),
            export::Quality::Standard
        );
        assert_eq!(
            ask_quality(Target::Apk, &mut |_| Ok("yes".into())).unwrap(),
            export::Quality::High
        );
    }

    #[test]
    fn guided_macos_choice_requires_an_available_template() {
        assert_eq!(
            select_target(&[Target::Macos], &mut |_| panic!("Only one target")).unwrap(),
            Target::Macos
        );
        assert_eq!(
            select_target(&[Target::Vpk, Target::Macos], &mut |prompt| {
                assert!(prompt.contains("(m)acOS (Apple Silicon)"));
                Ok("m".into())
            })
            .unwrap(),
            Target::Macos
        );
        let mut answers = ["m", "a"].into_iter();
        assert_eq!(
            select_target(&[Target::Vpk, Target::Apk], &mut |prompt| {
                assert_eq!(prompt, "Build for (v)ita or (a)ndroid? (q quits): ");
                Ok(answers.next().unwrap().into())
            })
            .unwrap(),
            Target::Apk
        );
    }

    #[test]
    fn macos_availability_follows_the_default_template() {
        assert_eq!(
            Target::available().contains(&Target::Macos),
            macos::default_base().is_some()
        );
        assert_eq!(Target::Macos.extension(), None);
        assert!(Target::Macos
            .done(Path::new("Install"))
            .contains("Applications"));
    }

    struct Fixture(PathBuf);

    impl Fixture {
        fn new() -> Self {
            let path = env::temp_dir().join(format!(
                "mn9-importer-test-{}-{}",
                std::process::id(),
                NEXT_FIXTURE.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }

        fn write(&self, relative: &str, bytes: &[u8]) {
            let path = self.0.join(relative);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, bytes).unwrap();
        }

        fn source(&self) {
            let header = [0xc1, 0x83, 0x2a, 0x9e, 0x65, 0x03, 0, 0];
            for name in [
                "MN9Game",
                "Engine",
                "Map10_Tutorial_Persistent00",
                "RefShaderCache-PC-OpenGL",
            ] {
                self.write(&format!("MN9Game/CookedLinux/{name}.upk"), &header);
            }
            for name in ["Textures", "CharTextures", "Lighting"] {
                self.write(&format!("MN9Game/CookedLinux/{name}.tfc"), &[1]);
            }
            for name in ["GameTips", "SystemTips"] {
                self.write(&format!("MN9Game/Localization/INT/{name}.int"), b"fixture");
            }
        }
    }

    impl Drop for Fixture {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn verified_command() {
        assert_eq!(
            DOWNLOAD_COMMAND,
            "download_depot 314710 314717 8908205257485975639"
        );
        assert_eq!(DEPOT_PATH, "steamapps/content/app_314710/depot_314717");
    }

    #[test]
    fn version_exits_without_requiring_cli_mode() {
        let options = parse_options([OsString::from("--version")]).unwrap();
        assert!(options.version && !options.cli);
        assert!(run(options).is_ok());
    }

    #[test]
    fn gui_is_default_and_cli_requires_an_explicit_flag() {
        let options = parse_options(Vec::<OsString>::new()).unwrap();
        assert!(!options.cli);
        assert!(!options.command && !options.help && !options.version && !options.download);
        assert!(options.source.is_none());
        assert!(parse_options(["--cli"].map(OsString::from)).unwrap().cli);
        let options = parse_options(["--cli", "--command"].map(OsString::from)).unwrap();
        assert!(options.cli && options.command);
    }

    #[test]
    fn existing_folder_guide_skips_steam_and_download_prompts() {
        let fixture = Fixture::new();
        fixture.source();
        let mut answers = ["2".to_owned(), fixture.0.to_string_lossy().into_owned()].into_iter();
        let mut ask = |message: &str| {
            assert!(!message.contains("download completion"));
            answers.next().ok_or_else(|| "Unexpected prompt".into())
        };
        let mut open_console = |_: &[PathBuf]| -> Result<(), String> {
            panic!("Existing-folder mode must not touch Steam")
        };
        let report = guided_setup(&[], false, &mut ask, &mut open_console).unwrap();
        assert_eq!(report.root, fixture.0.canonicalize().unwrap());
        assert!(answers.next().is_none());
    }

    #[test]
    fn download_guide_opens_console_and_waits_for_confirmation() {
        let fixture = Fixture::new();
        fixture.source();
        let mut answers = [
            "1".to_owned(),
            "".to_owned(),
            fixture.0.to_string_lossy().into_owned(),
        ]
        .into_iter();
        let mut confirmed = false;
        let mut ask = |message: &str| {
            if message.contains("download completion") {
                confirmed = true;
            }
            if message.contains("Choose an asset folder")
                || message.contains("Enter a source folder")
            {
                assert!(confirmed);
            }
            answers.next().ok_or_else(|| "Unexpected prompt".into())
        };
        let mut open_count = 0;
        let mut open_console = |_: &[PathBuf]| {
            open_count += 1;
            Ok(())
        };
        let report = guided_setup(&[], false, &mut ask, &mut open_console).unwrap();
        assert_eq!(report.root, fixture.0.canonicalize().unwrap());
        assert!(confirmed);
        assert_eq!(open_count, 1);
        assert!(answers.next().is_none());
    }

    #[test]
    fn guided_language_step_defaults_retries_and_quits() {
        let mut answers = ["".to_owned(), "".to_owned()].into_iter();
        let mut ask = |_: &str| {
            answers
                .next()
                .ok_or_else(|| "Unexpected prompt".to_string())
        };
        assert_eq!(
            ask_languages(&mut ask).unwrap(),
            language::Selection::default()
        );
        let mut answers = [
            "xx".to_owned(),
            "de,ja".to_owned(),
            "de".to_owned(),
            "fr".to_owned(),
        ]
        .into_iter();
        let mut ask = |_: &str| {
            answers
                .next()
                .ok_or_else(|| "Unexpected prompt".to_string())
        };
        let selection = ask_languages(&mut ask).unwrap();
        assert_eq!(selection.text, ["en", "de", "ja"]);
        assert_eq!(selection.audio, ["en", "fr"]);
        let mut answers = ["q".to_owned()].into_iter();
        let mut ask = |_: &str| {
            answers
                .next()
                .ok_or_else(|| "Unexpected prompt".to_string())
        };
        assert!(ask_languages(&mut ask).is_err());
    }

    #[test]
    fn guide_recovers_from_invalid_choices_and_unavailable_console() {
        let fixture = Fixture::new();
        fixture.source();
        let mut answers = [
            "invalid".to_owned(),
            "1".to_owned(),
            "".to_owned(),
            fixture.0.to_string_lossy().into_owned(),
        ]
        .into_iter();
        let mut ask = |_: &str| answers.next().ok_or_else(|| "Unexpected prompt".into());
        let mut open_console = |_: &[PathBuf]| Err("Steam not installed".into());
        assert!(guided_setup(&[], false, &mut ask, &mut open_console).is_ok());
        assert!(answers.next().is_none());
    }

    #[test]
    fn already_running_steam_needs_no_wait() {
        assert!(wait_for_steam(&mut || Ok(true), &mut || panic!("Must not wait")).is_ok());
    }

    #[test]
    fn stopped_steam_is_monitored_until_the_user_starts_it() {
        let mut states = [false, false, true].into_iter();
        let mut pauses = 0;
        let mut running = || {
            states
                .next()
                .ok_or_else(|| "Unexpected status check".into())
        };
        assert!(wait_for_steam(&mut running, &mut || pauses += 1).is_ok());
        assert_eq!(pauses, 2);
        assert!(states.next().is_none());
    }

    #[test]
    fn steam_detection_errors_stop_monitoring() {
        assert!(
            wait_for_steam(&mut || Err("Cannot read processes".into()), &mut || panic!(
                "Must not wait after a detection error"
            ))
            .is_err()
        );
    }

    #[test]
    fn console_request_uses_uri_without_startup_or_shutdown_flags() {
        let launcher = Launcher {
            program: "steam".into(),
            prefix: Vec::new(),
        };
        let command = steam_command(&launcher, CONSOLE_URI);
        assert_eq!(command.get_program(), "steam");
        assert_eq!(command.get_args().collect::<Vec<_>>(), vec![CONSOLE_URI]);
        let flatpak = Launcher {
            program: "flatpak".into(),
            prefix: vec!["run".into(), "com.valvesoftware.Steam".into()],
        };
        assert_eq!(
            steam_command(&flatpak, CONSOLE_URI)
                .get_args()
                .collect::<Vec<_>>(),
            vec!["run", "com.valvesoftware.Steam", CONSOLE_URI]
        );
    }

    #[test]
    fn closed_download_confirmation_does_not_verify_files() {
        let mut open_console = |_: &[PathBuf]| Ok(());
        let mut prompts = 0;
        let mut ask = |message: &str| {
            prompts += 1;
            assert!(message.contains("download completion"));
            Err("Input closed".into())
        };
        assert_eq!(
            guided_setup(&[], true, &mut ask, &mut open_console).unwrap_err(),
            "Input closed"
        );
        assert_eq!(prompts, 1);
    }

    #[cfg(unix)]
    #[test]
    fn steam_child_streams_are_detached_from_the_terminal() {
        let launcher = Launcher {
            program: "/bin/sh".into(),
            prefix: vec!["-c".into()],
        };
        let result = steam_command(
            &launcher,
            "test /dev/null -ef /dev/fd/0 && test /dev/null -ef /dev/fd/1 && test /dev/null -ef /dev/fd/2",
        )
        .status()
        .unwrap();
        assert!(result.success());
    }

    #[test]
    fn quitting_or_closed_input_stops_the_guide() {
        let mut open_console =
            |_: &[PathBuf]| -> Result<(), String> { panic!("Canceled setup must not touch Steam") };
        assert!(
            guided_setup(&[], false, &mut |_: &str| Ok("q".into()), &mut open_console).is_err()
        );
        let mut open_console =
            |_: &[PathBuf]| -> Result<(), String> { panic!("Closed input must not touch Steam") };
        assert!(guided_setup(
            &[],
            false,
            &mut |_: &str| Err("Input closed".into()),
            &mut open_console
        )
        .is_err());
    }

    #[test]
    fn arguments_and_paths_with_spaces() {
        let options = parse_options(["--source", "/tmp/game folder"].map(OsString::from)).unwrap();
        assert_eq!(options.source, Some(PathBuf::from("/tmp/game folder")));
        assert!(parse_options(["--source"].map(OsString::from)).is_err());
        assert!(parse_options(["--source", "--command"].map(OsString::from)).is_err());
        assert!(parse_options(["--unknown"].map(OsString::from)).is_err());
        assert!(
            parse_options(["--download"].map(OsString::from))
                .unwrap()
                .download
        );
        assert!(
            parse_options(["--restart-steam"].map(OsString::from))
                .unwrap()
                .download
        );
        assert!(parse_options(["--command", "--download"].map(OsString::from)).is_err());
        assert!(parse_options(["--command", "--restart-steam"].map(OsString::from)).is_err());
        assert!(
            parse_options(["--source", "/tmp", "--restart-steam"].map(OsString::from)).is_err()
        );
    }

    #[test]
    fn accepts_root_and_nested_source_paths() {
        let fixture = Fixture::new();
        fixture.source();
        for relative in ["", "MN9Game", "MN9Game/CookedLinux"] {
            let report = validate_source(&fixture.0.join(relative)).unwrap();
            assert_eq!(report.root, fixture.0.canonicalize().unwrap());
            assert_eq!(report.package_count, 4);
            assert!(report.dlc.is_empty());
        }
    }

    #[test]
    fn missing_empty_and_truncated_files_fail() {
        let fixture = Fixture::new();
        fixture.source();
        fixture.write("MN9Game/CookedLinux/Textures.tfc", &[]);
        fixture.write("MN9Game/CookedLinux/Engine.upk", &[1, 2]);
        fs::remove_file(fixture.0.join("MN9Game/Localization/INT/GameTips.int")).unwrap();
        let error = validate_source(&fixture.0).unwrap_err();
        assert!(error.contains("Textures.tfc"));
        assert!(error.contains("Engine.upk"));
        assert!(error.contains("GameTips.int"));
    }

    #[test]
    fn unsupported_package_fails() {
        let fixture = Fixture::new();
        fixture.source();
        fixture.write("MN9Game/CookedLinux/Engine.upk", &[0; 8]);
        assert!(validate_source(&fixture.0)
            .unwrap_err()
            .contains("unsupported package"));
    }

    #[test]
    fn windows_source_is_validated_without_tips_files() {
        let windows = Fixture::new();
        fs::create_dir_all(windows.0.join("MN9Game/CookedPCConsole")).unwrap();
        let error = validate_source(&windows.0).unwrap_err();
        assert!(error.contains("CookedPCConsole/RefShaderCache-PC-D3D-SM3.upk"));
        assert!(!error.contains("GameTips.int"));
        let header = [0xc1, 0x83, 0x2a, 0x9e, 0x65, 0x03, 0, 0];
        for name in [
            "MN9Game",
            "Engine",
            "Map10_Tutorial_Persistent00",
            "RefShaderCache-PC-D3D-SM3",
        ] {
            windows.write(&format!("MN9Game/CookedPCConsole/{name}.upk"), &header);
        }
        for name in ["Textures", "CharTextures", "Lighting"] {
            windows.write(&format!("MN9Game/CookedPCConsole/{name}.tfc"), &[1]);
        }
        let report = validate_source(&windows.0).unwrap();
        assert_eq!(report.platform, Platform::Windows);
        assert_eq!(report.package_count, 4);
    }

    #[test]
    fn mac_app_bundle_is_found_from_any_nested_folder() {
        let mac = Fixture::new();
        let game = "MN9Game.app/Contents/Resources/MN9Game";
        let header = [0xc1, 0x83, 0x2a, 0x9e, 0x65, 0x03, 0, 0];
        for name in [
            "MN9Game",
            "Engine",
            "Map10_Tutorial_Persistent00",
            "RefShaderCache-PC-OpenGL",
        ] {
            mac.write(&format!("{game}/CookedMac/{name}.upk"), &header);
        }
        for name in ["Textures", "CharTextures", "Lighting"] {
            mac.write(&format!("{game}/CookedMac/{name}.tfc"), &[1]);
        }
        mac.write(&format!("{game}/Localization/INT/GameTips.int"), b"fixture");
        let error = validate_source(&mac.0).unwrap_err();
        assert!(error.contains(&format!("{game}/Localization/INT/SystemTips.int")));
        mac.write(
            &format!("{game}/Localization/INT/SystemTips.int"),
            b"fixture",
        );
        mac.write("MN9Game/SaveData/SaveData1.dat", &[1]);
        mac.write("DLC/RetroHero/RetroBeck_Model_SF.upk", &[1]);
        mac.write("DLC/RetroHero/RetroBeck_Archetype_SF.upk", &[1]);
        for relative in [
            "",
            "MN9Game",
            "MN9Game.app",
            game,
            &format!("{game}/CookedMac"),
        ] {
            let report = validate_source(&mac.0.join(relative)).unwrap();
            assert_eq!(report.root, mac.0.canonicalize().unwrap());
            assert_eq!(report.platform, Platform::Mac);
            assert_eq!(report.package_count, 4);
            assert_eq!(report.dlc, [export::Dlc::RetroHero]);
        }
    }

    #[test]
    fn discovers_native_flatpak_and_explicit_roots() {
        let fixture = Fixture::new();
        let native = fixture.0.join(".local/share/Steam");
        let flatpak = fixture
            .0
            .join(".var/app/com.valvesoftware.Steam/.local/share/Steam");
        fs::create_dir_all(native.join(DEPOT_PATH)).unwrap();
        fs::create_dir_all(flatpak.join(DEPOT_PATH)).unwrap();
        fs::create_dir_all(native.join("ubuntu12_32").join(DEPOT_PATH)).unwrap();
        fs::create_dir_all(flatpak.join("ubuntu12_32").join(DEPOT_PATH)).unwrap();
        let roots = steam_roots(&fixture.0, Some(&fixture.0.join(".local/share")));
        assert_eq!(roots.len(), 2);
        assert_eq!(source_candidates(&roots).len(), 4);
        assert_eq!(discover_steam_roots(Some(&native)), vec![native]);
    }

    #[test]
    fn finds_game_in_secondary_steam_library() {
        let fixture = Fixture::new();
        let steam = fixture.0.join("Steam");
        let library = fixture.0.join("Other Steam Library");
        let game = library.join("steamapps/common/Mighty No. 9");
        fs::create_dir_all(&game).unwrap();
        let path = library
            .to_str()
            .unwrap()
            .replace('\\', "\\\\")
            .replace('"', "\\\"");
        fixture.write(
            "Steam/steamapps/libraryfolders.vdf",
            format!(r#""libraryfolders" {{ "1" {{ "path" "{path}" }} }}"#).as_bytes(),
        );
        assert_eq!(
            source_candidates(&[steam]),
            [library
                .canonicalize()
                .unwrap()
                .join("steamapps/common/Mighty No. 9")]
        );
    }

    #[test]
    fn discovers_and_verifies_steamos_runtime_depot() {
        let fixture = Fixture::new();
        let steam = fixture.0.join(".local/share/Steam");
        let source = Fixture(steam.join("ubuntu12_32").join(DEPOT_PATH));
        source.source();
        let roots = steam_roots(&fixture.0, None);
        assert_eq!(
            source_candidates(&roots),
            vec![source.0.canonicalize().unwrap()]
        );
        let report = select_source(&roots, &mut |_: &str| {
            panic!("The only valid SteamOS depot must be selected automatically")
        })
        .unwrap();
        assert_eq!(report.root, source.0.canonicalize().unwrap());
        assert_eq!(report.package_count, 4);
    }

    #[test]
    fn source_menu_rescans_after_assets_become_available() {
        let fixture = Fixture::new();
        let steam = fixture.0.join("Steam");
        fs::create_dir_all(&steam).unwrap();
        let source = Fixture(steam.join("ubuntu12_32").join(DEPOT_PATH));
        let mut prompts = 0;
        let report = select_source(&[steam], &mut |message: &str| {
            assert!(message.contains("Choose an asset folder"));
            prompts += 1;
            source.source();
            Ok("r".into())
        })
        .unwrap();
        assert_eq!(prompts, 1);
        assert_eq!(report.root, source.0.canonicalize().unwrap());
    }

    #[test]
    fn source_menu_manual_path_retries_invalid_paths_and_accepts_spaces() {
        let fixture = Fixture::new();
        let source = Fixture(fixture.0.join("assets with spaces"));
        source.source();
        let mut answers = [
            "m".to_owned(),
            fixture.0.join("missing").to_string_lossy().into_owned(),
            "m".to_owned(),
            source.0.to_string_lossy().into_owned(),
        ]
        .into_iter();
        let report = select_source(&[], &mut |_: &str| {
            answers.next().ok_or_else(|| "Unexpected prompt".into())
        })
        .unwrap();
        assert_eq!(report.root, source.0.canonicalize().unwrap());
        assert!(answers.next().is_none());
    }

    #[test]
    fn source_menu_defaults_to_rescan_and_allows_return_or_quit() {
        for sequence in [vec!["", "q"], vec!["m", "", "q"], vec!["m", "q"]] {
            let mut answers = sequence.into_iter();
            let result = select_source(&[], &mut |_: &str| {
                answers
                    .next()
                    .map(str::to_owned)
                    .ok_or_else(|| "Unexpected prompt".into())
            });
            assert_eq!(result.unwrap_err(), "Setup canceled.");
            assert!(answers.next().is_none());
        }
        assert!(select_source(&[], &mut |_: &str| Err("Input closed".into())).is_err());
    }

    #[test]
    fn dlc_is_optional_and_requires_both_registration_files() {
        let fixture = Fixture::new();
        fixture.source();
        fixture.write("DLC/Ray/dlcdatapl03_SF.upk", &[1]);
        assert!(validate_source(&fixture.0).unwrap().dlc.is_empty());
        fixture.write("DLC/Ray/dlcdatast13_SF.upk", &[1]);
        assert_eq!(validate_source(&fixture.0).unwrap().dlc, [export::Dlc::Ray]);
        fixture.write("DLC/RetroHero/RetroBeck_Model_SF.upk", &[1]);
        fixture.write("DLC/RetroHero/RetroBeck_Archetype_SF.upk", &[1]);
        assert_eq!(
            check_folder(&fixture.0).dlc,
            [export::Dlc::Ray, export::Dlc::RetroHero]
        );
    }

    #[test]
    fn windows_game_files_are_recognized_but_rejected() {
        let fixture = Fixture::new();
        fixture.write("MN9Game/CookedPCConsole/MN9Game.upk", &[1]);
        let check = check_folder(&fixture.0.join("MN9Game"));
        assert_eq!(check.platform, Some(Platform::Windows));
        assert!(check.result.is_err());
        let check = check_folder(&fixture.0.join("missing"));
        assert_eq!(check.platform, None);
        assert!(check.result.is_err());
    }
}
