//! The engine's own intro video, built into the importer once and added to each package in the version its game plays
//! (tools/encode-engine-intro.sh, src/main.c engine_intro_path).

use std::fs;
use std::path::Path;

use crate::export::Quality;

pub struct Video {
    /// Below data/ui/.
    pub name: &'static str,
    pub bytes: &'static [u8],
}

/// H.264 for the Vita's hardware decoder.
pub const VITA: Video = Video {
    name: "engine-intro.mp4",
    bytes: include_bytes!("../../vita-ui/engine-intro/engine-intro.mp4"),
};
const STANDARD: Video = Video {
    name: "engine-intro.mpg",
    bytes: include_bytes!("../../vita-ui/engine-intro/engine-intro.mpg"),
};
const HIGH: Video = Video {
    name: "engine-intro-hq.mpg",
    bytes: include_bytes!("../../vita-ui/engine-intro/engine-intro-hq.mpg"),
};

/// The Android and desktop version, decoded by the game itself.
pub fn portable(quality: Quality) -> &'static Video {
    match quality {
        Quality::High => &HIGH,
        Quality::Standard => &STANDARD,
    }
}

/// Adds the High Quality version to a desktop install's data folder.
pub fn install(data: &Path) -> Result<(), String> {
    let video = portable(Quality::High);
    let ui = data.join("ui");
    let path = ui.join(video.name);
    fs::create_dir_all(&ui)
        .and_then(|()| fs::write(&path, video.bytes))
        .map_err(|error| format!("{}: {error}", path.display()))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn desktop_installs_get_only_the_high_quality_version() {
        let data = tempfile::tempdir().unwrap();
        install(data.path()).unwrap();
        let ui = data.path().join("ui");
        assert_eq!(fs::read_dir(&ui).unwrap().count(), 1);
        let video = fs::read(ui.join("engine-intro-hq.mpg")).unwrap();
        // An MPEG-1 program stream.
        assert!(video == HIGH.bytes && video.starts_with(&[0, 0, 1, 0xba]));
    }
}
