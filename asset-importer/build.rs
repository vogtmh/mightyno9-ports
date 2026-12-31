// Compiles the vendored stb_vorbis decoder (public domain, identical to the game's src/third_party copy) so the
// packed main audio bank decodes effects to exactly the PCM the runtime and tools/audio_pack.c produce.
// Release builds also embed the data-free game bases (see release.sh).
use std::path::PathBuf;

fn main() {
    println!("cargo:rerun-if-env-changed=MN9_BUILD_ID");
    let version = match std::env::var("MN9_BUILD_ID") {
        Ok(id) if !id.is_empty() => {
            assert!(
                !id.contains(['\n', '\r']),
                "MN9_BUILD_ID must be a single line"
            );
            id
        }
        Ok(_) | Err(std::env::VarError::NotPresent) => {
            concat!(env!("CARGO_PKG_VERSION"), "-dev").to_owned()
        }
        Err(error) => panic!("MN9_BUILD_ID: {error}"),
    };
    println!("cargo:rustc-env=MN9_IMPORTER_VERSION={version}");

    println!("cargo:rerun-if-changed=third_party/stb_vorbis.c");
    cc::Build::new()
        .file("third_party/stb_vorbis.c")
        .warnings(false)
        .compile("stb_vorbis");

    // The game's own particle code prerenders Trinity's shots (src/export/bs13_shot.c).
    println!("cargo:rerun-if-changed=src/export/bs13_shot.c");
    for name in [
        "bs13_shot.h",
        "particles.c",
        "particles.h",
        "level.c",
        "level.h",
        "file_io.h",
    ] {
        println!("cargo:rerun-if-changed=../src/{name}");
    }
    cc::Build::new()
        .files([
            "src/export/bs13_shot.c",
            "../src/particles.c",
            "../src/level.c",
        ])
        .include("../src")
        .warnings(false)
        .compile("mn9_particles");

    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());
    let apple_silicon = std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("macos")
        && std::env::var("CARGO_CFG_TARGET_ARCH").as_deref() == Ok("aarch64");
    for (variable, name) in [
        ("MN9_BASE_VPK", "base.vpk"),
        ("MN9_BASE_APK", "base.apk"),
        ("MN9_BASE_MACOS", "base-macos.zip"),
        ("MN9_BASE_WINDOWS", "base-windows.zip"),
        ("MN9_BASE_LINUX", "base-linux.zip"),
    ] {
        println!("cargo:rerun-if-env-changed={variable}");
        if variable == "MN9_BASE_MACOS" && !apple_silicon {
            continue;
        }
        let bytes = match std::env::var(variable) {
            Ok(path) => {
                println!("cargo:rerun-if-changed={path}");
                std::fs::read(&path).unwrap_or_else(|error| panic!("{variable}={path}: {error}"))
            }
            // Empty: nothing embedded, the importer needs --base or the package next to it.
            Err(_) => Vec::new(),
        };
        std::fs::write(out.join(name), bytes).unwrap();
    }
}
