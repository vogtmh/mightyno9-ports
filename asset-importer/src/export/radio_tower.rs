use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use super::character::{export_character, Options, Path};
use super::Context;
use crate::ue3::assets::StaticMesh;
use crate::ue3::package::{props_array, props_struct, Package, Props};

const PERSISTENT: &str = "Map09_RT_Persistent00";

pub fn write_middle_boss(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 512, ctx.quality);
    let pkg = ex.res.package(PERSISTENT)?;
    for (name, actor) in [
        ("body", "Bs15_RadioTower2"),
        ("core", "Bs15_CoreBoss"),
        ("gun", "Bs15BackGun"),
        ("back", "Parts.Bs15Back"),
        ("head", "Parts.Bs15Head"),
        ("lwing", "Parts.Bs15WingL"),
        ("rwing", "Parts.Bs15WingR"),
        ("bwing", "Parts.Bs15BWing"),
        ("cont", "Parts.Bs15Cont"),
        ("prop", "Parts.Bs15Propeller"),
        ("side", "Parts.Bs15Side"),
    ] {
        let path = format!("Bs15_ArcheType.{actor}.MySkeletalMeshComponent");
        let component = pkg.read_object(pkg.lookup(&path).ok_or_else(|| format!("missing {path}"))?)?.0;
        let mesh = object_value(&component, "SkeletalMesh");
        if mesh <= 0 { return Err(format!("{path} without local mesh")); }
        let mesh_path = pkg.full_path(mesh);
        let mut meshes = vec![mesh];
        if name == "gun" {
            let actor_path = format!("Bs15_ArcheType.{actor}");
            let actor_props = pkg.read_object(pkg.lookup(&actor_path).ok_or("missing Bs15 gun actor")?)?.0;
            let body_props = pkg.read_object(object_value(&actor_props, "BodyMeshComponent"))?.0;
            meshes.push(object_value(&body_props, "SkeletalMesh"));
            meshes.push(object_value(&actor_props, "HeadMissileMesh"));
            if meshes.iter().any(|mesh| *mesh <= 0) { return Err("missing Bs15 gun component mesh".into()); }
        }
        let mut sockets = Vec::new();
        for source in &meshes {
            let mesh_props = pkg.read_object(*source)?.0;
            for socket in int_array(mesh_props.raw("Sockets").unwrap_or(&[])) {
                let socket_name = name_value(&pkg.read_object(socket)?.0, "SocketName")
                    .ok_or_else(|| format!("{mesh_path} without socket name"))?;
                if !sockets.contains(&socket_name) { sockets.push(socket_name); }
            }
        }
        let axes = sockets.iter().flat_map(|socket| [format!("{socket}_Aim"), format!("{socket}_Up")])
            .collect::<Vec<_>>();
        sockets.extend(axes);
        let sets = int_array(component.raw("AnimSets").unwrap_or(&[]))
            .into_iter()
            .map(|set| (Path::main(pkg.full_path(set)), Vec::new()))
            .collect::<Vec<_>>();
        let socket_names = sockets.iter().map(String::as_str).collect::<Vec<_>>();
        let mesh_paths = meshes.iter().map(|mesh| Path::main(pkg.full_path(*mesh))).collect::<Vec<_>>();
        let branch_flags = match name {
            "core" => vec![("M_Screw", 1)],
            "gun" => vec![("M_Center", 1)],
            "head" => vec![("M_Gun1", 1)],
            "prop" => vec![("M_Fprop", 1), ("M_FpropBr", 2)],
            _ => Vec::new(),
        };
        let options = Options { branch_flags, photon: (name == "gun").then(|| vec![1.0, 0.0, 0.0]),
            geometry: (name == "gun").then(|| mesh_paths[1..].to_vec()),
            ..Options::default() };
        let mut bytes = export_character(
            &mut ex, &pkg, &mesh_paths, &sets, &socket_names, &options,
        )?;
        let (_, native) = pkg.read_object(mesh)?;
        let count_at = native + 28;
        let material_count = i32::from_le_bytes(pkg.data.get(count_at..count_at + 4)
            .ok_or("truncated Bs15 material count")?.try_into().unwrap());
        if !(0..=256).contains(&material_count) { return Err("invalid Bs15 material count".into()); }
        let origin_at = count_at + 4 + material_count as usize * 4;
        bytes.extend_from_slice(b"MN9N");
        bytes.extend_from_slice(pkg.data.get(origin_at..origin_at + 24).ok_or("truncated Bs15 mesh origin")?);
        ctx.write(&format!("stages/rt/bs15{name}.bin"), &bytes)?;
    }
    Ok(())
}

pub fn write_airship(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 512, ctx.quality);
    let pkg = ex.res.package(PERSISTENT)?;
    let monitor = write_monitor(&mut ex, &pkg)?;
    let mut out = export_character(
        &mut ex,
        &pkg,
        &[Path::main("Gm31_Model.Mesh.Gm31_Airship00")],
        &[],
        &[],
        &Options {
            material_flags: vec![("M_Rat_A_Monitor_Bs06_INST", 1 << 22)],
            ..Options::default()
        },
    )?;
    let actor = pkg.lookup("TheWorld.PersistentLevel.SkeletalMeshActorMAT_10").ok_or("missing Gm31 intro actor")?;
    let trigger = pkg.lookup("TheWorld.PersistentLevel.Trigger_0").ok_or("missing Gm31 trigger")?;
    let actor = pkg.read_object(actor)?.0;
    if fixed_value(&actor, "Rotation") != Some(vec![0.0, -16384.0, 0.0]) {
        return Err("unexpected Gm31 intro rotation".into());
    }
    let trigger = pkg.read_object(trigger)?.0;
    let cylinder = pkg.read_object(object_value(&trigger, "CylinderComponent"))?.0;
    let data = pkg.read_object(pkg.lookup("TheWorld.PersistentLevel.Main_Sequence.SubSeqDemoGm31.InterpData_1")
        .ok_or("missing Gm31 Matinee")?)?.0;
    let group = *int_array(data.raw("InterpGroups").ok_or("missing Gm31 groups")?).first()
        .ok_or("empty Gm31 groups")?;
    let group = pkg.read_object(group)?.0;
    let track = *int_array(group.raw("InterpTracks").ok_or("missing Gm31 tracks")?).first()
        .ok_or("empty Gm31 tracks")?;
    let track = pkg.read_object(track)?.0;
    if name_value(&track, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
        return Err("Gm31 needs relative movement".into());
    }
    out.extend_from_slice(b"MN9A");
    out.extend_from_slice(&7u32.to_le_bytes());
    for props in [&actor, &trigger] {
        for value in fixed_value(props, "Location").ok_or("missing Gm31 location")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
    }
    for value in [cylinder.number("CollisionRadius").unwrap_or(200.0),
                  cylinder.number("CollisionHeight").unwrap_or(587.8125),
                  data.number("InterpLength").ok_or("missing Gm31 length")?] {
        out.extend_from_slice(&(value as f32).to_le_bytes());
    }
    for field in ["PosTrack", "EulerTrack"] {
        let curve = props_struct(&pkg.names, track.raw(field).ok_or("missing Gm31 curve")?)?;
        let points = links(&pkg, &curve, "Points")?;
        if points.is_empty() || points.len() > 16 { return Err("invalid Gm31 curve size".into()); }
        let origin = fixed_value(&points[0], "OutVal").unwrap_or(vec![0.0; 3]);
        out.extend_from_slice(&(points.len() as u32).to_le_bytes());
        for point in points {
            out.extend_from_slice(&(point.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
            for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
                let mut values = fixed_value(&point, member).unwrap_or(vec![0.0; 3]);
                if field == "PosTrack" {
                    if member == "OutVal" {
                        for axis in 0..3 { values[axis] -= origin[axis]; }
                    }
                    values = vec![values[1], -values[0], values[2]];
                }
                for value in values {
                    out.extend_from_slice(&(value as f32).to_le_bytes());
                }
            }
            let mode = match name_value(&point, "InterpMode").as_deref() {
                Some("CIM_Constant") => 0u32,
                Some("CIM_Linear") => 1,
                _ => 2,
            };
            out.extend_from_slice(&mode.to_le_bytes());
        }
    }
    let checkpoints = ex.actors(&[PERSISTENT.to_owned()], &["MN9RestartTrigger"])?;
    out.extend_from_slice(&(checkpoints.len() as u32).to_le_bytes());
    for checkpoint in checkpoints {
        out.extend_from_slice(&(checkpoint.props.number("ExtraCost").unwrap_or(0.0) as u32).to_le_bytes());
        let position = fixed_value(&checkpoint.props, "Location").ok_or("checkpoint without location")?;
        for value in &position[1..3] { out.extend_from_slice(&(*value as f32).to_le_bytes()); }
    }
    for path in ["TheWorld.PersistentLevel.MN9Gm31Pawn_2", "TheWorld.PersistentLevel.Note_14"] {
        let props = pkg.read_object(pkg.lookup(path).ok_or("missing later Gm31 origin")?)?.0;
        for value in fixed_value(&props, "Location").ok_or("later Gm31 origin without location")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
    }
    for action in ["SeqAct_Interp_3", "SeqAct_Interp_10"] {
        let path = format!("TheWorld.PersistentLevel.Main_Sequence.SubSequenceHangable.{action}");
        let props = pkg.read_object(pkg.lookup(&path).ok_or("missing later Gm31 Matinee")?)?.0;
        let data = *variables(&pkg, &props, "Data")?.first().ok_or("later Gm31 without data")?;
        let data = pkg.read_object(data)?.0;
        out.extend_from_slice(&(data.number("InterpLength").ok_or("later Gm31 without duration")? as f32).to_le_bytes());
        let mut found = false;
        for group in int_array(data.raw("InterpGroups").ok_or("later Gm31 without groups")?) {
            let group = pkg.read_object(group)?.0;
            if name_value(&group, "GroupName").as_deref() != Some("Gm31") { continue; }
            for track in int_array(group.raw("InterpTracks").ok_or("later Gm31 without tracks")?) {
                if pkg.class_of(pkg.export(track)) != "InterpTrackMove" { continue; }
                if found { return Err("multiple later Gm31 move tracks".into()); }
                found = true;
                let track = pkg.read_object(track)?.0;
                if name_value(&track, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
                    return Err("later Gm31 requires relative movement".into());
                }
                let rotation = props_struct(&pkg.names, track.raw("EulerTrack").ok_or("later Gm31 without rotation")?)?;
                for point in links(&pkg, &rotation, "Points")? {
                    if fixed_value(&point, "OutVal") != Some(vec![0.0; 3]) {
                        return Err("later Gm31 has unexpected rotation".into());
                    }
                }
                let curve = props_struct(&pkg.names, track.raw("PosTrack").ok_or("later Gm31 without movement")?)?;
                let points = links(&pkg, &curve, "Points")?;
                if points.is_empty() || points.len() > 16 { return Err("invalid later Gm31 curve size".into()); }
                out.extend_from_slice(&(points.len() as u32).to_le_bytes());
                for point in points {
                    out.extend_from_slice(&(point.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
                    for field in ["OutVal", "ArriveTangent", "LeaveTangent"] {
                        for value in fixed_value(&point, field).unwrap_or(vec![0.0; 3]) {
                            out.extend_from_slice(&(value as f32).to_le_bytes());
                        }
                    }
                    let mode = match name_value(&point, "InterpMode").as_deref() {
                        Some("CIM_Constant") => 0u32,
                        Some("CIM_Linear") => 1,
                        _ => 2,
                    };
                    out.extend_from_slice(&mode.to_le_bytes());
                }
            }
        }
        if !found { return Err("later Gm31 move track missing".into()); }
    }
    out.extend_from_slice(&monitor);
    let collision_pkg = ex.res.package("MN9Game")?;
    let collision_id = collision_pkg.lookup("Gm31_Model.Mesh.RaT_AirShipColl00_01").ok_or("missing Gm31 collision mesh")?;
    let collision = StaticMesh::read(&collision_pkg, collision_id)?;
    let body = collision_pkg.read_object(collision.body_setup)?.0;
    let geometry = props_struct(&collision_pkg.names, body.raw("AggGeom").ok_or("missing Gm31 simple collision")?)?;
    let mut triangles = Vec::new();
    for hull in links(&collision_pkg, &geometry, "ConvexElems")? {
        let vertices = hull.raw("VertexData").ok_or("Gm31 collision hull without vertices")?;
        if vertices.len() < 4 || (vertices.len() - 4) % 12 != 0 { return Err("invalid Gm31 collision vertices".into()); }
        let vertices = vertices[4..].chunks_exact(12).map(|vertex|
            [0, 1, 2].map(|axis| f32::from_le_bytes(vertex[axis * 4..axis * 4 + 4].try_into().unwrap())))
            .collect::<Vec<_>>();
        let indices = int_array(hull.raw("FaceTriData").ok_or("Gm31 collision hull without faces")?);
        if indices.len() % 3 != 0 || indices.iter().any(|index| *index < 0 || *index as usize >= vertices.len()) {
            return Err("invalid Gm31 collision faces".into());
        }
        for face in indices.chunks_exact(3) { triangles.push([0, 1, 2].map(|index| vertices[face[index] as usize])); }
    }
    let mut segments = Vec::new();
    for triangle in triangles {
        let mut intersections = Vec::new();
        for (from, to) in [(0, 1), (1, 2), (2, 0)] {
            let (a, b) = (triangle[from], triangle[to]);
            if (a[0] < 0.0) != (b[0] < 0.0) {
                let fraction = a[0] / (a[0] - b[0]);
                intersections.push([a[1] + (b[1] - a[1]) * fraction, a[2] + (b[2] - a[2]) * fraction]);
            }
        }
        if intersections.len() == 2 && (intersections[1][0] - intersections[0][0])
            .hypot(intersections[1][1] - intersections[0][1]) > 0.5 {
            segments.push([intersections[0][0], intersections[0][1], intersections[1][0], intersections[1][1]]);
        }
    }
    if segments.is_empty() || segments.len() > 256 { return Err("invalid Gm31 deck collision slice".into()); }
    out.extend_from_slice(b"MN9D");
    out.extend_from_slice(&(segments.len() as u32).to_le_bytes());
    for segment in segments { for coordinate in segment { out.extend_from_slice(&coordinate.to_le_bytes()); } }
    out.extend_from_slice(b"MN9V");
    write_carrier_camera(&pkg, pkg.lookup("TheWorld.PersistentLevel.CameraActor_5").ok_or("missing Gm31 battle camera")?,
        "TheWorld.PersistentLevel.Main_Sequence.SubSequenceHangable.SeqAct_Interp_10", "Gm31Camera", &mut out)?;
    out.extend_from_slice(b"MN9F");
    for note in ["Note_15", "Note_9"] {
        let props = pkg.read_object(pkg.lookup(&format!("TheWorld.PersistentLevel.{note}")).ok_or("missing carrier handoff note")?)?.0;
        for value in fixed_value(&props, "Location").ok_or("carrier handoff note without location")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
    }
    let exit_action = "TheWorld.PersistentLevel.Main_Sequence.SubSequenceHangable.SeqAct_Interp_6";
    let action = pkg.read_object(pkg.lookup(exit_action).ok_or("missing carrier exit camera action")?)?.0;
    let data = *variables(&pkg, &action, "Data")?.first().ok_or("carrier exit camera without data")?;
    out.extend_from_slice(&(pkg.read_object(data)?.0.number("InterpLength").ok_or("carrier exit camera without length")? as f32).to_le_bytes());
    let mut exit_camera = None;
    for (offset, export) in pkg.exports.iter().enumerate() {
        if pkg.class_of(export) != "SeqVar_Object" { continue; }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        if name_value(&props, "VarName").as_deref() == Some("MiddleBossCamera3") {
            exit_camera = Some(object_value(&props, "ObjValue"));
            break;
        }
    }
    write_carrier_camera(&pkg, exit_camera.ok_or("missing carrier exit camera binding")?, exit_action, "Gm31Camera", &mut out)?;
    out.extend_from_slice(b"MN9B");
    write_carrier_camera(&pkg, pkg.lookup("TheWorld.PersistentLevel.CameraActor_4").ok_or("missing boarding camera")?,
        "TheWorld.PersistentLevel.Main_Sequence.SubSequenceHangable.SeqAct_Interp_21", "HangerCamera", &mut out)?;
    Ok(out)
}

fn write_carrier_camera(pkg: &std::rc::Rc<Package>, camera: i32, action_path: &str, group_name: &str, out: &mut Vec<u8>) -> Result<(), String> {
    let camera = pkg.read_object(camera)?.0;
    for field in ["Location", "Rotation"] {
        let values = fixed_value(&camera, field).or_else(|| (field == "Rotation").then(|| vec![0.0; 3]))
            .ok_or("Gm31 camera without location")?;
        for value in values {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
    }
    out.extend_from_slice(&(camera.number("FOVAngle").unwrap_or(90.0) as f32).to_le_bytes());
    let action = pkg.read_object(pkg.lookup(action_path)
        .ok_or("missing Gm31 camera Matinee")?)?.0;
    let data = *variables(&pkg, &action, "Data")?.first().ok_or("Gm31 camera without data")?;
    let data = pkg.read_object(data)?.0;
    let mut camera_group = None;
    for group in int_array(data.raw("InterpGroups").ok_or("Gm31 camera without groups")?) {
        let props = pkg.read_object(group)?.0;
        if name_value(&props, "GroupName").as_deref() == Some(group_name) { camera_group = Some(props); }
    }
    let group = camera_group.ok_or("missing Gm31 battle camera group")?;
    let track = int_array(group.raw("InterpTracks").ok_or("Gm31 camera without tracks")?).into_iter()
        .find(|track| pkg.class_of(pkg.export(*track)) == "InterpTrackMove").ok_or("missing Gm31 camera movement")?;
    let track = pkg.read_object(track)?.0;
    if name_value(&track, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") { return Err("unexpected Gm31 camera frame".into()); }
    for field in ["PosTrack", "EulerTrack"] {
        let curve = props_struct(&pkg.names, track.raw(field).ok_or("Gm31 camera without curve")?)?;
        let points = links(&pkg, &curve, "Points")?;
        if points.is_empty() || points.len() > 16 { return Err("invalid Gm31 camera curve".into()); }
        out.extend_from_slice(&(points.len() as u32).to_le_bytes());
        for point in points {
            out.extend_from_slice(&(point.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
            for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
                for value in fixed_value(&point, member).unwrap_or(vec![0.0; 3]) {
                    out.extend_from_slice(&(value as f32).to_le_bytes());
                }
            }
            let mode = match name_value(&point, "InterpMode").as_deref() { Some("CIM_Constant") => 0u32, Some("CIM_Linear") => 1, _ => 2 };
            out.extend_from_slice(&mode.to_le_bytes());
        }
    }
    Ok(())
}

fn write_monitor(ex: &mut Exporter, pkg: &std::rc::Rc<Package>) -> Result<Vec<u8>, String> {
    let mut out = b"MN9R".to_vec();
    out.extend_from_slice(&1u32.to_le_bytes());
    let capture = pkg.read_object(pkg.lookup("TheWorld.PersistentLevel.SceneCapture2DActor_0")
        .ok_or("missing Radio Tower capture")?)?.0;
    for value in fixed_value(&capture, "Location").ok_or("capture without location")? {
        out.extend_from_slice(&(value as f32).to_le_bytes());
    }
    let capture = pkg.read_object(object_value(&capture, "SceneCapture"))?.0;
    if capture.number("FieldOfView") != Some(20.0) || capture.number("FrameRate") != Some(15.0) {
        return Err("unexpected Radio Tower capture settings".into());
    }
    for name in ["Gm31Demo_Bs06", "Gm31Demo_Bs06Camera0", "Gm31Demo_Bs06Camera1"] {
        let variable = pkg.exports.iter().enumerate().find_map(|(offset, export)| {
            if pkg.class_of(export) != "SeqVar_Object" { return None; }
            let props = pkg.read_object(offset as i32 + 1).ok()?.0;
            (name_value(&props, "VarName").as_deref() == Some(name)).then_some(props)
        }).ok_or("missing monitor actor variable")?;
        let actor = pkg.read_object(object_value(&variable, "ObjValue"))?.0;
        let props = pkg.read_object(object_value(&actor, "ParentActor"))?.0;
        for value in fixed_value(&props, "Location").ok_or("monitor dummy without location")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
        let rotation = fixed_value(&props, "Rotation").ok_or("monitor dummy without rotation")?;
        if rotation != vec![0.0, -16384.0, 0.0] { return Err("unexpected monitor dummy rotation".into()); }
    }
    let material = pkg.lookup("Gm31_Model.Materials.M_Rat_A_Monitor_Bs06").ok_or("missing airship monitor material")?;
    let material = pkg.read_object(material)?.0;
    let expressions = int_array(material.raw("Expressions").ok_or("monitor material without expressions")?);
    for name in ["MaterialExpressionTextureSampleParameter2D_1", "Noiz", "X1", "X2", "x3"] {
        let expression = expressions.iter().find_map(|reference| {
            if *reference <= 0 { return None; }
            let props = pkg.read_object(*reference).ok()?.0;
            (name_value(&props, "ParameterName").as_deref() == Some(name)).then_some(props)
        }).ok_or_else(|| format!("missing monitor texture {name}"))?;
        let (texture_pkg, texture) = ex.resolve_some(pkg, object_value(&expression, "Texture"))?;
        out.extend_from_slice(&ex.diffuse_texture(&texture_pkg, texture)?.to_le_bytes());
    }
    let screenshot = pkg.lookup("Gm31_Model.Materials.T_RaT_A_Monitor_TutScrShot")
        .ok_or("missing monitor screenshot")?;
    out.extend_from_slice(&ex.diffuse_texture(pkg, screenshot)?.to_le_bytes());
    for action in ["SeqAct_Interp_13", "SeqAct_Interp_25", "SeqAct_Interp_3"] {
        let path = format!("TheWorld.PersistentLevel.Main_Sequence.SubSeqDemoGm31.{action}");
        let props = pkg.read_object(pkg.lookup(&path).ok_or("missing monitor Matinee")?)?.0;
        let data = *variables(pkg, &props, "Data")?.first().ok_or("monitor Matinee without data")?;
        let data = pkg.read_object(data)?.0;
        let length = data.number("InterpLength").unwrap_or(5.0) as f32;
        out.extend_from_slice(&length.to_le_bytes());
        for name in ["Bs06", "Bs06Camera0", "Bs06Camera1"] {
            let group = int_array(data.raw("InterpGroups").ok_or("monitor without groups")?).into_iter()
                .find(|group| pkg.read_object(*group).ok().and_then(|value| name_value(&value.0, "GroupName")).as_deref() == Some(name))
                .ok_or("monitor group missing")?;
            let group = pkg.read_object(group)?.0;
            let track = int_array(group.raw("InterpTracks").ok_or("monitor group without tracks")?).into_iter()
                .find(|track| pkg.class_of(pkg.export(*track)) == "InterpTrackMove").ok_or("monitor move track missing")?;
            let track = pkg.read_object(track)?.0;
            if name_value(&track, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
                return Err("monitor requires relative Matinee".into());
            }
            for field in ["PosTrack", "EulerTrack"] {
                let curve = props_struct(&pkg.names, track.raw(field).ok_or("missing monitor curve")?)?;
                let points = links(pkg, &curve, "Points")?;
                if points.len() < 2 || points.len() > 16 { return Err("invalid monitor key count".into()); }
                let origin = fixed_value(&points[0], "OutVal").unwrap_or(vec![0.0; 3]);
                out.extend_from_slice(&(points.len() as u32).to_le_bytes());
                for point in points {
                    out.extend_from_slice(&(point.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
                    for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
                        let mut value = fixed_value(&point, member).unwrap_or(vec![0.0; 3]);
                        if member == "OutVal" {
                            for axis in 0..3 { value[axis] -= origin[axis]; }
                        }
                        if field == "PosTrack" { value = vec![value[1], -value[0], value[2]]; }
                        for value in value { out.extend_from_slice(&(value as f32).to_le_bytes()); }
                    }
                    let mode = match name_value(&point, "InterpMode").as_deref() {
                        Some("CIM_Constant") => 0u32,
                        Some("CIM_Linear") => 1,
                        _ => 2,
                    };
                    out.extend_from_slice(&mode.to_le_bytes());
                }
            }
        }
    }
    Ok(out)
}

// src/radio_event.h indexes these lists; keep their order.
const EVENT_NOTES: [&str; 13] = [
    "Note_11", "Note_12", "Note_16", "Note_17", "Note_18", "Note_19", "Note_20", "Note_21", "Note_22", "Note_23",
    "Note_24", "Note_25", "Note_27",
];
const EVENT_ACTORS: [&str; 25] = [
    "Boss06 Mat00", "Zk03_00", "Zk03_01", "Zk03_02", "Zk03_03", "Zk03_04", "Zk03_05", "Zk03Missil00",
    "Zk03Missil01", "Zk03Missil02", "Zk03Missil03", "Zk03Missil04", "Zk03Missil05", "R_Mis2", "R_Mis3", "R_Mis4",
    "L_Mis2", "L_Mis3", "L_Mis4", "As_Bs08", "As_Bs08Bit", "As_Bs08Shell", "As_Bs08Shell_Atk", "Bs08_RideGm01",
    "DemoBs06",
];
const EVENT_MODELS: [&str; 6] = [
    "Bs06_model.Mesh.Bs06_Body1", "Zk03_model.Mesh.Zk03_body1", "Bs06_model.Mesh.Bs06_Bomb1",
    "Bs08_model.Mesh.Bs08_Body1", "Bs08_model.Mesh.Bs08_Camera1", "Gm01_Model.Mesh.Gm01_Model01",
];
const EVENT_MATINEES: [&str; 25] = [
    "Event00Base.InterpData_1", "Event00Base.InterpData_18", "Event00Base.InterpData_23", "InterpData_6",
    "NormalEvent.InterpData_13", "NormalEvent.InterpData_3", "NormalEvent.InterpData_9",
    "NormalEvent.SubSeq_Bs06ZkMissile1.InterpData_16", "NormalEvent.SubSeq_Bs06ZkMissile2.InterpData_22",
    "NormalEvent.SubSeq_Bs06ZkMissile3.InterpData_24", "NormalEvent.SubSeq_Bs06ZkMissile4.InterpData_26",
    "NormalEvent.SubSeq_Bs06ZkMissile5.InterpData_28", "NormalEvent.SubSeq_Bs06ZkMissile6.InterpData_12",
    "InterpData_1", "InterpData_4", "OfficialEvent.InterpData_10", "OfficialEvent.InterpData_11",
    "OfficialEvent.InterpData_14", "OfficialEvent.InterpData_17", "OfficialEvent.InterpData_19",
    "OfficialEvent.InterpData_20", "OfficialEvent.InterpData_22", "OfficialEvent.InterpData_33",
    "OfficialEvent.InterpData_9", "::SubSeqDemoBs06MBsAfter.InterpData_15",
];

fn put_name(out: &mut Vec<u8>, name: &str, size: usize) -> Result<(), String> {
    if name.len() >= size || !name.is_ascii() { return Err(format!("event name {name} does not fit {size}")); }
    out.extend_from_slice(name.as_bytes());
    out.resize(out.len() + size - name.len(), 0);
    Ok(())
}

fn put_curve(pkg: &Package, track: &Props, field: &str, length: f64, out: &mut Vec<u8>) -> Result<(), String> {
    let curve = props_struct(&pkg.names, track.raw(field).ok_or("event move without curve")?)?;
    let points = links(pkg, &curve, "Points")?;
    if points.len() > 16 { return Err("event curve has too many keys".into()); }
    out.extend_from_slice(&(points.len() as u32).to_le_bytes());
    let mut previous = -1.0;
    for point in points {
        let time = point.number("InVal").unwrap_or(0.0);
        if time <= previous || time > length + 1e-3 { return Err("event curve keys out of order".into()); }
        previous = time;
        out.extend_from_slice(&(time as f32).to_le_bytes());
        for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
            for value in fixed_value(&point, member).unwrap_or(vec![0.0; 3]) {
                out.extend_from_slice(&(value as f32).to_le_bytes());
            }
        }
        let mode = match name_value(&point, "InterpMode").as_deref() { Some("CIM_Constant") => 0u32, Some("CIM_Linear") => 1, _ => 2 };
        out.extend_from_slice(&mode.to_le_bytes());
    }
    Ok(())
}

/// The after-middle-boss demo (SubSequenceHangable Event00Base/NormalEvent/OfficialEvent): placed actors, their
/// model native transforms, the scripted notes and every Matinee the Kismet graph plays on them.
pub fn write_event(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 512, ctx.quality);
    let pkg = ex.res.package(PERSISTENT)?;
    let mut out = b"MN9Y".to_vec();
    out.extend_from_slice(&1u32.to_le_bytes());
    for note in EVENT_NOTES {
        let props = pkg.read_object(pkg.lookup(&format!("TheWorld.PersistentLevel.{note}")).ok_or("missing event note")?)?.0;
        for value in fixed_value(&props, "Location").ok_or("event note without location")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
        for value in fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]) {
            out.extend_from_slice(&(value as i32).to_le_bytes());
        }
    }
    let mut variables = std::collections::HashMap::new();
    for (offset, export) in pkg.exports.iter().enumerate() {
        if pkg.class_of(export) != "SeqVar_Object" { continue; }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        if let Some(name) = name_value(&props, "VarName") {
            let object = object_value(&props, "ObjValue");
            if object > 0 { variables.entry(name).or_insert(object); }
        }
    }
    let mut gm01 = None;
    for name in EVENT_ACTORS {
        let actor = *variables.get(name).ok_or_else(|| format!("missing event actor {name}"))?;
        let props = pkg.read_object(actor)?.0;
        let component = object_value(&props, if name == "Bs08_RideGm01" { "StaticMeshComponent" } else { "SkeletalMeshComponent" });
        let component_props = pkg.read_object(component)?.0;
        let mesh = object_value(&component_props, if name == "Bs08_RideGm01" { "StaticMesh" } else { "SkeletalMesh" });
        let mesh_path = pkg.full_path(mesh);
        let model = EVENT_MODELS.iter().position(|path| *path == mesh_path)
            .ok_or_else(|| format!("unexpected event mesh {mesh_path}"))?;
        if name == "Bs08_RideGm01" { gm01 = Some((mesh, component_props.clone())); }
        out.extend_from_slice(&(model as u32).to_le_bytes());
        for value in fixed_value(&props, "Location").ok_or("event actor without location")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
        for value in fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]) {
            out.extend_from_slice(&(value as i32).to_le_bytes());
        }
    }
    for path in &EVENT_MODELS[..5] {
        let (mesh_pkg, mesh) = ex.resolve_some(&pkg, pkg.lookup(path).ok_or_else(|| format!("missing {path}"))?)?;
        let (_, native) = mesh_pkg.read_object(mesh)?;
        let count_at = native + 28;
        let count = i32::from_le_bytes(mesh_pkg.data.get(count_at..count_at + 4).ok_or("truncated event mesh")?.try_into().unwrap());
        if !(0..=256).contains(&count) { return Err("invalid event mesh material count".into()); }
        let origin_at = count_at + 4 + count as usize * 4;
        out.extend_from_slice(mesh_pkg.data.get(origin_at..origin_at + 24).ok_or("truncated event mesh origin")?);
    }
    for path in EVENT_MATINEES {
        let full = match path.strip_prefix("::") {
            Some(root) => format!("TheWorld.PersistentLevel.Main_Sequence.{root}"),
            None => format!("TheWorld.PersistentLevel.Main_Sequence.SubSequenceHangable.{path}"),
        };
        let data = pkg.read_object(pkg.lookup(&full).ok_or_else(|| format!("missing {full}"))?)?.0;
        let length = data.number("InterpLength").unwrap_or(5.0);
        out.extend_from_slice(&(length as f32).to_le_bytes());
        let groups = int_array(data.raw("InterpGroups").ok_or("event Matinee without groups")?);
        out.extend_from_slice(&(groups.len() as u32).to_le_bytes());
        for group in groups {
            let group = pkg.read_object(group)?.0;
            put_name(&mut out, &name_value(&group, "GroupName").ok_or("event group without name")?, 16)?;
            let tracks = int_array(group.raw("InterpTracks").unwrap_or(&[]));
            let class = |track: &i32| pkg.class_of(pkg.export(*track)).to_owned();
            let moves = tracks.iter().filter(|track| class(track) == "InterpTrackMove").collect::<Vec<_>>();
            if moves.len() > 1 { return Err("event group with several move tracks".into()); }
            if let Some(track) = moves.first() {
                let track = pkg.read_object(**track)?.0;
                if name_value(&track, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
                    return Err("event move must be relative".into());
                }
                put_curve(&pkg, &track, "PosTrack", length, &mut out)?;
                put_curve(&pkg, &track, "EulerTrack", length, &mut out)?;
            } else {
                out.extend_from_slice(&[0; 8]);
            }
            let mut anims = Vec::new();
            let mut events = Vec::new();
            let mut sounds = Vec::new();
            for track in &tracks {
                let kind = class(track);
                let props = pkg.read_object(*track)?.0;
                if kind == "InterpTrackAnimControl" {
                    let overlay = name_value(&props, "SlotName").as_deref() == Some("SlotA");
                    for key in links(&pkg, &props, "AnimSeqs")? {
                        let looping = matches!(key.get("bLooping"), Some(crate::ue3::package::Value::Bool(true)));
                        anims.push((key.number("StartTime").unwrap_or(0.0), name_value(&key, "AnimSeqName").unwrap_or_default(),
                                    key.number("AnimPlayRate").unwrap_or(1.0), looping, overlay));
                    }
                } else if kind == "InterpTrackEvent" {
                    for key in links(&pkg, &props, "EventTrack")? {
                        events.push((key.number("Time").unwrap_or(0.0), name_value(&key, "EventName").unwrap_or_default()));
                    }
                } else if kind == "InterpTrackSound" {
                    for key in links(&pkg, &props, "Sounds")? {
                        let sound = object_value(&key, "Sound");
                        let name = pkg.full_path(sound);
                        sounds.push((key.number("Time").unwrap_or(0.0), name.rsplit('.').next().unwrap_or("").to_owned()));
                    }
                }
            }
            out.extend_from_slice(&(anims.len() as u32).to_le_bytes());
            for (time, clip, rate, looping, overlay) in anims {
                out.extend_from_slice(&(time as f32).to_le_bytes());
                put_name(&mut out, &clip, 32)?;
                out.extend_from_slice(&(rate as f32).to_le_bytes());
                out.extend_from_slice(&(looping as u32 | (overlay as u32) << 1).to_le_bytes());
            }
            out.extend_from_slice(&(events.len() as u32).to_le_bytes());
            for (time, name) in events {
                out.extend_from_slice(&(time as f32).to_le_bytes());
                put_name(&mut out, &name, 16)?;
            }
            out.extend_from_slice(&(sounds.len() as u32).to_le_bytes());
            for (time, name) in sounds {
                out.extend_from_slice(&(time as f32).to_le_bytes());
                put_name(&mut out, &name, 48)?;
            }
        }
    }
    // SubSeqDemoBs06MBsAfter's SeqEvent_Touch: Aviator's flyby above the carrier hand-off.
    let trigger = pkg.read_object(pkg.lookup("TheWorld.PersistentLevel.Trigger_2").ok_or("missing flyby trigger")?)?.0;
    let cylinder = pkg.read_object(object_value(&trigger, "CylinderComponent"))?.0;
    for value in fixed_value(&trigger, "Location").ok_or("flyby trigger without location")? {
        out.extend_from_slice(&(value as f32).to_le_bytes());
    }
    for key in ["CollisionRadius", "CollisionHeight"] {
        out.extend_from_slice(&(cylinder.number(key).ok_or("flyby trigger without size")? as f32).to_le_bytes());
    }
    ctx.write("stages/rt/event.bin", &out)?;
    let (mesh, component) = gm01.ok_or("missing Gm01 ride")?;
    let (mesh_pkg, mesh_index) = ex.resolve_some(&pkg, mesh)?;
    let static_mesh = StaticMesh::read(&mesh_pkg, mesh_index)?;
    let overrides = int_array(component.raw("Materials").unwrap_or(&[]));
    let mut sections = Vec::new();
    for (index, section) in static_mesh.sections.iter().enumerate() {
        let (diffuse, flags) = match overrides.get(index).copied().filter(|material| *material != 0) {
            Some(material) => ex.material(&pkg, material)?,
            None => ex.material(&mesh_pkg, section.material)?,
        };
        sections.push((section.first, section.faces * 3, diffuse, flags));
    }
    ctx.write("stages/rt/gm01.bin", &super::enemies::static_sections_character(&static_mesh, &sections, &ex))
}

fn links(pkg: &Package, props: &Props, field: &str) -> Result<Vec<Props>, String> {
    props
        .raw(field)
        .map_or(Ok(Vec::new()), |raw| props_array(&pkg.names, raw))
}

fn variables(pkg: &Package, props: &Props, desc: &str) -> Result<Vec<i32>, String> {
    Ok(links(pkg, props, "VariableLinks")?
        .iter()
        .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
        .flat_map(|link| int_array(link.raw("LinkedVariables").unwrap_or(&[])))
        .collect())
}

fn delay(pkg: &Package, props: &Props, output: &str) -> Result<f64, String> {
    for link in links(pkg, props, "OutputLinks")? {
        if name_value(&link, "LinkDesc").as_deref() != Some(output) {
            continue;
        }
        let mut value = link.number("ActivateDelay").unwrap_or(0.0);
        for edge in links(pkg, &link, "Links")? {
            let target = object_value(&edge, "LinkedOp");
            if target > 0 && pkg.class_of(pkg.export(target)) == "SeqAct_Delay" {
                value += pkg.read_object(target)?.0.number("Duration").unwrap_or(0.0);
            }
        }
        return Ok(value);
    }
    Ok(0.0)
}

pub fn write_hooks(ex: &Exporter) -> Result<Vec<u8>, String> {
    let levels = ex.level_packages(PERSISTENT)?;
    let mut actors = ex.actors(&levels, &["MN9HangableActor"])?;
    actors.retain(|actor| name_value(&actor.props, "HangableType").as_deref() != Some("TYPE_BS") ||
        (actor.level == PERSISTENT && (actor.index == 4091 || actor.index == 4098 || actor.index == 4106)));
    actors.sort_by(|left, right| {
        left.level
            .cmp(&right.level)
            .then(left.index.cmp(&right.index))
    });
    if actors.len() != 25 {
        return Err(format!(
            "Radio Tower: expected 22 ordinary hooks and three encounter hooks, got {}",
            actors.len()
        ));
    }
    let pkg = ex.res.package(PERSISTENT)?;
    let mut out = b"MN9H".to_vec();
    out.extend_from_slice(&6u32.to_le_bytes());
    out.extend_from_slice(&(actors.len() as u32).to_le_bytes());
    let (moving, visuals) = hook_records(&pkg, PERSISTENT, &actors,
        |actor| format!("{}:{}", actor.level, actor.index),
        |actor| if actor.index == 4106 { 8 } else if actor.index == 4098 { 16 }
            else if name_value(&actor.props, "HangableType").as_deref() == Some("TYPE_BS") { 4 } else { 0 },
        &mut out)?;
    if moving != 18 {
        return Err(format!(
            "Radio Tower: expected 18 moving hook curves, got {moving}"
        ));
    }
    let arrival = pkg.lookup("TheWorld.PersistentLevel.Note_0").ok_or("Radio Tower boss arrival note missing")?;
    let position = fixed_value(&pkg.read_object(arrival)?.0, "Location").ok_or("Radio Tower boss arrival location missing")?;
    for value in position { out.extend_from_slice(&(value as f32).to_le_bytes()); }
    // The persistent map has five winds; the Aviator arena (Map09_RAT12) supplies the sixth.
    let winds = ex.actors(&levels, &["MN9WindVolume"])?;
    if winds.len() != 6 {
        return Err(format!("Radio Tower: expected six wind volumes, got {}", winds.len()));
    }
    out.extend_from_slice(b"MN9W");
    out.extend_from_slice(&(winds.len() as u32).to_le_bytes());
    for wind in winds {
        let (center, extent) = ex.brush_box(&wind.package, &wind.props)?.ok_or("wind without bounds")?;
        if fixed_value(&wind.props, "Rotation").is_some_and(|angles| angles.iter().any(|value| *value != 0.0)) ||
            wind.props.number("DrawScale").unwrap_or(1.0) != 1.0 ||
            fixed_value(&wind.props, "DrawScale3D").is_some_and(|scale| scale.iter().any(|value| *value != 1.0)) {
            return Err("Radio Tower: transformed wind volume".into());
        }
        for side in [-1.0, 1.0] {
            for axis in 0..3 {
                out.extend_from_slice(&((center[axis] + side * extent[axis]) as f32).to_le_bytes());
            }
        }
        for value in fixed_value(&wind.props, "ZoneVelocity").ok_or("wind without velocity")? {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
    }
    for visual in visuals { out.extend_from_slice(&visual.to_le_bytes()); }
    Ok(out)
}

/// The Prison's two Twin propeller hooks (MN9HangableActor_1 / _13 in Map08_CallStage_Persistent00): each rises
/// with its SubSequenceHangable Matinee while Call hangs on it (HangableAttach plays, HangableDetach reverses).
/// MN9H v6 like the Radio Tower's, with no arrival note (zero) and no wind volumes.
pub fn write_prison_hooks(ex: &Exporter) -> Result<Vec<u8>, String> {
    const PRISON: &str = "Map08_CallStage_Persistent00";
    let levels = ex.level_packages(PRISON)?;
    let mut actors = ex.actors(&levels, &["MN9HangableActor"])?;
    actors.sort_by(|left, right| left.level.cmp(&right.level).then(left.index.cmp(&right.index)));
    if actors.len() != 2 || actors.iter().any(|actor| actor.level != PRISON) {
        return Err(format!("Prison: expected two persistent hooks, got {}", actors.len()));
    }
    let pkg = ex.res.package(PRISON)?;
    let mut out = b"MN9H".to_vec();
    out.extend_from_slice(&6u32.to_le_bytes());
    out.extend_from_slice(&(actors.len() as u32).to_le_bytes());
    let (moving, visuals) = hook_records(&pkg, PRISON, &actors, |actor| format!("prison:{}", actor.index),
        |_| 0, &mut out)?;
    if moving != 2 { return Err(format!("Prison: expected two moving hooks, got {moving}")); }
    out.extend_from_slice(&[0; 12]);
    out.extend_from_slice(b"MN9W");
    out.extend_from_slice(&0u32.to_le_bytes());
    for visual in visuals { out.extend_from_slice(&visual.to_le_bytes()); }
    Ok(out)
}

/// The MN9H records of `actors` (placed in `persistent`): identity, Location, mode (Matinee motion 1 continuous / 2
/// attach-driven, plus `flags`), length, Completed / Reversed delays and the relative move keys of the SeqAct_Interp
/// bound to each. Returns how many ordinary (not TYPE_BS) hooks move, and each hook's mesh visual.
fn hook_records(pkg: &std::rc::Rc<Package>, persistent: &str, actors: &[super::exporter::Actor],
                identity: impl Fn(&super::exporter::Actor) -> String,
                flags: impl Fn(&super::exporter::Actor) -> u32, out: &mut Vec<u8>) -> Result<(u32, Vec<u32>), String> {
    let pkg = pkg.clone();
    let mut moving = 0;
    let mut visuals = Vec::new();
    for actor in actors {
        let component = object_value(&actor.props, "Mesh");
        let mesh = if component > 0 {
            object_value(&actor.package.read_object(component)?.0, "SkeletalMesh")
        } else { 0 };
        let visual = match actor.package.object_name(mesh) {
            "G_MN_DriftHangTwin00" => 1u32,
            "G_MN_DriftHangEvent00" => 2,
            _ if mesh == 0 => 0,
            "G_MN_DriftHang00" => 0,
            name => return Err(format!("Radio Tower: unknown hook mesh {name}")),
        };
        visuals.push(visual);
        let special = name_value(&actor.props, "HangableType").as_deref() == Some("TYPE_BS");
        let mut binding = None;
        let mut bound_group = None;
        if actor.level == persistent {
            for (offset, entry) in pkg.exports.iter().enumerate() {
                if pkg.class_of(entry) != "SeqAct_Interp" {
                    continue;
                }
                let props = pkg.read_object(offset as i32 + 1)?.0;
                for link in links(&pkg, &props, "VariableLinks")? {
                    if name_value(&link, "LinkDesc").as_deref() == Some("Data") {
                        continue;
                    }
                    for variable in int_array(link.raw("LinkedVariables").unwrap_or(&[])) {
                        if variable <= 0 { continue; }
                        let variable_props = pkg.read_object(variable)?.0;
                        let named_middle = persistent == PERSISTENT && actor.index == 4106 &&
                            name_value(&variable_props, "FindVarName").as_deref() == Some("MiddleBossHangable");
                        if object_value(&variable_props, "ObjValue") == actor.index || named_middle {
                            if binding.is_some() {
                                return Err("Radio Tower: multiple hook Matinees".into());
                            }
                            let parent = object_value(&props, "ParentSequence");
                            let mut on_attach = false;
                            for (event_offset, event) in pkg.exports.iter().enumerate() {
                                if pkg.class_of(event) == "MN9SeqEventHangableAttach"
                                    && object_value(
                                        &pkg.read_object(event_offset as i32 + 1)?.0,
                                        "ParentSequence",
                                    ) == parent
                                {
                                    on_attach = true;
                                }
                            }
                            binding = Some((props.clone(), on_attach));
                            bound_group = name_value(&link, "LinkDesc");
                        }
                    }
                }
            }
        }
        let mut name = identity(actor).into_bytes();
        if name.len() >= 32 {
            return Err("Radio Tower hook identity exceeds 31 bytes".into());
        }
        name.resize(32, 0);
        out.extend_from_slice(&name);
        let position =
            fixed_value(&actor.props, "Location").ok_or("Radio Tower hook without Location")?;
        for value in position {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
        let mode = binding
            .as_ref()
            .map_or(0u32, |(_, on_attach)| if *on_attach { 2 } else { 1 });
        out.extend_from_slice(&(mode | flags(actor)).to_le_bytes());
        let mut length = 0.0;
        let mut forward_hold = 0.0;
        let mut reverse_hold = 0.0;
        let mut points = Vec::new();
        if let Some((props, _)) = binding {
            let data = *variables(&pkg, &props, "Data")?
                .first()
                .ok_or("Radio Tower hook without InterpData")?;
            let data = pkg.read_object(data)?.0;
            length = data.number("InterpLength").unwrap_or(5.0);
            forward_hold = delay(&pkg, &props, "Completed")?;
            reverse_hold = delay(&pkg, &props, "Reversed")?;
            for group in int_array(data.raw("InterpGroups").unwrap_or(&[])) {
                let group = pkg.read_object(group)?.0;
                if name_value(&group, "GroupName") != bound_group { continue; }
                for track in int_array(group.raw("InterpTracks").unwrap_or(&[]))
                {
                    if pkg.class_of(pkg.export(track)) != "InterpTrackMove" {
                        continue;
                    }
                    let track = pkg.read_object(track)?.0;
                    if name_value(&track, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
                        return Err("Radio Tower hook has a non-relative track".into());
                    }
                    let curve = props_struct(
                        &pkg.names,
                        track
                            .raw("PosTrack")
                            .ok_or("Radio Tower hook without PosTrack")?,
                    )?;
                    points = links(&pkg, &curve, "Points")?;
                }
            }
            if points.is_empty() {
                return Err("Radio Tower hook has an empty movement curve".into());
            }
            if !special { moving += 1; }
        }
        for value in [length, forward_hold, reverse_hold] {
            out.extend_from_slice(&(value as f32).to_le_bytes());
        }
        out.extend_from_slice(&(points.len() as u32).to_le_bytes());
        if let Some(first) = points.first() {
            let origin = fixed_value(first, "OutVal").ok_or("Radio Tower curve without origin")?;
            for point in points {
                out.extend_from_slice(&(point.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
                let value =
                    fixed_value(&point, "OutVal").ok_or("Radio Tower key without OutVal")?;
                for axis in 0..3 {
                    out.extend_from_slice(&((value[axis] - origin[axis]) as f32).to_le_bytes());
                }
                for field in ["ArriveTangent", "LeaveTangent"] {
                    let values = fixed_value(&point, field).unwrap_or(vec![0.0; 3]);
                    for value in &values[..3] {
                        out.extend_from_slice(&(*value as f32).to_le_bytes());
                    }
                }
                let mode = match name_value(&point, "InterpMode").as_deref() {
                    Some("CIM_Constant") => 0u32,
                    Some("CIM_Linear") => 1,
                    _ => 2,
                };
                out.extend_from_slice(&mode.to_le_bytes());
            }
        }
    }
    Ok((moving, visuals))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ue3::resolver::Resolver;

    #[test]
    #[ignore = "requires original game data; MN9_WIND_SOURCE points to CookedPCConsole"]
    fn radio_tower_arena_updraft_source() {
        let cooked = std::env::var_os("MN9_WIND_SOURCE").expect("MN9_WIND_SOURCE");
        let resolver = Resolver::new(cooked).unwrap();
        let ex = Exporter::new(&resolver, 256, super::super::Quality::Standard);
        let hooks = write_hooks(&ex).unwrap();
        let hook_count = u32::from_le_bytes(hooks[8..12].try_into().unwrap()) as usize;
        let wind_end = hooks.len() - hook_count * 4; // MN9H v6 hook visuals follow the winds.
        const RECORD_BYTES: usize = 9 * 4;
        let winds = &hooks[wind_end - (8 + 6 * RECORD_BYTES)..wind_end];
        assert_eq!(&winds[..8], b"MN9W\x06\0\0\0");
        let arena = winds[8 + 5 * RECORD_BYTES..]
            .chunks_exact(4)
            .map(|value| f32::from_le_bytes(value.try_into().unwrap()))
            .collect::<Vec<_>>();
        assert_eq!(arena, [-128.0, 1648.0, 65952.0, 128.0, 5744.0, 68000.0, 0.0, 0.0, 400.0]);
    }
}
