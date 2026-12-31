//! The native post-tutorial laboratory (tools/export_lab.py): character models and lab-scene.bin (the hub's
//! cameras and placements). laboratory.bin itself needs the level exporter; AfterEv01 is a campaign scene.

use std::f64::consts::{PI, TAU};

use super::audio::{Alternatives, AudioExporter};
use super::character::{export_character, matmul4, Mat4, Options, Override, Path};
use super::exporter::{array, fixed_value, int_array, name_value, transform, Exporter};
use super::stage_select::localized;
use super::Context;
use crate::ue3::package::{props_array, Package, Reader};

const WHITE_MESH: &str = "Npc01_Model.Mesh.Npc01_Body1";
const WHITE_HUB_CLIPS: [&str; 2] = ["Npc01_Sitting", "Npc01_StageSelect"];

type Actor = (
    &'static str,
    &'static str,
    &'static [&'static str],
    &'static [(&'static str, &'static [&'static str])],
    i32,
    f64,
);

const ACTORS: [Actor; 5] = [
    (
        "white",
        "Map_StageSelect",
        &[WHITE_MESH],
        &[(
            "Npc01_Motion.Npc01_AnimSet",
            &[
                "Npc01_Stay",
                "Npc01_Talking",
                "Npc01_LookUpStay",
                "Npc01_ShakeNeck",
                "Npc01_TalkingWithBeck",
                WHITE_HUB_CLIPS[0],
                WHITE_HUB_CLIPS[1],
            ],
        )],
        469,
        80.0,
    ),
    (
        "sanda",
        "Map_StageSelect",
        &["Npc03_Model.Mesh.Npc03_Body1"],
        &[(
            "Npc03_Motion.Npc03_AnimSet",
            &[
                "Npc03_Stay",
                "Npc03_Talk",
                "Npc03_Nod",
                "Npc03_UseKeyBoard",
                "Npc03_StageSelect",
            ],
        )],
        470,
        80.0,
    ),
    (
        "seijiro",
        "AfterEv01_Persistent00",
        &["Npc04_Model.Mesh.Npc04_Body1"],
        &[(
            "Npc03_Motion.Npc03_AnimSet",
            &["Npc03_Stay", "Npc03_Talk", "Npc03_Nod"],
        )],
        471,
        80.0,
    ),
    (
        "call",
        "MN9Game",
        &[
            "Pl02_Model.Mesh.PL02_body01",
            "Pl02_Model.Mesh.PL02_LHand1",
            "Pl02_Model.Mesh.PL02_RHand1",
        ],
        &[
            (
                "Pl02_Motion.Pl02Lab_AnimSet",
                &["Pl02_LabMaintenance", "Pl02_LabStay", "Pl02_LabResponse"],
            ),
            ("Pl02_Motion.Pl02_AnimSet", &["Pl02_DemoStay"]),
        ],
        474,
        64.0,
    ),
    (
        "beck",
        "MN9Game",
        &[
            "Spw09_Model.Mesh.Spw09_Body1",
            "Spw09_Model.Mesh.Spw09_LHand1",
            "Spw09_Model.Mesh.Spw09_RHand1",
        ],
        &[(
            "Pl01_Motion.Pl01_AnimSet",
            &[
                "Pl01_Stay",
                "Pl01_DemoStay",
                "Pl01_LookUp",
                "Pl01_Surprise",
                "Pl01_SurpriseStay",
                "Pl01_SurpriseReturn",
                "Pl01_Negative",
                "Pl01_Nod",
            ],
        )],
        492,
        64.0,
    ),
];

/// struct.pack 'Ns': truncated or zero-padded to exactly n bytes.
fn padded(text: &str, n: usize) -> Vec<u8> {
    let mut out = text.as_bytes()[..text.len().min(n)].to_vec();
    out.resize(n, 0);
    out
}

fn f32s(out: &mut Vec<u8>, values: &[f64]) {
    for v in values {
        out.extend_from_slice(&(*v as f32).to_le_bytes());
    }
}

fn vector(props: &crate::ue3::package::Props, key: &str) -> Result<Vec<f64>, String> {
    fixed_value(props, key).ok_or_else(|| format!("missing {key}"))
}

fn object(pkg: &Package, path: &str) -> Result<crate::ue3::package::Props, String> {
    let index = pkg
        .lookup(path)
        .ok_or_else(|| format!("{path} not found"))?;
    Ok(pkg.read_object(index)?.0)
}

/// The hub's MN9Npc06Pawn uses Note_1 and its mesh's native Origin/RotOrigin, not
/// the extra -2 Z inherited by the AfterEv MN9Npc01Pawn's mesh component.
fn white_hub_model(pkg: &Package) -> Result<Mat4, String> {
    let marker = object(pkg, "TheWorld.PersistentLevel.Note_1")?;
    let skelet = pkg.lookup(WHITE_MESH).ok_or("missing White mesh")?;
    let (_, native) = pkg.read_object(skelet)?;
    let mut r = Reader::new(&pkg.data, native + 28); // bounds, then the material references
    let materials = r.count()?;
    r.bytes(materials * 4)?;
    let origin = [r.f32()? as f64, r.f32()? as f64, r.f32()? as f64];
    let rotation = [r.i32()? as f64, r.i32()? as f64, r.i32()? as f64];
    let local = matmul4(
        &transform(&origin, &[0.0; 3], &[1.0; 3]),
        &transform(&[0.0; 3], &rotation, &[1.0; 3]),
    );
    Ok(matmul4(
        &local,
        &transform(
            &vector(&marker, "Location")?,
            &vector(&marker, "Rotation")?,
            &[1.0; 3],
        ),
    ))
}

#[derive(Clone, Copy)]
struct WhiteAtom {
    q: [f64; 4],
    p: [f64; 3],
}

impl WhiteAtom {
    const IDENTITY: Self = Self {
        q: [0.0, 0.0, 0.0, 1.0],
        p: [0.0; 3],
    };

    fn compose(self, child: Self) -> Self {
        let cross = |a: &[f64], b: &[f64]| {
            [
                a[1] * b[2] - a[2] * b[1],
                a[2] * b[0] - a[0] * b[2],
                a[0] * b[1] - a[1] * b[0],
            ]
        };
        let (a, b) = (self.q, child.q);
        let c = cross(&a, &b);
        let q = [
            a[3] * b[0] + b[3] * a[0] + c[0],
            a[3] * b[1] + b[3] * a[1] + c[1],
            a[3] * b[2] + b[3] * a[2] + c[2],
            a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
        ];
        let t = cross(&a, &child.p).map(|v| 2.0 * v);
        let u = cross(&a, &t);
        Self {
            q,
            p: std::array::from_fn(|i| self.p[i] + child.p[i] + a[3] * t[i] + u[i]),
        }
    }

    fn relative_to(self, parent: Self) -> Self {
        let [x, y, z, w] = parent.q;
        let inverse = Self {
            q: [-x, -y, -z, w],
            p: [0.0; 3],
        };
        inverse.compose(Self {
            p: std::array::from_fn(|i| self.p[i] - parent.p[i]),
            ..self
        })
    }
}

/// Npc06_AnimTree_White's always-enabled AnimNodeMirror operates in skeletal
/// component space. Bake its X mirror/X flip and bone pairs only into the hub
/// loops, so playback still samples one ordinary clip and keeps native winding.
fn bake_white_hub_clips(pkg: &Package, bytes: &mut [u8]) -> Result<(), String> {
    let props = object(pkg, WHITE_MESH)?;
    if name_value(&props, "SkelMirrorAxis").is_some_and(|axis| axis != "AXIS_X")
        || name_value(&props, "SkelMirrorFlipAxis").as_deref() != Some("AXIS_X")
    {
        return Err("unexpected mirror axes for hub White".into());
    }
    let mut r = Reader::new(bytes, 4);
    let version = r.u32()?;
    let [bones, vertices, indices, sections, textures, clips] = [
        r.count()?,
        r.count()?,
        r.count()?,
        r.count()?,
        r.count()?,
        r.count()?,
    ];
    r.u32()?; // socket count
    let entries = array(pkg, &props, "SkelMirrorTable");
    if entries.len() != bones || !matches!(version, 4 | 5) {
        return Err("unexpected hub White skeleton or character format".into());
    }
    let mut parents = Vec::with_capacity(bones);
    let mut sources = Vec::with_capacity(bones);
    for (i, entry) in entries.iter().enumerate() {
        let parent = r.i32()? as usize;
        r.bytes(48)?; // inverse bind matrix
        if i > 0 && parent >= i {
            return Err("hub White skeleton is not parent-first".into());
        }
        parents.push(parent);
        let source = entry.number("SourceIndex").unwrap_or(0.0) as usize;
        sources.push(match name_value(entry, "BoneFlipAxis").as_deref() {
            Some("AXIS_BLANK") => None, // Keep its unmirrored component-space atom.
            None | Some("AXIS_NONE" | "AXIS_X") if source < bones => Some(source),
            _ => return Err("unexpected mirror table entry for hub White".into()),
        });
    }
    // MN9C geometry, section lighting and variable-size textures precede the clips.
    r.bytes(
        vertices * 32
            + (indices * 2).next_multiple_of(4)
            + sections * if version == 5 { 56 } else { 36 }
            + 12,
    )?;
    for _ in 0..textures {
        r.bytes(12)?;
        let size = r.count()?;
        r.bytes(size.next_multiple_of(4))?;
    }
    let mut hub_ranges = Vec::new();
    for _ in 0..clips {
        let name = r.bytes(32)?;
        let frames = r.count()?;
        r.f32()?; // rate
        let start = r.pos;
        r.bytes(frames * bones * 28)?;
        if WHITE_HUB_CLIPS
            .iter()
            .any(|clip| name.starts_with(clip.as_bytes()) && name[clip.len()] == 0)
        {
            hub_ranges.push(start..r.pos);
        }
    }
    if hub_ranges.len() != WHITE_HUB_CLIPS.len() {
        return Err("missing hub White clips to mirror".into());
    }
    let mut component = vec![WhiteAtom::IDENTITY; bones];
    let mut mirrored = component.clone();
    for range in hub_ranges {
        for frame in bytes[range].chunks_exact_mut(bones * 28) {
            for (i, atom) in frame.chunks_exact(28).enumerate() {
                let f = |k: usize| {
                    f32::from_le_bytes(atom[k * 4..k * 4 + 4].try_into().unwrap()) as f64
                };
                let q = [f(0), f(1), f(2), f(3)];
                let norm = q.iter().map(|v| v * v).sum::<f64>().sqrt();
                let local = WhiteAtom {
                    q: q.map(|v| v / norm),
                    p: [f(4), f(5), f(6)],
                };
                component[i] = if i == 0 {
                    local
                } else {
                    component[parents[i]].compose(local)
                };
            }
            for (i, source) in sources.iter().enumerate() {
                mirrored[i] = source.map_or(component[i], |j| {
                    let mut atom = component[j];
                    atom.q[1] = -atom.q[1];
                    atom.q[2] = -atom.q[2];
                    atom.p[0] = -atom.p[0];
                    atom
                });
            }
            for (i, dest) in frame.chunks_exact_mut(28).enumerate() {
                let atom = if i == 0 {
                    mirrored[i]
                } else {
                    mirrored[i].relative_to(mirrored[parents[i]])
                };
                for (field, value) in dest
                    .chunks_exact_mut(4)
                    .zip(atom.q.into_iter().chain(atom.p))
                {
                    field.copy_from_slice(&(value as f32).to_le_bytes());
                }
            }
        }
    }
    Ok(())
}

/// (group, chara type, chara number, name, text, cue)
pub(super) type Page = (u32, u32, u32, String, String, String);

pub(super) fn add_pages(
    audio: &mut AudioExporter,
    pkg: &Package,
    group: u32,
    message: &str,
    cues: &mut Vec<(String, Alternatives)>,
    pages: &mut Vec<Page>,
) -> Result<(), String> {
    let props = object(pkg, message)?;
    let raw = props.raw("TMDA").ok_or("message without TMDA")?;
    for page in props_array(&pkg.names, raw)? {
        let cue = format!("lab_{}", pages.len());
        let voice = super::exporter::object_value(&page, "Voice");
        cues.push((
            cue.clone(),
            audio.cue(&[format!("{}.{}", pkg.name(), pkg.full_path(voice))])?,
        ));
        let kind = match name_value(&page, "CharaType").as_deref() {
            Some("ECharaType_Player") => 0,
            Some("ECharaType_NPC") => 1,
            Some("ECharaType_Boss") => 2,
            Some("ECharaType_Other") => 3,
            other => return Err(format!("unknown CharaType {other:?}")),
        };
        let number = page.number("CharaNo").ok_or("page without CharaNo")? as u32;
        let name = localized(page.raw("Name").ok_or("page without Name")?)?;
        let text = localized(page.raw("Message").ok_or("page without Message")?)?;
        pages.push((group, kind, number, name, text, cue));
    }
    Ok(())
}

fn export_patch_left(
    ctx: &Context,
    selection: &std::rc::Rc<Package>,
    props: &crate::ue3::package::Props,
) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let materials = int_array(
        props
            .raw("Materials")
            .ok_or("Patch Left without materials")?,
    );
    let eye = selection.object_name(*materials.get(1).ok_or("Patch Left without eyes")?);
    let options = Options {
        material_overrides: materials
            .iter()
            .enumerate()
            .filter(|(_, r)| **r != 0)
            .map(|(i, r)| (i, Override::Ref(selection.clone(), *r)))
            .collect(),
        eye_materials: &[eye],
        opaque: true,
        photon: Some(vec![0.0; 3]),
        ..Options::default()
    };
    let pkg = ex.res.package("MN9Game")?;
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[Path::main("Spt01_model.Mesh.Spt01_model1")],
        &[(
            Path::main("Spt01_Motion.Spt01_AnimSet"),
            vec!["Spt01_Stay".into()],
        )],
        &[],
        &options,
    )?;
    ctx.write("lab-patch-left.bin", &bytes)
}

/// The Retro Hero DLC's lab-beck.bin: the cinematic Beck (MN9Spw09DemoPawn) with RetroBeck's meshes.
pub fn run_retro_beck(ctx: &Context, out: &str) -> Result<(), String> {
    let (_, source, _, clips, _, _) = ACTORS[4];
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(source)?;
    let paths: Vec<Path> = [
        "RetroBeck_Model.Mesh.RetroBeck_Body1",
        "RetroBeck_Model.Mesh.RetroBeck_LHand1",
        "RetroBeck_Model.Mesh.RetroBeck_RHand1",
    ]
    .iter()
    .map(|m| Path::other(super::character::RETRO_PACKAGE, *m))
    .collect();
    let sets: Vec<(Path, Vec<String>)> = clips
        .iter()
        .map(|(set, names)| {
            (
                Path::main(*set),
                names.iter().map(|n| n.to_string()).collect(),
            )
        })
        .collect();
    let bytes = export_character(&mut ex, &pkg, &paths, &sets, &[], &Options::default())?;
    ctx.write(out, &bytes)
}

pub fn run(ctx: &Context) -> Result<(), String> {
    let package = ctx.resolver.package("AfterEv01_Persistent00")?;
    let mut placements: Vec<[f64; 4]> = Vec::new();
    for (name, source, meshes, clips, actor, height) in ACTORS {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let pkg = ex.res.package(source)?;
        let paths: Vec<Path> = meshes.iter().map(|m| Path::main(*m)).collect();
        let sets: Vec<(Path, Vec<String>)> = clips
            .iter()
            .map(|(set, names)| {
                (
                    Path::main(*set),
                    names.iter().map(|n| n.to_string()).collect(),
                )
            })
            .collect();
        let eyes: &[&str] = if name == "call" { &["PL02_Eye1"] } else { &[] };
        let options = Options {
            eye_materials: eyes,
            ..Options::default()
        };
        let mut bytes = export_character(&mut ex, &pkg, &paths, &sets, &[], &options)?;
        if name == "white" {
            bake_white_hub_clips(&pkg, &mut bytes)?;
        }
        ctx.write(&format!("lab-{name}.bin"), &bytes)?;
        let props = package.read_object(actor)?.0;
        let mut position = vector(&props, "Location")?;
        position[2] -= height + 2.0;
        let yaw = if name == "seijiro" {
            let rotation = fixed_value(&props, "Rotation").unwrap_or(vec![0.0, 16384.0, 0.0]);
            rotation[1] * TAU / 65536.0 - PI / 2.0
        } else if props.get("DirLR").is_none()
            || matches!(props.get("DirLR"), Some(crate::ue3::Value::Bool(true)))
        {
            0.0
        } else {
            PI
        };
        placements.push([position[0], position[1], position[2], yaw]);
    }
    let mut audio = AudioExporter::new(ctx);
    let mut cues = Vec::new();
    let mut pages: Vec<Page> = Vec::new();
    for group in 0..6 {
        add_pages(
            &mut audio,
            &package,
            group,
            &format!("AfterEvent01.MS{group:04}"),
            &mut cues,
            &mut pages,
        )?;
    }
    let selection = ctx.resolver.package("Map_StageSelect")?;
    let mut hub_models = vec![white_hub_model(&selection)?];
    for marker in [Some(5), Some(7), Some(6), None] {
        let Some(marker) = marker else {
            hub_models.push(transform(&[0.0; 3], &[0.0; 3], &[1.0; 3]));
            continue;
        };
        let props = object(
            &selection,
            &format!("TheWorld.PersistentLevel.Note_{marker}"),
        )?;
        let mut position = vector(&props, "Location")?;
        let mut rotation = vector(&props, "Rotation")?;
        let scale = match marker {
            6 => {
                // Boot Call: pawn mesh origin Z -80 and the mesh's native yaw.
                position[2] -= 80.0;
                rotation[1] -= 16384.0;
                1.0
            }
            7 => {
                // Boot Patch uses the hub's otherwise unused Seijiro transform slot.
                let patch = object(
                    &selection,
                    "Npc06_Archetype.Npc06_PatchLeft.MySkeletalMeshComponent",
                )?;
                let scale = patch
                    .number("Scale")
                    .ok_or("Patch Left without a mesh scale")?;
                position[2] -= 32.0 * scale;
                rotation[1] -= 16384.0;
                export_patch_left(ctx, &selection, &patch)?;
                scale
            }
            _ => {
                position[2] -= 82.0;
                rotation[1] += 32768.0;
                1.0
            }
        };
        let mut model = transform(&position, &rotation, &[scale; 3]);
        if marker == 5 {
            for row in model.iter_mut().take(3) {
                row[1] = -row[1];
            }
        }
        hub_models.push(model);
    }
    let room = ctx.resolver.package("Map_DemoLaboratory")?;
    for (helper, component) in [378, 379, 380, 381].into_iter().enumerate() {
        let props = room.read_object(component)?.0;
        let actor = room.read_object(room.export(component).outer)?.0;
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let materials = int_array(props.raw("Materials").unwrap_or(&[]));
        let overrides = materials
            .iter()
            .enumerate()
            .filter(|(_, r)| **r != 0)
            .map(|(i, r)| (i, Override::Ref(room.clone(), *r)))
            .collect();
        let eye = room.object_name(materials[1]).to_owned();
        let eyes = [eye.as_str()];
        let options = Options {
            material_overrides: overrides,
            opaque: true,
            photon: Some(vec![0.0, 0.0, 0.0]),
            eye_materials: &eyes,
            ..Options::default()
        };
        let pkg = ex.res.package("MN9Game")?;
        let bytes = export_character(
            &mut ex,
            &pkg,
            &[Path::main("Spt01_model.Mesh.Spt01_model1")],
            &[(
                Path::main("Spt01_Motion.Spt01_AnimSet"),
                vec!["Spt01_Stay".into()],
            )],
            &[],
            &options,
        )?;
        ctx.write(&format!("lab-helper{helper}.bin"), &bytes)?;
        let mut position = vector(&actor, "Location")?;
        let scale = actor.number("DrawScale").unwrap_or(1.0);
        position[2] += actor.number("OriginZ").ok_or("helper without OriginZ")? * scale;
        let mut rotation = vector(&actor, "Rotation")?;
        let yaw = rotation[1];
        rotation[1] -= 16384.0;
        hub_models.push(transform(&position, &rotation, &[scale; 3]));
        placements.push([position[0], position[1], position[2], yaw * TAU / 65536.0]);
    }
    add_pages(
        &mut audio,
        &selection,
        6,
        "BaseMessage.MS_Sanda_0001",
        &mut cues,
        &mut pages,
    )?;

    let mut out = b"MN9B".to_vec();
    for v in [3u32, 8, placements.len() as u32, pages.len() as u32] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    let camera = |out: &mut Vec<u8>,
                  props: &crate::ue3::package::Props,
                  rotation: Vec<f64>,
                  fov: f64|
     -> Result<(), String> {
        let location = vector(props, "Location")?;
        f32s(
            out,
            &[
                location[0],
                location[1],
                location[2],
                rotation[0] * TAU / 65536.0,
                rotation[1] * TAU / 65536.0,
                fov,
            ],
        );
        Ok(())
    };
    for index in 0..6 {
        let props = object(
            &package,
            &format!("TheWorld.PersistentLevel.CameraActor_{index}"),
        )?;
        let rotation = fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]);
        let fov = props.number("FOVAngle").ok_or("camera without FOVAngle")?;
        camera(&mut out, &props, rotation, fov)?;
    }
    let props = object(&package, "TheWorld.PersistentLevel.SceneCapture2DActor_0")?;
    let capture = object(
        &package,
        "TheWorld.PersistentLevel.SceneCapture2DActor_0.SceneCapture2DComponent_0",
    )?;
    let fov = capture
        .number("FieldOfView")
        .ok_or("capture without FieldOfView")?;
    camera(&mut out, &props, vector(&props, "Rotation")?, fov)?;
    let cameras: Vec<i32> = selection
        .exports
        .iter()
        .enumerate()
        .filter(|(_, e)| selection.class_of(e) == "CameraActor")
        .map(|(o, _)| o as i32 + 1)
        .collect();
    if cameras.len() != 1 {
        return Err(format!(
            "expected one stage select camera, found {}",
            cameras.len()
        ));
    }
    let props = selection.read_object(cameras[0])?.0;
    let rotation = fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]);
    let fov = props.number("FOVAngle").ok_or("camera without FOVAngle")?;
    camera(&mut out, &props, rotation, fov)?;
    for p in &placements {
        f32s(&mut out, p);
    }
    let props = object(&selection, "TheWorld.PersistentLevel.Note_5")?;
    let position = vector(&props, "Location")?;
    let yaw = vector(&props, "Rotation")?[1];
    f32s(
        &mut out,
        &[
            position[0],
            position[1],
            position[2] - 82.0,
            yaw * TAU / 65536.0,
        ],
    );
    for model in &hub_models {
        for row in model {
            f32s(&mut out, &row[..3]);
        }
    }
    for (group, kind, number, name, text, cue) in &pages {
        for v in [*group, *kind, *number] {
            out.extend_from_slice(&v.to_le_bytes());
        }
        out.extend(super::message::message_field(name, 64)?);
        out.extend(super::message::message_field(text, 512)?);
        out.extend(padded(cue, 32));
    }
    ctx.write("lab-scene.bin", &out)
}
