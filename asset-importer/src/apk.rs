//! Builds the installable Android APK: the game APK without data plus the exported files as
//! `assets/data/...`, aligned like zipalign and signed (APK Signature Scheme v2) with the
//! player's own key. The key is kept so that later rebuilds can update the installed game.

use std::fs;
use std::io::{Cursor, Read, Write};
use std::path::{Path, PathBuf};

use p256::ecdsa::signature::Signer;
use p256::ecdsa::{Signature, SigningKey};
use p256::elliptic_curve::rand_core::OsRng;
use sha2::{Digest, Sha256};
use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipWriter};

use crate::artwork::{Artwork, Choice};
use crate::engine_intro;
use crate::export::{self, sub_report, Report};
use crate::vpk::{data_files, optional_files, prepare, Base};

/// Native libraries stay uncompressed and are mapped straight from the APK, so they need
/// page alignment (16 KiB covers 4 KiB and 16 KiB page devices); other stored entries need 4.
const LIBRARY_ALIGNMENT: u16 = 16384;
const STORED_ALIGNMENT: u16 = 4;
const ECDSA_SHA256: u32 = 0x0201;
const V2_BLOCK_ID: u32 = 0x7109_871a;
const CHUNK: usize = 1 << 20;

pub fn assemble(
    base: &Base,
    assets: &Path,
    out: &Path,
    key: &Path,
    artwork: &Artwork,
    report: &Report,
) -> Result<(), String> {
    if base.replaced_by(out) {
        return Err("The output APK must not replace the game APK.".into());
    }
    let mut files = data_files();
    let quality = export::Quality::from_assets(assets)?;
    if quality == export::Quality::High {
        files.push((export::QUALITY_FILE.into(), false));
    }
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
    let mut archive = base.open("APK")?;
    let names: Vec<String> = archive.file_names().map(str::to_owned).collect();
    for required in ["AndroidManifest.xml", "classes.dex"] {
        if !names.iter().any(|name| name == required) {
            return Err(format!(
                "{} has no {required}; choose the game APK.",
                base.describe()
            ));
        }
    }
    if let Some(name) = names.iter().find(|name| {
        name.as_str() == "assets/data/quality.bin" || files
            .iter()
            .any(|(file, _)| name.strip_prefix("assets/data/") == Some(file.as_str()))
    }) {
        return Err(format!(
            "{} already contains game data ({name}); choose the APK without data.",
            base.describe()
        ));
    }
    let signer = load_or_create_key(key)?;

    let video = engine_intro::portable(quality);
    let intro = format!("assets/data/ui/{}", video.name);
    let mut writer = ZipWriter::new(Cursor::new(Vec::new()));
    let zip_error = |error: zip::result::ZipError| format!("{}: {error}", out.display());
    for index in 0..archive.len() {
        let mut entry = archive.by_index(index).map_err(zip_error)?;
        let name = entry.name().to_owned();
        if entry.is_dir() || is_old_signature(&name) || name == intro {
            continue;
        }
        let method = entry.compression();
        let mut bytes = Vec::with_capacity(entry.size() as usize);
        entry
            .read_to_end(&mut bytes)
            .map_err(|error| format!("{}: {name}: {error}", base.describe()))?;
        if let Some(icon) = launcher_icon_size(&name, &bytes).and_then(|size| artwork.launcher_icon(size)) {
            bytes = icon?;
        }
        let method = if method == CompressionMethod::Stored {
            CompressionMethod::Stored
        } else {
            CompressionMethod::Deflated
        };
        writer
            .start_file(name.as_str(), entry_options(&name, method))
            .map_err(zip_error)?;
        writer
            .write_all(&bytes)
            .map_err(|error| format!("{}: {error}", out.display()))?;
    }

    writer
        .start_file(intro.as_str(), entry_options(&intro, CompressionMethod::Stored))
        .map_err(zip_error)?;
    writer
        .write_all(video.bytes)
        .map_err(|error| format!("{}: {error}", out.display()))?;

    report(&format!("Compressing {} data files", files.len()), 0.0);
    let sizes: Vec<u64> = files
        .iter()
        .map(|(name, _)| fs::metadata(assets.join(name)).map_or(0, |meta| meta.len()))
        .collect();
    let total = sizes.iter().sum::<u64>().max(1) as f32;
    let payloads = prepare(assets, &files, &sizes, &|done| {
        report("", 0.5 * done / total)
    })?;
    let mut written = 0;
    for (number, (((name, _), (bytes, deflate)), size)) in
        files.iter().zip(payloads).zip(&sizes).enumerate()
    {
        report(
            &format!("[{}/{}] assets/data/{name}", number + 1, files.len()),
            0.5 + 0.45 * written as f32 / total,
        );
        written += size;
        let method = if deflate {
            CompressionMethod::Deflated
        } else {
            CompressionMethod::Stored
        };
        let path = format!("assets/data/{name}");
        writer
            .start_file(path.as_str(), entry_options(&path, method))
            .map_err(zip_error)?;
        writer
            .write_all(&bytes)
            .map_err(|error| format!("{}: {error}", out.display()))?;
    }
    let unsigned = writer.finish().map_err(zip_error)?.into_inner();

    report("Signing the APK", 0.95);
    let signed = sign(unsigned, &signer)?;
    let partial = out.with_extension("apk.partial");
    let result = fs::write(&partial, &signed)
        .map_err(|error| format!("{}: {error}", partial.display()))
        .and_then(|()| {
            fs::rename(&partial, out).map_err(|error| format!("{}: {error}", out.display()))
        });
    if result.is_err() {
        let _ = fs::remove_file(&partial);
    }
    report("", 1.0);
    result
}

pub fn build(
    source: &Path,
    dlc: export::DlcMode,
    quality: export::Quality,
    base: &Base,
    out: &Path,
    key: &Path,
    choice: &Choice,
    languages: &crate::language::Selection,
    report: &Report,
) -> Result<(), String> {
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
                quality,
                ray_reflection: false,
            },
            &sub_report(report, 0.0, EXPORT),
        )?;
        report("Building the APK", EXPORT);
        let artwork = Artwork::render(choice, &|message| report(message, EXPORT));
        assemble(base, &scratch, out, key, &artwork, &sub_report(report, EXPORT, 1.0))
    })();
    let _ = fs::remove_dir_all(&scratch);
    result
}

const EMBEDDED: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/base.apk"));

/// The game APK built into the importer or shipped next to it, if any.
pub fn default_base() -> Option<Base> {
    Base::find(EMBEDDED, ["mightyno9-base.apk", "mightyno9.apk"])
}

/// Output next to the game APK, never the game APK itself.
pub fn default_output(base: &Base) -> PathBuf {
    base.output("mightyno9.apk", "mightyno9-full.apk")
}

/// The signing key's default home: the per-user configuration folder.
pub fn default_key() -> Result<PathBuf, String> {
    if cfg!(windows) {
        let config = std::env::var_os("APPDATA")
            .map(PathBuf::from)
            .filter(|path| path.is_absolute())
            .or_else(|| std::env::home_dir().map(|home| home.join("AppData/Roaming")))
            .ok_or("Cannot find your per-user AppData folder for the APK signing key. Use apk --key FILE to specify a private location.")?;
        return Ok(config.join("mn9-asset-importer").join("apk-signing.key"));
    }
    let home = std::env::var_os("HOME")
        .map(PathBuf::from)
        .unwrap_or_default();
    let config = if cfg!(target_os = "macos") {
        home.join("Library/Application Support")
    } else {
        std::env::var_os("XDG_CONFIG_HOME")
            .map(PathBuf::from)
            .filter(|path| path.is_absolute())
            .unwrap_or_else(|| home.join(".config"))
    };
    Ok(config.join("mn9-asset-importer").join("apk-signing.key"))
}

fn entry_options(name: &str, method: CompressionMethod) -> SimpleFileOptions {
    let options = SimpleFileOptions::default()
        .compression_method(method)
        .large_file(false);
    if method != CompressionMethod::Stored {
        options
    } else if name.ends_with(".so") {
        options.with_alignment(LIBRARY_ALIGNMENT)
    } else {
        options.with_alignment(STORED_ALIGNMENT)
    }
}

/// JAR (v1) signature files of the base APK; they would not match the rebuilt APK.
fn is_old_signature(name: &str) -> bool {
    let Some(file) = name.strip_prefix("META-INF/") else {
        return false;
    };
    let upper = file.to_ascii_uppercase();
    upper == "MANIFEST.MF"
        || [".SF", ".RSA", ".DSA", ".EC"]
            .iter()
            .any(|suffix| upper.ends_with(suffix))
}

/// Size of the placeholder launcher icon, if `name` is one: the APK's only square PNG resources at the launcher
/// densities (release builds shorten resource paths to e.g. res/9w.png, so the size is what identifies them).
fn launcher_icon_size(name: &str, bytes: &[u8]) -> Option<u32> {
    if !name.starts_with("res/") || !name.ends_with(".png") || bytes.get(..8)? != b"\x89PNG\r\n\x1a\n" {
        return None;
    }
    let width = u32::from_be_bytes(bytes.get(16..20)?.try_into().ok()?);
    let height = u32::from_be_bytes(bytes.get(20..24)?.try_into().ok()?);
    (width == height && [48, 72, 96, 144, 192].contains(&width)).then_some(width)
}

/// The key file holds the raw 32-byte P-256 private scalar. Uses owner-only mode on Unix
/// and inherits the per-user configuration folder's access controls on Windows.
fn load_or_create_key(path: &Path) -> Result<SigningKey, String> {
    if path.exists() {
        let bytes = fs::read(path).map_err(|error| format!("{}: {error}", path.display()))?;
        return SigningKey::from_slice(&bytes)
            .map_err(|_| format!("{} is not an APK signing key", path.display()));
    }
    let key = SigningKey::random(&mut OsRng);
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|error| format!("{}: {error}", parent.display()))?;
    }
    let mut options = fs::OpenOptions::new();
    options.write(true).create_new(true);
    #[cfg(unix)]
    std::os::unix::fs::OpenOptionsExt::mode(&mut options, 0o600);
    options
        .open(path)
        .and_then(|mut file| file.write_all(&key.to_bytes()))
        .map_err(|error| format!("{}: {error}", path.display()))?;
    Ok(key)
}

/// Inserts an APK Signing Block holding a v2 signature in front of the central directory.
fn sign(mut apk: Vec<u8>, key: &SigningKey) -> Result<Vec<u8>, String> {
    const EOCD: usize = 22;
    let eocd = apk
        .len()
        .checked_sub(EOCD)
        .filter(|&at| apk[at..at + 4] == [0x50, 0x4b, 0x05, 0x06])
        .ok_or("the rebuilt APK has no end of central directory record")?;
    let directory_size = u32_at(&apk, eocd + 12) as usize;
    let directory = u32_at(&apk, eocd + 16) as usize;
    if directory == u32::MAX as usize || directory + directory_size != eocd {
        return Err("the rebuilt APK is too large to sign".into());
    }

    // The EOCD's directory offset already equals where the signing block will start.
    let digest = content_digest(&[
        &apk[..directory],
        &apk[directory..eocd],
        &apk[eocd..],
    ]);
    let public_key = public_key_info(key);
    let certificate = certificate(key, &public_key);

    let mut signed_data = Vec::new();
    put_prefixed(&mut signed_data, &prefixed(&{
        let mut entry = ECDSA_SHA256.to_le_bytes().to_vec();
        put_prefixed(&mut entry, &digest);
        entry
    }));
    put_prefixed(&mut signed_data, &prefixed(&certificate));
    put_prefixed(&mut signed_data, &[]);

    let signature: Signature = key.sign(&signed_data);
    let mut signer = Vec::new();
    put_prefixed(&mut signer, &signed_data);
    put_prefixed(&mut signer, &prefixed(&{
        let mut entry = ECDSA_SHA256.to_le_bytes().to_vec();
        put_prefixed(&mut entry, &signature_der(&signature));
        entry
    }));
    put_prefixed(&mut signer, &public_key);
    let value = prefixed(&prefixed(&signer));

    let pair_len = 4 + value.len() as u64;
    let block_size = 8 + pair_len + 8 + 16;
    let mut block = Vec::with_capacity(block_size as usize + 8);
    block.extend_from_slice(&block_size.to_le_bytes());
    block.extend_from_slice(&pair_len.to_le_bytes());
    block.extend_from_slice(&V2_BLOCK_ID.to_le_bytes());
    block.extend_from_slice(&value);
    block.extend_from_slice(&block_size.to_le_bytes());
    block.extend_from_slice(b"APK Sig Block 42");

    let moved = u32::try_from(directory + block.len())
        .map_err(|_| "the rebuilt APK is too large to sign")?;
    apk[eocd + 16..eocd + 20].copy_from_slice(&moved.to_le_bytes());
    apk.splice(directory..directory, block);
    Ok(apk)
}

fn content_digest(sections: &[&[u8]]) -> Vec<u8> {
    let chunks: Vec<&[u8]> = sections
        .iter()
        .flat_map(|section| section.chunks(CHUNK))
        .collect();
    let digests: Vec<[u8; 32]> = std::thread::scope(|scope| {
        let workers = std::thread::available_parallelism().map_or(4, |count| count.get());
        let per = chunks.len().div_ceil(workers).max(1);
        let handles: Vec<_> = chunks
            .chunks(per)
            .map(|group| {
                scope.spawn(move || {
                    group
                        .iter()
                        .map(|chunk| {
                            let mut hash = Sha256::new();
                            hash.update([0xa5]);
                            hash.update((chunk.len() as u32).to_le_bytes());
                            hash.update(chunk);
                            hash.finalize().into()
                        })
                        .collect::<Vec<[u8; 32]>>()
                })
            })
            .collect();
        handles
            .into_iter()
            .flat_map(|handle| handle.join().expect("digest worker"))
            .collect()
    });
    let mut hash = Sha256::new();
    hash.update([0x5a]);
    hash.update((digests.len() as u32).to_le_bytes());
    for digest in &digests {
        hash.update(digest);
    }
    hash.finalize().to_vec()
}

fn u32_at(bytes: &[u8], at: usize) -> u32 {
    u32::from_le_bytes(bytes[at..at + 4].try_into().unwrap())
}

fn prefixed(bytes: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(bytes.len() + 4);
    put_prefixed(&mut out, bytes);
    out
}

fn put_prefixed(out: &mut Vec<u8>, bytes: &[u8]) {
    out.extend_from_slice(&(bytes.len() as u32).to_le_bytes());
    out.extend_from_slice(bytes);
}

// --- Minimal DER for a self-signed P-256 certificate ---

const OID_EC_PUBLIC_KEY: &[u8] = &[0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01];
const OID_PRIME256V1: &[u8] = &[0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07];
const OID_ECDSA_SHA256: &[u8] = &[0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x02];
const OID_COMMON_NAME: &[u8] = &[0x55, 0x04, 0x03];

fn der(tag: u8, content: &[u8]) -> Vec<u8> {
    let mut out = vec![tag];
    let len = content.len();
    if len < 0x80 {
        out.push(len as u8);
    } else {
        let bytes: Vec<u8> = len
            .to_be_bytes()
            .into_iter()
            .skip_while(|&byte| byte == 0)
            .collect();
        out.push(0x80 | bytes.len() as u8);
        out.extend_from_slice(&bytes);
    }
    out.extend_from_slice(content);
    out
}

fn sequence(parts: &[&[u8]]) -> Vec<u8> {
    der(0x30, &parts.concat())
}

fn unsigned_integer(bytes: &[u8]) -> Vec<u8> {
    let trimmed: Vec<u8> = bytes.iter().copied().skip_while(|&byte| byte == 0).collect();
    let mut content = if trimmed.first().is_some_and(|&byte| byte & 0x80 != 0) {
        vec![0]
    } else {
        Vec::new()
    };
    content.extend_from_slice(if trimmed.is_empty() { &[0] } else { &trimmed });
    der(0x02, &content)
}

fn bit_string(bytes: &[u8]) -> Vec<u8> {
    der(0x03, &[&[0u8][..], bytes].concat())
}

fn public_key_info(key: &SigningKey) -> Vec<u8> {
    let point = key.verifying_key().to_encoded_point(false);
    sequence(&[
        &sequence(&[&der(0x06, OID_EC_PUBLIC_KEY), &der(0x06, OID_PRIME256V1)]),
        &bit_string(point.as_bytes()),
    ])
}

fn signature_der(signature: &Signature) -> Vec<u8> {
    let bytes = signature.to_bytes();
    sequence(&[&unsigned_integer(&bytes[..32]), &unsigned_integer(&bytes[32..])])
}

/// Deterministic for a given key (fixed validity, serial from the key, RFC 6979 signature),
/// so every rebuild carries the same signer certificate.
fn certificate(key: &SigningKey, public_key: &[u8]) -> Vec<u8> {
    let algorithm = sequence(&[&der(0x06, OID_ECDSA_SHA256)]);
    let name = sequence(&[&der(
        0x31,
        &sequence(&[
            &der(0x06, OID_COMMON_NAME),
            &der(0x0c, b"Mighty No. 9 port (local build)"),
        ]),
    )]);
    let serial = &Sha256::digest(public_key)[..16];
    let validity = sequence(&[
        &der(0x17, b"250101000000Z"),
        &der(0x18, b"21241231235959Z"),
    ]);
    let tbs = sequence(&[
        &der(0xa0, &der(0x02, &[2])),
        &unsigned_integer(serial),
        &algorithm,
        &name,
        &validity,
        &name,
        public_key,
    ]);
    let signature: Signature = key.sign(&tbs);
    sequence(&[&tbs, &algorithm, &bit_string(&signature_der(&signature))])
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn quality_metadata_is_apk_only_and_standard_has_no_marker() {
        let fixture = export::quality_tests::Fixture::new();
        let assets = fixture.0.join("assets");
        for (name, _) in data_files() {
            let path = assets.join(name);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, b"test bank").unwrap();
        }
        fs::write(assets.join("stages/oil/items.bin"), b"Oil items").unwrap();
        let base_path = fixture.0.join("base.apk");
        let mut writer = ZipWriter::new(Cursor::new(Vec::new()));
        for name in ["AndroidManifest.xml", "classes.dex", "lib/arm64-v8a/libmain.so"] {
            writer.start_file(name, SimpleFileOptions::default()).unwrap();
            writer.write_all(b"base").unwrap();
        }
        fs::write(&base_path, writer.finish().unwrap().into_inner()).unwrap();
        let base = Base::File(base_path);
        let out = fixture.0.join("out.apk");
        let key = fixture.0.join("key");
        let report = export::console_report(true);
        let artwork = Artwork::none();
        assemble(&base, &assets, &out, &key, &artwork, &report).unwrap();
        let standard = fs::read(&out).unwrap();
        let mut archive = zip::ZipArchive::new(Cursor::new(&standard)).unwrap();
        assert!(archive.by_name("assets/data/quality.bin").is_err());
        assert!(archive.by_name("assets/data/beck.bin").is_ok());
        assert!(archive.by_name("assets/data/ui/engine-intro.mpg").is_ok());
        assert!(archive.by_name("assets/data/ui/engine-intro-hq.mpg").is_err());
        assert!(archive.by_name("assets/data/stages/mine/cut4.bin").is_err());
        let colo_cinematics = ["aviator.bin", "cameo.bin", "opening.bin"];
        for name in colo_cinematics {
            assert!(archive
                .by_name(&format!("assets/data/stages/colo/{name}"))
                .is_err());
        }
        let mut oil_items = Vec::new();
        archive
            .by_name("assets/data/stages/oil/items.bin")
            .unwrap()
            .read_to_end(&mut oil_items)
            .unwrap();
        assert_eq!(oil_items, b"Oil items");
        assemble(&base, &assets, &out, &key, &artwork, &report).unwrap();
        assert_eq!(fs::read(&out).unwrap(), standard);

        fs::write(assets.join(export::QUALITY_FILE), export::HIGH_QUALITY_MARKER).unwrap();
        fs::write(assets.join("stages/mine/cut4.bin"), b"Deep Mine pillar").unwrap();
        for name in colo_cinematics {
            fs::write(assets.join("stages/colo").join(name), name.as_bytes()).unwrap();
        }
        assemble(&base, &assets, &out, &key, &artwork, &report).unwrap();
        let bytes = fs::read(&out).unwrap();
        let mut archive = zip::ZipArchive::new(Cursor::new(bytes)).unwrap();
        let mut marker = Vec::new();
        archive.by_name("assets/data/quality.bin").unwrap().read_to_end(&mut marker).unwrap();
        assert_eq!(marker, b"MN9HQ001");
        assert!(archive.by_name("assets/data/ui/engine-intro-hq.mpg").is_ok());
        assert!(archive.by_name("assets/data/ui/engine-intro.mpg").is_err());
        for name in colo_cinematics {
            let mut asset = Vec::new();
            archive
                .by_name(&format!("assets/data/stages/colo/{name}"))
                .unwrap()
                .read_to_end(&mut asset)
                .unwrap();
            assert_eq!(asset, name.as_bytes());
        }
        let mut pillar = Vec::new();
        archive
            .by_name("assets/data/stages/mine/cut4.bin")
            .unwrap()
            .read_to_end(&mut pillar)
            .unwrap();
        assert_eq!(pillar, b"Deep Mine pillar");
        let vpk = fixture.0.join("out.vpk");
        assert!(crate::vpk::assemble(&base, &assets, &vpk, &artwork, &report)
            .unwrap_err().contains("Vita does not support High Quality"));
        assert!(!vpk.exists());
        fs::write(assets.join(export::QUALITY_FILE), b"MN9HQ001\n").unwrap();
        assert!(assemble(&base, &assets, &out, &key, &artwork, &report)
            .unwrap_err().contains("invalid quality metadata"));

        fs::remove_file(assets.join(export::QUALITY_FILE)).unwrap();
        let mut writer = ZipWriter::new(Cursor::new(Vec::new()));
        for name in ["AndroidManifest.xml", "classes.dex", "assets/data/quality.bin"] {
            writer.start_file(name, SimpleFileOptions::default()).unwrap();
            writer.write_all(b"MN9HQ001").unwrap();
        }
        let marked_base = fixture.0.join("marked-base.apk");
        fs::write(&marked_base, writer.finish().unwrap().into_inner()).unwrap();
        assert!(assemble(&Base::File(marked_base), &assets, &out, &key, &artwork, &report)
            .unwrap_err().contains("already contains game data"));
    }

    #[test]
    fn launcher_icons_by_png_size() {
        let png = |w: u32, h: u32| {
            let mut bytes = b"\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR".to_vec();
            bytes.extend(w.to_be_bytes());
            bytes.extend(h.to_be_bytes());
            bytes
        };
        assert_eq!(launcher_icon_size("res/mipmap-mdpi-v4/ic_launcher.png", &png(48, 48)), Some(48));
        assert_eq!(launcher_icon_size("res/9w.png", &png(192, 192)), Some(192));
        assert_eq!(launcher_icon_size("res/9w.png", &png(192, 96)), None);
        assert_eq!(launcher_icon_size("res/9w.png", &png(64, 64)), None);
        assert_eq!(launcher_icon_size("assets/data/a.png", &png(48, 48)), None);
        assert_eq!(launcher_icon_size("res/9w.png", b"not a png at all, really"), None);
    }
}
