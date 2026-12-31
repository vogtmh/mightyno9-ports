//! Portable Windows and Linux installs, assembled locally from data-free templates.

use std::collections::HashSet;
use std::fs::{self, File};
use std::io::{self, Read, Seek};
use std::path::{Path, PathBuf};

use zip::ZipArchive;

use crate::{export, language, vpk::Base};

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub(crate) enum Desktop {
    Windows,
    Linux,
}

pub(crate) const RESTORE: &str = "An earlier install is not changed. To restore saves and settings, close the game and copy the contents of the old user/ into the new user/. Keep the original as a backup.";

impl Desktop {
    pub(crate) fn command(self) -> &'static str {
        match self {
            Self::Windows => "windows",
            Self::Linux => "linux",
        }
    }

    pub(crate) fn executable(self) -> &'static str {
        match self {
            Self::Windows => "mightyno9.exe",
            Self::Linux => "mightyno9",
        }
    }

    pub(crate) fn folder(self) -> &'static str {
        match self {
            Self::Windows => "Mighty No. 9 - Windows",
            Self::Linux => "Mighty No. 9 - Linux",
        }
    }

    pub(crate) fn default_base(self) -> Option<Base> {
        let (bytes, name): (&[u8], _) = match self {
            Self::Windows => (
                include_bytes!(concat!(env!("OUT_DIR"), "/base-windows.zip")),
                "mightyno9-base-windows.zip",
            ),
            Self::Linux => (
                include_bytes!(concat!(env!("OUT_DIR"), "/base-linux.zip")),
                "mightyno9-base-linux.zip",
            ),
        };
        if !bytes.is_empty() {
            return Some(Base::Embedded(bytes));
        }
        let path = std::env::current_exe().ok()?.parent()?.join(name);
        path.is_file().then_some(Base::File(path))
    }

    pub(crate) fn available_output(self, parent: &Path) -> Result<PathBuf, String> {
        for number in 1..=999 {
            let out = parent.join(if number == 1 {
                self.folder().to_owned()
            } else {
                format!("{} {number}", self.folder())
            });
            if !occupied(&out)? {
                return Ok(out);
            }
        }
        Err(format!(
            "No free install folder name in {}.",
            parent.display()
        ))
    }

    pub(crate) fn done(self, out: &Path) -> String {
        let mut message = format!(
            "To play, run {}. {RESTORE}",
            out.join(self.executable()).display()
        );
        if self == Self::Linux && cfg!(windows) {
            message.push_str(" After copying to Linux, run `chmod +x mightyno9` in the install folder before launching.");
        }
        message
    }

    pub(crate) fn build(
        self,
        source: &Path,
        dlc: export::DlcMode,
        base: &Base,
        out: &Path,
        languages: &language::Selection,
        report: &export::Report,
    ) -> Result<(), String> {
        stage_install(out, |install| {
            let mut archive = base.open("desktop template ZIP")?;
            check_template(self, &mut archive)
                .map_err(|error| format!("{}: {error}", base.describe()))?;
            export::run(
                &export::Options {
                    source: source.to_path_buf(),
                    out: install.join("data"),
                    only: Vec::new(),
                    dlc,
                    languages: languages.clone(),
                    quality: export::Quality::High,
                    ray_reflection: false,
                },
                &export::sub_report(report, 0.0, 0.97),
            )?;
            report("Unpacking the desktop game template", 0.97);
            unpack(self, &mut archive, install)?;
            crate::engine_intro::install(&install.join("data"))?;
            if self == Self::Windows {
                let exe = install.join(self.executable());
                match crate::windows_icon::add_from_steam(source, &exe) {
                    Ok(Some(bytes)) => {
                        at(&exe, fs::write(&exe, bytes))?;
                        report("Added the original Steam Windows icon", 0.99);
                    }
                    Ok(None) => {}
                    Err(error) => report(&format!("Windows icon not added: {error}"), 0.99),
                }
            }
            let user = install.join("user");
            at(&user, fs::create_dir(&user))
        })?;
        report("", 1.0);
        Ok(())
    }
}

fn at<T>(path: &Path, result: io::Result<T>) -> Result<T, String> {
    result.map_err(|error| format!("{}: {error}", path.display()))
}

fn occupied(path: &Path) -> Result<bool, String> {
    match fs::symlink_metadata(path) {
        Ok(_) => Ok(true),
        Err(error) if error.kind() == io::ErrorKind::NotFound => Ok(false),
        Err(error) => at(path, Err(error)),
    }
}

fn stage_install(
    out: &Path,
    populate: impl FnOnce(&Path) -> Result<(), String>,
) -> Result<(), String> {
    let name = out.file_name().ok_or("Choose a new install folder.")?;
    let parent = out
        .parent()
        .filter(|path| !path.as_os_str().is_empty())
        .unwrap_or(Path::new("."));
    let parent = at(parent, parent.canonicalize())?;
    let out = parent.join(name);
    let exists = || {
        format!(
            "{} already exists; choose a new install folder. {RESTORE}",
            out.display()
        )
    };
    if occupied(&out)? {
        return Err(exists());
    }
    // The unpublished install lives on the destination filesystem, so publication is one rename.
    let mut builder = tempfile::Builder::new();
    builder.prefix(".mn9-desktop-");
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        builder.permissions(fs::Permissions::from_mode(0o700));
    }
    let stage = at(&parent, builder.tempdir_in(&parent))?;
    let install = stage.path().join("install");
    at(&install, fs::create_dir(&install))?;
    populate(&install)?;
    match publish(&install, &out) {
        Err(error) if error.kind() == io::ErrorKind::AlreadyExists => Err(exists()),
        result => at(&out, result),
    }
}

#[cfg(any(target_os = "macos", target_os = "linux"))]
fn publish(from: &Path, to: &Path) -> io::Result<()> {
    use rustix::fs::{renameat_with, RenameFlags, CWD};
    renameat_with(CWD, from, CWD, to, RenameFlags::NOREPLACE).map_err(Into::into)
}

#[cfg(windows)]
fn publish(from: &Path, to: &Path) -> io::Result<()> {
    use windows_sys::Win32::Storage::FileSystem::MoveFileExW;
    let from = crate::windows::wide(from.as_os_str())?;
    let to = crate::windows::wide(to.as_os_str())?;
    // No MOVEFILE_REPLACE_EXISTING or cross-volume copying.
    if unsafe { MoveFileExW(from.as_ptr(), to.as_ptr(), 0) } == 0 {
        return Err(io::Error::last_os_error());
    }
    Ok(())
}

#[cfg(not(any(target_os = "macos", target_os = "linux", windows)))]
fn publish(_from: &Path, _to: &Path) -> io::Result<()> {
    Err(io::Error::new(
        io::ErrorKind::Unsupported,
        "Portable installs are supported on Windows, Linux and macOS hosts",
    ))
}

// Check ZIP names independent of the host. Even on Unix, reject Windows aliases,
// drive/stream separators, and device names rather than passing them to a filesystem.
fn portable_component(part: &str) -> bool {
    if part.is_empty()
        || part.ends_with(['.', ' '])
        || !part
            .bytes()
            .all(|c| c.is_ascii_alphanumeric() || matches!(c, b' ' | b'.' | b'-' | b'_'))
    {
        return false;
    }
    let stem = part
        .split('.')
        .next()
        .unwrap()
        .trim_end()
        .to_ascii_uppercase();
    !matches!(stem.as_str(), "CON" | "PRN" | "AUX" | "NUL")
        && !["COM", "LPT"].iter().any(|prefix| {
            stem.strip_prefix(prefix)
                .is_some_and(|suffix| suffix.len() == 1 && suffix.as_bytes()[0].is_ascii_digit())
        })
}

fn check_template(
    target: Desktop,
    archive: &mut ZipArchive<impl Read + Seek>,
) -> Result<(), String> {
    let mut names = HashSet::new();
    let mut executable = false;
    let mut license = false;
    for index in 0..archive.len() {
        let entry = archive.by_index(index).map_err(|error| error.to_string())?;
        let raw = entry.name();
        let dir = raw.ends_with('/');
        let name = raw.strip_suffix('/').unwrap_or(raw);
        let mode = entry.unix_mode().unwrap_or(0) & 0o170000;
        let regular = mode == 0 || mode == if dir { 0o040000 } else { 0o100000 };
        let ui = name.starts_with("data/ui/") || (dir && matches!(name, "data" | "data/ui"));
        let icon = target == Desktop::Linux && name == "mightyno9.png";
        if !regular
            || !name.split('/').all(portable_component)
            || !(ui
                || (!dir
                    && (matches!(name, "LICENSE" | "SDL2-LICENSE.txt")
                        || name == target.executable()
                        || icon)))
            || !names.insert(name.to_ascii_lowercase())
        {
            return Err(format!("Unexpected or unsafe template path {raw:?}. Expected {}, LICENSE, optional SDL2-LICENSE.txt and data/ui/ files, or mightyno9.png for Linux.", target.executable()));
        }
        executable |= name == target.executable() && entry.size() > 0;
        license |= name == "LICENSE" && entry.size() > 0;
    }
    if !executable || !license {
        return Err(format!(
            "Template must contain nonempty {} and LICENSE at its root.",
            target.executable()
        ));
    }
    Ok(())
}

fn unpack(
    target: Desktop,
    archive: &mut ZipArchive<impl Read + Seek>,
    install: &Path,
) -> Result<(), String> {
    for index in 0..archive.len() {
        let mut entry = archive.by_index(index).map_err(|error| error.to_string())?;
        let raw = entry.name();
        let dir = raw.ends_with('/');
        let name = raw.strip_suffix('/').unwrap_or(raw);
        let is_executable = name == target.executable();
        let mut path = install.to_path_buf();
        let mut parts = name.split('/').peekable();
        while let Some(part) = parts.next() {
            // Detect case aliases against exported assets and implicit directories as well.
            for sibling in at(&path, fs::read_dir(&path))? {
                let sibling = at(&path, sibling)?.file_name();
                if sibling != part
                    && sibling
                        .to_str()
                        .is_some_and(|s| s.eq_ignore_ascii_case(part))
                {
                    return Err(format!(
                        "Template path {name:?} conflicts with {}",
                        path.join(sibling).display()
                    ));
                }
            }
            path.push(part);
            if dir || parts.peek().is_some() {
                at(&path, fs::create_dir_all(&path))?;
            }
        }
        if !dir {
            let mut file = at(&path, File::create_new(&path))?;
            at(&path, io::copy(&mut entry, &mut file))?;
            #[cfg(unix)]
            if is_executable && target == Desktop::Linux {
                use std::os::unix::fs::PermissionsExt;
                at(
                    &path,
                    file.set_permissions(fs::Permissions::from_mode(0o755)),
                )?;
            }
            #[cfg(not(unix))]
            let _ = is_executable;
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::{Cursor, Write};
    use zip::write::SimpleFileOptions;

    fn template(target: Desktop, extra: &[&str]) -> ZipArchive<Cursor<Vec<u8>>> {
        let mut writer = zip::ZipWriter::new(Cursor::new(Vec::new()));
        let options = SimpleFileOptions::default();
        for name in [target.executable(), "LICENSE"]
            .into_iter()
            .chain(extra.iter().copied())
        {
            if name.ends_with('/') {
                writer.add_directory(name, options).unwrap();
            } else {
                writer.start_file(name, options).unwrap();
                writer.write_all(b"fixture").unwrap();
            }
        }
        ZipArchive::new(writer.finish().unwrap()).unwrap()
    }

    #[test]
    fn embedded_desktop_templates_can_be_unpacked() {
        let bases: [(Desktop, &[u8]); 2] = [
            (
                Desktop::Windows,
                include_bytes!(concat!(env!("OUT_DIR"), "/base-windows.zip")),
            ),
            (
                Desktop::Linux,
                include_bytes!(concat!(env!("OUT_DIR"), "/base-linux.zip")),
            ),
        ];
        for (target, bytes) in bases {
            if bytes.is_empty() {
                continue;
            }
            let mut archive = ZipArchive::new(Cursor::new(bytes)).unwrap();
            check_template(target, &mut archive).unwrap();
            let out = tempfile::tempdir().unwrap();
            unpack(target, &mut archive, out.path()).unwrap();
            assert!(out.path().join(target.executable()).is_file());
            assert!(!out.path().join("user").exists());
        }
    }

    #[test]
    fn creates_flat_install_without_modifying_a_prior_install() {
        let parent = tempfile::tempdir().unwrap();
        for target in [Desktop::Windows, Desktop::Linux] {
            let first = target.available_output(parent.path()).unwrap();
            fs::create_dir_all(first.join("user")).unwrap();
            fs::write(first.join("user/save.dat"), b"old save").unwrap();
            let error = stage_install(&first, |_| panic!("existing install must not be populated"))
                .unwrap_err();
            assert!(error.contains("already exists"));
            let out = target.available_output(parent.path()).unwrap();
            assert!(out.ends_with(format!("{} 2", target.folder())));
            let mut entries = vec!["data/", "data/ui/", "data/ui/controls.png"];
            if target == Desktop::Linux {
                entries.push("mightyno9.png");
            }
            let mut archive = template(target, &entries);
            check_template(target, &mut archive).unwrap();
            stage_install(&out, |install| {
                assert!(!out.exists());
                fs::create_dir_all(install.join("data/ui")).unwrap();
                fs::write(install.join("data/ui/hp-back.png"), b"exported").unwrap();
                unpack(target, &mut archive, install)?;
                fs::create_dir(install.join("user")).unwrap();
                Ok(())
            })
            .unwrap();
            assert_eq!(fs::read(first.join("user/save.dat")).unwrap(), b"old save");
            assert_eq!(
                fs::read(out.join("data/ui/hp-back.png")).unwrap(),
                b"exported"
            );
            assert_eq!(
                fs::read(out.join("data/ui/controls.png")).unwrap(),
                b"fixture"
            );
            assert!(out.join(target.executable()).is_file() && out.join("LICENSE").is_file());
            if target == Desktop::Linux {
                assert_eq!(fs::read(out.join("mightyno9.png")).unwrap(), b"fixture");
            }
            assert!(fs::read_dir(out.join("user")).unwrap().next().is_none());
            #[cfg(unix)]
            if target == Desktop::Linux {
                use std::os::unix::fs::PermissionsExt;
                assert_eq!(
                    fs::metadata(out.join(target.executable()))
                        .unwrap()
                        .permissions()
                        .mode()
                        & 0o777,
                    0o755
                );
            }
        }
    }

    #[test]
    fn template_rejects_nonportable_and_non_template_paths() {
        let target = Desktop::Windows;
        for name in [
            "data/ui/../escape",
            "data/ui//controls.png",
            "data/ui/COM1.log",
            "data/ui/controls.png.",
            "data/ui/controls.png:stream",
            "data/ui/\\evil",
            "/absolute",
            "data/quality.bin",
            "user/",
            "user/save.dat",
            "SDL2.dll",
            "mightyno9.png",
            "wrapper/LICENSE",
        ] {
            assert!(
                check_template(target, &mut template(target, &[name])).is_err(),
                "accepted {name:?}"
            );
        }
        assert!(check_template(target, &mut template(Desktop::Linux, &[])).is_err());
        assert!(check_template(
            target,
            &mut template(target, &["data/ui/A.png", "data/ui/a.png"])
        )
        .is_err());
        let mut zip = zip::ZipWriter::new(Cursor::new(Vec::new()));
        zip.add_symlink(
            "data/ui/controls.png",
            "../../outside",
            SimpleFileOptions::default(),
        )
        .unwrap();
        let mut archive = ZipArchive::new(zip.finish().unwrap()).unwrap();
        assert!(check_template(target, &mut archive)
            .unwrap_err()
            .contains("unsafe template path"));
    }

    #[test]
    fn unsuccessful_populate_and_publication_leave_no_partial_install() {
        let parent = tempfile::tempdir().unwrap();
        let out = parent.path().join("Game");
        let mut archive = template(Desktop::Linux, &["data/ui/controls.png"]);
        check_template(Desktop::Linux, &mut archive).unwrap();
        let result = stage_install(&out, |install| {
            fs::create_dir_all(install.join("data/ui")).unwrap();
            fs::write(install.join("data/ui/Controls.png"), b"exported").unwrap();
            unpack(Desktop::Linux, &mut archive, install)
        });
        assert!(result.unwrap_err().contains("conflicts"));
        assert!(fs::read_dir(parent.path()).unwrap().next().is_none());
        assert!(stage_install(&out, |install| {
            fs::write(install.join("not-published.txt"), b"staged").unwrap();
            fs::create_dir(&out).unwrap();
            Ok(())
        })
        .is_err());
        assert!(fs::read_dir(&out).unwrap().next().is_none());
        assert_eq!(fs::read_dir(parent.path()).unwrap().count(), 1);
    }
}
