//! The source files of the archives: listed by Git, grouped by the root that owns them, and hashed.
use super::*;

pub(super) fn source_list(
    workspace: &Path,
    roots: &BTreeSet<PathBuf>,
) -> Result<(Vec<String>, String)> {
    let args = source_args(
        workspace,
        roots
            .iter()
            .map(PathBuf::as_path)
            .chain([Path::new(MANIFESTS)]),
    );
    let out = run("git", &args)?;
    Ok((args, out))
}

pub(super) fn listed_manifests(listing: &str) -> impl Iterator<Item = &str> {
    listing
        .split_terminator('\0')
        .filter(|name| Path::new(name).file_name() == Some(OsStr::new("Cargo.toml")))
}

fn source_groups<'a>(
    name: &'a str,
    roots: &HashMap<&Path, usize>,
    owners: &HashSet<&Path>,
    cache: &mut Option<(&'a [u8], Option<&'a Path>, bool)>,
) -> [usize; 2] {
    let path = Path::new(name);
    let find = |p: &'a Path| {
        p.ancestors()
            .find(|a| owners.contains(a) || roots.contains_key(a))
    };
    let excluded = |s: &OsStr| matches!(s.to_str(), Some("tests" | "benches" | "target"));
    let (owner, dir_excl) = if owners.contains(path) || roots.contains_key(path) {
        (roots.contains_key(path).then_some(path), false)
    } else {
        let dir = path.parent().unwrap_or_else(|| Path::new(""));
        let key = dir.as_os_str().as_encoded_bytes();
        match *cache {
            Some((k, o, e)) if k == key => (o, e),
            _ => {
                let o = find(dir).filter(|o| roots.contains_key(o));
                let e = dir.components().any(|c| excluded(c.as_os_str()));
                *cache = Some((key, o, e));
                (o, e)
            }
        }
    };
    let primary = owner.filter(|o| {
        (*o != Path::new("apple")
            || path.starts_with("apple/src")
            || matches!(name, "apple/Cargo.toml" | "apple/link_table.rs"))
            && (*o == path
                || (!dir_excl
                    && !path.file_name().is_some_and(excluded)
                    && !name.ends_with("_tests.rs")))
    });
    let parent = primary
        .filter(|o| *o == path)
        .and_then(Path::parent)
        .and_then(find)
        .filter(|p| roots.contains_key(p));
    let id = |p: Option<&Path>| p.and_then(|p| roots.get(p).copied()).unwrap_or(usize::MAX);
    [id(primary), id(parent)]
}

type Grouped<'a> = (HashMap<&'a Path, usize>, Vec<(&'a str, [usize; 2])>);

fn group_sources<'a>(
    files: &'a str,
    roots: &'a BTreeSet<PathBuf>,
    owners: &BTreeSet<PathBuf>,
) -> Grouped<'a> {
    let owners: HashSet<&Path> = owners.iter().map(PathBuf::as_path).collect();
    let root_ids: HashMap<&'a Path, usize> = roots
        .iter()
        .enumerate()
        .map(|(i, p)| (p.as_path(), i))
        .collect();
    let mut names: Vec<&str> = files.split_terminator('\0').collect();
    names.sort_unstable();
    names.dedup();
    let mut cache = None;
    let entries = names
        .into_iter()
        .filter_map(|name| {
            let groups = source_groups(name, &root_ids, &owners, &mut cache);
            (groups != [usize::MAX; 2]).then_some((name, groups))
        })
        .collect();
    (root_ids, entries)
}

pub(super) fn scope_grouped((root_ids, entries): &Grouped<'_>, scope: &BTreeSet<PathBuf>) -> Hash {
    let mut in_scope = vec![false; root_ids.len()];
    for id in scope.iter().filter_map(|p| root_ids.get(p.as_path())) {
        in_scope[*id] = true;
    }
    let mut hash = Sha256::new();
    for &(name, groups) in entries {
        if groups.into_iter().any(|id| in_scope.get(id) == Some(&true)) {
            frame(&mut hash, name.as_bytes());
        }
    }
    hash.finalize().into()
}

pub(super) fn scope_sources(
    files: &str,
    roots: &BTreeSet<PathBuf>,
    owners: &BTreeSet<PathBuf>,
    scope: &BTreeSet<PathBuf>,
) -> Hash {
    scope_grouped(&group_sources(files, roots, owners), scope)
}

pub(super) fn hash_sources<'a>(
    workspace: &Path,
    roots: &'a BTreeSet<PathBuf>,
    owners: &BTreeSet<PathBuf>,
    files: &'a str,
    read: &impl Fn(&Path) -> io::Result<Vec<u8>>,
    covered: &RefCell<BTreeMap<PathBuf, BTreeSet<PathBuf>>>,
) -> Result<(BTreeMap<PathBuf, Hash>, Grouped<'a>)> {
    let grouped = group_sources(files, roots, owners);
    let root_paths: Vec<&Path> = roots.iter().map(PathBuf::as_path).collect();
    let mut hashes = vec![Sha256::new(); roots.len()];
    for &(name, groups) in &grouped.1 {
        let file = workspace.join(name);
        let result = read(&file);
        // Track absent files too. Restoring one need not change the Git listing.
        let mut covered = covered.borrow_mut();
        let watched = covered.entry(file).or_default();
        let bytes = match result {
            Ok(bytes) => Some(bytes),
            Err(e) if e.kind() == io::ErrorKind::NotFound => None,
            Err(e) => return Err(format!("read archive input {name}: {e}").into()),
        };
        for gid in groups.into_iter().filter(|&g| g != usize::MAX) {
            watched.insert(root_paths[gid].to_owned());
            if let Some(bytes) = &bytes {
                let hash = &mut hashes[gid];
                frame(hash, name.as_bytes());
                frame(hash, bytes);
            }
        }
    }
    let hashed = roots
        .iter()
        .zip(hashes)
        .map(|(p, h)| (p.clone(), h.finalize().into()))
        .collect();
    Ok((hashed, grouped))
}

pub(super) fn external_sources(
    directory: &Path,
    read: &impl Fn(&Path) -> io::Result<Vec<u8>>,
    watch: &impl Fn(&Path) -> io::Result<()>,
) -> Result<Hash> {
    fn visit(
        root: &Path,
        dir: &Path,
        files: &mut Vec<PathBuf>,
        watch: &impl Fn(&Path) -> io::Result<()>,
    ) -> io::Result<()> {
        watch(dir)?;
        for entry in dir.read_dir()? {
            let entry = entry?;
            if matches!(
                entry.file_name().to_str(),
                Some(".git" | ".cargo-ok" | "target")
            ) {
                continue;
            }
            let path = entry.path();
            if entry.file_type()?.is_dir() {
                visit(root, &path, files, watch)?;
            } else {
                files.push(path.strip_prefix(root).unwrap().to_path_buf());
            }
        }
        Ok(())
    }
    let mut paths = Vec::new();
    visit(directory, directory, &mut paths, watch)
        .map_err(|e| format!("list archive dependencies: {e}"))?;
    paths.sort_unstable();
    let mut hash = Sha256::new();
    for file in paths {
        frame(&mut hash, file.as_os_str().as_encoded_bytes());
        let bytes = read(&directory.join(&file))
            .map_err(|e| format!("read archive dependency {}: {e}", file.display()))?;
        frame(&mut hash, &bytes);
    }
    Ok(hash.finalize().into())
}
