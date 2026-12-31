use super::{Context, exporter::{Exporter, fixed_value, object_value}};

/// MN9P v2: the twelve alarm / elevator lights, then the corridor CCTV records (see captures).
pub fn write_visuals(ctx: &Context, dir: &str) -> Result<(), String> {
    let ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let mut bytes = b"MN9P".to_vec();
    bytes.extend(2u32.to_le_bytes());
    bytes.extend(12u32.to_le_bytes());
    for (package, class) in [("Map08_CallStage_Persistent00", "PointLightToggleable"),
                             ("Map08_CallStage06b", "PointLightMovable")] {
        let actors = ex.actors(&[package.to_owned()], &[class])?;
        if actors.len() != 6 { return Err(format!("Prison: expected six {class}")); }
        for actor in actors {
            let light = actor.package.read_object(object_value(&actor.props, "LightComponent"))?.0;
            let pos = fixed_value(&actor.props, "Location").ok_or("Prison light location")?;
            let color = fixed_value(&light, "LightColor").ok_or("Prison light color")?;
            for v in pos.iter().take(3).copied().chain([
                light.number("Radius").ok_or("Prison light radius")?,
                light.number("Brightness").ok_or("Prison light brightness")?,
                color[2], color[1], color[0],
            ]) { bytes.extend((v as f32).to_le_bytes()); }
        }
    }
    let captures = captures(ctx, &ex)?;
    bytes.extend((captures.len() as u32).to_le_bytes());
    for record in &captures {
        for v in record { bytes.extend(v.to_le_bytes()); }
    }
    ctx.write(&format!("{dir}/visuals.bin"), &bytes)
}

/// Per Map08_SceneCapture_Lv0N SceneCapture2DActor writing T_Call_Monitor00_NN (the Sanda room's _09 has its own
/// pages): Location, Rotation (UE units), FieldOfView, FarPlane, FrameRate, then the Location of the
/// MN9StaticMeshActor showing it (StaticMesh Call_Monitor00_NN).
fn captures(ctx: &Context, ex: &Exporter) -> Result<Vec<[f32; 12]>, String> {
    let mut screens = std::collections::HashMap::new();
    for package in ["Map08_CallStage_Persistent00", "Map08_CallStage02", "Map08_CallStage03", "Map08_CallStage04",
                    "Map08_CallStage05"] {
        let pkg = ctx.resolver.package(package)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) != "StaticMeshComponent" { continue; }
            let props = pkg.read_object(offset as i32 + 1)?.0;
            let Some(nn) = pkg.object_name(object_value(&props, "StaticMesh")).strip_prefix("Call_Monitor00_") else {
                continue;
            };
            let owner = pkg.read_object(e.outer)?.0;
            let location = fixed_value(&owner, "Location").ok_or("Prison monitor location")?;
            screens.insert(nn.to_owned(), [location[0] as f32, location[1] as f32, location[2] as f32]);
        }
    }
    let mut out = Vec::new();
    for level in 0..7 {
        for actor in ex.actors(&[format!("Map08_SceneCapture_Lv{level:02}")], &["SceneCapture2DActor"])? {
            let comp = actor.package.read_object(object_value(&actor.props, "SceneCapture"))?.0;
            let target = actor.package.object_name(object_value(&comp, "TextureTarget"));
            let nn = target.strip_prefix("T_Call_Monitor00_").ok_or_else(|| format!("Prison capture target {target}"))?;
            if nn == "09" { continue; }
            let screen = screens.get(nn).ok_or_else(|| format!("Prison: no Call_Monitor00_{nn} screen"))?;
            let pos = fixed_value(&actor.props, "Location").ok_or("Prison capture location")?;
            let rot = fixed_value(&actor.props, "Rotation").unwrap_or(vec![0.0; 3]);
            // SceneCapture2DComponent / SceneCaptureComponent defaults when not serialized
            let fov = comp.number("FieldOfView").unwrap_or(80.0);
            let far = comp.number("FarPlane").unwrap_or(0.0);
            let rate = comp.number("FrameRate").unwrap_or(30.0);
            let mut record = [0.0f32; 12];
            for (k, v) in pos.iter().take(3).chain(rot.iter().take(3)).chain([fov, far, rate].iter()).enumerate() {
                record[k] = *v as f32;
            }
            record[9..].copy_from_slice(screen);
            out.push(record);
        }
    }
    if out.len() != 6 { return Err(format!("Prison: expected six corridor captures, found {}", out.len())); }
    Ok(out)
}
/// Cryosphere's room CCTV (Map05_WWB13): MN9K v1, a count, then per SceneCapture2DActor the PrisonCapture record
/// (Location, Rotation, FieldOfView, FarPlane, FrameRate, the Location of the MN_Monitor00 screen whose override
/// material shows its TextureTarget) and the target's aspect (SizeX / SizeY).
pub fn write_wwb_captures(ctx: &Context, dir: &str) -> Result<(), String> {
    use super::exporter::{array, int_array};
    let pkg = ctx.resolver.package("Map05_WWB13")?;
    let mut screens = std::collections::HashMap::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "StaticMeshComponent" { continue; }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        if pkg.object_name(object_value(&props, "StaticMesh")) != "MN_Monitor00" { continue; }
        let Some(&material) = int_array(props.raw("Materials").unwrap_or(&[])).first() else { continue };
        if material == 0 { continue; }
        let mprops = pkg.read_object(material)?.0;
        // M_MN_Monitor00's TextureSampleParameter2D_0 defaults to MN_Monitor00_Ref; MN_Monitor01 shows no capture.
        let target = array(&pkg, &mprops, "TextureParameterValues").iter()
            .map(|value| object_value(value, "ParameterValue")).find(|&t| t != 0)
            .map(|t| pkg.object_name(t).to_owned())
            .or_else(|| (pkg.object_name(object_value(&mprops, "Parent")) == "M_MN_Monitor00")
                .then(|| "MN_Monitor00_Ref".to_owned()));
        let Some(target) = target else { continue };
        let owner = pkg.read_object(e.outer)?.0;
        let location = fixed_value(&owner, "Location").ok_or("Water Works monitor location")?;
        screens.insert(target, [location[0] as f32, location[1] as f32, location[2] as f32]);
    }
    let ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let mut bytes = b"MN9K".to_vec();
    bytes.extend(1u32.to_le_bytes());
    let actors = ex.actors(&["Map05_WWB13".to_owned()], &["SceneCapture2DActor"])?;
    bytes.extend((actors.len() as u32).to_le_bytes());
    for actor in &actors {
        let comp = actor.package.read_object(object_value(&actor.props, "SceneCapture"))?.0;
        let target_ref = object_value(&comp, "TextureTarget");
        let target = actor.package.object_name(target_ref).to_owned();
        let screen = screens.get(&target).ok_or_else(|| format!("Water Works: no screen shows {target}"))?;
        let rt = actor.package.read_object(target_ref)?.0;
        let aspect = rt.number("SizeX").ok_or("capture SizeX")? / rt.number("SizeY").ok_or("capture SizeY")?;
        let pos = fixed_value(&actor.props, "Location").ok_or("Water Works capture location")?;
        let rot = fixed_value(&actor.props, "Rotation").unwrap_or(vec![0.0; 3]);
        let values = pos.iter().take(3).chain(rot.iter().take(3)).copied()
            .chain([comp.number("FieldOfView").unwrap_or(80.0), comp.number("FarPlane").unwrap_or(0.0),
                    comp.number("FrameRate").unwrap_or(30.0)])
            .map(|v| v as f32).chain(screen.iter().copied()).chain([aspect as f32]);
        for v in values { bytes.extend(v.to_le_bytes()); }
    }
    if actors.len() != 2 { return Err(format!("Water Works: expected two room captures, found {}", actors.len())); }
    ctx.write(&format!("{dir}/captures.bin"), &bytes)
}
