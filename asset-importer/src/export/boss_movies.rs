//! Boss-room movies flattened to MN9U: encounter.bin (BossEncounterNN splash) and clear.bin (EffectClear) for
//! Bs10 (tutorial), Bs05 (stages/mib) and Bs07 (stages/hiw) (export_boss_movies.py --boss).

use std::rc::Rc;

use super::movie::{
    movie_of, stage_texture_quality, stem, texture_rgba, write_movie, Bitmap, ClipMode, Instance,
};
use super::Context;
use crate::image::Image;
use crate::swf::{Movie, IDENTITY, NO_CX};

const ENCOUNTER_FRAMES: usize = 420;
/// Scaleform gfxExtensions _yrotation set by the root's frame actions on these instances (degrees).
const Y_ROTATION: [(&str, f64); 5] = [
    ("beltA", 20.0),
    ("beltB", 20.0),
    ("beltC", 20.0),
    ("profile", -35.0),
    ("spec", -35.0),
];
/// Must match src/tutorial_boss.h.
const ENCOUNTER_EVENTS: [(&str, u32); 4] = [
    ("'PlaySEEncounter'", 1),
    ("'PlaySEMonitor'", 2),
    ("'PlaySEBossName'", 4),
    ("'PlaySEStatus'", 8),
];
const CLEAR_EVENTS: [(&str, u32); 4] = [
    ("'PlaySEChara'", 1),
    ("push 0.0, 'PlayVoice'", 2),
    ("push 1, 'PlayVoice'", 4),
    ("FSCommand:EffectClear End", 16),
];
/// Map09_RAT12's SubSeq_BossBattleStartScene opens TVEff (MN9UITVEffContent): the TV turn-on stops at frame 59
/// ('FSCommand:TVEffWait', bit 1), its scanline sprite loops 60 frames until GFxAction_CloseMovie. Must match
/// src/boss_bs06.h bs06_tv_frame.
const TV_EFFECT: (&str, &str, &str) = ("Map09_RAT12", "TVEff.TVEff", "stages/rt/tveff.bin");
const TV_EFFECT_EVENTS: [(&str, u32); 1] = [("FSCommand:TVEffWait", 1)];
const TV_EFFECT_FRAMES: usize = 120;
/// Its scanline shape (sprite 11's character 10 holds shape 9).
const TV_EFFECT_ROWS: [u32; 1] = [9];

/// (boss number, encounter package, output folder).
pub const BOSSES: [(u32, &str, &str); 12] = [
    (10, "Map10_TUT07", ""),
    (5, "map04_mib15", "stages/mib/"),
    (7, "Map13_HIW09", "stages/hiw/"),
    (3, "Map06_EGP13", "stages/egp/"),
    (2, "Map05_WWB13", "stages/wwb/"),
    (8, "Map12_WH08", "stages/wh/"),
    (1, "Map11_OIL12_13", "stages/oil/"),
    (6, "Map09_RAT12", "stages/rt/"),
    (4, "Map07_Mine08", "stages/mine/"),
    (11, "Map08_CallStage06b", "stages/prison/"),
    (12, "Map14_Factory_page10", "stages/factory/"),
    // The Colosseum's final boss Bs13 Trinity (Map15_COLO12 1stBossBattle opens BossEncounter13).
    (13, "Map15_COLO12", "stages/colo/"),
];

fn flatten(
    movie: &Movie,
    mode: &Rc<ClipMode>,
    events: &[(&str, u32)],
    frames_max: usize,
    end_bit: u32,
) -> Result<(Vec<Vec<super::movie::Quad>>, Vec<u32>), String> {
    let mut sink = Vec::new();
    let mut root = Instance::new(Rc::new(movie.root.clone()));
    root.clip = Some(mode.clone());
    let (mut frames, mut bits) = (Vec::new(), Vec::new());
    while frames.len() < frames_max {
        sink.clear();
        root.advance(movie, &mut sink)?;
        let mut out = Vec::new();
        root.quads(movie, &IDENTITY, &NO_CX, 1, &mut out)?;
        frames.push(out);
        let text = sink.join(" ; ");
        let value = events
            .iter()
            .filter(|(key, _)| text.contains(key))
            .map(|(_, bit)| bit)
            .sum();
        bits.push(value);
        if value & end_bit != 0 {
            break;
        }
    }
    Ok((frames, bits))
}

pub fn run(context: &Context) -> Result<(), String> {
    for (boss, encounter_package, folder) in BOSSES {
        let boss_no = format!("{boss:02}");
        let encounter_path = format!("BossEncounter{boss_no}.BossEncounter{boss_no}");
        write_boss_movies(context, &boss_no, encounter_package, &encounter_path, folder)?;
    }
    // The Ray DLC's stage boss Bs20: BossEncounter_Ray in its persistent package (BossNo EBN_20).
    match super::players::ray_context(context)? {
        Some(ray) => write_boss_movies(
            &ray,
            "20",
            "Map16_RayStage_Persistent00",
            "BossEncounter_Ray.BossEncounter_Ray",
            "stages/ray/",
        )?,
        None => {
            for name in RAY_OUTPUTS {
                let _ = std::fs::remove_file(context.out.join(name));
            }
        }
    }
    let (package_name, path, output) = TV_EFFECT;
    let package = context.resolver.package(package_name)?;
    let movie = movie_of(&package, path)?;
    let mode = Rc::new(ClipMode { boss_no: "06".into(), y_rotation: Vec::new(), start_label: None, rows: &TV_EFFECT_ROWS });
    let (frames, bits) = flatten(&movie, &mode, &TV_EFFECT_EVENTS, TV_EFFECT_FRAMES, 0)?;
    let bytes = write_movie(movie.rate, &frames, &bits, &mut |bitmap| {
        movie_texture(&context.source.cooked, &package, package_name, &movie, "TVEff", bitmap, context.quality)
    })?;
    context.write(output, &bytes)?;
    get_weapon_movies(context, 1, "Map11_OIL_Persistent00", "stages/oil/")?;
    get_weapon_movies(context, 2, "Map05_WWB_Persistent00", "stages/wwb/")?;
    get_weapon_movies(context, 3, "Map06_EGP_Persistent00", "stages/egp/")?;
    get_weapon_movies(context, 8, "Map12_WH_Persistent00", "stages/wh/")?;
    get_weapon_movies(context, 5, "Map04_MiB_Persistent00", "stages/mib/")?;
    get_weapon_movies(context, 4, "Map07_Mine_Persistent00", "stages/mine/")?;
    get_weapon_movies(context, 6, "Map09_RT_Persistent00", "stages/rt/")?;
    get_weapon_movies(context, 7, "Map13_HighWay_Persistent00", "stages/hiw/")
}

/// The Ray stage's boss movies (with the Ray DLC only).
pub const RAY_OUTPUTS: [&str; 2] = ["stages/ray/encounter.bin", "stages/ray/clear.bin"];

fn write_boss_movies(
    context: &Context,
    boss_no: &str,
    encounter_package: &str,
    encounter_path: &str,
    folder: &str,
) -> Result<(), String> {
    let mode = Rc::new(ClipMode {
        boss_no: boss_no.to_owned(),
        y_rotation: Y_ROTATION.to_vec(),
        start_label: None,
        rows: &[],
    });
    for (name, package_name, path, events, frames_max, end_bit) in [
        ("encounter", encounter_package, encounter_path, &ENCOUNTER_EVENTS, ENCOUNTER_FRAMES, 0),
        ("clear", "MN9Game", "EffectClear.EffectClear", &CLEAR_EVENTS, 2000, 16),
    ] {
        let package = context.resolver.package(package_name)?;
        let movie = movie_of(&package, path)?;
        let (frames, bits) = flatten(&movie, &mode, events, frames_max, end_bit)?;
        if end_bit != 0 && bits.last().is_none_or(|b| b & end_bit == 0) {
            return Err(format!("{path} never ended"));
        }
        let group = path.split('.').next().unwrap();
        let bytes = write_movie(movie.rate, &frames, &bits, &mut |bitmap| {
            movie_texture(&context.source.cooked, &package, package_name, &movie, group, bitmap, context.quality)
        })?;
        context.write(&format!("{folder}{name}.bin"), &bytes)?;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    #[ignore = "requires original game data; MN9_MOVIE_SOURCE points to CookedLinux/PCConsole/Mac"]
    fn radio_tower_tv_effect_source() {
        let cooked = std::env::var("MN9_MOVIE_SOURCE").expect("MN9_MOVIE_SOURCE");
        let package = crate::ue3::Package::open(std::path::Path::new(&cooked).join("Map09_RAT12.upk")).unwrap();
        let movie = movie_of(&package, TV_EFFECT.1).unwrap();
        let mode = Rc::new(ClipMode { boss_no: "06".into(), y_rotation: Vec::new(), start_label: None, rows: &TV_EFFECT_ROWS });
        let (frames, bits) = flatten(&movie, &mode, &TV_EFFECT_EVENTS, TV_EFFECT_FRAMES, 0).unwrap();
        assert_eq!(movie.rate, 60.0);
        assert_eq!(frames.len(), TV_EFFECT_FRAMES);
        let waits: Vec<_> = bits.iter().enumerate().filter_map(|(f, b)| (*b != 0).then_some(f)).collect();
        assert_eq!(waits, vec![59]);
        assert!(frames[60..].iter().all(|frame| !frame.is_empty()), "the scanline loop must keep drawing");
        assert!(frames[70].iter().any(|quad| quad.bitmap == Bitmap::Name("rows9".into())), "scanlines as rows");
        assert_eq!(super::super::movie::shape_rows(&movie, 9).unwrap().width, 8);
    }

    #[test]
    #[ignore = "requires original game data; MN9_MOVIE_SOURCE points to CookedLinux/PCConsole/Mac"]
    fn all_encounter_source_projections() {
        let cooked = std::env::var("MN9_MOVIE_SOURCE").expect("MN9_MOVIE_SOURCE");
        for (boss, package_name, _) in BOSSES {
            let directory = std::path::Path::new(&cooked);
            let wanted = format!("{package_name}.upk");
            let path = std::fs::read_dir(directory).unwrap().map(|entry| entry.unwrap().path())
                .find(|path| path.file_name().unwrap().to_string_lossy().eq_ignore_ascii_case(&wanted)).unwrap();
            let package = crate::ue3::Package::open(path).unwrap();
            let name = format!("BossEncounter{boss:02}.BossEncounter{boss:02}");
            let movie = movie_of(&package, &name).unwrap();
            let mode = Rc::new(ClipMode { boss_no: format!("{boss:02}"), y_rotation: Y_ROTATION.to_vec(), start_label: None, rows: &[] });
            let (frames, bits) = flatten(&movie, &mode, &ENCOUNTER_EVENTS, ENCOUNTER_FRAMES, 0).unwrap();
            assert_eq!(frames.len(), ENCOUNTER_FRAMES);
            assert!(frames[180].len() > 5, "{name}: empty card");
            assert_eq!(bits.iter().fold(0, |all, bits| all | bits) & 15, 15);
            for frame in &frames {
                for quad in frame {
                    for (x, y) in [(0.0,0.0), (quad.width,quad.height)] {
                        let m = quad.matrix;
                        let point = (m[0]*x+m[2]*y+m[4], m[1]*x+m[3]*y+m[5]);
                        let point = quad.projection.as_ref().map_or(point, |project| project(point.0,point.1));
                        assert!(point.0.is_finite() && point.1.is_finite(), "{name}: invalid projection");
                    }
                }
            }
            eprintln!("{name}: source timeline, projection and sound events passed");
        }
    }

    #[test]
    #[ignore = "requires original game data; MN9_MOVIE_SOURCE points to CookedLinux/PCConsole/Mac"]
    fn highway_encounter_source() {
        let cooked = std::env::var("MN9_MOVIE_SOURCE").expect("MN9_MOVIE_SOURCE");
        let package = crate::ue3::Package::open(std::path::Path::new(&cooked).join("Map13_HIW09.upk")).unwrap();
        let movie = movie_of(&package, "BossEncounter07.BossEncounter07").unwrap();
        let mode = Rc::new(ClipMode { boss_no: "07".into(), y_rotation: Y_ROTATION.to_vec(), start_label: None, rows: &[] });
        let (frames, bits) = flatten(&movie, &mode, &ENCOUNTER_EVENTS, ENCOUNTER_FRAMES, 0).unwrap();
        assert_eq!(movie.rate, 60.0);
        assert_eq!(frames.len(), 420);
        for (bit, expected) in [(1, vec![0]), (2, vec![35]), (4, vec![59]), (8, vec![74, 82, 90])] {
            let actual: Vec<_> = bits.iter().enumerate().filter_map(|(f, b)| (b & bit != 0).then_some(f)).collect();
            assert_eq!(actual, expected);
        }

        // Verify selection through the source's labelled timelines, independently of bitmap IDs.
        // The name is four pieces; the values are the authored weight/height/power digits.
        let mut root = Instance::new(Rc::new(movie.root.clone()));
        root.clip = Some(mode.clone());
        let mut sink = Vec::new();
        for tick in 0..420 {
            root.advance(&movie, &mut sink).unwrap();
            if tick < 100 { continue; }
            let profile = root.items.values().find(|i| i.name.as_deref() == Some("profile")).unwrap();
            let spec = root.items.values().find(|i| i.name.as_deref() == Some("spec")).unwrap();
            for (item, labels) in [(profile, &["baseBoss07", "nameBoss07"][..]), (spec, &["value07"][..])] {
                fn selected(instance: &Instance, label: &str) -> bool {
                    if let Some(start) = instance.timeline.label(label) {
                        let end = instance.timeline.labels.iter().map(|(_, f)| *f)
                            .filter(|f| *f > start).min().unwrap_or(instance.timeline.frames.len());
                        return (start as i64..end as i64).contains(&instance.frame);
                    }
                    instance.items.values().filter_map(|i| i.instance.as_ref()).any(|i| selected(i, label))
                }
                for label in labels { assert!(selected(item.instance.as_ref().unwrap(), label), "tick {tick}: {label}"); }
            }
            // These visible source bitmap pieces survive every profileLoop jump and the root stop.
            for id in [26, 57, 40, 43, 60, 79, 114, 117] {
                assert!(frames[tick].iter().any(|q| q.bitmap == Bitmap::Id(id) && q.cx.mul[3] == 1.0),
                        "tick {tick}: missing visible bitmap {id}");
            }
            assert!(frames[tick].iter().all(|q| {
                let (x, y) = q.projection.as_ref().map_or((q.matrix[4], q.matrix[5]), |p| p(q.matrix[4], q.matrix[5]));
                x.is_finite() && y.is_finite()
            }));
        }
        let bytes = write_movie(movie.rate, &frames, &bits, &mut |bitmap| {
            movie_texture(std::path::Path::new(&cooked), &package, "Map13_HIW09", &movie, "BossEncounter07", bitmap, super::super::Quality::Standard)
        }).unwrap();
        assert_eq!(u32::from_le_bytes(bytes[8..12].try_into().unwrap()), 24);
        if let Ok(path) = std::env::var("MN9_MOVIE_EXPECTED") {
            assert_eq!(bytes, std::fs::read(path).unwrap(), "installed movie differs from source export");
        }
        // Capture evidence: all-bosses.mp4 at 811s is the reference. In the deterministic desktop
        // entrance (--stage 7 --pos 79811 127 --demo 4 --wav ...), gameplay tick 2149 draws movie
        // frame 180 (intro_t=4.2). Tick 2400 is already combat, NOT a missing-art card capture.
        eprintln!("BossEncounter07: 420 frames; boss-07 labels, visible profile/stats and one-shot cues verified");
    }
}

/// A flattened movie's texture: the cooked `<group>.<stem>` (EffectClear's as `effectClear_I*`), or white.
fn movie_texture(
    cooked: &std::path::Path,
    package: &crate::ue3::package::Package,
    package_name: &str,
    movie: &Movie,
    group: &str,
    bitmap: &Bitmap,
    quality: super::Quality,
) -> Result<Image, String> {
    let id = match bitmap {
        Bitmap::Name(name) if name == "solid" => return Ok(Image::from_rgba(8, 8, vec![255; 8 * 8 * 4])),
        Bitmap::Name(name) if name.starts_with("rows") => {
            let id = name[4..].parse().map_err(|_| format!("bad shape {name}"))?;
            return super::movie::shape_rows(movie, id);
        }
        Bitmap::Name(name) => return Err(format!("unexpected texture {name}")),
        Bitmap::Id(id) => id,
    };
    let info = movie.images.get(id).ok_or("missing bitmap")?;
    let stem = stem(&info.file);
    let mut rest = stem.chars();
    let lowered: String = rest
        .next()
        .map(|first| first.to_lowercase().chain(rest).collect())
        .unwrap_or_default();
    let texture = [format!("{group}.{stem}"), format!("{group}.{lowered}")]
        .into_iter()
        .find(|name| package.lookup(name).is_some())
        .ok_or_else(|| format!("{package_name}: no texture for {stem}"))?;
    let rgba = texture_rgba(package, cooked, &texture)?;
    Ok(stage_texture_quality(&rgba, info.width as f64, info.height as f64, quality))
}

/// Must match src/tutorial_boss.h.
const SPW_IMAGE_EVENTS: [(&str, u32); 1] = [("PlaySEMonitor", 1)];
const SPW_GET_EVENTS: [(&str, u32); 3] = [("PlaySENewForm", 1), ("SpwGetStop", 2), ("EndSpwGetEff", 4)];
const SPW_IMAGE_FRAMES: usize = 360;

/// MN9Pl01Pawn.StateGetWeapon's movies for Battalion (BossNo 5): SpwImage05 (the two hologram panels, _yrotation
/// -50 / 50) and SpwGet05 (the NEW FORM banner; its windows start at label spw05). The banner's SpwGetStop frame
/// holds for StopTime in the game; here it plays on to EndSpwGetEff.
fn get_weapon_movies(context: &Context, boss: u32, package_name: &str, folder: &str) -> Result<(), String> {
    weapon_movies(context, boss, package_name, folder, "", "")?;
    // Ray's StateGetWeapon (SeqCond_PlayerType Ray): SpwImage_RayNN / SpwGet_RayNN, the "VARIATION CODE" banner.
    weapon_movies(context, boss, package_name, folder, "_Ray", "_ray")
}

fn weapon_movies(
    context: &Context,
    boss: u32,
    package_name: &str,
    folder: &str,
    infix: &str,
    suffix: &str,
) -> Result<(), String> {
    let package = context.resolver.package(package_name)?;
    let boss_no = format!("{boss:02}");
    let image = format!("SpwImage{infix}{boss_no}.SpwImage{infix}{boss_no}");
    let banner = format!("SpwGet{infix}{boss_no}.SpwGet{infix}{boss_no}");
    let label = format!("spw{boss_no}");
    let image_name = format!("spwimage{suffix}");
    let banner_name = format!("spwget{suffix}");
    for (name, path, events, start_label) in [
        (image_name.as_str(), image.as_str(), &SPW_IMAGE_EVENTS[..], None),
        (banner_name.as_str(), banner.as_str(), &SPW_GET_EVENTS[..], Some(label.as_str())),
    ] {
        let movie = movie_of(&package, path)?;
        let mode = Rc::new(ClipMode {
            boss_no: boss_no.clone(),
            y_rotation: vec![("cap01", -50.0), ("cap02", 50.0)],
            start_label: start_label.map(str::to_owned),
            rows: &[],
        });
        let mut sink = Vec::new();
        let mut root = Instance::new(Rc::new(movie.root.clone()));
        root.clip = Some(mode);
        let (mut frames, mut bits) = (Vec::new(), Vec::new());
        loop {
            sink.clear();
            root.advance(&movie, &mut sink)?;
            let mut out = Vec::new();
            root.quads(&movie, &IDENTITY, &NO_CX, 1, &mut out)?;
            frames.push(out);
            let text = sink.join(" ; ");
            let value: u32 = events
                .iter()
                .filter(|(key, _)| text.contains(key))
                .map(|(_, bit)| bit)
                .sum();
            bits.push(value);
            if value & 2 != 0 {
                // EndStop: the banner plays on to its out label.
                for item in root.items.values_mut() {
                    if let Some(instance) = item.instance.as_mut() {
                        instance.stopped = false;
                    }
                }
            }
            if value & 4 != 0 || (start_label.is_none() && frames.len() >= SPW_IMAGE_FRAMES) {
                break;
            }
            if frames.len() > 2000 {
                return Err(format!("{path} never ended"));
            }
        }
        let group = path.split('.').next().unwrap();
        let bytes = write_movie(movie.rate, &frames, &bits, &mut |bitmap| {
            movie_texture(&context.source.cooked, &package, package_name, &movie, group, bitmap, context.quality)
        })?;
        context.write(&format!("{folder}{name}.bin"), &bytes)?;
    }
    Ok(())
}
