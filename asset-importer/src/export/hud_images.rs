//! Original HUD bitmaps (CokMain textures) as PNGs and the shot pattern as raw RGBA, decoded
//! exactly like ffmpeg did for the former JS exporter.

use super::Context;
use crate::image::Image;
use crate::ue3::assets::Texture;
use crate::ue3::dxt::decode_dxt_ffmpeg;

/// (texture, output) pairs.
const IMAGES: [(&str, &str); 9] = [
    ("CokMain.CokMain_I36", "ui/I36.png"),
    ("CokMain.CokMain_I39", "ui/hp-back.png"),
    // frameHpBase 'alert' (bMoribund): under the track, pulsing cyan to red
    ("CokMain.CokMain_I42", "ui/hp-alert.png"),
    ("CokMain.CokMain_I3F", "ui/face-back.png"),
    ("CokMain.CokMain_I5F", "ui/hp-fill.png"),
    ("CokMain.CokMain_I62", "ui/hp-divider.png"),
    ("CokMain.CokMain_I79", "ui/beck-face-no09.png"),
    // frameFace.facePl label facePlCall
    ("CokMain.CokMain_I7D", "ui/call-face.png"),
    ("CokMain.CokMain_I83", "ui/face-frame.png"),
];

/// RGBA of a texture's first mip as ffmpeg decodes the exported DDS.
fn first_mip(context: &Context, name: &str) -> Result<Image, String> {
    let package = context.resolver.package("MN9Game")?;
    let index = package
        .lookup(name)
        .ok_or_else(|| format!("texture {name} not found"))?;
    let texture = Texture::read(&package, index, &context.source.cooked)?;
    let (width, height, bulk) = texture
        .mips
        .first()
        .ok_or_else(|| format!("{name} has no mips"))?;
    let data = bulk
        .data(&package.data, texture.cache.as_deref())?
        .ok_or_else(|| format!("{name}: unused texture"))?;
    let (width, height) = (*width as usize, *height as usize);
    let rgba = match texture.format.as_str() {
        "PF_A8R8G8B8" => data
            .chunks_exact(4)
            .take(width * height)
            .flat_map(|p| [p[2], p[1], p[0], p[3]])
            .collect(),
        "PF_DXT1" | "PF_DXT5" => decode_dxt_ffmpeg(&data, width, height, &texture.format),
        other => return Err(format!("{name}: unsupported format {other}")),
    };
    Ok(Image::from_rgba(width, height, rgba))
}

pub fn run(context: &Context) -> Result<(), String> {
    for (texture, output) in IMAGES {
        context.write(output, &first_mip(context, texture)?.png()?)?;
    }
    let shot = first_mip(context, "Model_Materials.Textures.Shot_B")?;
    context.write("shot-pattern.rgba", &shot.data)
}
