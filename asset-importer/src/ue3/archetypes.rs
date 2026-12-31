//! Objects with properties merged down their archetype / class-default chain, the way tools/ue3particles.py's
//! Reader sees them (sound cues, particle systems, actor archetypes).

use std::cell::RefCell;
use std::collections::HashMap;
use std::rc::Rc;

use super::package::{Package, Props, Value};
use super::resolver::Resolver;

/// A package as it was named by the caller or reference (Python keys objects by `Path.stem`, i.e. that spelling).
#[derive(Clone)]
pub struct Pkg {
    pub stem: Rc<str>,
    pub package: Rc<Package>,
}

pub struct Archetypes<'r> {
    resolver: &'r Resolver,
    /// Full path -> first export with that path (empty exports included), per package.
    paths: RefCell<HashMap<String, Rc<HashMap<String, i32>>>>,
    cache: RefCell<HashMap<ObjectKey, Rc<Props>>>,
}

/// (package stem, export index)
type ObjectKey = (Rc<str>, i32);

impl<'r> Archetypes<'r> {
    pub fn new(resolver: &'r Resolver) -> Self {
        Self {
            resolver,
            paths: RefCell::new(HashMap::new()),
            cache: RefCell::new(HashMap::new()),
        }
    }

    pub fn package(&self, name: &str) -> Result<Pkg, String> {
        Ok(Pkg {
            stem: Rc::from(name),
            package: self.resolver.package(name)?,
        })
    }

    fn paths_of(&self, pkg: &Pkg) -> Rc<HashMap<String, i32>> {
        let key = pkg.package.name().to_ascii_lowercase();
        if let Some(paths) = self.paths.borrow().get(&key) {
            return paths.clone();
        }
        let mut paths = HashMap::new();
        for index in (1..=pkg.package.exports.len() as i32).rev() {
            paths.insert(pkg.package.full_path(index), index);
        }
        let paths = Rc::new(paths);
        self.paths.borrow_mut().insert(key, paths.clone());
        paths
    }

    /// `Package.Object.Path` -> the package and the first export with that path.
    pub fn find(&self, path: &str) -> Result<(Pkg, i32), String> {
        let (head, target) = path.split_once('.').unwrap_or((path, ""));
        let pkg = self.package(head)?;
        let index = *self
            .paths_of(&pkg)
            .get(target)
            .ok_or_else(|| format!("{path} not found"))?;
        Ok((pkg, index))
    }

    /// Package and export index of a reference; imports resolve in their owning package, localized assets
    /// (voices) in the importing package's _LOC_INT twin.
    pub fn locate(&self, pkg: &Pkg, reference: i32) -> Result<(Pkg, i32), String> {
        if reference > 0 {
            return Ok((pkg.clone(), reference));
        }
        let path = pkg.package.full_path(reference);
        self.find(&path)
            .or_else(|_| self.find(&format!("{}_LOC_INT.{path}", pkg.stem)))
    }

    /// Cooked instances store archetype 0: their defaults are the class default object.
    fn archetype(&self, pkg: &Pkg, index: i32) -> Result<Option<(Pkg, i32)>, String> {
        let export = pkg.package.export(index);
        if export.archetype != 0 {
            return self.locate(pkg, export.archetype).map(Some);
        }
        if export.name.starts_with("Default__") || export.class_index == 0 {
            return Ok(None);
        }
        let class = export.class_index;
        let owner = if class > 0 {
            pkg.stem.to_string()
        } else {
            let full = pkg.package.full_path(class);
            full.rsplit_once('.')
                .map_or(full.clone(), |(owner, _)| owner.to_owned())
        };
        self.find(&format!(
            "{owner}.Default__{}",
            pkg.package.object_name(class)
        ))
        .map(Some)
    }

    /// Own properties over the archetype's (distribution structs merge key by key).
    pub fn props(&self, pkg: &Pkg, index: i32) -> Result<Rc<Props>, String> {
        let key = (pkg.stem.clone(), index);
        if let Some(props) = self.cache.borrow().get(&key) {
            return Ok(props.clone());
        }
        let base = match self.archetype(pkg, index)? {
            Some((arch, arch_index)) => (*self.props(&arch, arch_index)?).clone(),
            None => Props::default(),
        };
        let (own, _) = pkg.package.read_object(index)?;
        let mut merged = base.clone();
        for (name, value) in own.0 {
            let value = match (value, base.get(&name)) {
                (Value::Distribution(inner, dims), Some(Value::Distribution(base_inner, _))) => {
                    let mut combined = base_inner.clone();
                    combined.0.extend(inner.0);
                    Value::Distribution(combined, dims)
                }
                (value, _) => value,
            };
            merged.0.push((name, value));
        }
        let merged = Rc::new(merged);
        self.cache.borrow_mut().insert(key, merged.clone());
        Ok(merged)
    }
}
