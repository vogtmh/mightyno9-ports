//! Parameter-only subcommands (no prompts, no GUI).

use std::ffi::OsString;
use std::fs;
use std::path::{Path, PathBuf};

use crate::artwork::{Choice, GatePos, Slot, Source};
use crate::desktop::Desktop;
use crate::export::{self, DlcMode};
use crate::ue3::assets::{SkeletalMesh, StaticMesh, Texture};
use crate::ue3::dxt;
use crate::ue3::{Package, Props, Value};

pub const COMMANDS: &[&str] = &[
    "export", "vpk", "apk", "macos", "windows", "linux", "compare", "inspect",
];

const APK_USAGE: &str =
    "usage: apk [--base GAME.apk] --out OUT.apk (--source PATH [--dlc auto|none] | --assets DIR) [--key FILE] [--quiet]
--base: the game APK without data (default: the one built into the importer); --out: the installable APK to write.
--source: export from the game folder first; --assets: use an existing export folder.
--high-quality: Android source-resolution textures and sharper artwork (Standard by default).
With --assets the preset is read from quality.bin; --high-quality requires an HQ folder.
--key: signing key (created if missing); keep it to update the installed game later.
--bubble IMG: the launcher icon (image file or https:// link; default: the chosen SteamGridDB icon).
--quiet: print errors only.";

const MACOS_USAGE: &str =
    "usage: macos [--base GAME.zip] --source PATH --out NEW_FOLDER [--dlc auto|none] [--quiet]
--base: Apple Silicon macOS game template ZIP (default: the importer's template).
--source: the game folder, app bundle, or cooked package folder.
--out: a new install folder to create. An existing path will not be overwritten.
--dlc: auto includes installed DLC (default); none skips it.
--quiet: print errors only. The build always uses High Quality assets.";

const VPK_USAGE: &str =
    "usage: vpk [--base GAME.vpk] --out OUT.vpk (--source PATH [--dlc auto|none] | --assets DIR) [--quiet]
           [--bubble IMG] [--background IMG] [--startup IMG] [--button centre|right] [--bg-position 0..1]
--base: the game VPK without data (default: the one built into the importer); --out: the installable VPK to write.
--source: export from the game folder first; --assets: use an existing export folder.
--bubble, --background, --startup: LiveArea pictures (image file or https:// link; default: chosen SteamGridDB
images, or the built-in placeholders when offline). --button places the start button, --bg-position the background crop.
--quiet: print errors only.";

const EXPORT_USAGE: &str =
    "usage: export --source PATH --out DIR [--only NAME[,NAME...]] [--dlc auto|none]
              [--high-quality | --no-ray-reflection]
       export --list
--source: the game folder (or MN9Game / MN9Game.app / the cooked package folder below it); --out: the data folder to write.
--only: export names or output paths (repeatable). --dlc none ignores installed DLC.
--no-ray-reflection: leave Ray's water reflection inputs out of a Standard export (her sewer water then only ripples).";
const QUALITY_USAGE: &str = "--high-quality: export High Quality assets for Android or desktop (source-resolution textures, 2x artwork).
Standard is the default. Presets cannot be mixed in one output folder, including --only exports.";

const LANGUAGE_OPTIONS: &str = "--text-languages CODE[,CODE...]: default en,fr,es,it,de,pt; also ru,ja,ko,zh-Hans,zh-Hant.
--audio-languages CODE[,CODE...]: default en; optional fr,ja. English is always retained as fallback.";
const ASSETS_LANGUAGE_NOTE: &str =
    "Language flags require --source; --assets packages the languages already exported.";

const COMPARE_USAGE: &str = "usage: compare REFERENCE OUTPUT [--all]
Compares OUTPUT's files with REFERENCE (bytes; PNG files by decoded pixels).
--all also requires every REFERENCE file to exist in OUTPUT.";

pub fn run(command: &str, arguments: Vec<OsString>) -> Result<(), String> {
    let arguments: Vec<String> = arguments
        .into_iter()
        .map(|argument| {
            argument
                .into_string()
                .map_err(|_| "arguments must be UTF-8".to_owned())
        })
        .collect::<Result<_, _>>()?;
    match command {
        "export" => export_command(&arguments),
        "vpk" => vpk_command(&arguments),
        "apk" => apk_command(&arguments),
        "macos" => macos_command(&arguments),
        "windows" => desktop_command(Desktop::Windows, &arguments),
        "linux" => desktop_command(Desktop::Linux, &arguments),
        "compare" => compare(&arguments),
        "inspect" => inspect(&arguments),
        _ => Err(format!("unknown command {command}")),
    }
}

fn export_command(arguments: &[String]) -> Result<(), String> {
    let Some(options) = parse_export_options(arguments)? else {
        return Ok(());
    };
    export::run(&options, &export::console_report(false))
}

fn parse_export_options(arguments: &[String]) -> Result<Option<export::Options>, String> {
    let mut source = None;
    let mut out = None;
    let mut only = Vec::new();
    let mut dlc = DlcMode::Auto;
    let mut quality = export::Quality::Standard;
    let mut ray_reflection = true;
    let mut languages = crate::language::Selection::default();
    let mut arguments = arguments.iter();
    while let Some(argument) = arguments.next() {
        let mut value = || {
            arguments
                .next()
                .cloned()
                .ok_or_else(|| format!("{argument} requires a value\n{EXPORT_USAGE}"))
        };
        match argument.as_str() {
            "--high-quality" => quality = export::Quality::High,
            "--no-ray-reflection" => ray_reflection = false,
            "--source" => source = Some(PathBuf::from(value()?)),
            "--out" => out = Some(PathBuf::from(value()?)),
            "--only" => only.extend(value()?.split(',').map(str::to_owned)),
            "--text-languages" => {
                languages.text = crate::language::Selection::parse_list(&value()?, false)?
            }
            "--audio-languages" => {
                languages.audio = crate::language::Selection::parse_list(&value()?, true)?
            }
            "--dlc" => {
                dlc = match value()?.as_str() {
                    "auto" => DlcMode::Auto,
                    "none" => DlcMode::None,
                    other => return Err(format!("--dlc must be auto or none, not {other}")),
                }
            }
            "--list" => {
                for job in export::JOBS {
                    println!("{:16} {}", job.name, job.outputs.join(" "));
                }
                return Ok(None);
            }
            "-h" | "--help" => {
                println!(
                    "{EXPORT_USAGE}\n{QUALITY_USAGE}\n{LANGUAGE_OPTIONS}\n{ASSETS_LANGUAGE_NOTE}"
                );
                return Ok(None);
            }
            other => return Err(format!("unknown option {other}\n{EXPORT_USAGE}")),
        }
    }
    let (Some(source), Some(out)) = (source, out) else {
        return Err(EXPORT_USAGE.into());
    };
    if !ray_reflection && quality == export::Quality::High {
        return Err("--no-ray-reflection is only for Standard exports; High Quality always includes Ray reflections.".into());
    }
    let options = export::Options {
        source,
        out,
        only,
        dlc,
        languages,
        quality,
        ray_reflection,
    };
    Ok(Some(options))
}

#[cfg(test)]
mod quality_tests {
    use super::*;

    fn args(arguments: &[&str]) -> Vec<String> {
        arguments.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn export_quality_defaults_and_partial_export_flag() {
        let mut arguments = args(&[
            "--source",
            "game",
            "--out",
            "assets",
            "--only",
            "beck,effects",
        ]);
        let standard = parse_export_options(&arguments).unwrap().unwrap();
        assert_eq!(standard.quality, export::Quality::Standard);
        arguments.push("--high-quality".into());
        let high = parse_export_options(&arguments).unwrap().unwrap();
        assert_eq!(high.quality, export::Quality::High);
        assert_eq!(high.only, ["beck", "effects"]);
        assert_eq!(high.source, standard.source);
        assert_eq!(high.out, standard.out);
        assert!(vpk_command(&args(&["--high-quality"]))
            .unwrap_err()
            .contains("Vita does not support High Quality"));
    }

    #[test]
    fn ray_reflection_is_an_opt_out_for_standard_export_only() {
        let mut arguments = args(&[
            "--source",
            "game",
            "--out",
            "assets",
            "--only",
            "stage-levels",
        ]);
        assert!(
            parse_export_options(&arguments)
                .unwrap()
                .unwrap()
                .ray_reflection
        );
        arguments.push("--no-ray-reflection".into());
        let options = parse_export_options(&arguments).unwrap().unwrap();
        assert!(!options.ray_reflection);
        assert_eq!(options.quality, export::Quality::Standard);
        assert_eq!(options.only, ["stage-levels"]);
        arguments.push("--high-quality".into());
        assert!(parse_export_options(&arguments)
            .err()
            .unwrap()
            .contains("only for Standard exports"));
        for command in ["vpk", "apk", "macos", "windows", "linux"] {
            assert!(run(command, vec!["--no-ray-reflection".into()])
                .unwrap_err()
                .contains("unknown option --no-ray-reflection"));
        }
    }

    #[test]
    fn macos_options_reuse_language_and_dlc_defaults_and_overrides() {
        let defaults = parse_macos_options(&args(&[
            "--source",
            "game",
            "--out",
            "Mighty No. 9 - Install",
        ]))
        .unwrap()
        .unwrap();
        assert!(defaults.base.is_none() && !defaults.quiet);
        assert_eq!(defaults.source, Path::new("game"));
        assert_eq!(defaults.out, Path::new("Mighty No. 9 - Install"));
        assert_eq!(defaults.dlc, DlcMode::Auto);
        assert_eq!(defaults.languages, crate::language::Selection::default());

        let custom = parse_macos_options(&args(&[
            "--base",
            "game.zip",
            "--source",
            "game",
            "--out",
            "Install",
            "--quiet",
            "--dlc",
            "none",
            "--text-languages",
            "ja,de",
            "--audio-languages",
            "fr",
        ]))
        .unwrap()
        .unwrap();
        assert_eq!(custom.base.as_deref(), Some(Path::new("game.zip")));
        assert!(custom.quiet);
        assert_eq!(custom.dlc, DlcMode::None);
        assert_eq!(custom.languages.text, ["en", "ja", "de"]);
        assert_eq!(custom.languages.audio, ["en", "fr"]);
    }

    #[test]
    fn macos_options_require_source_and_out_and_reject_package_flags() {
        assert!(parse_macos_options(&args(&["--help"])).unwrap().is_none());
        assert!(parse_macos_options(&args(&["--out", "Install"])).is_err());
        assert!(parse_macos_options(&args(&["--source", "game"])).is_err());
        assert!(
            parse_macos_options(&args(&["--source", "--out", "Install"]))
                .unwrap_err()
                .contains("--source requires a value")
        );
        for option in ["--assets", "--high-quality", "--bubble"] {
            assert!(
                parse_macos_options(&args(&["--source", "game", "--out", "Install", option]))
                    .unwrap_err()
                    .contains("unknown option")
            );
        }
    }

    #[cfg(not(all(target_os = "macos", target_arch = "aarch64")))]
    #[test]
    fn macos_command_rejects_unsupported_hosts_even_with_explicit_base() {
        let arguments = args(&[
            "--base", "game.zip", "--source", "game", "--out", "Install", "--quiet",
        ]);
        assert!(macos_command(&arguments)
            .unwrap_err()
            .contains("requires Apple Silicon macOS"));
    }

    #[test]
    fn desktop_commands_refuse_existing_output_before_opening_the_template() {
        let parent = tempfile::tempdir().unwrap();
        let out = parent.path().join("Prior install");
        fs::create_dir_all(out.join("user")).unwrap();
        fs::write(out.join("user/save.dat"), b"prior save").unwrap();
        for command in ["windows", "linux"] {
            let arguments = [
                "--base",
                "missing.zip",
                "--source",
                "missing game",
                "--out",
                out.to_str().unwrap(),
                "--quiet",
            ];
            let error = run(command, arguments.map(OsString::from).to_vec()).unwrap_err();
            assert!(error.contains("already exists") && error.contains("old user/"));
        }
        assert_eq!(fs::read(out.join("user/save.dat")).unwrap(), b"prior save");
    }

    #[test]
    fn apk_high_quality_assets_flag_is_an_assertion_not_an_upgrade() {
        let fixture = export::quality_tests::Fixture::new();
        let arguments = args(&[
            "--out",
            "out.apk",
            "--assets",
            fixture.0.to_str().unwrap(),
            "--high-quality",
        ]);
        assert!(apk_command(&arguments)
            .unwrap_err()
            .contains("requires High Quality assets"));
        fs::write(fixture.0.join(export::QUALITY_FILE), b"MN9HQ001!").unwrap();
        assert!(apk_command(&arguments)
            .unwrap_err()
            .contains("invalid quality metadata"));
    }
}

#[derive(Debug)]
struct InstallOptions {
    base: Option<PathBuf>,
    source: PathBuf,
    out: PathBuf,
    dlc: DlcMode,
    quiet: bool,
    languages: crate::language::Selection,
}

fn parse_macos_options(arguments: &[String]) -> Result<Option<InstallOptions>, String> {
    parse_install_options(arguments, MACOS_USAGE)
}

fn parse_install_options(
    arguments: &[String],
    usage: &str,
) -> Result<Option<InstallOptions>, String> {
    let (mut base, mut source, mut out) = (None, None, None);
    let mut dlc = DlcMode::Auto;
    let mut quiet = false;
    let mut languages = crate::language::Selection::default();
    let mut arguments = arguments.iter();
    while let Some(argument) = arguments.next() {
        let mut value = || {
            arguments
                .next()
                .filter(|value| !value.is_empty() && !value.starts_with("--") && *value != "-h")
                .map(String::as_str)
                .ok_or_else(|| format!("{argument} requires a value\n{usage}"))
        };
        match argument.as_str() {
            "--base" => base = Some(PathBuf::from(value()?)),
            "--source" => source = Some(PathBuf::from(value()?)),
            "--out" => out = Some(PathBuf::from(value()?)),
            "--dlc" => {
                dlc = match value()? {
                    "auto" => DlcMode::Auto,
                    "none" => DlcMode::None,
                    other => return Err(format!("--dlc must be auto or none, not {other}")),
                };
            }
            "--text-languages" => {
                languages.text = crate::language::Selection::parse_list(value()?, false)?
            }
            "--audio-languages" => {
                languages.audio = crate::language::Selection::parse_list(value()?, true)?
            }
            "--quiet" => quiet = true,
            "-h" | "--help" => {
                println!("{usage}\n{LANGUAGE_OPTIONS}");
                return Ok(None);
            }
            other => return Err(format!("unknown option {other}\n{usage}")),
        }
    }
    let (Some(source), Some(out)) = (source, out) else {
        return Err(usage.into());
    };
    Ok(Some(InstallOptions {
        base,
        source,
        out,
        dlc,
        quiet,
        languages,
    }))
}

fn macos_command(arguments: &[String]) -> Result<(), String> {
    let Some(options) = parse_macos_options(arguments)? else {
        return Ok(());
    };
    if !cfg!(all(target_os = "macos", target_arch = "aarch64")) {
        return Err("The macOS build command requires Apple Silicon macOS.".into());
    }
    let base = options
        .base
        .map(crate::vpk::Base::File)
        .or_else(crate::macos::default_base)
        .ok_or_else(|| {
            format!("no usable Apple Silicon macOS game template found; use --base\n{MACOS_USAGE}")
        })?;
    crate::macos::build(
        &options.source,
        options.dlc,
        &base,
        &options.out,
        &options.languages,
        &export::console_report(options.quiet),
    )?;
    if !options.quiet {
        println!("Wrote {}", options.out.display());
    }
    Ok(())
}

fn desktop_command(target: Desktop, arguments: &[String]) -> Result<(), String> {
    let command = target.command();
    let usage = format!("usage: {command} [--base GAME.zip] --source PATH --out NEW_FOLDER [--dlc auto|none] [--quiet]
--base: x86-64 game template ZIP (default: built in or mightyno9-base-{command}.zip next to the importer).
--source: the game folder, app bundle, or cooked package folder.
--out: a new portable folder under an existing parent directory. Existing folders are never overwritten.
--dlc: auto includes installed DLC (default); none skips it.
--quiet: print errors only. The build always uses High Quality assets.
{}", crate::desktop::RESTORE);
    let Some(options) = parse_install_options(arguments, &usage)? else {
        return Ok(());
    };
    let base = options
        .base
        .map(crate::vpk::Base::File)
        .or_else(|| target.default_base())
        .ok_or_else(|| format!("no usable {command} game template found; use --base\n{usage}"))?;
    target.build(
        &options.source,
        options.dlc,
        &base,
        &options.out,
        &options.languages,
        &export::console_report(options.quiet),
    )?;
    if !options.quiet {
        println!(
            "Wrote {}\n{}",
            options.out.display(),
            target.done(&options.out)
        );
    }
    Ok(())
}

fn vpk_command(arguments: &[String]) -> Result<(), String> {
    if arguments
        .iter()
        .any(|argument| argument == "--high-quality")
    {
        return Err(
            "Vita does not support High Quality assets; use a Standard export for vpk.".into(),
        );
    }
    let (mut base, mut out, mut source, mut assets) = (None, None, None, None);
    let mut dlc = DlcMode::Auto;
    let mut quiet = false;
    let mut choice = Choice::default();
    let mut languages = crate::language::Selection::default();
    let mut language_flags = false;
    let mut arguments = arguments.iter();
    while let Some(argument) = arguments.next() {
        let mut value = || {
            arguments
                .next()
                .map(PathBuf::from)
                .ok_or_else(|| format!("{argument} requires a value\n{VPK_USAGE}"))
        };
        match argument.as_str() {
            "--quiet" => quiet = true,
            "--base" => base = Some(value()?),
            "--out" => out = Some(value()?),
            "--source" => source = Some(value()?),
            "--assets" => assets = Some(value()?),
            "--text-languages" => {
                language_flags = true;
                languages.text =
                    crate::language::Selection::parse_list(&value()?.to_string_lossy(), false)?;
            }
            "--audio-languages" => {
                language_flags = true;
                languages.audio =
                    crate::language::Selection::parse_list(&value()?.to_string_lossy(), true)?;
            }
            "--bubble" | "--background" | "--startup" | "--button" | "--bg-position" => {
                artwork_option(&mut choice, argument, &value()?.to_string_lossy())?
            }
            "--dlc" => {
                dlc = match value()?.to_str() {
                    Some("auto") => DlcMode::Auto,
                    Some("none") => DlcMode::None,
                    _ => return Err("--dlc must be auto or none".into()),
                }
            }
            "-h" | "--help" => {
                println!("{VPK_USAGE}\n{LANGUAGE_OPTIONS}\n{ASSETS_LANGUAGE_NOTE}");
                return Ok(());
            }
            other => return Err(format!("unknown option {other}\n{VPK_USAGE}")),
        }
    }
    let Some(out) = out else {
        return Err(VPK_USAGE.into());
    };
    if assets.is_some() && language_flags {
        return Err("Language flags require --source, not --assets.".into());
    }
    let base = base
        .map(crate::vpk::Base::File)
        .or_else(crate::vpk::default_base)
        .ok_or_else(|| format!("no game VPK built in; use --base\n{VPK_USAGE}"))?;
    let report = export::console_report(quiet);
    match (source, assets) {
        (Some(source), None) => {
            crate::vpk::build(&source, dlc, &base, &out, &choice, &languages, &report)?
        }
        (None, Some(assets)) => {
            let artwork = crate::artwork::Artwork::render(&choice, &|message| report(message, 0.0));
            crate::vpk::assemble(&base, &assets, &out, &artwork, &report)?
        }
        _ => return Err(format!("use either --source or --assets\n{VPK_USAGE}")),
    }
    if !quiet {
        println!("Wrote {}", out.display());
    }
    Ok(())
}

fn apk_command(arguments: &[String]) -> Result<(), String> {
    let (mut base, mut out, mut source, mut assets, mut key) = (None, None, None, None, None);
    let mut dlc = DlcMode::Auto;
    let mut quiet = false;
    let mut choice = Choice::default();
    let mut languages = crate::language::Selection::default();
    let mut language_flags = false;
    let mut quality = export::Quality::Standard;
    let mut arguments = arguments.iter();
    while let Some(argument) = arguments.next() {
        let mut value = || {
            arguments
                .next()
                .map(PathBuf::from)
                .ok_or_else(|| format!("{argument} requires a value\n{APK_USAGE}"))
        };
        match argument.as_str() {
            "--high-quality" => quality = export::Quality::High,
            "--quiet" => quiet = true,
            "--base" => base = Some(value()?),
            "--out" => out = Some(value()?),
            "--source" => source = Some(value()?),
            "--assets" => assets = Some(value()?),
            "--text-languages" => {
                language_flags = true;
                languages.text =
                    crate::language::Selection::parse_list(&value()?.to_string_lossy(), false)?;
            }
            "--audio-languages" => {
                language_flags = true;
                languages.audio =
                    crate::language::Selection::parse_list(&value()?.to_string_lossy(), true)?;
            }
            "--key" => key = Some(value()?),
            "--bubble" => artwork_option(&mut choice, argument, &value()?.to_string_lossy())?,
            "--dlc" => {
                dlc = match value()?.to_str() {
                    Some("auto") => DlcMode::Auto,
                    Some("none") => DlcMode::None,
                    _ => return Err("--dlc must be auto or none".into()),
                }
            }
            "-h" | "--help" => {
                println!("{APK_USAGE}\n{LANGUAGE_OPTIONS}\n{ASSETS_LANGUAGE_NOTE}");
                return Ok(());
            }
            other => return Err(format!("unknown option {other}\n{APK_USAGE}")),
        }
    }
    let Some(out) = out else {
        return Err(APK_USAGE.into());
    };
    if assets.is_some() && language_flags {
        return Err("Language flags require --source, not --assets.".into());
    }
    if let Some(assets) = &assets {
        let actual = export::Quality::from_assets(assets)?;
        if quality == export::Quality::High && actual != quality {
            return Err("--high-quality requires High Quality assets; re-export into a new folder with --high-quality.".into());
        }
    }
    let base = base
        .map(crate::vpk::Base::File)
        .or_else(crate::apk::default_base)
        .ok_or_else(|| format!("no game APK built in; use --base\n{APK_USAGE}"))?;
    let key = match key {
        Some(key) => key,
        None => crate::apk::default_key()?,
    };
    let report = export::console_report(quiet);
    match (source, assets) {
        (Some(source), None) => crate::apk::build(
            &source, dlc, quality, &base, &out, &key, &choice, &languages, &report,
        )?,
        (None, Some(assets)) => {
            let artwork = crate::artwork::Artwork::render(&choice, &|message| report(message, 0.0));
            crate::apk::assemble(&base, &assets, &out, &key, &artwork, &report)?
        }
        _ => return Err(format!("use either --source or --assets\n{APK_USAGE}")),
    }
    if !quiet {
        println!("Wrote {} (signed with {})", out.display(), key.display());
    }
    Ok(())
}

fn artwork_option(choice: &mut Choice, argument: &str, value: &str) -> Result<(), String> {
    let slot = match argument {
        "--bubble" => Slot::Bubble,
        "--background" => Slot::Background,
        "--startup" => Slot::Startup,
        "--button" => {
            choice.gate = match value {
                "centre" | "center" => GatePos::Center,
                "right" => GatePos::Right,
                _ => return Err("--button needs centre or right".into()),
            };
            return Ok(());
        }
        _ => {
            let focus: f32 = value
                .parse()
                .map_err(|_| "--bg-position needs a number from 0 to 1")?;
            choice.bg_focus = Some(focus.clamp(0.0, 1.0));
            return Ok(());
        }
    };
    let source = if value.starts_with("https://") {
        Source::Url(value.into())
    } else {
        Source::File(value.into())
    };
    choice.set(slot, source);
    Ok(())
}

fn files_below(root: &Path) -> Result<Vec<String>, String> {
    let mut files = Vec::new();
    let mut pending = vec![root.to_path_buf()];
    while let Some(folder) = pending.pop() {
        for entry in
            fs::read_dir(&folder).map_err(|error| format!("{}: {error}", folder.display()))?
        {
            let path = entry.map_err(|error| error.to_string())?.path();
            if path
                .file_name()
                .is_some_and(|name| name.to_string_lossy().starts_with('.'))
            {
                continue;
            }
            if path.is_dir() {
                pending.push(path);
            } else if let Ok(relative) = path.strip_prefix(root) {
                files.push(relative.to_string_lossy().replace('\\', "/"));
            }
        }
    }
    files.sort();
    Ok(files)
}

pub(crate) fn png_pixels(bytes: &[u8]) -> Result<(u32, u32, Vec<u8>), String> {
    let mut decoder = png::Decoder::new(std::io::Cursor::new(bytes));
    decoder.set_transformations(
        png::Transformations::normalize_to_color8() | png::Transformations::ALPHA,
    );
    let mut reader = decoder.read_info().map_err(|error| error.to_string())?;
    let mut pixels = vec![0; reader.output_buffer_size().ok_or("PNG too large")?];
    let info = reader
        .next_frame(&mut pixels)
        .map_err(|error| error.to_string())?;
    pixels.truncate(info.buffer_size());
    if info.color_type == png::ColorType::GrayscaleAlpha {
        pixels = pixels
            .chunks_exact(2)
            .flat_map(|p| [p[0], p[0], p[0], p[1]])
            .collect();
    }
    Ok((info.width, info.height, pixels))
}

fn compare_file(reference: &[u8], output: &[u8], name: &str) -> Option<String> {
    if reference == output {
        return None;
    }
    if name.ends_with(".png") {
        return match (png_pixels(reference), png_pixels(output)) {
            (Ok(a), Ok(b)) if a == b => None,
            (Ok(a), Ok(b)) if (a.0, a.1) != (b.0, b.1) => {
                Some(format!("size {}x{} -> {}x{}", a.0, a.1, b.0, b.1))
            }
            (Ok(a), Ok(b)) => {
                let max =
                    a.2.iter()
                        .zip(&b.2)
                        .map(|(x, y)| x.abs_diff(*y))
                        .max()
                        .unwrap_or(0);
                Some(format!("pixels differ (max {max})"))
            }
            _ => Some("unreadable PNG".into()),
        };
    }
    let first = reference
        .iter()
        .zip(output)
        .position(|(a, b)| a != b)
        .unwrap_or(reference.len().min(output.len()));
    Some(format!(
        "{} -> {} bytes, first difference at {first:#x}",
        reference.len(),
        output.len()
    ))
}

fn compare(arguments: &[String]) -> Result<(), String> {
    let (reference, output, all) = match arguments {
        [reference, output] => (Path::new(reference), Path::new(output), false),
        [reference, output, flag] if flag == "--all" => {
            (Path::new(reference), Path::new(output), true)
        }
        _ => return Err(COMPARE_USAGE.into()),
    };
    let reference_files = files_below(reference)?;
    let output_files = files_below(output)?;
    let (mut identical, mut different, mut missing) = (0, 0, 0);
    for name in &reference_files {
        if !output_files.contains(name) {
            missing += 1;
            if all {
                println!("missing      {name}");
            }
            continue;
        }
        let read =
            |root: &Path| fs::read(root.join(name)).map_err(|error| format!("{name}: {error}"));
        match compare_file(&read(reference)?, &read(output)?, name) {
            None => identical += 1,
            Some(detail) => {
                different += 1;
                println!("different    {name}: {detail}");
            }
        }
    }
    let extra: Vec<&String> = output_files
        .iter()
        .filter(|name| !reference_files.contains(name))
        .collect();
    for name in &extra {
        println!("extra        {name}");
    }
    println!(
        "{identical} identical, {different} different, {missing} not exported, {} extra",
        extra.len()
    );
    if different > 0 || !extra.is_empty() || (all && missing > 0) {
        Err("outputs differ from the reference".into())
    } else {
        Ok(())
    }
}

/// Package diagnostics; `exports` matches `tools/ue3pkg.py exports` line for line.
fn inspect(arguments: &[String]) -> Result<(), String> {
    let usage = "usage: inspect info|exports|data|props|assets <package.upk> [class]";
    let (mode, path) = match arguments {
        [mode, path, ..] => (mode.as_str(), PathBuf::from(path)),
        _ => return Err(usage.into()),
    };
    let package = Package::open(&path)?;
    match mode {
        "info" => println!(
            "version {} licensee {} compression {} names {} imports {} exports {}",
            package.version,
            package.licensee,
            package.compression,
            package.names.len(),
            package.imports.len(),
            package.exports.len()
        ),
        "exports" => {
            let class = arguments.get(2);
            for (index, export) in package.exports.iter().enumerate() {
                let class_name = package.class_of(export);
                if class.is_none_or(|wanted| wanted == class_name) {
                    let index = index as i32 + 1;
                    let archetype = if export.archetype != 0 {
                        format!(" <- {}", package.full_path(export.archetype))
                    } else {
                        String::new()
                    };
                    println!(
                        "{index:6} {class_name:32} {:9} {}{archetype}",
                        export.size,
                        package.full_path(index)
                    );
                }
            }
        }
        "data" => {
            use std::io::Write;
            std::io::stdout()
                .write_all(&package.data)
                .map_err(|error| error.to_string())?;
        }
        "props" => {
            for index in 1..=package.exports.len() as i32 {
                match package.read_object(index) {
                    Ok((props, end)) => println!("{index} {end} {{{}}}", fields(&props).join(";")),
                    Err(_) => println!("{index} ERR"),
                }
            }
        }
        "assets" => {
            let cooked = arguments
                .get(2)
                .map(std::path::Path::new)
                .unwrap_or_else(|| path.parent().unwrap_or(std::path::Path::new(".")));
            for index in 1..=package.exports.len() as i32 {
                let line = match package.class_of(package.export(index)) {
                    "Texture2D" | "LightMapTexture2D" | "ShadowMapTexture2D" => {
                        texture_summary(&package, index, cooked)
                    }
                    "StaticMesh" => static_mesh_summary(&package, index),
                    "SkeletalMesh" => skeletal_mesh_summary(&package, index),
                    _ => continue,
                };
                println!(
                    "{index} {}",
                    line.unwrap_or_else(|error| {
                        eprintln!("{index}: {error}");
                        "ERR".into()
                    })
                );
            }
        }
        _ => return Err(usage.into()),
    }
    Ok(())
}

/// Type-erased property dump shared with the Python cross-check: dict semantics
/// (first position, last value), floats as f64 bits, blobs as length and CRC-32.
fn fields(props: &Props) -> Vec<String> {
    let mut keys: Vec<&str> = Vec::new();
    for (key, _) in &props.0 {
        if !keys.contains(&key.as_str()) {
            keys.push(key);
        }
    }
    keys.iter()
        .map(|key| format!("{key}={}", canonical_value(props.get(key).unwrap())))
        .collect()
}

fn canonical_value(value: &Value) -> String {
    let float = |value: f64| format!("{:016x}", value.to_bits());
    match value {
        Value::Bool(value) => format!("B{}", *value as u8),
        Value::Byte(value) => format!("I{value}"),
        Value::Int(value) | Value::Object(value) => format!("I{value}"),
        Value::Float(value) => format!("F{}", float(*value as f64)),
        Value::Enum(text) | Value::Name(text) | Value::Str(text) => {
            let hex: String = text.bytes().map(|byte| format!("{byte:02x}")).collect();
            format!("S{hex}")
        }
        Value::Fixed(_, values) => {
            let parts: Vec<String> = values.iter().map(|&value| float(value)).collect();
            format!("T[{}]", parts.join(","))
        }
        Value::Distribution(props, dims) => {
            let mut parts = fields(props);
            parts.push(format!("_dims=I{dims}"));
            format!("D{{{}}}", parts.join(";"))
        }
        Value::Raw(_, bytes) => format!("R{}:{:08x}", bytes.len(), crc32(bytes)),
    }
}

fn bytes_crc<T: Copy>(values: &[T], encode: impl Fn(T) -> Vec<u8>) -> String {
    let bytes: Vec<u8> = values.iter().flat_map(|&value| encode(value)).collect();
    format!("{:08x}", crc32(&bytes))
}

fn texture_summary(
    package: &Package,
    index: i32,
    cooked: &std::path::Path,
) -> Result<String, String> {
    let texture = Texture::read(package, index, cooked)?;
    let chain: Vec<String> = texture
        .chain(package, 256, 4)?
        .iter()
        .map(|mip| format!("{}x{}:{:08x}", mip.width, mip.height, crc32(&mip.data)))
        .collect();
    let mut line = format!(
        "T {} mips={} chain={}",
        texture.format,
        texture.mips.len(),
        chain.join(";")
    );
    if let Some(mip) = texture.mip(package, 256)? {
        line += &format!(" mip={}x{}:{:08x}", mip.width, mip.height, crc32(&mip.data));
        if texture.format == "PF_DXT1" || texture.format == "PF_DXT5" {
            let (w, h) = (mip.width as usize, mip.height as usize);
            let rgba = dxt::decode_dxt(&mip.data, w, h, &texture.format);
            line += &format!(" decode={:08x}", crc32(&rgba));
            if w % 4 == 0 && h % 4 == 0 {
                let single: Vec<f32> = rgba.iter().map(|&v| v as f32 / 255.0).collect();
                let double: Vec<f64> = rgba.iter().map(|&v| v as f64 / 255.0).collect();
                let rgb = |source: &[f32]| -> Vec<f32> {
                    source
                        .chunks_exact(4)
                        .flat_map(|p| [p[0], p[1], p[2]])
                        .collect()
                };
                let rgb64: Vec<f64> = double
                    .chunks_exact(4)
                    .flat_map(|p| [p[0], p[1], p[2]])
                    .collect();
                line += &format!(
                    " enc={:08x},{:08x},{:08x},{:08x}",
                    crc32(&dxt::encode_dxt1(&rgb(&single), w, h)),
                    crc32(&dxt::encode_dxt5(&single, w, h)),
                    crc32(&dxt::encode_dxt1(&rgb64, w, h)),
                    crc32(&dxt::encode_dxt5(&double, w, h))
                );
            }
        }
    }
    Ok(line)
}

fn static_mesh_summary(package: &Package, index: i32) -> Result<String, String> {
    let mesh = StaticMesh::read(package, index)?;
    let sections: Vec<String> = mesh
        .sections
        .iter()
        .map(|s| {
            format!(
                "{},{},{},{},{}",
                s.material, s.first, s.faces, s.vmin, s.vmax
            )
        })
        .collect();
    let f32s = |v: f32| v.to_le_bytes().to_vec();
    let positions: Vec<f32> = mesh.positions.iter().flatten().copied().collect();
    let uvs: Vec<f32> = mesh.uvs.iter().flatten().flatten().copied().collect();
    let colors = mesh
        .colors
        .as_ref()
        .map_or("-".to_owned(), |c| bytes_crc(c, |v| v.to_vec()));
    Ok(format!(
        "S lm={} sections={} pos={} uv={} n={} t={} col={} idx={}",
        mesh.lightmap_uv,
        sections.join(";"),
        bytes_crc(&positions, f32s),
        bytes_crc(&uvs, f32s),
        bytes_crc(&mesh.normals, |v| v.to_vec()),
        bytes_crc(&mesh.tangents, |v| v.to_vec()),
        colors,
        bytes_crc(&mesh.indices, |v| v.to_le_bytes().to_vec())
    ))
}

fn skeletal_mesh_summary(package: &Package, index: i32) -> Result<String, String> {
    let mesh = SkeletalMesh::read(package, index)?;
    let names: Vec<&str> = mesh.bones.iter().map(|bone| bone.name.as_str()).collect();
    let f32s = |v: f32| v.to_le_bytes().to_vec();
    let bones: Vec<f32> = mesh
        .bones
        .iter()
        .flat_map(|bone| bone.quat.into_iter().chain(bone.pos))
        .collect();
    let positions: Vec<f32> = mesh.positions.iter().flatten().copied().collect();
    let normals: Vec<f32> = mesh.normals.iter().flatten().copied().collect();
    let uvs: Vec<f32> = mesh.uvs.iter().flatten().copied().collect();
    let sections: Vec<String> = mesh
        .sections
        .iter()
        .map(|s| format!("{},{},{},{}", s.material, s.chunk, s.first, s.tris))
        .collect();
    Ok(format!(
        "K bones={}:{:08x}:{} sections={} pos={} n={} bi={} bw={} uv={} idx={}",
        names.len(),
        crc32(names.join(",").as_bytes()),
        bytes_crc(&bones, f32s),
        sections.join(";"),
        bytes_crc(&positions, f32s),
        bytes_crc(&normals, f32s),
        bytes_crc(&mesh.bone_index, |v| v.to_vec()),
        bytes_crc(&mesh.bone_weight, |v| v.to_vec()),
        bytes_crc(&uvs, f32s),
        bytes_crc(&mesh.indices, |v| v.to_le_bytes().to_vec())
    ))
}

fn crc32(bytes: &[u8]) -> u32 {
    let mut crc = !0u32;
    for &byte in bytes {
        crc ^= byte as u32;
        for _ in 0..8 {
            crc = if crc & 1 != 0 {
                (crc >> 1) ^ 0xEDB8_8320
            } else {
                crc >> 1
            };
        }
    }
    !crc
}
