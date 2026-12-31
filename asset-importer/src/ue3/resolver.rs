//! Loads packages on demand and resolves import references to exports anywhere in the cooked folder.

use std::cell::{OnceCell, RefCell};
use std::collections::HashMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::rc::Rc;

use super::package::Package;

const INDEXED_CLASSES: [&str; 4] = [
    "StaticMesh",
    "Material",
    "MaterialInstanceConstant",
    "Texture2D",
];

pub struct Resolver {
    cooked: PathBuf,
    /// Lower-case package name -> file name; package names in references and code vary in case.
    files: HashMap<String, String>,
    /// Sorted like Python's `sorted(glob('*.upk'))`, for first-match-wins indexing.
    sorted_files: Vec<String>,
    /// Lower-case package name -> path of DLC packages: opened by name, kept out of the object index.
    extra: HashMap<String, PathBuf>,
    /// Loaded packages in load order; lookups check them first, in this order.
    packages: RefCell<Vec<Rc<Package>>>,
    /// Shared with fresh() copies: building it reads every package header.
    index: Rc<OnceCell<HashMap<String, String>>>,
}

impl Resolver {
    pub fn new(cooked: impl AsRef<Path>) -> Result<Self, String> {
        let cooked = cooked.as_ref().to_path_buf();
        let mut sorted_files: Vec<String> = fs::read_dir(&cooked)
            .map_err(|error| format!("{}: {error}", cooked.display()))?
            .filter_map(|entry| entry.ok()?.file_name().into_string().ok())
            .filter(|name| name.to_ascii_lowercase().ends_with(".upk"))
            .collect();
        sorted_files.sort();
        let files = sorted_files
            .iter()
            .map(|name| (name[..name.len() - 4].to_ascii_lowercase(), name.clone()))
            .collect();
        Ok(Self {
            cooked,
            files,
            sorted_files,
            extra: HashMap::new(),
            packages: RefCell::new(Vec::new()),
            index: Rc::new(OnceCell::new()),
        })
    }

    /// Makes the packages of an extra folder (an installed DLC) loadable by name.
    pub fn add_folder(&mut self, folder: &Path) -> Result<(), String> {
        for entry in
            fs::read_dir(folder).map_err(|error| format!("{}: {error}", folder.display()))?
        {
            let Some(name) = entry
                .ok()
                .and_then(|entry| entry.file_name().into_string().ok())
            else {
                continue;
            };
            if name.to_ascii_lowercase().ends_with(".upk") {
                let key = name[..name.len() - 4].to_ascii_lowercase();
                self.extra.insert(key, folder.join(&name));
            }
        }
        Ok(())
    }

    /// A resolver with no packages loaded (a fresh Python `Resolver`), sharing the object index.
    pub fn fresh(&self) -> Self {
        Self {
            cooked: self.cooked.clone(),
            files: self.files.clone(),
            sorted_files: self.sorted_files.clone(),
            extra: self.extra.clone(),
            packages: RefCell::new(Vec::new()),
            index: self.index.clone(),
        }
    }

    pub fn cooked(&self) -> &Path {
        &self.cooked
    }

    pub fn has_package(&self, name: &str) -> bool {
        let key = name.to_ascii_lowercase();
        self.files.contains_key(&key) || self.extra.contains_key(&key)
    }

    pub fn package(&self, name: &str) -> Result<Rc<Package>, String> {
        let key = name.to_ascii_lowercase();
        if let Some(package) = self
            .packages
            .borrow()
            .iter()
            .find(|package| package.name().eq_ignore_ascii_case(&key))
        {
            return Ok(package.clone());
        }
        let path = match (self.files.get(&key), self.extra.get(&key)) {
            (Some(file), _) => self.cooked.join(file),
            (None, Some(path)) => path.clone(),
            (None, None) => {
                return Err(format!(
                    "package {name} not found in {}",
                    self.cooked.display()
                ))
            }
        };
        let package = Rc::new(Package::open(path)?);
        self.packages.borrow_mut().push(package.clone());
        Ok(package)
    }

    fn index(&self) -> &HashMap<String, String> {
        self.index.get_or_init(|| {
            let mut index = HashMap::new();
            for file in &self.sorted_files {
                let Ok(package) = Package::open_headers(self.cooked.join(file)) else {
                    eprintln!("index: skip {file}");
                    continue;
                };
                for (offset, export) in package.exports.iter().enumerate() {
                    if export.size > 0 && INDEXED_CLASSES.contains(&package.class_of(export)) {
                        index
                            .entry(package.full_path(offset as i32 + 1))
                            .or_insert_with(|| file[..file.len() - 4].to_owned());
                    }
                }
            }
            index
        })
    }

    /// Package and export index for an object reference inside `package`, or `None`.
    pub fn resolve(
        &self,
        package: &Rc<Package>,
        reference: i32,
    ) -> Result<Option<(Rc<Package>, i32)>, String> {
        if reference > 0 {
            return Ok(Some((package.clone(), reference)));
        }
        if reference == 0 {
            return Ok(None);
        }
        let path = package.full_path(reference);
        let loaded: Vec<Rc<Package>> = self.packages.borrow().clone();
        for candidate in loaded {
            if let Some(hit) = candidate.lookup(&path) {
                return Ok(Some((candidate, hit)));
            }
        }
        let Some(name) = self.index().get(&path).cloned() else {
            return Ok(None);
        };
        let owner = self.package(&name)?;
        Ok(owner.lookup(&path).map(|hit| (owner, hit)))
    }
}
