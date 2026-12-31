//! export_lab.LabExporter: the post-tutorial laboratory on top of the level exporter (lab materials, the
//! stage-select hub props, the animated SWF map and the wall decals projected onto the screen walls).

use super::*;
use crate::export::menu::{flatten, Item};
use crate::export::message::{sorted_placements, timeline_of};
use crate::export::movie::{cx_mul, mat_mul, movie_of, texture_rgba};
use crate::export::stage_select::Renderer;
use crate::swf::{Character, CxForm, Matrix, Movie, IDENTITY, NO_CX};

const FLAG_FEED: u32 = 2048;
const FLAG_WALL_SCREEN: u32 = 8192;
pub(super) const FLAG_HUB_ONLY: u32 = 16384;
// In hub-only batches bit 23 is available (map panels use it for the stage number).
const FLAG_HUB_CHAIR: u32 = FLAG_HUB_ONLY | (1 << 23);
const FLAG_STORY_ONLY: u32 = 32768;
const FLAG_WALL_DECAL: u32 = 65536;
const FLAG_RING: u32 = 131072;
const FLAG_MAP: u32 = 4096;

/// These papers already sit on their receivers in the cooked scene. The coplanar
/// heuristic offsets clockwise faces along their cross product, into the receiver.
pub(super) fn keep_paper_depth(package: &str, mesh: &str) -> bool {
    matches!(
        (package, mesh),
        (
            "map_demolaboratory",
            "Lab_Paper00.Mesh.Lab_Paper00" | "Lab_Paper00.Mesh.Lab_Paper01"
        ) | ("afterev04_persistent00", "Demo_Paper00.Mesh.Demo_Paper00")
    )
}

/// laboratory.bin (export_lab.export).
pub fn run_laboratory(ctx: &Context) -> Result<(), String> {
    let mut level = Level::new(ctx, Options::default());
    level.lab = true;
    let bytes = level.export("AfterEv01_Persistent00")?;
    if level.lab_decals != 57 {
        return Err(format!(
            "expected 57 lab decal panels, found {}",
            level.lab_decals
        ));
    }
    ctx.write("laboratory.bin", &bytes)
}

/// Pixels of a material layer (Pillow bicubic), as float32 / 255.
fn layer(image: &Image, width: usize, height: usize) -> Vec<[f32; 4]> {
    let image = image.to_rgba().resize(width, height, Filter::Bicubic);
    image
        .data
        .chunks_exact(4)
        .map(|p| {
            p.iter()
                .map(|&c| c as f32 / 255.0)
                .collect::<Vec<_>>()
                .try_into()
                .unwrap()
        })
        .collect()
}

fn srgb3(p: &[f32; 4]) -> [f32; 3] {
    [
        srgb_decode32(p[0]),
        srgb_decode32(p[1]),
        srgb_decode32(p[2]),
    ]
}

/// numpy (rows, 3) @ (3, n): sequential fma from 0.
fn rowmat3<const N: usize>(v: [f64; 3], m: &[[f64; N]; 3]) -> [f64; N] {
    std::array::from_fn(|j| {
        let mut s = 0.0;
        for k in 0..3 {
            s = v[k].mul_add(m[k][j], s);
        }
        s
    })
}

/// Solves the 3x3 system m x = b (partial pivoting).
fn solve3<const N: usize>(mut m: [[f64; 3]; 3], mut b: [[f64; N]; 3]) -> [[f64; N]; 3] {
    for col in 0..3 {
        let pivot = (col..3)
            .max_by(|&a, &c| m[a][col].abs().total_cmp(&m[c][col].abs()))
            .unwrap();
        m.swap(col, pivot);
        b.swap(col, pivot);
        for row in col + 1..3 {
            let f = m[row][col] / m[col][col];
            for k in col..3 {
                m[row][k] -= f * m[col][k];
            }
            for k in 0..N {
                b[row][k] -= f * b[col][k];
            }
        }
    }
    let mut x = [[0.0; N]; 3];
    for row in (0..3).rev() {
        for k in 0..N {
            let mut s = b[row][k];
            for c in row + 1..3 {
                s -= m[row][c] * x[c][k];
            }
            x[row][k] = s / m[row][row];
        }
    }
    x
}

/// np.linalg.lstsq(c_[uv, 1], positions) for an overdetermined planar fit (normal equations).
fn fit_plane(uv: &[[f64; 2]], positions: &[[f64; 3]]) -> [[f64; 3]; 3] {
    let mut ata = [[0.0; 3]; 3];
    let mut atb = [[0.0; 3]; 3];
    for (u, p) in uv.iter().zip(positions) {
        let a = [u[0], u[1], 1.0];
        for i in 0..3 {
            for j in 0..3 {
                ata[i][j] += a[i] * a[j];
                atb[i][j] += a[i] * p[j];
            }
        }
    }
    solve3(ata, atb)
}

/// Minimum-norm np.linalg.lstsq(c_[triangle, 1], uv) of the underdetermined 3 x 4 system.
fn min_norm_uv(triangle: &[[f64; 3]; 3], uv: &[[f64; 2]; 3]) -> [[f64; 2]; 4] {
    let rows: [[f64; 4]; 3] =
        std::array::from_fn(|i| [triangle[i][0], triangle[i][1], triangle[i][2], 1.0]);
    let gram: [[f64; 3]; 3] = std::array::from_fn(|i| {
        std::array::from_fn(|j| (0..4).map(|k| rows[i][k] * rows[j][k]).sum())
    });
    let y = solve3(gram, *uv);
    std::array::from_fn(|k| std::array::from_fn(|c| (0..3).map(|i| rows[i][k] * y[i][c]).sum()))
}

/// Pillow getbbox of an RGBA image (alpha only).
fn alpha_bbox(image: &Image) -> Option<(usize, usize, usize, usize)> {
    let alpha = Image {
        width: image.width,
        height: image.height,
        channels: 1,
        data: image.data.chunks_exact(4).map(|p| p[3]).collect(),
    };
    alpha.bbox()
}

/// export_lab.add_map.animated_items: map items with each sprite at its looping / settled frame.
fn animated_items(
    movie: &Movie,
    character: u16,
    tick: usize,
    matrix: Matrix,
    color: CxForm,
    state: bool,
) -> Result<Vec<Item>, String> {
    let Character::Sprite(_) = movie.character(character as u32)? else {
        return flatten(movie, character, &matrix, &color, 0, &[]);
    };
    let timeline = timeline_of(movie, character)?;
    let count = timeline.frames.len();
    let mut frame = if character == 137 {
        count - 1
    } else if timeline.label("blank").is_some() {
        0
    } else {
        tick % timeline
            .label("clear")
            .or(timeline.label("lastPart"))
            .unwrap_or(count)
    };
    if state {
        frame = if character == 136 {
            let last = timeline
                .label("lastPart")
                .ok_or("map sprite without lastPart")?;
            last + tick % (count - last)
        } else {
            count - 1
        };
    }
    let mut items = Vec::new();
    for (_, place) in sorted_placements(timeline, frame) {
        if let Some(child) = place.character {
            items.extend(animated_items(
                movie,
                child,
                tick,
                mat_mul(&matrix, &place.matrix.unwrap_or(IDENTITY)),
                cx_mul(&color, &place.cx.unwrap_or(NO_CX)),
                false,
            )?);
        }
    }
    Ok(items)
}

impl Level {
    fn lab_layer_size(&self, image: &Image) -> (usize, usize) {
        if self.ex.quality == crate::export::Quality::High {
            (image.width, image.height)
        } else {
            (256, 256)
        }
    }

    /// LabExporter.display_texture: display-space DXT5 from linear colour and 8-bit alpha.
    fn display_texture(
        &mut self,
        key: &str,
        width: usize,
        height: usize,
        linear: &[[f64; 3]],
        alpha: &[u8],
    ) -> i32 {
        let mut data = Vec::with_capacity(linear.len() * 4);
        for (rgb, &a) in linear.iter().zip(alpha) {
            for c in rgb {
                let byte = (c.clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0).round_ties_even() as u8;
                data.push(byte as f64 / 255.0);
            }
            data.push(a as f64 / 255.0);
        }
        let encoded = self.ex.encode_dxt5(&data, width, height);
        self.ex
            .add_texture(key, FMT_DXT5, width as u32, height as u32, encoded, 1)
    }

    fn texture_image(&self, pkg: &Package, name: &str) -> Result<Image, String> {
        texture_rgba(pkg, self.ex.res.cooked(), name)
    }

    /// Diffuse copies that must directly follow `texture` (the runtime reads them at texture + 1, + 2).
    fn layer_textures(
        &mut self,
        texture: i32,
        sources: &[(Rc<Package>, i32)],
        key: &str,
    ) -> Result<(), String> {
        for (offset, (pkg, index)) in sources.iter().enumerate() {
            let id =
                self.ex
                    .diffuse_texture_keyed(pkg, *index, &format!("{key} #{}", offset + 1))?;
            if id != texture + offset as i32 + 1 {
                return Err(format!(
                    "{key}: layer texture {} not consecutive",
                    offset + 1
                ));
            }
        }
        Ok(())
    }

    fn lab_screen_layers(&self, pkg: &Rc<Package>) -> Result<Vec<(Rc<Package>, i32)>, String> {
        ["T_Lab_Screen00_01", "T_Lab_Screen00"]
            .iter()
            .map(|name| {
                let path = format!("Lab_Screen00.Materials.{name}");
                pkg.lookup(&path)
                    .map(|i| (pkg.clone(), i))
                    .ok_or_else(|| format!("{}: missing {path}", pkg.name()))
            })
            .collect()
    }

    /// LabExporter.material overrides, or None for the generic exporter.
    pub(super) fn lab_material(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
    ) -> Result<Option<(i32, u32)>, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(None);
        };
        let mc = self.ex.material_chain(&hp, hi)?;
        let base_name = mc.base_name().to_owned();
        let (bp, bi) = (mc.base().package.clone(), mc.base().index);
        if base_name.starts_with("M_Lab_ScreenUI00_Npc") {
            let key = "lab-feed 0".to_owned();
            if let Some(&cached) = self.lab_cache.get(&key) {
                return Ok(Some(cached));
            }
            let texture = self.display_texture(&key, 8, 8, &[[1.0; 3]; 64], &[255; 64]);
            let sources =
                self.ex
                    .material_textures_of(&bp, bi, &["Texture2D", "TextureRenderTarget2D"])?;
            let mut layers = Vec::new();
            for name in ["T_Call_Monitor00_E", "T_MN_EventScreenAlpha00"] {
                layers.push(
                    sources
                        .get(name)
                        .cloned()
                        .flatten()
                        .ok_or_else(|| format!("feed: missing {name}"))?,
                );
            }
            self.layer_textures(texture, &layers, "lab-feed-layer")?;
            let result = (texture, FLAG_ALPHA | FLAG_TWO_SIDED | FLAG_FEED);
            self.lab_cache.insert(key, result);
            return Ok(Some(result));
        }
        let stem = match &self.spelling {
            Some(spelling) if Rc::ptr_eq(&hp, pkg) => spelling.clone(),
            _ => hp.name().to_owned(),
        };
        let key = format!("lab-display {stem} {hi}");
        if let Some(&cached) = self.lab_cache.get(&key) {
            return Ok(Some(cached));
        }
        if base_name == "M_Lab_CallChairDisplay00_02" {
            let sources = self.ex.material_textures(&bp, bi)?;
            let mut images = Vec::new();
            for name in ["T_Lab_CallChairDisplay00_01", "T_Lab_CallChairDisplayFlame"] {
                let (sp, si) = sources
                    .get(name)
                    .cloned()
                    .flatten()
                    .ok_or_else(|| format!("chair: missing {name}"))?;
                let image = self.texture_image(&sp, &sp.full_path(si))?;
                images.push(image);
            }
            let (width, height) = self.lab_layer_size(&images[0]);
            let layers: Vec<Vec<_>> = images.iter()
                .map(|image| layer(image, width, height).iter().map(srgb3).collect())
                .collect();
            let linear: Vec<[f64; 3]> = layers[0]
                .iter()
                .zip(&layers[1])
                .map(|(a, b)| {
                    std::array::from_fn(|c| {
                        (a[c] * 3.0 * (1.0 - b[c])) as f64 + b[c] as f64 * c as f64
                    })
                })
                .collect();
            let texture = self.display_texture(&key, width, height, &linear, &vec![102; width * height]);
            let result = (texture, FLAG_ALPHA | FLAG_TWO_SIDED);
            self.lab_cache.insert(key, result);
            return Ok(Some(result));
        }
        if base_name.starts_with("D_Lab_Window") || base_name == "M_Lab_CallChairDisplay00_00" {
            let image = match mc.textures.0.first() {
                Some((_, (sp, si))) => {
                    let (rp, ri) = self.ex.resolve_some(sp, *si)?;
                    self.texture_image(&rp, &rp.full_path(ri))?
                }
                None => self.texture_image(&hp, "Lab_Screen00.Materials.T_Lab_Window00")?,
            };
            let (width, height) = self.lab_layer_size(&image);
            let pixels = layer(&image, width, height);
            let tint = mc
                .vectors
                .get("None")
                .cloned()
                .unwrap_or(vec![0.0, 0.0, 1.5, 1.0]);
            let mut linear: Vec<[f64; 3]> = pixels
                .iter()
                .map(|p| {
                    let s = srgb3(p);
                    std::array::from_fn(|c| s[c] as f64 * tint[c])
                })
                .collect();
            let mut alpha: Vec<u8> = pixels
                .iter()
                .map(|p| (p[3].clamp(0.0, 1.0) * 255.0).round_ties_even() as u8)
                .collect();
            let add = |linear: &mut Vec<[f64; 3]>, image: &Image, color: [f64; 3]| {
                for (l, p) in linear.iter_mut().zip(layer(image, width, height)) {
                    let s = srgb3(&p);
                    for c in 0..3 {
                        l[c] += s[c] as f64 * color[c];
                    }
                }
            };
            if base_name == "D_Lab_Window01" {
                let background =
                    self.texture_image(&hp, "Lab_Screen00.Materials.T_Lab_Window01_00")?;
                linear = layer(&background, width, height)
                    .iter()
                    .map(|p| {
                        let s = srgb3(p);
                        let color = [0.0, 0.2, 3.0];
                        let offset = [0.0, 0.25, 1.0];
                        std::array::from_fn(|c| s[c] as f64 * color[c] + offset[c])
                    })
                    .collect();
                for (name, color) in [
                    ("T_Lab_Window01_01", [0.0, 0.7, 3.0]),
                    ("T_Lab_Window01_02", [0.5, 0.2, 0.1]),
                ] {
                    let ring =
                        self.texture_image(&hp, &format!("Lab_Screen00.Materials.{name}"))?;
                    add(&mut linear, &ring, color);
                }
            }
            let mut flags = FLAG_ALPHA | FLAG_TWO_SIDED;
            if base_name == "M_Lab_CallChairDisplay00_00" {
                let sources = self.ex.material_textures(&bp, bi)?;
                let (fp, fi) = sources
                    .get("T_Lab_CallChairDisplayFlame")
                    .cloned()
                    .flatten()
                    .ok_or("chair desk: missing frame texture")?;
                let frame = self.texture_image(&fp, &fp.full_path(fi))?;
                linear = layer(&frame, width, height)
                    .iter()
                    .map(|p| {
                        let s = srgb3(p);
                        let color = [0.1, 0.5, 2.0];
                        std::array::from_fn(|c| s[c] as f64 * color[c])
                    })
                    .collect();
                for (l, p) in linear.iter_mut().zip(&pixels) {
                    let s = srgb3(p);
                    let color = [0.0, 0.1, 0.5];
                    for c in 0..3 {
                        l[c] += s[c] as f64 * color[c];
                    }
                }
                alpha = vec![102; width * height];
            } else {
                flags = FLAG_TWO_SIDED
                    | FLAG_WALL_DECAL
                    | if base_name == "D_Lab_Window01" {
                        FLAG_RING
                    } else {
                        0
                    };
            }
            let texture = self.display_texture(&key, width, height, &linear, &alpha);
            if flags & FLAG_WALL_DECAL != 0 {
                let wall = self.ex.res.package("Map_DemoLaboratory")?;
                let layers = self.lab_screen_layers(&wall)?;
                self.layer_textures(texture, &layers, &key)?;
            }
            let result = (texture, flags);
            self.lab_cache.insert(key, result);
            return Ok(Some(result));
        }
        if hp.object_name(hi) != "M_Lab_Screen00" {
            return Ok(None);
        }
        let key = "native-lab-screen 0".to_owned();
        if let Some(&cached) = self.lab_cache.get(&key) {
            return Ok(Some(cached));
        }
        let mut images = Vec::new();
        for name in ["T_Lab_Screen00_01", "T_Lab_Screen00"] {
            let image = self.texture_image(&hp, &format!("Lab_Screen00.Materials.{name}"))?;
            images.push(image);
        }
        let (width, height) = self.lab_layer_size(&images[0]);
        let layers: Vec<Vec<_>> = images.iter()
            .map(|image| layer(image, width, height).iter().map(srgb3).collect())
            .collect();
        let linear: Vec<[f64; 3]> = (0..width * height)
            .map(|i| {
                let (y, x) = (i / width, i % width);
                let tiled = layers[1][(4 * y % height) * width + 4 * x % width];
                let a = layers[0][i];
                let (gain, offset) = ([0.0, 1.0, 0.6], [0.0, 0.1, 0.6]);
                std::array::from_fn(|c| a[c] as f64 * gain[c] + tiled[c] as f64 + offset[c])
            })
            .collect();
        let texture = self.display_texture(&key, width, height, &linear, &vec![255; width * height]);
        let sources = self.lab_screen_layers(&hp)?;
        self.layer_textures(texture, &sources, "lab-wall-layer")?;
        let result = (texture, FLAG_WALL_SCREEN);
        self.lab_cache.insert(key.clone(), result);
        self.lab_screen = Some(texture);
        Ok(Some(result))
    }

    /// LabExporter.add_component: story-only flag on event props, original UV1 for the remote feed.
    pub(super) fn lab_component(
        &mut self,
        pkg: &Rc<Package>,
        index: i32,
        rec: &mut Record,
    ) -> Result<(), String> {
        if pkg.name() == "AfterEv01_Persistent00" {
            for section in &mut rec.sections {
                section.flags |= FLAG_STORY_ONLY;
            }
        }
        if rec.sections.iter().any(|s| s.flags & FLAG_FEED != 0) {
            let props = pkg.read_object(index)?.0;
            let (_, mesh) = self
                .static_mesh(pkg, object_value(&props, "StaticMesh"))?
                .ok_or("feed component without a mesh")?;
            if mesh.uvs.first().is_none_or(|u| u.len() < 2) {
                return Err("feed mesh needs a second UV set".into());
            }
            rec.uv1 = mesh
                .uvs
                .iter()
                .map(|u| [u[1][0] as f64, u[1][1] as f64])
                .collect();
        }
        Ok(())
    }

    /// LabExporter.add_hub_chair: Call's chair from Map_StageSelect at Note_4 (hub only).
    pub(super) fn add_hub_chair(&mut self, records: &mut Vec<Record>) -> Result<(), String> {
        self.spelling = Some("Map_StageSelect".into());
        let pkg = self.ex.res.package("Map_StageSelect")?;
        let find = |path: &str| {
            pkg.lookup(path)
                .ok_or_else(|| format!("Map_StageSelect: missing {path}"))
        };
        let props = pkg
            .read_object(find(
                "Npc07_Archetype.NPC07_Call_Chair.StaticMeshComponent0",
            )?)?
            .0;
        let (owner, mesh) = self
            .static_mesh(&pkg, object_value(&props, "StaticMesh"))?
            .ok_or("hub chair without a mesh")?;
        let marker = pkg.read_object(find("TheWorld.PersistentLevel.Note_4")?)?.0;
        let matrix = transform(
            &fixed_value(&marker, "Location").ok_or("Note_4 without location")?,
            &fixed_value(&marker, "Rotation").unwrap_or(vec![0.0; 3]),
            &[1.0, 1.0, 1.0],
        );
        let rows = mesh.positions.len();
        let pos: Vec<[f32; 3]> = mesh
            .positions
            .iter()
            .map(|p| {
                let o = rows_matmul4([p[0] as f64, p[1] as f64, p[2] as f64, 1.0], &matrix, rows);
                [o[0] as f32, o[1] as f32, o[2] as f32]
            })
            .collect();
        let materials = props.raw("Materials").map(int_array).unwrap_or_default();
        let mut sections = Vec::new();
        for (index, section) in mesh.sections.iter().enumerate() {
            let (diffuse, flags) = if index < materials.len() {
                self.material(&pkg, materials[index])?
            } else {
                self.material(&owner, section.material)?
            };
            let first = section.first as usize;
            let tris = mesh.indices[first..first + section.faces as usize * 3]
                .chunks_exact(3)
                .map(|t| [t[0] as i64, t[1] as i64, t[2] as i64])
                .collect();
            sections.push(Section {
                tris,
                diffuse,
                flags: flags | FLAG_HUB_CHAIR,
                tint: None,
                glow_uv: false,
            });
        }
        let uv0: Vec<[f32; 2]> = mesh.uvs.iter().map(|u| u[0]).collect();
        let mut rec = Record::scenery(pos, uv0.clone(), sections, -1);
        rec.uv1 = uv0.iter().map(|u| [u[0] as f64, u[1] as f64]).collect();
        records.push(rec);
        Ok(())
    }

    /// The four papers authored in the stage-select persistent level, not in the shared room.
    /// Append after coplanar resolution so neither they nor the story geometry change depth.
    pub(super) fn add_hub_papers(&mut self, records: &mut Vec<Record>) -> Result<(), String> {
        let pkg = self.ex.res.package("Map_StageSelect")?;
        self.spelling = Some("Map_StageSelect".into());
        for actor in [112, 125, 127, 79] {
            let path = format!("{PERSISTENT_LEVEL}.MN9StaticMeshActor_{actor}");
            let index = pkg
                .lookup(&path)
                .ok_or_else(|| format!("Map_StageSelect: missing {path}"))?;
            let props = pkg.read_object(index)?.0;
            let component = object_value(&props, "StaticMeshComponent");
            if component <= 0 {
                return Err(format!(
                    "Map_StageSelect: missing paper component for {path}"
                ));
            }
            let mut record = self
                .add_component(&pkg, component, None, true)?
                .ok_or_else(|| format!("Map_StageSelect: missing paper mesh for {path}"))?;
            for section in &mut record.sections {
                section.flags |= FLAG_HUB_ONLY;
            }
            for (_, _, flags, ..) in &mut record.emissive {
                *flags |= FLAG_HUB_ONLY;
            }
            records.push(record);
        }
        Ok(())
    }

    /// LabExporter.add_map: the Base.BaseStage map as layered DXT5 frame textures on the map mesh.
    fn add_map(&mut self, records: &mut Vec<Record>) -> Result<(), String> {
        let pkg = self.ex.res.package("Map_StageSelect")?;
        let movie = movie_of(&pkg, "Base.BaseStage")?;
        let actor_index = pkg
            .lookup("TheWorld.PersistentLevel.MN9StaticMeshActor_1")
            .ok_or("map actor missing")?;
        let actor = pkg.read_object(actor_index)?.0;
        let component = pkg
            .read_object(object_value(&actor, "StaticMeshComponent"))?
            .0;
        let (_, mesh) = self
            .static_mesh(&pkg, object_value(&component, "StaticMesh"))?
            .ok_or("map actor without a mesh")?;
        let matrix = transform(
            &fixed_value(&actor, "Location").ok_or("map actor without location")?,
            &fixed_value(&actor, "Rotation").unwrap_or(vec![0.0; 3]),
            &fixed_value(&actor, "DrawScale3D").ok_or("map actor without scale")?,
        );
        let rows = mesh.positions.len();
        let positions: Vec<[f64; 3]> = mesh
            .positions
            .iter()
            .map(|p| {
                let o = rows_matmul4([p[0] as f64, p[1] as f64, p[2] as f64, 1.0], &matrix, rows);
                [o[0], o[1], o[2]]
            })
            .collect();
        let uv: Vec<[f64; 2]> = mesh
            .uvs
            .iter()
            .map(|u| [u[0][0] as f64, u[0][1] as f64])
            .collect();
        let surface = fit_plane(&uv, &positions);
        let mut background = Vec::new();
        let mut layers = Vec::new();
        for (_, place) in sorted_placements(timeline_of(&movie, 137)?, 64) {
            let name = place.name.clone().unwrap_or_default();
            let number = |range: std::ops::Range<usize>| -> i64 {
                name.get(range).and_then(|s| s.parse().ok()).unwrap_or(0) - 1
            };
            let stage = if name.starts_with("imageSt") {
                number(7..9)
            } else if name.starts_with("st0") {
                number(2..name.len())
            } else {
                0
            };
            let special = match name.as_str() {
                "stripeAll" => Some(9),
                "spotPrison" => Some(10),
                "spotCircleAll" => Some(11),
                _ => None,
            };
            if stage != 0 || special.is_some() {
                let state_id = if stage != 0 {
                    stage as u32
                } else {
                    special.unwrap()
                };
                let still = name.starts_with("imageSt") || name == "spotPrison";
                let animated_clear = name == "spotCircleAll";
                layers.push((name, vec![place], state_id, still, animated_clear));
            } else {
                background.push(place);
            }
        }
        layers.insert(0, ("background".to_owned(), background, 0, true, false));
        let cooked = self.ex.res.cooked().to_path_buf();
        let renderer = Renderer {
            quality: self.ex.quality,
            cooked: &cooked,
            package: &pkg,
            movie: &movie,
            prefix: "Base.",
        };
        let logical_renderer = Renderer { quality: crate::export::Quality::Standard, ..renderer };
        let raster = self.ex.quality.raster_scale() as usize;
        for (name, places, state_id, still, animated_clear) in layers {
            let mut images = Vec::new();
            let mut boxes = Vec::new();
            for state in 0..if state_id != 0 { 2 } else { 1 } {
                let count = if still || (state == 1 && !animated_clear) {
                    1
                } else {
                    36
                };
                for frame in 0..count {
                    let mut items = Vec::new();
                    for place in &places {
                        if let Some(child) = place.character {
                            items.extend(animated_items(
                                &movie,
                                child,
                                frame * 5,
                                place.matrix.unwrap_or(IDENTITY),
                                place.cx.unwrap_or(NO_CX),
                                state == 1,
                            )?);
                        }
                    }
                    let image = renderer.render(&items, (960, 544), (480.0, 272.0))?;
                    let bounds = if raster > 1 {
                        alpha_bbox(&logical_renderer.render(&items, (960, 544), (480.0, 272.0))?)
                    } else {
                        alpha_bbox(&image)
                    };
                    if let Some(bounds) = bounds { boxes.push(bounds); }
                    images.push(image);
                }
            }
            if boxes.is_empty() {
                return Err(format!("map layer {name} is empty"));
            }
            let left = boxes.iter().map(|b| b.0).min().unwrap();
            let top = boxes.iter().map(|b| b.1).min().unwrap();
            let right = boxes.iter().map(|b| b.2).max().unwrap();
            let bottom = boxes.iter().map(|b| b.3).max().unwrap();
            let fit = |extent: usize, scale: f64, view: f64| {
                ((((extent * scale as usize) as f64 / view / 4.0).ceil() as usize) * 4)
                    .max(4)
                    .next_power_of_two()
            };
            let (w, h) = (
                fit(right - left, 512.0, 960.0) * raster,
                fit(bottom - top, 288.0, 544.0) * raster,
            );
            let diffuse = self.ex.textures.len() as i32;
            for (frame, image) in images.iter().enumerate() {
                let crop = image
                    .crop((left * raster) as i64, (top * raster) as i64,
                          (right * raster) as i64, (bottom * raster) as i64)
                    .resize(w, h, Filter::Bicubic);
                let pixels: Vec<f32> = crop.data.iter().map(|&c| c as f32 / 255.0).collect();
                let id = self.ex.add_texture(
                    &format!("lab-map {name} {frame}"),
                    FMT_DXT5,
                    w as u32,
                    h as u32,
                    self.ex.encode_dxt5(&pixels, w, h),
                    1,
                );
                if id != diffuse + frame as i32 {
                    return Err("map frame textures not consecutive".into());
                }
            }
            let (l, t, r, b) = (
                left as f64 / 960.0,
                top as f64 / 544.0,
                right as f64 / 960.0,
                bottom as f64 / 544.0,
            );
            let pos: Vec<[f32; 3]> = [[l, t], [r, t], [r, b], [l, b]]
                .iter()
                .map(|m| rowmat3([m[0], m[1], 1.0], &surface).map(|v| v as f32))
                .collect();
            let texture_uv: Vec<[f32; 2]> = vec![[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]];
            let flags = FLAG_ALPHA
                | FLAG_TWO_SIDED
                | FLAG_MAP
                | state_id << 20
                | (still as u32) << 18
                | (animated_clear as u32) << 19;
            let section = Section {
                tris: vec![[0, 1, 2], [0, 2, 3]],
                diffuse,
                flags,
                tint: None,
                glow_uv: false,
            };
            let mut rec = Record::scenery(pos, texture_uv.clone(), vec![section], -1);
            rec.uv1 = texture_uv
                .iter()
                .map(|u| [u[0] as f64, u[1] as f64])
                .collect();
            records.push(rec);
        }
        Ok(())
    }

    /// LabExporter.resolve_coplanar tail: map layers, then the Map_DemoLaboratory decals clipped onto the screen walls.
    pub(super) fn lab_after_coplanar(&mut self, records: &mut Vec<Record>) -> Result<(), String> {
        let screen = self
            .lab_screen
            .ok_or("lab wall screen material never used")?;
        let mut walls: Vec<[[f64; 3]; 3]> = Vec::new();
        let mut wall_uvs: Vec<[[f64; 2]; 3]> = Vec::new();
        for rec in records.iter() {
            for section in rec.sections.iter().filter(|s| s.diffuse == screen) {
                for t in &section.tris {
                    walls.push(t.map(|v| rec.pos[v as usize].map(|c| c as f64)));
                    wall_uvs.push(t.map(|v| rec.uv0[v as usize].map(|c| c as f64)));
                }
            }
        }
        self.add_map(records)?;
        let pkg = self.ex.res.package("Map_DemoLaboratory")?;
        self.spelling = Some("Map_DemoLaboratory".into());
        for (offset, entry) in pkg.exports.iter().enumerate() {
            if pkg.class_of(entry) != "DecalComponent" {
                continue;
            }
            let props = pkg.read_object(offset as i32 + 1)?.0;
            let vector = |key: &str| -> Result<[f64; 3], String> {
                let v = fixed_value(&props, key).ok_or_else(|| format!("decal without {key}"))?;
                Ok([v[0], v[1], v[2]])
            };
            let origin = vector("HitLocation")?;
            let axes = [
                vector("HitNormal")?,
                vector("HitTangent")?,
                vector("HitBinormal")?,
            ];
            let axes_t: [[f64; 3]; 3] =
                std::array::from_fn(|k| std::array::from_fn(|j| axes[j][k]));
            let width = props.number("Width").unwrap_or(200.0);
            let height = props.number("Height").unwrap_or(200.0);
            let far = props.number("FarPlane").unwrap_or(200.0);
            let bounds = [
                (-far, 0.0),
                (-width / 2.0, width / 2.0),
                (-height / 2.0, height / 2.0),
            ];
            let (mut positions, mut coordinates, mut surface_uvs, mut triangles) =
                (Vec::new(), Vec::new(), Vec::new(), Vec::new());
            for (wall, wall_uv) in walls.iter().zip(&wall_uvs) {
                let triangle: [[f64; 3]; 3] = wall.map(|p| {
                    rowmat3(
                        [p[0] - origin[0], p[1] - origin[1], p[2] - origin[2]],
                        &axes_t,
                    )
                });
                let mut polygon: Vec<[f64; 3]> = triangle.to_vec();
                for (axis, limits) in bounds.iter().enumerate() {
                    for (sign, limit) in [(1.0, limits.0), (-1.0, limits.1)] {
                        let mut clipped = Vec::new();
                        for (i, start) in polygon.iter().enumerate() {
                            let end = polygon[(i + 1) % polygon.len()];
                            let first = sign * (start[axis] - limit);
                            let last = sign * (end[axis] - limit);
                            if first >= 0.0 {
                                clipped.push(*start);
                            }
                            if (first >= 0.0) != (last >= 0.0) {
                                clipped.push(std::array::from_fn(|c| {
                                    start[c] + (end[c] - start[c]) * first / (first - last)
                                }));
                            }
                        }
                        polygon = clipped;
                    }
                }
                if polygon.len() < 3 {
                    continue;
                }
                let base = positions.len() as i64;
                for p in &polygon {
                    let q = rowmat3(*p, &axes);
                    positions.push(std::array::from_fn::<f32, 3, _>(|j| {
                        (q[j] + origin[j] + axes[0][j] * 0.4) as f32
                    }));
                    coordinates.push([(0.5 + p[1] / width) as f32, (0.5 - p[2] / height) as f32]);
                }
                let uv_transform = min_norm_uv(&triangle, wall_uv);
                for p in &polygon {
                    let v = [p[0], p[1], p[2], 1.0];
                    let uv: [f64; 2] = std::array::from_fn(|j| {
                        v[2].mul_add(uv_transform[2][j], v[0] * uv_transform[0][j])
                            + v[3].mul_add(uv_transform[3][j], v[1] * uv_transform[1][j])
                    });
                    surface_uvs.push([uv[0] as f32 as f64, uv[1] as f32 as f64]);
                }
                for corner in 1..polygon.len() as i64 - 1 {
                    triangles.push([base, base + corner, base + corner + 1]);
                }
            }
            if triangles.is_empty() {
                continue;
            }
            let (diffuse, flags) = self.material(&pkg, object_value(&props, "DecalMaterial"))?;
            let section = Section {
                tris: triangles,
                diffuse,
                flags,
                tint: None,
                glow_uv: false,
            };
            let mut rec = Record::scenery(positions, coordinates, vec![section], -1);
            rec.uv1 = surface_uvs;
            records.push(rec);
            self.lab_decals += 1;
        }
        Ok(())
    }
}
