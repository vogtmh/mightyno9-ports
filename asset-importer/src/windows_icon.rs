//! Copy the Steam game's Windows icon resources without running either executable.

use std::io;
use std::path::Path;

use editpe::constants::{RT_GROUP_ICON, RT_ICON};
use editpe::{DataDirectoryType, Image, ResourceDirectory, ResourceEntryName};

pub(crate) fn add_from_steam(source: &Path, target: &Path) -> Result<Option<Vec<u8>>, String> {
    let (root, platform) = crate::normalize_source(source)?;
    if platform != crate::Platform::Windows {
        return Ok(None);
    }

    let mut skipped = None;
    for bin in ["Binaries/Win64/MN9Game.exe", "Binaries/Win32/MN9Game.exe"] {
        let path = root.join(bin);
        let icon = match std::fs::read(&path) {
            Ok(bytes) => Image::parse(bytes)
                .map_err(|error| error.to_string())
                .and_then(|image| icon_resources(image.resource_directory())),
            Err(error) if error.kind() == io::ErrorKind::NotFound => continue,
            Err(error) => Err(error.to_string()),
        };
        match icon {
            Ok(Some(icon)) => return add_to_template(icon, target).map(Some),
            Ok(None) => {}
            Err(error) => skipped = Some(format!("{}: {error}", path.display())),
        }
    }
    skipped.map_or(Ok(None), Err)
}

fn icon_resources(source: Option<&ResourceDirectory>) -> Result<Option<ResourceDirectory>, String> {
    let Some(source) = source else {
        return Ok(None);
    };
    if source
        .get_main_icon()
        .map_err(|error| error.to_string())?
        .is_none()
    {
        return Ok(None);
    }
    let mut icon = ResourceDirectory::default();
    copy_icon_tables(source, &mut icon);
    Ok(Some(icon))
}

fn copy_icon_tables(source: &ResourceDirectory, target: &mut ResourceDirectory) {
    // Groups reference image IDs; copy both tables as-is to preserve all sizes and languages.
    for kind in [RT_ICON, RT_GROUP_ICON] {
        let id = ResourceEntryName::ID(kind.into());
        if let Some(table) = source.root().get(&id) {
            target.root_mut().insert(&id, table.clone());
        }
    }
}

fn add_to_template(icon: ResourceDirectory, target: &Path) -> Result<Vec<u8>, String> {
    let mut exe = Image::parse_file(target).map_err(|error| error.to_string())?;
    if exe
        .data_directory(DataDirectoryType::CertificateTable)
        .is_some_and(|cert| cert.size != 0)
    {
        return Err("the Windows template is signed".into());
    }
    let mut resources = exe.resource_directory().cloned().unwrap_or_default();
    copy_icon_tables(&icon, &mut resources);
    exe.set_resource_directory(resources)
        .map_err(|error| error.to_string())?;
    Ok(exe.data().to_vec())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn copies_all_icon_images_but_not_other_steam_resources() {
        // Two 1x1 and 2x2 frames with distinct payloads (no decoding is needed for PE resources).
        let ico: &[u8] = &[
            0, 0, 1, 0, 2, 0, 1, 1, 0, 0, 1, 0, 32, 0, 4, 0, 0, 0, 38, 0, 0, 0, 2, 2, 0, 0, 1, 0,
            32, 0, 4, 0, 0, 0, 42, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8,
        ];
        let mut source = ResourceDirectory::default();
        source.set_manifest("source manifest").unwrap();
        assert!(icon_resources(Some(&source)).unwrap().is_none());
        source.set_main_icon(ico).unwrap();
        let icon = icon_resources(Some(&source)).unwrap().unwrap();
        assert!(icon.get_manifest().unwrap().is_none());
        let mut target = ResourceDirectory::default();
        target.set_manifest("template manifest").unwrap();
        copy_icon_tables(&icon, &mut target);
        assert_eq!(
            target.get_manifest().unwrap().as_deref(),
            Some("template manifest")
        );
        assert_eq!(target.get_main_icon().unwrap(), Some(&[1, 2, 3, 4][..]));
        for (id, payload) in [(1, &[1, 2, 3, 4]), (2, &[5, 6, 7, 8])] {
            let lang = target
                .root()
                .get(ResourceEntryName::ID(RT_ICON.into()))
                .unwrap()
                .as_table()
                .unwrap()
                .get(ResourceEntryName::ID(id))
                .unwrap()
                .as_table()
                .unwrap();
            assert_eq!(
                lang.get(lang.entries()[0])
                    .unwrap()
                    .as_data()
                    .unwrap()
                    .data(),
                payload
            );
        }
    }
}
