//! The lock of a generated package that links an app's data crate with crates of Exact. The app's
//! lock pins what the app uses, and Exact's lock the rest.
use std::collections::BTreeMap;
use toml::{Table, Value};

/// The name, version and registry of a crate. A local crate has no registry.
type Id = (String, String, Option<String>);

/// Both locks as one, for Cargo to complete. Where they differ on a crate that Cargo would link
/// once, the app's version counts.
pub fn joined(app: Option<&str>, exact: &str) -> Result<String, String> {
    let Some(app) = app else {
        return Ok(exact.to_owned());
    };
    let mut lock = parse(exact)?;
    let (ours, theirs) = (packages(&lock)?, packages(&parse(app)?)?);
    let mut joined = BTreeMap::new();
    for (id, package) in &theirs {
        joined.insert(id.clone(), spelled(package, &theirs, &BTreeMap::new()));
    }
    let replaced: BTreeMap<Id, Id> = ours
        .keys()
        .filter_map(|id| Some((id.clone(), twin(id, &theirs)?.clone())))
        .collect();
    for (id, package) in &ours {
        if !replaced.contains_key(id) {
            joined.insert(id.clone(), spelled(package, &ours, &replaced));
        }
    }
    let packages = joined.into_values().map(Value::Table).collect();
    lock.insert("package".into(), Value::Array(packages));
    toml::to_string(&lock).map_err(|e| e.to_string())
}

/// What a completed lock holds that neither lock pins.
#[derive(Debug, Default, PartialEq)]
pub struct Unpinned {
    /// Crates that neither lock has, each with its version. Those that a local crate names come
    /// first, because their names are in the app.
    pub absent: Vec<String>,
    /// The name of a crate, the version in the app's lock and the one that Exact needs.
    pub moved: Option<(String, String, String)>,
}

pub fn unpinned(complete: &str, app: Option<&str>, exact: &str) -> Result<Unpinned, String> {
    let theirs = app.map_or_else(|| Ok(BTreeMap::new()), |app| packages(&parse(app)?))?;
    let ours = packages(&parse(exact)?)?;
    let complete = packages(&parse(complete)?)?;
    let (mut found, mut absent) = (Unpinned::default(), Vec::new());
    for id in complete.keys() {
        let (name, version, source) = id;
        if source.is_none() || theirs.contains_key(id) {
            continue;
        }
        if let Some((_, old, _)) = twin(id, &theirs) {
            found.moved = Some((name.clone(), old.clone(), version.clone()));
        } else if !ours.contains_key(id) {
            let local = |package: &Table| {
                let rows = package.get("dependencies").and_then(Value::as_array);
                let mut rows = rows.into_iter().flatten().filter_map(Value::as_str);
                rows.any(|row| row.split(' ').next() == Some(name))
            };
            let mut packages = complete.iter().filter(|(id, _)| id.2.is_none());
            let direct = packages.any(|(_, package)| local(package));
            absent.push((!direct, format!("{name} {version}")));
        }
    }
    absent.sort();
    found.absent = absent.into_iter().map(|(_, name)| name).collect();
    Ok(found)
}

/// The crate of `lock` with another version that Cargo would link in place of `id`.
fn twin<'a>(id: &Id, lock: &'a BTreeMap<Id, Table>) -> Option<&'a Id> {
    let (name, version, source) = id;
    source.as_ref()?;
    let same = |other: &&Id| {
        other.0 == *name
            && other.2 == *source
            && other.1 != *version
            && compatible(&other.1) == compatible(version)
    };
    lock.keys().find(same)
}

/// The numbers of a version up to the first that is not zero. A pre-release counts as its release.
fn compatible(version: &str) -> Vec<&str> {
    let numbers = version.split(['-', '+']).next().unwrap_or(version);
    let mut kept = Vec::new();
    for number in numbers.split('.') {
        kept.push(number);
        if number != "0" {
            break;
        }
    }
    kept
}

fn parse(lock: &str) -> Result<Table, String> {
    toml::from_str(lock).map_err(|e| format!("Cargo.lock: {e}"))
}

fn packages(lock: &Table) -> Result<BTreeMap<Id, Table>, String> {
    let rows = lock.get("package").and_then(Value::as_array);
    rows.into_iter()
        .flatten()
        .map(|row| {
            let text = |key| Some(row.get(key)?.as_str()?.to_owned());
            let id = text("name").zip(text("version"));
            let (name, version) = id.ok_or("Cargo.lock has a package without a name")?;
            let package = row.as_table().cloned().unwrap_or_default();
            Ok(((name, version, text("source")), package))
        })
        .collect()
}

/// `package` with its dependencies written in full, because a name that is enough in one lock can
/// have two versions in the joined one. `replaced` gives the crates that stand in for others.
fn spelled(package: &Table, lock: &BTreeMap<Id, Table>, replaced: &BTreeMap<Id, Id>) -> Table {
    let mut package = package.clone();
    let rows = package
        .get_mut("dependencies")
        .and_then(Value::as_array_mut);
    for row in rows.into_iter().flatten() {
        let Some(written) = row.as_str() else {
            continue;
        };
        let mut words = written.splitn(3, ' ');
        let name = words.next().unwrap_or_default();
        let version = words.next();
        let source = words.next().map(|s| s.trim_matches(['(', ')']));
        let named = |id: &&Id| {
            id.0 == name
                && version.is_none_or(|v| v == id.1)
                && source.is_none_or(|s| Some(s) == id.2.as_deref())
        };
        // Cargo ignores a row that names no package of the lock.
        if let Some(id) = lock.keys().find(named) {
            let (name, version, source) = replaced.get(id).unwrap_or(id);
            let source = source.as_ref().map(|s| format!(" ({s})"));
            *row = Value::String(format!("{name} {version}{}", source.unwrap_or_default()));
        }
    }
    package
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXACT: &str = r#"version = 4
[[package]]
name = "exact-seam"
version = "0.1.0"
dependencies = ["json", "bits"]
[[package]]
name = "json"
version = "1.0.9"
source = "registry+x"
dependencies = ["digits"]
[[package]]
name = "digits"
version = "1.0.0"
source = "registry+x"
[[package]]
name = "bits"
version = "1.3.0"
source = "registry+x"
"#;
    const APP: &str = r#"version = 4
[[package]]
name = "app-data"
version = "0.1.0"
dependencies = ["curve", "exact-seam", "json", "bits 2.0.0"]
[[package]]
name = "exact-seam"
version = "0.1.0"
dependencies = ["json", "bits 1.3.0"]
[[package]]
name = "curve"
version = "0.4.1"
source = "registry+x"
[[package]]
name = "json"
version = "1.0.2"
source = "registry+x"
[[package]]
name = "bits"
version = "1.3.0"
source = "registry+x"
[[package]]
name = "bits"
version = "2.0.0"
source = "registry+x"
"#;

    #[test]
    fn the_joined_lock_takes_the_apps_versions_and_exacts_for_the_rest() {
        assert_eq!(joined(None, EXACT).unwrap(), EXACT);
        let lock = packages(&parse(&joined(Some(APP), EXACT).unwrap()).unwrap()).unwrap();
        let versions = |name: &str| -> Vec<_> {
            let rows = lock.keys().filter(|id| id.0 == name);
            rows.map(|id| id.1.as_str()).collect()
        };
        assert_eq!(versions("json"), ["1.0.2"]);
        assert_eq!(versions("digits"), ["1.0.0"]);
        assert_eq!(versions("bits"), ["1.3.0", "2.0.0"]);
        let seam = &lock[&("exact-seam".into(), "0.1.0".into(), None)];
        let expected = ["json 1.0.2 (registry+x)", "bits 1.3.0 (registry+x)"];
        assert_eq!(seam["dependencies"], Value::from(expected.to_vec()));
    }

    #[test]
    fn a_crate_that_neither_lock_pins_is_named() {
        let complete = joined(Some(APP), EXACT).unwrap();
        let none = Unpinned::default();
        assert_eq!(unpinned(&complete, Some(APP), EXACT).unwrap(), none);
        let alone = unpinned(&complete, None, EXACT).unwrap();
        assert_eq!(alone.absent, ["bits 2.0.0", "curve 0.4.1", "json 1.0.2"]);
        let deeper = complete.replace("name = \"json\"", "name = \"base\"");
        let deeper = unpinned(&deeper, None, EXACT).unwrap();
        assert_eq!(deeper.absent, ["bits 2.0.0", "curve 0.4.1", "base 1.0.2"]);
        let newer = complete.replace("1.0.2", "1.0.9");
        let moved = unpinned(&newer, Some(APP), EXACT).unwrap().moved;
        assert_eq!(moved, Some(("json".into(), "1.0.2".into(), "1.0.9".into())));
    }

    #[test]
    fn cargo_links_one_version_for_the_same_leading_number() {
        let same = |a, b| compatible(a) == compatible(b);
        assert!(same("1.2.3", "1.9.0") && same("0.4.1", "0.4.9") && same("0.0.3", "0.0.3+x"));
        assert!(!same("1.2.3", "2.0.0") && !same("0.4.1", "0.5.0") && !same("0.0.3", "0.0.4"));
    }
}
