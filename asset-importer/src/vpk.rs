//! Builds the installable VPK: the data-free game VPK plus the exported data/ folder, packed into data/data.pak.

use std::fs::{self, File};
use std::io::{BufWriter, Cursor, Read, Seek, Write};
use std::path::{Path, PathBuf};

use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipArchive, ZipWriter};

use crate::artwork::{Artwork, Choice};
use crate::engine_intro;
use crate::export::{self, sub_report, Report};

/// Big banks the game reads through file_io.h (file_read_all), stored as LZ4 frames when that shrinks them.
const PACKED: &[&str] = &[
    "tutorial.bin",
    "roof.bin",
    "opdemo.bin",
    "beck.bin",
    "beck-forms.bin",
    "call.bin",
    "call-audio.bin",
    "effects.bin",
    "grading.bin",
    "audio.bin",
    "start-effect.bin",
    "title.bin",
    "message.bin",
    "helpinfo.bin",
    "absorb.bin",
    "hudfx.bin",
    "xel.bin",
    "pyrocharge.bin",
    "formtray.bin",
    "menu.bin",
    "wallpaper.bin",
    "items.bin",
    "gm29.bin",
    "gm29twin.bin",
    "gm29event.bin",
    "bs05.bin",
    "bs06.bin",
    "bs06bomb.bin",
    "bs07.bin",
    "bs02.bin",
    "bs01.bin",
    "bs04.bin",
    "bs10.bin",
    "gm38.bin",
    "support.bin",
    "encounter.bin",
    "clear.bin",
    "result.bin",
    "bossgauge.bin",
    "laboratory.bin",
    "lab-scene.bin",
    "lab-white.bin",
    "lab-sanda.bin",
    "lab-seijiro.bin",
    "lab-call.bin",
    "lab-beck.bin",
    "lab-helper0.bin",
    "lab-helper1.bin",
    "lab-helper2.bin",
    "lab-helper3.bin",
    "zk01.bin",
    "zk02.bin",
    "zk03.bin",
    "zk04.bin",
    "zk05.bin",
    "zk06.bin",
    "zk06box.bin",
    "zk06drum.bin",
    "zk07.bin",
    "zk08.bin",
    "zk09.bin",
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
    "zk27.bin",
    "zk27lshield.bin",
    "zk27rshield.bin",
    "zk26.bin",
    "bs03bit.bin",
    "bs03barrier.bin",
    "spw03bit.bin",
    "bs03.bin",
    "zk13.bin",
    "zk14.bin",
    "zk15.bin",
    "bs16p.bin",
    "bs16c.bin",
    "bs08.bin",
    "bs08bit.bin",
    "zk31.bin",
    "zk32.bin",
    "zk32bg.bin",
    "zk33.bin",
    "zk10.bin",
    "zk11.bin",
    "zk12.bin",
    "ex-mode.bin",
    "ex-detail.bin",
];

/// Files the game reads without file_read_all (vita2d PNGs, weapon_texture.c), plus the `.bin` banks
/// of this list, which file_read_all reads like PACKED ones.
const RAW: &[&str] = &[
    crate::export::menu::TIP_PICTURES,
    "frontend.bin",
    "professor.bin",
    "crates.bin",
    "bs06cam.bin",
    "bs10missile.bin",
    "shot-pattern.rgba",
    "stage-select.bin",
    "stage-dialogue.bin",
    "select-audio.bin",
    "ex-text.bin",
    "routes.bin",
    "camera.bin",
    "ui/I36.png",
    "ui/score-frame.png",
    "ui/score-digits.png",
    "ui/beck-face-no09.png",
    "ui/call-face.png",
    "ui/hp-back.png",
    "ui/hp-alert.png",
    "ui/face-back.png",
    "ui/face-frame.png",
    "ui/hp-fill.png",
    "ui/hp-divider.png",
];

/// Stage package files besides the LZ4-packed level.bin (src/main.c stage_file).
const STAGES: &[(&str, &[&str])] = &[
    (
        "oil",
        &[
            "audio",
            "bossgauge",
            "camera",
            "crates0",
            "crates1",
            "crates2",
            "crates7",
            "dialogue",
            "encounter",
            "enemies",
            "items",
            "oil",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
        ],
    ),
    (
        "wwb",
        &[
            "audio",
            "bossgauge",
            "camera",
            "captures",
            "crates0",
            "dialogue",
            "encounter",
            "enemies",
            "items",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
        ],
    ),
    (
        "egp",
        &[
            "audio",
            "bossgauge",
            "camera",
            "dialogue",
            "encounter",
            "enemies",
            "items",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
        ],
    ),
    (
        "mine",
        &[
            "audio",
            "bossgauge",
            "camera",
            "crates0",
            "crates1",
            "crates2",
            "crates3",
            "crates4",
            "crates5",
            "crates6",
            "crates7",
            "crates8",
            "cut0",
            "cut1",
            "cut2",
            "cut3",
            "dialogue",
            "effects",
            "encounter",
            "enemies",
            "footholds",
            "items",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
            "zk19",
            "zk20",
            "zk21",
        ],
    ),
    (
        "mib",
        &[
            "audio",
            "bossgauge",
            "camera",
            "conveyors",
            "crates0",
            "crates1",
            "crates2",
            "crates3",
            "crates7",
            "cryo",
            "dialogue",
            "encounter",
            "enemies",
            "floors",
            "items",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
        ],
    ),
    (
        "rt",
        &[
            "bs15body",
            "bs15core",
            "bs15gun",
            "bs15back",
            "bs15head",
            "bs15lwing",
            "bs15rwing",
            "bs15bwing",
            "bs15cont",
            "bs15prop",
            "bs15side",
            "audio",
            "bossgauge",
            "camera",
            "crates0",
            "crates1",
            "dialogue",
            "encounter",
            "enemies",
            "event",
            "gm01",
            "gm31",
            "hooks",
            "items",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
            "tveff",
        ],
    ),
    (
        "hiw",
        &[
            "audio",
            "bossgauge",
            "camera",
            "crates0",
            "cut0",
            "cut1",
            "cut2",
            "cut3",
            "cutscene",
            "demo",
            "dialogue",
            "encounter",
            "enemies",
            "helper",
            "items",
            "motion",
            "ride",
            "routes",
            "spwimage",
            "spwget",
            "spwget_ray",
            "spwimage_ray",
            "stage",
            "support",
            "vehicle",
            "zk30missile",
        ],
    ),
    (
        "wh",
        &[
            "audio",
            "bossgauge",
            "camera",
            "capitol",
            "dialogue",
            "encounter",
            "enemies",
            "routes",
            "spwget",
            "spwimage",
            "spwget_ray",
            "spwimage_ray",
            "stage",
        ],
    ),
    (
        "prison",
        &[
            "audio",
            "bossgauge",
            "bs11",
            "camera",
            "crates0",
            "crates1",
            "crates2",
            "cut0",
            "dialogue",
            "doors",
            "effects",
            "encounter",
            "enemies",
            "hooks",
            "routes",
            "sanda",
            "stage",
            "visuals",
            "zk34",
            "zk35",
            "zk36",
            "zk36saw",
        ],
    ),
    (
        "factory",
        &[
            "audio",
            "bossgauge",
            "bossgauge18",
            "bossgauge19",
            "bs12",
            "bs12g",
            "bs12bg_arm",
            "bs12bg_head",
            "bs12bg_waist",
            "bs12missile",
            "bs18",
            "bs19",
            "camera",
            "cameo_bs01",
            "cameo_bs02",
            "cameo_bs03",
            "cameo_bs04",
            "cameo_bs05",
            "cameo_bs06",
            "cameo_bs07",
            "cameo_bs08",
            "cameo_npc08",
            "cameo_bs03bit",
            "cameo_bs08bit",
            "crates0",
            "crates1",
            "crates2",
            "crates3",
            "crates7",
            "dialogue",
            "effects",
            "encounter",
            "enemies",
            "factory",
            "floors",
            "footholds",
            "gm51bg",
            "gm52",
            "gm53a",
            "gm53b",
            "iceblock",
            "items",
            "routes",
            "stage",
        ],
    ),
    (
        "colo",
        &[
            "audio",
            "blocks",
            "bossgauge",
            "bs13a",
            "bs13b",
            "bs13c",
            "bs13core",
            "camera",
            "dialogue",
            "effects",
            "encounter",
            "enemies",
            "gm46",
            "routes",
            "stage",
            "updraft",
            "zk40l",
            "zk40m",
            "zk40s",
        ],
    ),
    // EX Mode solo challenges 1-23 (export/challenges.rs).
    ("ch01", CHALLENGE_FILES),
    ("ch02", CHALLENGE_FILES),
    ("ch03", CHALLENGE_FILES),
    (
        "ch04",
        &[
            "audio",
            "camera",
            "challenge",
            "dialogue",
            "enemies",
            "footholds",
            "items",
            "routes",
            "stage",
            "zk43",
        ],
    ),
    ("ch05", CHALLENGE_WAVE_FILES),
    (
        "ch06",
        &[
            "audio",
            "camera",
            "challenge",
            "dialogue",
            "effects",
            "enemies",
            "items",
            "nets",
            "routes",
            "stage",
        ],
    ),
    ("ch07", CHALLENGE_LIFT_FILES),
    ("ch08", CHALLENGE_LIFT_FILES),
    ("ch09", CHALLENGE_LIFT_FILES),
    ("ch10", CHALLENGE_LIFT_FILES),
    ("ch11", CHALLENGE_LIFT_FILES),
    ("ch12", CHALLENGE_LIFT_FILES),
    ("ch13", CHALLENGE_LIFT_FILES),
    ("ch14", CHALLENGE_LIFT_FILES),
    ("ch15", CHALLENGE_WAVE_FILES),
    (
        "ch16",
        &[
            "audio",
            "camera",
            "challenge",
            "crates0",
            "dialogue",
            "effects",
            "enemies",
            "items",
            "routes",
            "stage",
        ],
    ),
    ("ch17", CHALLENGE_WAVE_FILES),
    (
        "ch18",
        &[
            "audio",
            "camera",
            "challenge",
            "crates0",
            "dialogue",
            "effects",
            "enemies",
            "items",
            "nets",
            "routes",
            "stage",
        ],
    ),
    (
        "ch19",
        &[
            "audio",
            "camera",
            "challenge",
            "crates0",
            "crates1",
            "dialogue",
            "effects",
            "enemies",
            "items",
            "routes",
            "stage",
        ],
    ),
    (
        "ch20",
        &[
            "audio",
            "camera",
            "challenge",
            "dialogue",
            "effects",
            "enemies",
            "footholds",
            "items",
            "routes",
            "stage",
        ],
    ),
    ("ch21", CHALLENGE_WAVE_FILES),
    ("ch22", CHALLENGE_WAVE_FILES),
    (
        "ch23",
        &[
            "audio",
            "camera",
            "challenge",
            "crates0",
            "crates1",
            "dialogue",
            "effects",
            "enemies",
            "floors",
            "footholds",
            "items",
            "nets",
            "routes",
            "stage",
        ],
    ),
];

/// Challenges 1-3: the goal marker (eff_goal) in effects.bin.
const CHALLENGE_FILES: &[&str] = &[
    "audio",
    "camera",
    "challenge",
    "dialogue",
    "effects",
    "enemies",
    "items",
    "routes",
    "stage",
];
const CHALLENGE_LIFT_FILES: &[&str] = &[
    "audio",
    "camera",
    "challenge",
    "dialogue",
    "enemies",
    "footholds",
    "items",
    "routes",
    "stage",
];
const CHALLENGE_WAVE_FILES: &[&str] = &[
    "audio",
    "camera",
    "challenge",
    "dialogue",
    "enemies",
    "items",
    "routes",
    "stage",
    "waves",
];

/// Every data file the VPK ships, relative to data/, with whether it may be LZ4-packed (every bank
/// the game reads through file_read_all).
pub fn data_files() -> Vec<(String, bool)> {
    let mut files: Vec<(String, bool)> = PACKED
        .iter()
        .map(|name| (name.to_string(), true))
        .chain(
            RAW.iter()
                .map(|name| (name.to_string(), name.ends_with(".bin"))),
        )
        .collect();
    for (stage, names) in STAGES {
        files.push((format!("stages/{stage}/level.bin"), true));
        files.extend(
            names
                .iter()
                .map(|name| (format!("stages/{stage}/{name}.bin"), true)),
        );
    }
    files.extend(
        export::campaign::OUTPUTS
            .iter()
            .map(|name| (name.to_string(), true)),
    );
    files.extend(
        export::picture_stories::BASE_OUTPUTS
            .iter()
            .map(|name| (name.to_string(), true)),
    );
    files
}

/// Optional files present in `assets` (LZ4-packed, PNGs raw for vita2d); a DLC ships only if all of its files exist.
pub fn optional_files(assets: &Path) -> Vec<(String, bool)> {
    let mut files = crate::language::catalog_files(assets);
    if assets.join("lab-patch-left.bin").is_file() {
        files.push(("lab-patch-left.bin".into(), true));
    }
    // Include added assets without rejecting older exports that use runtime fallbacks.
    for name in [
        "stages/colo/aviator.bin",
        "stages/colo/bs13bud.bin",
        "stages/colo/bs13wbud.bin",
        "stages/colo/cameo.bin",
        "stages/colo/opening.bin",
        "stages/colo/wurm-cinema.bin",
        "stages/mine/cut4.bin",
        "stages/wh/effects.bin",
    ] {
        if assets.join(name).is_file() {
            files.push((name.into(), true));
        }
    }
    for outputs in [
        &export::retro_hero::OUTPUTS[..],
        &export::players::RAY_OUTPUTS[..],
        &export::RAY_STAGE_FILES[..],
        &export::RAY_LAYOUT_FILES[..],
        export::picture_stories::RAY_OUTPUTS,
    ] {
        if outputs.iter().all(|name| assets.join(name).is_file()) {
            files.extend(
                outputs
                    .iter()
                    .map(|name| (name.to_string(), !name.ends_with(".png"))),
            );
        }
    }
    files
}

/// One LZ4 frame as `lz4 -9 --content-size` writes it (independent blocks of up to 4 MiB, the
/// smallest block size that fits small files, content checksum); the Vita loader needs the
/// content size.
pub fn lz4_frame(data: &[u8]) -> Result<Vec<u8>, String> {
    use lz4_sys::*;
    let block_size_id = match data.len() {
        0..=0x1_0000 => BlockSize::Max64KB,
        0x1_0001..=0x4_0000 => BlockSize::Max256KB,
        0x4_0001..=0x10_0000 => BlockSize::Max1MB,
        _ => BlockSize::Max4MB,
    };
    let preferences = LZ4FPreferences {
        frame_info: LZ4FFrameInfo {
            block_size_id,
            block_mode: BlockMode::Independent,
            content_checksum_flag: ContentChecksum::ChecksumEnabled,
            frame_type: FrameType::Frame,
            content_size: data.len() as u64,
            dict_id: 0,
            block_checksum_flag: BlockChecksum::NoBlockChecksum,
        },
        compression_level: 9,
        auto_flush: 1,
        favor_dec_speed: 0,
        reserved: [0; 3],
    };
    let check = |code: usize| -> Result<usize, String> {
        // SAFETY: LZ4F_isError/LZ4F_getErrorName only inspect the returned code.
        unsafe {
            if LZ4F_isError(code) != 0 {
                let name = std::ffi::CStr::from_ptr(LZ4F_getErrorName(code));
                return Err(format!("LZ4: {}", name.to_string_lossy()));
            }
        }
        Ok(code)
    };
    const BLOCK: usize = 4 << 20;
    let mut context = LZ4FCompressionContext(std::ptr::null_mut());
    // SAFETY: each call gets the context created here and a destination buffer of at least
    // LZ4F_compressBound bytes for the source handed in; the context is freed on every path.
    unsafe {
        check(LZ4F_createCompressionContext(&mut context, LZ4F_VERSION))?;
        let bound = LZ4F_compressBound(BLOCK, &preferences);
        let mut out = Vec::with_capacity(data.len() / 2 + bound);
        let mut buffer = vec![0u8; bound.max(64)];
        let result = (|| {
            let written = check(LZ4F_compressBegin(
                context,
                buffer.as_mut_ptr(),
                buffer.len(),
                &preferences,
            ))?;
            out.extend_from_slice(&buffer[..written]);
            for chunk in data.chunks(BLOCK) {
                let written = check(LZ4F_compressUpdate(
                    context,
                    buffer.as_mut_ptr(),
                    buffer.len(),
                    chunk.as_ptr(),
                    chunk.len(),
                    std::ptr::null(),
                ))?;
                out.extend_from_slice(&buffer[..written]);
            }
            let written = check(LZ4F_compressEnd(
                context,
                buffer.as_mut_ptr(),
                buffer.len(),
                std::ptr::null(),
            ))?;
            out.extend_from_slice(&buffer[..written]);
            Ok(())
        })();
        LZ4F_freeCompressionContext(context);
        result.map(|()| out)
    }
}

/// Copies the game VPK with `artwork` in place of its placeholder LiveArea images and adds every data file from
/// `assets`; writes `out` atomically.
pub fn assemble(
    base: &Base,
    assets: &Path,
    out: &Path,
    artwork: &Artwork,
    report: &Report,
) -> Result<(), String> {
    if export::Quality::from_assets(assets)? == export::Quality::High {
        return Err(
            "Vita does not support High Quality assets; use a Standard export for vpk.".into(),
        );
    }
    if base.replaced_by(out) {
        return Err("The output VPK must not replace the game VPK.".into());
    }
    let mut files = data_files();
    let missing: Vec<&str> = files
        .iter()
        .filter(|(name, _)| !assets.join(name).is_file())
        .map(|(name, _)| name.as_str())
        .collect();
    if !missing.is_empty() {
        return Err(format!(
            "{} is missing {} exported file(s), e.g. {}. Export the game data again.",
            assets.display(),
            missing.len(),
            missing[..missing.len().min(3)].join(", ")
        ));
    }
    files.extend(optional_files(assets));
    let mut archive = base.open("VPK")?;
    let names: Vec<String> = archive.file_names().map(str::to_owned).collect();
    for required in ["eboot.bin", "sce_sys/param.sfo"] {
        if !names.iter().any(|name| name == required) {
            return Err(format!(
                "{} has no {required}; choose the game VPK.",
                base.describe()
            ));
        }
    }
    if let Some(name) = names.iter().find(|name| {
        name.as_str() == PACK
            || name.as_str() == "data/quality.bin"
            || files
                .iter()
                .any(|(file, _)| name.strip_prefix("data/") == Some(file.as_str()))
    }) {
        return Err(format!(
            "{} already contains game data ({name}); choose the VPK without data.",
            base.describe()
        ));
    }
    let artwork = artwork.vita()?;
    // Not in the pack: the Vita's video player opens the file itself.
    let intro = format!("data/ui/{}", engine_intro::VITA.name);
    let partial = out.with_extension("vpk.partial");
    let result = (|| {
        let file =
            File::create(&partial).map_err(|error| format!("{}: {error}", partial.display()))?;
        let mut writer = ZipWriter::new(BufWriter::new(file));
        let zip_error = |error: zip::result::ZipError| format!("{}: {error}", partial.display());
        for index in 0..archive.len() {
            let entry = archive.by_index_raw(index).map_err(zip_error)?;
            if entry.name() != intro && !artwork.iter().any(|(path, _)| path == entry.name()) {
                writer.raw_copy_file(entry).map_err(zip_error)?;
            }
        }
        for (path, bytes) in &artwork {
            writer
                .start_file(path.as_str(), SimpleFileOptions::default())
                .map_err(zip_error)?;
            writer
                .write_all(bytes)
                .map_err(|error| format!("{}: {error}", partial.display()))?;
        }
        writer
            .start_file(
                intro.as_str(),
                SimpleFileOptions::default().compression_method(CompressionMethod::Stored),
            )
            .map_err(zip_error)?;
        writer
            .write_all(engine_intro::VITA.bytes)
            .map_err(|error| format!("{}: {error}", partial.display()))?;
        report(&format!("Compressing {} data files", files.len()), 0.0);
        let sizes: Vec<u64> = files
            .iter()
            .map(|(name, _)| fs::metadata(assets.join(name)).map_or(0, |meta| meta.len()))
            .collect();
        let total = sizes.iter().sum::<u64>().max(1) as f32;
        let payloads = prepare(assets, &files, &sizes, &|done| {
            report("", 0.5 * done / total)
        })?;
        report(&format!("Writing {PACK}"), 0.5);
        let named: Vec<(&str, &[u8])> = files
            .iter()
            .zip(&payloads)
            .map(|((name, _), (bytes, _))| (name.as_str(), bytes.as_slice()))
            .collect();
        let pack = pack(&named)?;
        drop(payloads);
        writer
            .start_file(
                PACK,
                SimpleFileOptions::default().compression_method(CompressionMethod::Deflated),
            )
            .map_err(zip_error)?;
        const CHUNK: usize = 4 << 20;
        for (index, chunk) in pack.chunks(CHUNK).enumerate() {
            writer
                .write_all(chunk)
                .map_err(|error| format!("{}: {error}", partial.display()))?;
            report(
                "",
                0.5 + 0.5 * ((index + 1) * CHUNK).min(pack.len()) as f32 / pack.len() as f32,
            );
        }
        writer
            .finish()
            .map_err(zip_error)?
            .flush()
            .map_err(|error| format!("{}: {error}", partial.display()))?;
        fs::rename(&partial, out).map_err(|error| format!("{}: {error}", out.display()))?;
        report("", 1.0);
        Ok(())
    })();
    if result.is_err() {
        let _ = fs::remove_file(&partial);
    }
    result
}

/// The game data as one VPK entry, read by src/file_io.h: VitaShell rescans the archive from its start for every
/// entry it extracts (9 minutes for ~300 files). "MNPK", version 1, entry count, data start (u32 LE), then per entry
/// offset, size and name offset sorted by name, the NUL-terminated names and the 64-byte aligned files. Identical
/// files share one stored copy.
pub const PACK: &str = "data/data.pak";

pub(crate) fn pack(files: &[(&str, &[u8])]) -> Result<Vec<u8>, String> {
    const ALIGN: usize = 64;
    let mut order: Vec<usize> = (0..files.len()).collect();
    order.sort_by(|&a, &b| files[a].0.cmp(files[b].0));
    if let Some(pair) = order
        .windows(2)
        .find(|pair| files[pair[0]].0 == files[pair[1]].0)
    {
        return Err(format!("{} is packed twice", files[pair[0]].0));
    }
    let mut names = Vec::new();
    let mut records = Vec::with_capacity(files.len());
    for &index in &order {
        records.push((0, files[index].1.len(), names.len()));
        names.extend_from_slice(files[index].0.as_bytes());
        names.push(0);
    }
    let data_start = (16 + 12 * files.len() + names.len()).next_multiple_of(ALIGN);
    let mut end = data_start;
    let mut stored: std::collections::HashMap<&[u8], usize> = std::collections::HashMap::new();
    let mut unique = Vec::new();
    for (&index, record) in order.iter().zip(&mut records) {
        let body = files[index].1;
        if let Some(&offset) = stored.get(body) {
            record.0 = offset;
            continue;
        }
        record.0 = end.next_multiple_of(ALIGN);
        end = record.0 + record.1;
        stored.insert(body, record.0);
        unique.push((index, record.0));
    }
    // fio_open refuses files of 1 GiB or more.
    if end >= 1 << 30 || data_start > 1 << 20 {
        return Err(format!(
            "The game data does not fit one pack ({end} bytes)."
        ));
    }
    let mut out = Vec::with_capacity(end);
    out.extend_from_slice(b"MNPK");
    for value in [1, files.len(), data_start] {
        out.extend_from_slice(&(value as u32).to_le_bytes());
    }
    for &(offset, size, name) in &records {
        for value in [offset, size, name] {
            out.extend_from_slice(&(value as u32).to_le_bytes());
        }
    }
    out.extend_from_slice(&names);
    for (index, offset) in unique {
        out.resize(offset, 0);
        out.extend_from_slice(files[index].1);
    }
    Ok(out)
}

/// Whether `packed` saves at least a tenth of `raw` (smaller files install and load faster).
fn pays(packed: usize, raw: usize) -> bool {
    packed * 10 <= raw * 9
}

/// Whether deflating the zip entry pays, estimated from up to 8 spread 256 KiB samples; stored entries
/// install without inflating on the Vita.
fn deflate_pays(bytes: &[u8]) -> bool {
    use flate2::{write::DeflateEncoder, Compression};
    const SAMPLE: usize = 256 << 10;
    let windows = bytes.len().div_ceil(SAMPLE).min(8);
    let (mut raw, mut deflated) = (0, 0);
    for k in 0..windows {
        let start = if windows < 8 {
            k * SAMPLE
        } else {
            (bytes.len() - SAMPLE) * k / (windows - 1)
        };
        let sample = &bytes[start..(start + SAMPLE).min(bytes.len())];
        let mut encoder = DeflateEncoder::new(Vec::new(), Compression::default());
        encoder.write_all(sample).expect("deflate into memory");
        raw += sample.len();
        deflated += encoder.finish().expect("deflate into memory").len();
    }
    pays(deflated, raw)
}

/// Reads every data file, LZ4-packing the banks where that pays on all cores; `done` gets the bytes
/// finished. Each payload comes with whether its zip entry should be deflated.
pub(crate) fn prepare(
    assets: &Path,
    files: &[(String, bool)],
    sizes: &[u64],
    done: &(dyn Fn(f32) + Sync),
) -> Result<Vec<(Vec<u8>, bool)>, String> {
    use std::sync::atomic::{AtomicU64, AtomicUsize, Ordering};
    use std::sync::Mutex;
    type Slot = Option<Result<(Vec<u8>, bool), String>>;
    let next = AtomicUsize::new(0);
    let finished = AtomicU64::new(0);
    let results: Mutex<Vec<Slot>> = Mutex::new((0..files.len()).map(|_| None).collect());
    let workers = std::thread::available_parallelism().map_or(4, |count| count.get());
    std::thread::scope(|scope| {
        for _ in 0..workers {
            scope.spawn(|| loop {
                let index = next.fetch_add(1, Ordering::Relaxed);
                let Some((name, packed)) = files.get(index) else {
                    break;
                };
                let path = assets.join(name);
                let result = fs::read(&path)
                    .map_err(|error| format!("{}: {error}", path.display()))
                    .and_then(|bytes| {
                        if !*packed {
                            return Ok(bytes);
                        }
                        let frame = lz4_frame(&bytes)?;
                        Ok(if pays(frame.len(), bytes.len()) {
                            frame
                        } else {
                            bytes
                        })
                    })
                    .map(|bytes| {
                        let deflate = deflate_pays(&bytes);
                        (bytes, deflate)
                    });
                results.lock().unwrap()[index] = Some(result);
                let bytes = finished.fetch_add(sizes[index], Ordering::Relaxed) + sizes[index];
                done(bytes as f32);
            });
        }
    });
    results
        .into_inner()
        .unwrap()
        .into_iter()
        .map(|result| result.expect("every file prepared"))
        .collect()
}

/// Exports the game data into a scratch folder next to `out`, then assembles the VPK.
pub fn build(
    source: &Path,
    dlc: export::DlcMode,
    base: &Base,
    out: &Path,
    choice: &Choice,
    languages: &crate::language::Selection,
    report: &Report,
) -> Result<(), String> {
    // Share of the whole run spent exporting (about 97 s of 103 s on the reference machine).
    const EXPORT: f32 = 0.94;
    let folder = out
        .parent()
        .filter(|parent| !parent.as_os_str().is_empty())
        .unwrap_or(Path::new("."));
    let scratch: PathBuf = folder.join(format!(".mn9-export-{}", std::process::id()));
    let result = (|| {
        export::run(
            &export::Options {
                source: source.to_path_buf(),
                out: scratch.clone(),
                only: Vec::new(),
                dlc,
                languages: languages.clone(),
                quality: export::Quality::Standard,
                ray_reflection: true,
            },
            &sub_report(report, 0.0, EXPORT),
        )?;
        report("Building the VPK", EXPORT);
        let artwork = Artwork::render(choice, &|message| report(message, EXPORT));
        assemble(
            base,
            &scratch,
            out,
            &artwork,
            &sub_report(report, EXPORT, 1.0),
        )
    })();
    let _ = fs::remove_dir_all(&scratch);
    result
}

pub(crate) fn same_file(a: &Path, b: &Path) -> bool {
    match (a.canonicalize(), b.canonicalize()) {
        (Ok(a), Ok(b)) => a == b,
        _ => false,
    }
}

pub(crate) trait ReadSeek: Read + Seek {}
impl<T: Read + Seek> ReadSeek for T {}

/// The game VPK or APK without data: built into release importers, or a file.
#[derive(Clone)]
pub enum Base {
    Embedded(&'static [u8]),
    File(PathBuf),
}

impl Base {
    pub fn describe(&self) -> String {
        match self {
            Base::Embedded(_) => "The built-in game package".into(),
            Base::File(path) => path.display().to_string(),
        }
    }

    pub(crate) fn open(&self, kind: &str) -> Result<ZipArchive<Box<dyn ReadSeek>>, String> {
        let reader: Box<dyn ReadSeek> = match self {
            Base::Embedded(bytes) => Box::new(Cursor::new(*bytes)),
            Base::File(path) => {
                Box::new(File::open(path).map_err(|error| format!("{}: {error}", path.display()))?)
            }
        };
        ZipArchive::new(reader)
            .map_err(|error| format!("{} is not a {kind}: {error}", self.describe()))
    }

    pub(crate) fn replaced_by(&self, out: &Path) -> bool {
        matches!(self, Base::File(path) if same_file(path, out))
    }

    /// The built-in package, else one of `names` next to the importer.
    pub(crate) fn find(embedded: &'static [u8], names: [&str; 2]) -> Option<Self> {
        if !embedded.is_empty() {
            return Some(Base::Embedded(embedded));
        }
        let folder = std::env::current_exe().ok()?.parent()?.to_path_buf();
        names
            .iter()
            .map(|name| folder.join(name))
            .find(|path| path.is_file())
            .map(Base::File)
    }

    /// `name` next to the game package file (`full` if that is the package itself), else next to the importer.
    pub(crate) fn output(&self, name: &str, full: &str) -> PathBuf {
        let folder = match self {
            Base::File(path) => path.parent().map(Path::to_path_buf),
            Base::Embedded(_) => std::env::current_exe()
                .ok()
                .and_then(|exe| exe.parent().map(Path::to_path_buf)),
        }
        .unwrap_or_else(|| PathBuf::from("."));
        match self {
            Base::File(path) if path.file_name().is_some_and(|file| file == name) => {
                folder.join(full)
            }
            _ => folder.join(name),
        }
    }
}

const EMBEDDED: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/base.vpk"));

/// The game VPK built into the importer or shipped next to it, if any.
pub fn default_base() -> Option<Base> {
    Base::find(EMBEDDED, ["mightyno9-base.vpk", "mightyno9.vpk"])
}

/// Output next to the game VPK, never the game VPK itself.
pub fn default_output(base: &Base) -> PathBuf {
    base.output("mightyno9.vpk", "mightyno9-full.vpk")
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Read;

    fn lz4_decode(frame: &[u8], size: usize) -> Vec<u8> {
        use lz4_sys::*;
        let mut context = LZ4FDecompressionContext(std::ptr::null_mut());
        let mut out = vec![0u8; size];
        // SAFETY: test-only decode into a buffer of the known content size.
        unsafe {
            assert_eq!(
                LZ4F_isError(LZ4F_createDecompressionContext(&mut context, LZ4F_VERSION)),
                0
            );
            let mut dst = size;
            let mut src = frame.len();
            let code = LZ4F_decompress(
                context,
                out.as_mut_ptr(),
                &mut dst,
                frame.as_ptr(),
                &mut src,
                std::ptr::null(),
            );
            assert_eq!(LZ4F_isError(code), 0);
            assert_eq!(dst, size);
            LZ4F_freeDecompressionContext(context);
        }
        out
    }

    #[test]
    fn lz4_frames_carry_the_content_size_and_round_trip() {
        let data: Vec<u8> = (0..9_000_000u32)
            .map(|value| ((value % 251) ^ (value / 7)) as u8)
            .collect();
        let frame = lz4_frame(&data).unwrap();
        assert_eq!(&frame[..4], &[0x04, 0x22, 0x4d, 0x18]);
        assert_eq!(
            frame[4], 0x6c,
            "FLG: independent blocks, content size, content checksum"
        );
        assert_eq!(
            u64::from_le_bytes(frame[6..14].try_into().unwrap()),
            data.len() as u64
        );
        assert_eq!(lz4_decode(&frame, data.len()), data);
        assert!(lz4_frame(&[]).is_ok());
    }

    #[test]
    fn manifest_has_unique_entries_and_packed_levels() {
        let files = data_files();
        let mut names: Vec<&str> = files.iter().map(|(name, _)| name.as_str()).collect();
        names.sort_unstable();
        names.dedup();
        assert_eq!(names.len(), files.len());
        assert_eq!(
            files.len(),
            384 + 23 * 9
                + 35
                + export::campaign::OUTPUTS.len()
                + export::picture_stories::BASE_OUTPUTS.len()
        );
        assert!(files.contains(&("pyrocharge.bin".into(), true)));
        assert!(files.contains(&("stages/colo/updraft.bin".into(), true)));
        assert!(export::JOBS
            .iter()
            .any(|job| job.name == "stages" && job.outputs.contains(&"stages/colo/updraft.bin")));
        assert!(files.iter().any(|(name, _)| name == "grading.bin"));
        let campaign = crate::export::JOBS
            .iter()
            .find(|job| job.name == "campaign")
            .unwrap();
        for name in campaign.outputs {
            assert!(files.contains(&(name.to_string(), true)));
        }
        let hooks_job = crate::export::JOBS
            .iter()
            .find(|job| job.name == "gm29")
            .unwrap();
        for path in ["gm29.bin", "gm29twin.bin", "gm29event.bin"] {
            assert!(files.iter().any(|(name, _)| name == path));
            assert!(hooks_job.outputs.contains(&path));
        }
        let stages_job = crate::export::JOBS
            .iter()
            .find(|job| job.name == "stages")
            .unwrap();
        for part in [
            "body", "core", "gun", "back", "head", "lwing", "rwing", "bwing", "cont", "prop",
            "side",
        ] {
            let path = format!("stages/rt/bs15{part}.bin");
            assert!(files.contains(&(path.clone(), true)));
            assert!(stages_job.outputs.contains(&path.as_str()));
        }
        assert!(files.contains(&("stages/oil/items.bin".into(), true)));
        assert!(files.contains(&("stages/mib/conveyors.bin".into(), true)));
        assert!(files.contains(&("stages/hiw/level.bin".into(), true)));
        assert!(files.contains(&("stages/hiw/zk30missile.bin".into(), true)));
        assert!(files.contains(&("stages/hiw/cut0.bin".into(), true)));
        assert!(files.contains(&("stages/rt/bossgauge.bin".into(), true)));
        assert!(files.contains(&("stages/factory/crates7.bin".into(), true)));
        assert!(files.contains(&("stages/factory/gm52.bin".into(), true)));
        let gauge_job = crate::export::JOBS
            .iter()
            .find(|job| job.name == "bossgauge")
            .unwrap();
        assert!(gauge_job.outputs.contains(&"stages/rt/bossgauge.bin"));
        assert!(files.contains(&("stage-select.bin".into(), true)));
        assert!(files.contains(&("ui/I36.png".into(), false)));
        assert!(files.contains(&("shot-pattern.rgba".into(), false)));
    }

    /// xorshift64 bytes: incompressible like an Ogg bank.
    fn noise(len: usize) -> Vec<u8> {
        let mut state = 0x9e37_79b9_7f4a_7c15u64;
        (0..len)
            .map(|_| {
                state ^= state << 13;
                state ^= state >> 7;
                state ^= state << 17;
                (state >> 32) as u8
            })
            .collect()
    }

    #[test]
    fn deflate_is_skipped_where_it_cannot_shrink() {
        assert!(!deflate_pays(&noise(3_000_000)));
        assert!(deflate_pays(&"MN9C".repeat(1_000_000).into_bytes()));
        assert!(deflate_pays(b"") && pays(90, 100) && !pays(91, 100));
    }

    #[test]
    fn dlc_files_ship_only_as_a_complete_set() {
        let assets = std::env::temp_dir().join(format!("mn9-vpk-dlc-{}", std::process::id()));
        let outputs = export::retro_hero::OUTPUTS;
        for name in &outputs[..2] {
            let path = assets.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, "x").unwrap();
        }
        assert!(optional_files(&assets).is_empty());
        fs::write(assets.join(outputs[2]), "x").unwrap();
        let files = optional_files(&assets);
        assert_eq!(files.len(), 3);
        assert!(files
            .iter()
            .all(|(name, packed)| *packed && name.starts_with("dlc/retrohero/")));
        for name in export::players::RAY_OUTPUTS {
            let path = assets.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, "x").unwrap();
        }
        assert_eq!(
            optional_files(&assets).len(),
            3 + export::players::RAY_OUTPUTS.len()
        );
        assert!(optional_files(&assets).contains(&(export::players::RAY_FACE.into(), false)));
        for name in export::RAY_STAGE_FILES {
            let path = assets.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, "x").unwrap();
        }
        assert_eq!(
            optional_files(&assets).len(),
            3 + export::players::RAY_OUTPUTS.len() + export::RAY_STAGE_FILES.len()
        );
        fs::remove_dir_all(&assets).unwrap();
    }

    /// Reads a pack the way src/file_io.h does, checking its invariants.
    fn unpack(pack: &[u8]) -> std::collections::BTreeMap<String, Vec<u8>> {
        let word = |at: usize| u32::from_le_bytes(pack[at..at + 4].try_into().unwrap()) as usize;
        assert_eq!(&pack[..4], b"MNPK");
        assert_eq!(word(4), 1);
        let (count, data_start) = (word(8), word(12));
        assert_eq!(data_start % 64, 0);
        let names = &pack[16 + 12 * count..data_start];
        let mut files = std::collections::BTreeMap::new();
        let mut previous: Option<&[u8]> = None;
        for index in 0..count {
            let (offset, size, name) = (
                word(16 + 12 * index),
                word(20 + 12 * index),
                word(24 + 12 * index),
            );
            assert!(offset >= data_start && offset % 64 == 0 && offset + size <= pack.len());
            let name = &names[name..];
            let name = &name[..name.iter().position(|&byte| byte == 0).unwrap()];
            assert!(
                previous.is_none_or(|previous| previous < name),
                "sorted by name"
            );
            previous = Some(name);
            files.insert(
                String::from_utf8(name.to_vec()).unwrap(),
                pack[offset..offset + size].to_vec(),
            );
        }
        files
    }

    #[test]
    fn pack_sorts_aligns_and_refuses_duplicates() {
        let files: [(&str, &[u8]); 3] = [
            ("ui/b.png", b"png"),
            ("a.bin", b"level"),
            ("stages/x/c.bin", b""),
        ];
        let files = unpack(&pack(&files).unwrap());
        assert_eq!(
            files.keys().collect::<Vec<_>>(),
            ["a.bin", "stages/x/c.bin", "ui/b.png"]
        );
        assert_eq!(files["a.bin"], b"level");
        assert_eq!(files["ui/b.png"], b"png");
        assert!(files["stages/x/c.bin"].is_empty());
        assert!(pack(&[("a.bin", &b"1"[..]), ("a.bin", &b"2"[..])]).is_err());
        let body = vec![7u8; 1000];
        let shared = pack(&[
            ("a.bin", &body[..]),
            ("b.bin", &body[..]),
            ("c.bin", &b"x"[..]),
        ])
        .unwrap();
        let single = pack(&[("a.bin", &body[..]), ("c.bin", &b"x"[..])]).unwrap();
        assert!(shared.len() < single.len() + body.len() / 2);
        let files = unpack(&shared);
        assert_eq!(files["a.bin"], body);
        assert_eq!(files["b.bin"], body);
        assert_eq!(files["c.bin"], b"x");
    }

    #[test]
    fn assemble_adds_data_to_the_game_vpk_and_refuses_bad_inputs() {
        let root = std::env::temp_dir().join(format!("mn9-vpk-test-{}", std::process::id()));
        let assets = root.join("assets");
        for (name, _) in data_files() {
            let path = assets.join(&name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, name.repeat(50)).unwrap();
        }
        // A staged Standard Ray bank with an optional reflection footer is packaged unchanged.
        let ray_level = "stages/ray/level.bin";
        let mut ray_data = b"MN9L".repeat(128);
        ray_data.extend_from_slice(b"MN9R");
        for value in [1, (-95.852234f32).to_bits(), 512, 512, 0, 1, 0] {
            ray_data.extend_from_slice(&value.to_le_bytes());
        }
        for name in export::RAY_STAGE_FILES {
            let path = assets.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(
                &path,
                if name == ray_level {
                    &ray_data
                } else {
                    &b"Ray bank"[..]
                },
            )
            .unwrap();
        }
        // An Ogg bank: neither LZ4 nor deflate shrink it.
        let noise = noise(300_000);
        fs::write(assets.join("select-audio.bin"), &noise).unwrap();
        let base = root.join("base.vpk");
        let mut writer = ZipWriter::new(File::create(&base).unwrap());
        for (name, body) in [
            ("eboot.bin", "elf"),
            ("sce_sys/param.sfo", "sfo"),
            ("data/ui/controls.png", "png"),
            ("data/ui/engine-intro.mp4", "older intro"),
        ] {
            writer
                .start_file(name, SimpleFileOptions::default())
                .unwrap();
            writer.write_all(body.as_bytes()).unwrap();
        }
        writer.finish().unwrap();
        let out = root.join("out.vpk");
        let quiet = export::console_report(true);
        let fractions = std::sync::Arc::new(std::sync::Mutex::new(Vec::new()));
        let recorded = fractions.clone();
        let report: Report =
            std::sync::Arc::new(move |_, done| recorded.lock().unwrap().push(done));
        assemble(
            &Base::File(base.clone()),
            &assets,
            &out,
            &Artwork::none(),
            &sub_report(&report, 0.5, 1.0),
        )
        .unwrap();
        let fractions = fractions.lock().unwrap().clone();
        assert!(fractions.iter().all(|done| (0.5..=1.0).contains(done)));
        assert_eq!(fractions.last(), Some(&1.0));
        let mut archive = ZipArchive::new(File::open(&out).unwrap()).unwrap();
        // The base's 3 entries, the LiveArea template, the engine intro in place of the base's and the data pack.
        assert_eq!(archive.len(), 3 + 3);
        let mut intro = archive.by_name("data/ui/engine-intro.mp4").unwrap();
        assert_eq!(intro.compression(), CompressionMethod::Stored);
        let mut video = Vec::new();
        intro.read_to_end(&mut video).unwrap();
        assert!(video == engine_intro::VITA.bytes && &video[4..8] == b"ftyp");
        drop(intro);
        let mut eboot = String::new();
        archive
            .by_name("eboot.bin")
            .unwrap()
            .read_to_string(&mut eboot)
            .unwrap();
        assert_eq!(eboot, "elf");
        let mut pack = Vec::new();
        archive
            .by_name(PACK)
            .unwrap()
            .read_to_end(&mut pack)
            .unwrap();
        let files = unpack(&pack);
        assert_eq!(
            files.len(),
            data_files().len() + export::RAY_STAGE_FILES.len()
        );
        assert_eq!(lz4_decode(&files[ray_level], ray_data.len()), ray_data);
        assert!(!files.contains_key(export::QUALITY_FILE));
        for name in crate::export::campaign::OUTPUTS
            .iter()
            .chain(crate::export::picture_stories::BASE_OUTPUTS)
        {
            assert!(files.contains_key(*name), "missing campaign asset {name}");
        }
        assert!(files.contains_key("gm29twin.bin") && files.contains_key("gm29event.bin"));
        let expected = "tutorial.bin".repeat(50);
        assert_eq!(
            lz4_decode(&files["tutorial.bin"], expected.len()),
            expected.as_bytes()
        );
        // Stage files and the selector banks go through file_read_all: packed too.
        let expected = "stages/egp/camera.bin".repeat(50);
        assert_eq!(
            lz4_decode(&files["stages/egp/camera.bin"], expected.len()),
            expected.as_bytes()
        );
        assert_eq!(files["select-audio.bin"], noise);
        assert_eq!(files["ui/I36.png"], "ui/I36.png".repeat(50).as_bytes());
        let none = Artwork::none();
        let built = Base::File(out.clone());
        assert!(assemble(&built, &assets, &root.join("again.vpk"), &none, &quiet).is_err());
        let base = Base::File(base);
        assert!(assemble(&base, &assets, &root.join("base.vpk"), &none, &quiet).is_err());
        let embedded: &'static [u8] =
            Box::leak(fs::read(root.join("base.vpk")).unwrap().into_boxed_slice());
        assemble(
            &Base::Embedded(embedded),
            &assets,
            &root.join("embedded.vpk"),
            &none,
            &quiet,
        )
        .unwrap();
        assert_eq!(
            ZipArchive::new(File::open(root.join("embedded.vpk")).unwrap())
                .unwrap()
                .len(),
            3 + 3
        );
        fs::remove_file(assets.join("zk30.bin")).unwrap();
        assert!(assemble(&base, &assets, &root.join("missing.vpk"), &none, &quiet).is_err());
        assert!(!root.join("missing.vpk").exists() && !root.join("missing.vpk.partial").exists());
        fs::remove_dir_all(&root).unwrap();
    }
}
