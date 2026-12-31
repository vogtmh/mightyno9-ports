//! Builds an Apple Silicon app and its drag-to-Applications install folder.

use std::path::{Path, PathBuf};

use crate::{export, language, vpk};

pub(super) const INSTALL_FOLDER: &str = "Mighty No. 9 - Install";

#[cfg(all(target_arch = "aarch64", target_os = "macos"))]
pub(super) fn default_base() -> Option<vpk::Base> {
    const EMBEDDED: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/base-macos.zip"));
    if !EMBEDDED.is_empty() {
        return Some(vpk::Base::Embedded(EMBEDDED));
    }
    let exe = std::env::current_exe().ok()?;
    let path = exe.parent()?.join("mightyno9-base-macos.zip");
    path.is_file().then_some(vpk::Base::File(path))
}

#[cfg(not(all(target_arch = "aarch64", target_os = "macos")))]
pub(super) fn default_base() -> Option<vpk::Base> {
    None
}

pub(super) fn downloads_dir() -> Option<PathBuf> {
    std::env::var_os("HOME")
        .map(PathBuf::from)
        .filter(|home| home.is_absolute())
        .map(|home| home.join("Downloads"))
}

pub(super) fn default_output() -> PathBuf {
    // The executable may live inside the signed importer app; never default to writing beside it.
    downloads_dir()
        .filter(|dir| dir.is_dir())
        .unwrap_or_else(|| PathBuf::from("."))
        .join(INSTALL_FOLDER)
}

#[cfg(all(target_arch = "aarch64", target_os = "macos"))]
pub(super) fn build(
    source: &Path,
    dlc: export::DlcMode,
    base: &vpk::Base,
    out: &Path,
    languages: &language::Selection,
    report: &export::Report,
) -> Result<(), String> {
    native::stage_install(out, |app| {
        report("Unpacking the macOS app template", 0.0);
        native::unpack_template(base, app)?;
        export::run(
            &export::Options {
                source: source.to_path_buf(),
                out: app.join("Contents/Resources/data"),
                only: Vec::new(),
                dlc,
                languages: languages.clone(),
                quality: export::Quality::High,
                ray_reflection: false,
            },
            &export::sub_report(report, 0.0, 0.94),
        )?;
        crate::engine_intro::install(&app.join("Contents/Resources/data"))?;
        native::install_icon(app, source, native::steamgrid_icon, &|message| {
            report(message, 0.94);
        })?;
        report("Signing the macOS app", 0.96);
        let sign = ["--force", "--sign", "-"];
        run_tool("/usr/bin/codesign", &sign, &app.join(native::SDL2))?;
        run_tool("/usr/bin/codesign", &sign, app)?;
        report("Verifying the macOS app signature", 0.98);
        run_tool(
            "/usr/bin/codesign",
            &["--verify", "--deep", "--strict"],
            app,
        )
    })?;
    report("", 1.0);
    Ok(())
}

#[cfg(not(all(target_arch = "aarch64", target_os = "macos")))]
pub(super) fn build(
    _source: &Path,
    _dlc: export::DlcMode,
    _base: &vpk::Base,
    _out: &Path,
    _languages: &language::Selection,
    _report: &export::Report,
) -> Result<(), String> {
    Err("Building the macOS app requires the Apple Silicon macOS importer.".into())
}

#[cfg(target_os = "macos")]
pub(super) fn open_folder(out: &Path) -> Result<(), String> {
    let folder = out
        .canonicalize()
        .map_err(|error| format!("{}: {error}", out.display()))?;
    run_tool("/usr/bin/open", &[], &folder)
}

#[cfg(not(target_os = "macos"))]
pub(super) fn open_folder(_out: &Path) -> Result<(), String> {
    Err("Opening the macOS install folder in Finder is only supported on macOS.".into())
}

#[cfg(target_os = "macos")]
fn run_tool(tool: &str, args: &[&str], path: &Path) -> Result<(), String> {
    let context = || format!("{tool} {} ({})", args.join(" "), path.display());
    let output = std::process::Command::new(tool)
        .args(args)
        .arg(path)
        .output()
        .map_err(|error| format!("{}: {error}", context()))?;
    if output.status.success() {
        return Ok(());
    }
    let detail = if output.stderr.is_empty() {
        &output.stdout
    } else {
        &output.stderr
    };
    let detail = String::from_utf8_lossy(detail);
    Err(format!(
        "{} failed ({}): {}",
        context(),
        output.status,
        detail.trim()
    ))
}

#[cfg(all(target_arch = "aarch64", target_os = "macos"))]
mod native {
    use std::ffi::{c_char, c_int, c_uint, CString};
    use std::fs::{self, DirBuilder, File, Permissions};
    use std::io::{self, Read, Seek, SeekFrom};
    use std::os::unix::ffi::OsStrExt;
    use std::os::unix::fs::{symlink, DirBuilderExt, PermissionsExt};
    use std::path::{Path, PathBuf};
    use std::process::Command;
    use std::sync::atomic::{AtomicUsize, Ordering};

    use zip::ZipArchive;

    use crate::artwork::{self, Slot};
    use crate::export::Platform;
    use crate::vpk::Base;

    const APP: &str = "Mighty No. 9.app";
    const MAIN: &str = "Contents/MacOS/mightyno9";
    pub(super) const SDL2: &str = "Contents/Frameworks/SDL2.dylib";
    const ICON: &str = "Contents/Resources/mightyno9.icns";
    const TEMPLATE: [&str; 6] = [
        "Contents/Info.plist",
        MAIN,
        SDL2,
        "Contents/Resources/LICENSE",
        "Contents/Resources/SDL2-LICENSE.txt",
        ICON,
    ];

    fn at<T>(path: &Path, result: io::Result<T>) -> Result<T, String> {
        result.map_err(|error| format!("{}: {error}", path.display()))
    }

    fn steam_icon(source: &Path) -> Option<Vec<u8>> {
        let (root, platform) = crate::normalize_source(source).ok()?;
        if platform != Platform::Mac {
            return None;
        }
        let contents = root.join("MN9Game.app/Contents");
        let plist = Command::new("/usr/bin/plutil")
            .args([
                "-extract",
                "CFBundleIconFile",
                "raw",
                "-expect",
                "string",
                "-o",
                "-",
            ])
            .arg(contents.join("Info.plist"))
            .output()
            .ok()?;
        if !plist.status.success() {
            return None;
        }
        let name = std::str::from_utf8(&plist.stdout).ok()?.trim();
        if Path::new(name).file_name()?.to_str()? != name {
            return None;
        }
        let mut path = contents.join("Resources").join(name);
        if path.extension().is_none() {
            path.set_extension("icns");
        }
        if !path.is_file() {
            return None;
        }
        let info = Command::new("/usr/bin/sips")
            .args(["-g", "format", "-g", "pixelWidth"])
            .arg(&path)
            .output()
            .ok()?;
        let properties = std::str::from_utf8(&info.stdout).ok()?;
        let has_image = properties.lines().any(|line| {
            line.trim()
                .strip_prefix("pixelWidth: ")
                .and_then(|width| width.parse::<u32>().ok())
                .is_some_and(|width| width > 0)
        });
        if !info.status.success()
            || !has_image
            || !properties.lines().any(|line| line.trim() == "format: icns")
        {
            return None;
        }
        fs::read(path).ok()
    }

    pub(super) fn steamgrid_icon() -> Result<Vec<u8>, String> {
        let img = artwork::load(Slot::Bubble, &artwork::Source::Default)?;
        make_icon(&img)
    }

    fn make_icon(img: &image::RgbaImage) -> Result<Vec<u8>, String> {
        let scratch = Stage::new(&std::env::temp_dir())?;
        let iconset = scratch.0.join("icon.iconset");
        at(&iconset, fs::create_dir(&iconset))?;
        for size in [16, 32, 128, 256, 512] {
            for (scale, suffix) in [(1, ""), (2, "@2x")] {
                let path = iconset.join(format!("icon_{size}x{size}{suffix}.png"));
                at(
                    &path,
                    fs::write(&path, artwork::launcher_icon_png(img, size * scale)?),
                )?;
            }
        }
        super::run_tool("/usr/bin/iconutil", &["--convert", "icns"], &iconset)?;
        let output = scratch.0.join("icon.icns");
        at(&output, fs::read(&output))
    }

    pub(super) fn install_icon(
        app: &Path,
        source: &Path,
        steamgrid: impl FnOnce() -> Result<Vec<u8>, String>,
        log: &dyn Fn(&str),
    ) -> Result<(), String> {
        let bytes = if let Some(bytes) = steam_icon(source) {
            log("Using the original Steam macOS app icon");
            bytes
        } else {
            log("Looking up the macOS app icon on SteamGridDB");
            match steamgrid() {
                Ok(bytes) => {
                    log(&format!(
                        "Using the SteamGridDB icon by {}",
                        Slot::Bubble.default_author()
                    ));
                    bytes
                }
                Err(error) => {
                    log(&format!("Keeping the built-in macOS app icon: {error}"));
                    return Ok(());
                }
            }
        };
        let path = app.join(ICON);
        at(&path, fs::write(&path, bytes))
    }

    pub(super) fn unpack_template(base: &Base, app: &Path) -> Result<(), String> {
        let template_error =
            |error: &dyn std::fmt::Display| format!("{}: {error}", base.describe());
        let archive = base.open("macOS template ZIP")?;
        let start = archive.central_directory_start();
        let mut reader = archive.into_inner();
        let central =
            check_directory(&mut reader, start).map_err(|error| template_error(&error))?;
        let mut archive = ZipArchive::new(reader).map_err(|error| template_error(&error))?;
        let mut local = [0; TEMPLATE.len()];

        for (index, name) in TEMPLATE.into_iter().enumerate() {
            let mut entry = archive
                .by_name(name)
                .map_err(|error| template_error(&error))?;
            if entry.central_header_start() != central[index] {
                return Err(template_error(&format_args!(
                    "inconsistent ZIP name for {name}"
                )));
            }
            local[index] = entry.header_start();
            // Some ZIP writers omit the Unix file type bits for ordinary files.
            if entry
                .unix_mode()
                .is_some_and(|mode| !matches!(mode & 0o170000, 0 | 0o100000))
            {
                return Err(template_error(&format_args!(
                    "{name} is not a regular file"
                )));
            }
            let path = app.join(name);
            let parent = path.parent().expect("template file has a parent");
            at(parent, fs::create_dir_all(parent))?;
            let mut file = at(&path, File::create_new(&path))?;
            let written = at(&path, io::copy(&mut entry, &mut file))?;
            if written != entry.size() {
                return Err(template_error(&format_args!(
                    "incorrect ZIP size for {name}"
                )));
            }
            let mode = if name == MAIN { 0o755 } else { 0o644 };
            at(&path, file.set_permissions(Permissions::from_mode(mode)))?;
        }
        let mut reader = archive.into_inner();
        for (name, offset) in TEMPLATE.into_iter().zip(local) {
            check_local_name(&mut reader, offset, name).map_err(|error| template_error(&error))?;
        }
        Ok(())
    }

    // ZipArchive only uses central directory names; reject contradictory local names too.
    fn check_local_name(
        reader: &mut (impl Read + Seek),
        offset: u64,
        name: &str,
    ) -> io::Result<()> {
        let mut header = [0; 30];
        reader.seek(SeekFrom::Start(offset))?;
        reader.read_exact(&mut header)?;
        let len = usize::from(u16::from_le_bytes([header[26], header[27]]));
        if &header[..4] == b"PK\x03\x04" && len == name.len() {
            let mut raw = vec![0; len];
            reader.read_exact(&mut raw)?;
            if raw == name.as_bytes() {
                return Ok(());
            }
        }
        Err(io::Error::new(
            io::ErrorKind::InvalidData,
            format!("inconsistent local ZIP name for {name}"),
        ))
    }

    // ZipArchive indexes by name, hiding duplicate central directory records. Check the raw
    // records first, then let ZipArchive handle metadata, decompression and CRC verification.
    fn check_directory(
        reader: &mut (impl Read + Seek),
        start: u64,
    ) -> Result<[u64; TEMPLATE.len()], String> {
        let read_error = |error: io::Error| format!("invalid ZIP central directory: {error}");
        let mut offsets = [None; TEMPLATE.len()];
        let mut offset = start;
        reader.seek(SeekFrom::Start(start)).map_err(read_error)?;
        loop {
            let mut magic = [0; 4];
            reader.read_exact(&mut magic).map_err(read_error)?;
            match &magic {
                b"PK\x05\x06" | b"PK\x06\x06" => break, // ZIP or ZIP64 end record
                b"PK\x01\x02" => (),
                _ => return Err("invalid ZIP central directory header".into()),
            }
            let mut header = [0; 42]; // remainder of the fixed-size file header
            reader.read_exact(&mut header).map_err(read_error)?;
            let field = |at| u16::from_le_bytes([header[at], header[at + 1]]);
            let mut name = vec![0; usize::from(field(24))];
            reader.read_exact(&mut name).map_err(read_error)?;
            let index = TEMPLATE
                .iter()
                .position(|path| path.as_bytes() == name)
                .ok_or_else(|| {
                    format!(
                        "unexpected template entry {:?}",
                        String::from_utf8_lossy(&name)
                    )
                })?;
            if offsets[index].replace(offset).is_some() {
                return Err(format!("duplicate template entry {}", TEMPLATE[index]));
            }
            if header[34] & 0x10 != 0 {
                // DOS directory attribute.
                return Err(format!("{} is not a regular file", TEMPLATE[index]));
            }
            let skip = i64::from(field(26)) + i64::from(field(28)); // extra field and comment
            offset = reader.seek(SeekFrom::Current(skip)).map_err(read_error)?;
        }
        let mut found = [0; TEMPLATE.len()];
        for (index, (name, offset)) in TEMPLATE.into_iter().zip(offsets).enumerate() {
            found[index] = offset.ok_or_else(|| {
                let mut error = format!("missing template entry {name}");
                if name == ICON {
                    error.push_str("; regenerate the macOS template with ./build.sh dev macos-template and rebuild the importer with ./build.sh dev importer");
                }
                error
            })?;
        }
        Ok(found)
    }

    pub(super) fn stage_install(
        out: &Path,
        populate: impl FnOnce(&Path) -> Result<(), String>,
    ) -> Result<(), String> {
        let name = out
            .file_name()
            .ok_or_else(|| format!("{}: choose a new install folder", out.display()))?;
        let parent = out
            .parent()
            .filter(|path| !path.as_os_str().is_empty())
            .unwrap_or(Path::new("."));
        let parent = at(parent, parent.canonicalize())?;
        let out = parent.join(name);
        match fs::symlink_metadata(&out) {
            Ok(_) => return Err(output_exists(&out)),
            Err(error) if error.kind() == io::ErrorKind::NotFound => (),
            Err(error) => return at(&out, Err(error)),
        }

        let stage = Stage::new(&parent)?;
        let install = stage.0.join("install");
        at(&install, fs::create_dir(&install))?;
        populate(&install.join(APP))?;
        let link = install.join("Applications");
        at(&link, symlink("/Applications", &link))?;
        match rename_exclusive(&install, &out) {
            Err(error) if error.kind() == io::ErrorKind::AlreadyExists => Err(output_exists(&out)),
            result => at(&out, result),
        }
    }

    fn output_exists(out: &Path) -> String {
        format!(
            "{} already exists; choose a new install folder.",
            out.display()
        )
    }

    struct Stage(PathBuf);

    impl Stage {
        fn new(parent: &Path) -> Result<Self, String> {
            static NEXT: AtomicUsize = AtomicUsize::new(0);
            let mut builder = DirBuilder::new();
            builder.mode(0o700);
            for _ in 0..128 {
                let id = NEXT.fetch_add(1, Ordering::Relaxed);
                let path = parent.join(format!(".mn9-macos-{}-{id}", std::process::id()));
                match builder.create(&path) {
                    Ok(()) => return Ok(Self(path)),
                    Err(error) if error.kind() == io::ErrorKind::AlreadyExists => continue,
                    Err(error) => return at(&path, Err(error)),
                }
            }
            Err(format!(
                "Could not create a private staging folder in {}",
                parent.display()
            ))
        }
    }

    impl Drop for Stage {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    fn rename_exclusive(from: &Path, to: &Path) -> io::Result<()> {
        const RENAME_EXCL: c_uint = 0x0000_0004;
        unsafe extern "C" {
            fn renamex_np(from: *const c_char, to: *const c_char, flags: c_uint) -> c_int;
        }
        let from = CString::new(from.as_os_str().as_bytes())?;
        let to = CString::new(to.as_os_str().as_bytes())?;
        // Both path pointers remain valid and NUL-terminated for the call.
        if unsafe { renamex_np(from.as_ptr(), to.as_ptr(), RENAME_EXCL) } != 0 {
            return Err(io::Error::last_os_error());
        }
        Ok(())
    }

    #[cfg(test)]
    mod tests {
        use super::*;
        use std::io::{Cursor, Write};
        use std::os::unix::fs::MetadataExt;
        use zip::write::SimpleFileOptions;
        use zip::ZipWriter;

        fn zip(names: &[&str], link: Option<&str>) -> Vec<u8> {
            let mut zip = ZipWriter::new(Cursor::new(Vec::new()));
            let options = SimpleFileOptions::default().unix_permissions(0o600);
            for &name in names {
                if Some(name) == link {
                    zip.add_symlink(name, "/Applications", options).unwrap();
                } else {
                    zip.start_file(name, options).unwrap();
                    zip.write_all(b"fixture").unwrap();
                }
            }
            zip.finish().unwrap().into_inner()
        }

        fn fixture(dir: &Path, bytes: Vec<u8>) -> Base {
            let path = dir.join("base.zip");
            fs::write(&path, bytes).unwrap();
            Base::File(path)
        }

        #[test]
        fn publishes_only_app_and_applications_link() {
            let temp = Stage::new(&std::env::temp_dir()).unwrap();
            let out = temp.0.join("output");
            let base = fixture(&temp.0, zip(&TEMPLATE, None));
            stage_install(&out, |app| {
                unpack_template(&base, app)?;
                assert!(!out.exists());
                let data = app.join("Contents/Resources/data");
                fs::create_dir(&data).unwrap();
                fs::write(data.join("quality.bin"), crate::export::HIGH_QUALITY_MARKER).unwrap();
                Ok(())
            })
            .unwrap();
            let app = out.join(APP);
            assert_eq!(fs::read_dir(&out).unwrap().count(), 2);
            assert_eq!(
                fs::read_link(out.join("Applications")).unwrap(),
                Path::new("/Applications")
            );
            for name in TEMPLATE {
                assert_eq!(fs::read(app.join(name)).unwrap(), b"fixture");
            }
            assert_eq!(
                fs::metadata(app.join(MAIN)).unwrap().permissions().mode() & 0o777,
                0o755
            );
            assert!(app.join("Contents/Resources/data/quality.bin").is_file());
            assert_eq!(fs::read_dir(&temp.0).unwrap().count(), 2); // base and output, no stage
        }

        #[test]
        fn uses_steam_bundle_icon_without_downloading() {
            let temp = Stage::new(&std::env::temp_dir()).unwrap();
            let source = temp.0.join("source");
            let cooked = source.join(Platform::Mac.cooked());
            fs::create_dir_all(&cooked).unwrap();
            let contents = source.join("MN9Game.app/Contents");
            fs::write(
                contents.join("Info.plist"),
                r#"<?xml version="1.0"?><plist version="1.0"><dict><key>CFBundleIconFile</key><string>Original</string></dict></plist>"#,
            )
            .unwrap();
            let icon = make_icon(&image::RgbaImage::from_pixel(
                32,
                32,
                image::Rgba([1, 2, 3, 255]),
            ))
            .unwrap();
            assert!(icon.starts_with(b"icns"));
            let steam_path = contents.join("Resources/Original.icns");
            fs::write(&steam_path, &icon).unwrap();

            let app = temp.0.join(APP);
            let base = fixture(&temp.0, zip(&TEMPLATE, None));
            unpack_template(&base, &app).unwrap();
            install_icon(&app, &cooked, || panic!("should not download"), &|_| {}).unwrap();
            assert_eq!(fs::read(app.join(ICON)).unwrap(), icon);

            fs::write(steam_path, b"invalid icon").unwrap();
            fs::write(app.join(ICON), b"placeholder").unwrap();
            install_icon(&app, &cooked, || Ok(icon.clone()), &|_| {}).unwrap();
            assert_eq!(fs::read(app.join(ICON)).unwrap(), icon);
        }

        #[test]
        fn keeps_template_icon_when_download_is_unavailable() {
            let temp = Stage::new(&std::env::temp_dir()).unwrap();
            let source = temp.0.join("source");
            fs::create_dir_all(source.join(Platform::Windows.cooked())).unwrap();
            let app = temp.0.join(APP);
            let base = fixture(&temp.0, zip(&TEMPLATE, None));
            unpack_template(&base, &app).unwrap();
            install_icon(&app, &source, || Err("offline".into()), &|_| {}).unwrap();
            assert_eq!(fs::read(app.join(ICON)).unwrap(), b"fixture");
        }

        #[test]
        fn rejects_invalid_templates_without_publishing() {
            let temp = Stage::new(&std::env::temp_dir()).unwrap();
            let out = temp.0.join("output");
            let other = "Contents/Info.plis!";
            let mut duplicate = zip(&[TEMPLATE.as_slice(), &[other]].concat(), None);
            for index in (0..=duplicate.len() - other.len()).rev() {
                if &duplicate[index..index + other.len()] == other.as_bytes() {
                    duplicate[index..index + other.len()].copy_from_slice(TEMPLATE[0].as_bytes());
                }
            }
            let mut local_traversal = zip(&TEMPLATE, None);
            // Rewrite the first local header, leaving its central directory name intact.
            local_traversal[30..30 + TEMPLATE[0].len()].copy_from_slice(b"Contents/../escape!");
            for (bytes, expected) in [
                (
                    zip(&TEMPLATE[..TEMPLATE.len() - 1], None),
                    "regenerate the macOS template with ./build.sh dev macos-template",
                ),
                (
                    zip(
                        &[TEMPLATE.as_slice(), &["Contents/../escaped"]].concat(),
                        None,
                    ),
                    "unexpected template entry",
                ),
                (
                    zip(&[TEMPLATE.as_slice(), &["Contents/MacOS/"]].concat(), None),
                    "unexpected template entry",
                ),
                (zip(&TEMPLATE, Some(SDL2)), "not a regular file"),
                (zip(&TEMPLATE, Some(ICON)), "not a regular file"),
                (duplicate, "duplicate template entry"),
                (local_traversal, "inconsistent local ZIP name"),
            ] {
                let base = fixture(&temp.0, bytes);
                let error = stage_install(&out, |app| unpack_template(&base, app)).unwrap_err();
                assert!(error.contains(expected), "{error}");
                assert!(!out.exists());
                assert_eq!(fs::read_dir(&temp.0).unwrap().count(), 1); // only the base
            }
        }

        #[test]
        fn cleans_partial_app_on_failure() {
            let temp = Stage::new(&std::env::temp_dir()).unwrap();
            let out = temp.0.join("output");
            let result = stage_install(&out, |app| {
                fs::create_dir(app).unwrap();
                fs::write(app.join("partial"), b"not ready").unwrap();
                Err("export failed".into())
            });
            assert_eq!(result.unwrap_err(), "export failed");
            assert_eq!(fs::read_dir(&temp.0).unwrap().count(), 0);
        }

        #[test]
        fn never_replaces_existing_output() {
            let temp = Stage::new(&std::env::temp_dir()).unwrap();
            let out = temp.0.join("output");
            let target = temp.0.join("absent");
            symlink(&target, &out).unwrap();
            let error =
                stage_install(&out, |_| panic!("started with an existing output")).unwrap_err();
            assert!(error.contains("already exists"), "{error}");
            assert_eq!(fs::read_link(&out).unwrap(), target);
            fs::remove_file(&out).unwrap();

            let mut inode = 0;
            let error = stage_install(&out, |app| {
                fs::create_dir(app).unwrap();
                // An empty directory would be replaced by an ordinary rename.
                fs::create_dir(&out).unwrap();
                inode = fs::metadata(&out).unwrap().ino();
                Ok(())
            })
            .unwrap_err();
            assert!(error.contains("already exists"), "{error}");
            assert_eq!(fs::metadata(&out).unwrap().ino(), inode);
            assert_eq!(fs::read_dir(&out).unwrap().count(), 0);
            assert_eq!(fs::read_dir(&temp.0).unwrap().count(), 1); // only the competing output
        }
    }
}
