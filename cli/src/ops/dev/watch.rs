//! App input closure fingerprinting for `exact dev` (LLP 1199 D4).
//! Walks the app directory skipping build artifacts, tracking file metadata and optional
//! top-level files. The build also reports explicit file lookups outside that walk.

use std::{
    collections::{BTreeMap, BTreeSet},
    ffi::OsStr,
    fs,
    hash::{DefaultHasher, Hasher},
    io::ErrorKind,
    path::{Path, PathBuf},
    time::{Duration, SystemTime},
};

use exact_engine_carrier::contents;
use exact_module_schema::local::linked;

type Stamp = (u64, Option<SystemTime>, (u64, u64));

/// Leave room for filesystems that round timestamps to two seconds.
const TIME_STEP: Duration = Duration::from_secs(2);

/// The largest input whose contents are compared, in bytes. Every look reads them again.
const FRESH_SIZE: u64 = 1 << 20;

#[derive(Default, PartialEq, Eq)]
struct Snapshot {
    files: Vec<(PathBuf, Stamp)>,
    imports: Vec<(PathBuf, Option<Stamp>)>,
    has_locale_directory: bool,
    surface: Option<Stamp>,
}

pub enum SourceTarget {
    Web,
    Macos,
}

pub struct InputWatch {
    root: PathBuf,
    app_dirs: Option<Vec<(u64, u64)>>,
    surface_path: PathBuf,
    web: BTreeSet<PathBuf>,
    macos: BTreeSet<PathBuf>,
    seen: Snapshot,
    scratch: Snapshot,
    ts_imports: Option<Vec<(PathBuf, Option<Stamp>)>>,
    data: Option<Data>,
    /// The last capture began before the build read any inputs.
    captured: SystemTime,
    fresh: Fresh,
}

/// The contents of the inputs up to [`FRESH_SIZE`] that changed shortly before a capture. A second
/// save of the same length in one step of the file system's clock keeps the stamp.
struct Fresh {
    since: SystemTime,
    files: Vec<(PathBuf, Option<u64>)>,
}

type Find = fn(&Path) -> Result<BTreeSet<PathBuf>, String>;

/// What decides the build of an app's data crate, which can be outside the app's folder.
struct Data {
    find: Find,
    /// The files and folders that `find` gave, and those that only the last build could tell.
    paths: [BTreeSet<PathBuf>; 2],
    seen: BTreeMap<PathBuf, Option<Stamp>>,
}

impl Data {
    fn read(&self) -> BTreeMap<PathBuf, Option<Stamp>> {
        let paths = self.paths.iter().flatten().flat_map(|path| contents(path));
        paths.map(|path| (path.clone(), probe(&path))).collect()
    }

    fn find(&mut self, root: &Path) {
        // A manifest that is wrong now can be repaired in any file of before.
        if let Ok(paths) = (self.find)(root) {
            self.paths[0] = paths;
        }
        self.seen = self.read();
    }
}

impl Snapshot {
    fn capture_into<'a>(
        &mut self,
        root: &Path,
        surface: &Path,
        imports: impl Iterator<Item = &'a PathBuf>,
    ) {
        self.files.clear();
        walk(root, &mut self.files);
        // The walk follows no links, but `modules/<slug>` can be one to a shared module.
        for entry in fs::read_dir(root.join("modules"))
            .into_iter()
            .flatten()
            .flatten()
        {
            let (path, name) = (entry.path(), entry.file_name());
            let linked = || linked::module(root, name.to_str()?, None).ok();
            if path.is_symlink() && linked().is_some_and(|dir| dir.is_dir()) {
                walk(&path, &mut self.files);
            }
        }
        // Every build writes to stderr. To watch a file that receives it would build without end.
        #[cfg(unix)]
        if let Ok(fd) = std::os::fd::AsFd::as_fd(&std::io::stderr()).try_clone_to_owned() {
            let meta = fs::File::from(fd).metadata().ok();
            let own = meta.map(|meta| stamp(root, meta, false).2);
            self.files.retain(|(_, (_, _, id))| Some(*id) != own);
        }
        self.files.sort_unstable_by(|(a, _), (b, _)| a.cmp(b));
        self.imports.clear();
        self.imports.extend(imports.map(|p| (p.clone(), probe(p))));
        self.surface = probe(surface);
        self.has_locale_directory = root.join("strings").is_dir();
    }
}

impl InputWatch {
    pub fn new(app: &Path) -> Self {
        let root = app.canonicalize().unwrap_or_else(|_| app.to_owned());
        let surface_path = root.join(contract::SURFACE_ARGUMENTS_FILE);
        let captured = SystemTime::now();
        let mut seen = Snapshot::default();
        seen.capture_into(&root, &surface_path, std::iter::empty());
        let mut watch = Self {
            seen,
            scratch: Snapshot::default(),
            app_dirs: directory_ids(&root),
            root,
            surface_path,
            web: BTreeSet::new(),
            macos: BTreeSet::new(),
            ts_imports: None,
            data: None,
            captured,
            fresh: Fresh {
                since: captured,
                files: Vec::new(),
            },
        };
        watch.remember();
        watch
    }

    /// The inputs whose stamps the next look compares.
    fn stamped(&self) -> impl Iterator<Item = &PathBuf> {
        let files = self.seen.files.iter().map(|(path, _)| path);
        files
            .chain(self.seen.imports.iter().map(|(path, _)| path))
            .chain(self.ts_imports.iter().flatten().map(|(path, _)| path))
            .chain(self.data.iter().flat_map(|data| data.seen.keys()))
            .chain([&self.surface_path])
    }

    /// Keep the contents of each input whose stamp a later save could repeat.
    fn remember(&mut self) {
        let since = self.captured;
        let recent = |path: &&PathBuf| {
            fs::metadata(path).is_ok_and(|meta| {
                let at = changed(&meta).or_else(|| meta.modified().ok());
                meta.is_file()
                    && meta.len() <= FRESH_SIZE
                    && at.is_none_or(|at| at + TIME_STEP > since)
            })
        };
        let files = self.stamped().filter(recent);
        let files = files.map(|path| (path.clone(), digest(path))).collect();
        self.fresh = Fresh { since, files };
    }

    /// Whether the inputs that changed shortly before the last build still have their contents.
    fn kept(&mut self) -> bool {
        if self.fresh.files.is_empty() {
            return true;
        }
        // The build can have retired some of them.
        let inputs: BTreeSet<_> = self.stamped().collect();
        let mut files = self.fresh.files.iter();
        let kept = files.all(|(path, known)| !inputs.contains(path) || digest(path) == *known);
        if kept && self.captured > self.fresh.since + TIME_STEP {
            self.fresh.files.clear();
        }
        kept
    }

    /// Watch what `exact dev` builds for `host`. The web build reports the files that it read.
    pub fn opens(&mut self, host: Option<&str>) {
        if matches!(host, Some("macos" | "ios")) {
            self.watch_typescript();
            self.remember();
        }
    }

    pub fn watch_typescript(&mut self) {
        self.ts_imports = Some(
            exact_js_ts_build::calls::watch_inputs(&self.root)
                .into_iter()
                .map(|path| {
                    let stamp = probe(&path);
                    (path, stamp)
                })
                .collect(),
        );
    }

    pub fn watch_data(&mut self, find: Find) {
        let (paths, seen) = Default::default();
        let mut data = Data { find, paths, seen };
        data.find(&self.root);
        self.data = Some(data);
        self.remember();
    }

    /// Follow what the build that just ended `read` beside the inputs that were known before it.
    pub fn built(&mut self, read: BTreeSet<PathBuf>) {
        let Some(data) = &mut self.data else { return };
        data.paths[1] = read;
        let before = std::mem::take(&mut data.seen);
        data.seen = data.read();
        // A path that changed during the build stays unknown, so the next look builds again.
        data.seen.retain(|path, stamp| match before.get(path) {
            Some(known) => {
                *stamp = *known;
                true
            }
            None => unchanged(path, &self.root, self.captured - TIME_STEP),
        });
        // A listing does not name a file that was deleted during the build.
        let watched = |path: &Path| {
            let mut above = path.ancestors().skip(1);
            above.any(|folder| data.paths.iter().any(|paths| paths.contains(folder)))
        };
        let deleted = before.into_iter().filter(|(path, known)| {
            known.is_some() && watched(path) && fs::symlink_metadata(path).is_err()
        });
        data.seen.extend(deleted);
    }

    pub fn observe(&mut self, target: SourceTarget, paths: Vec<PathBuf>, complete: bool) {
        let observed = match target {
            SourceTarget::Web => &mut self.web,
            SourceTarget::Macos => &mut self.macos,
        };
        if complete {
            observed.clear();
        }
        observed.extend(paths.into_iter().filter(|p| {
            p.is_absolute()
                && p != &self.surface_path
                && self.seen.files.binary_search_by(|(k, _)| k.cmp(p)).is_err()
        }));
        // A retired edge cannot race the build that removed it.
        let imports = &mut self.seen.imports;
        imports.retain(|(p, _)| self.web.contains(p) || self.macos.contains(p));
        if self.app_dirs.is_none() || imports.len() == self.web.len() + self.macos.len() {
            return;
        }
        // A new input has no pre-build stamp. Sample it before checking for changes
        // so the next poll can still detect a save during the check.
        let known = imports.len();
        for path in self.web.union(&self.macos) {
            if imports[..known]
                .binary_search_by(|(p, _)| p.cmp(path))
                .is_err()
            {
                let stamp = probe(path);
                if unchanged(path, &self.root, self.captured - TIME_STEP) {
                    imports.push((path.clone(), stamp));
                }
            }
        }
        if imports.len() == known {
            return;
        }
        if directory_ids(&self.root) != self.app_dirs {
            imports.truncate(known);
            self.app_dirs = None;
        } else if known > 0 {
            imports.sort_unstable_by(|(a, _), (b, _)| a.cmp(b));
        }
    }

    pub fn rebuild(&mut self, mut manual: bool, mut build: impl FnMut(&mut Self)) {
        loop {
            self.captured = SystemTime::now();
            self.scratch
                .capture_into(&self.root, &self.surface_path, self.web.union(&self.macos));
            if !manual
                && self.scratch == self.seen
                && self
                    .ts_imports
                    .as_ref()
                    .is_none_or(|inputs| inputs.iter().all(|(path, stamp)| probe(path) == *stamp))
                && self
                    .data
                    .as_ref()
                    .is_none_or(|data| data.read() == data.seen)
                && self.kept()
            {
                return;
            }
            if self.ts_imports.is_some() {
                self.watch_typescript();
            }
            if let Some(data) = &mut self.data {
                data.find(&self.root);
            }
            if self.app_dirs.is_none() {
                self.app_dirs = directory_ids(&self.root);
            }
            std::mem::swap(&mut self.seen, &mut self.scratch);
            self.remember();
            manual = false;
            build(self);
        }
    }
}

fn stamp(_path: &Path, meta: fs::Metadata, _follow: bool) -> Stamp {
    #[cfg(unix)]
    let id = {
        use std::os::unix::fs::MetadataExt;
        (meta.dev(), meta.ino())
    };
    #[cfg(not(any(unix, windows)))]
    let id = (0, 0);
    // A directory listing on Windows has no file index. Keep size and time
    // when a sharing restriction prevents opening the file for attributes.
    #[cfg(windows)]
    let (meta, id) =
        exact_filesystem::metadata_with_identity(_path, _follow).unwrap_or((meta, (0, 0)));
    if meta.is_dir() {
        // Only existence and replacement matter. Sibling dependencies change mtime.
        (0, None, id)
    } else {
        (meta.len(), meta.modified().ok(), id)
    }
}

fn probe(path: &Path) -> Option<Stamp> {
    Some(stamp(path, fs::metadata(path).ok()?, true))
}

fn digest(path: &Path) -> Option<u64> {
    let mut hash = DefaultHasher::new();
    hash.write(&fs::read(path).ok()?);
    Some(hash.finish())
}

// Creating the build cache or writing a sibling changes a shared directory's time.
// Check its identity instead, since replacing it can install an older package tree.
fn directory_ids(root: &Path) -> Option<Vec<(u64, u64)>> {
    if !cfg!(unix) {
        return None;
    }
    root.ancestors()
        .map(|path| {
            let meta = fs::symlink_metadata(path).ok()?;
            meta.is_dir().then(|| stamp(path, meta, false).2)
        })
        .collect()
}

/// Check each file, directory and link beyond the shared app directories.
/// A missing entry also requires a stable parent, even in a shared directory.
fn unchanged(path: &Path, root: &Path, time: SystemTime) -> bool {
    let older = |meta: &fs::Metadata| changed(meta).is_some_and(|at| at < time);
    let names = |path: &Path| path.iter().rev().map(OsStr::to_owned).collect::<Vec<_>>();
    // `at` holds no link, so `..` leads to the folder above it. `rest` ends with the next name.
    let (mut at, mut rest, mut links) = (PathBuf::new(), names(path), 0);
    while let Some(name) = rest.pop() {
        if name == ".." {
            at.pop();
            continue;
        }
        at.push(name);
        if root.starts_with(&at) {
            continue;
        }
        match fs::symlink_metadata(&at) {
            Ok(meta) if !older(&meta) => return false,
            Ok(meta) if meta.is_symlink() => {
                let target = fs::read_link(&at);
                at.pop();
                links += 1;
                match target {
                    Ok(target) if links <= 40 => rest.extend(names(&target)),
                    _ => return false,
                }
            }
            Ok(_) => {}
            Err(error) if error.kind() == ErrorKind::NotFound => {
                at.pop();
                return fs::symlink_metadata(&at).is_ok_and(|meta| older(&meta));
            }
            Err(_) => return false,
        }
    }
    true
}

/// Unix change time covers renames and copies that preserve the write time.
fn changed(_meta: &fs::Metadata) -> Option<SystemTime> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::MetadataExt;
        let since = Duration::new(
            _meta.ctime().try_into().ok()?,
            _meta.ctime_nsec().try_into().ok()?,
        );
        SystemTime::UNIX_EPOCH.checked_add(since)
    }
    #[cfg(not(unix))]
    None
}

fn walk(dir: &Path, entries: &mut Vec<(PathBuf, Stamp)>) {
    let Ok(read) = fs::read_dir(dir) else { return };
    for entry in read.flatten() {
        let name = entry.file_name();
        if !name
            .to_str()
            .is_some_and(|n| !matches!(n, "target" | "node_modules") && !n.starts_with('.'))
            // A program can write to its log all the time. A log that the app reads is an import.
            || name.to_string_lossy().ends_with(".log")
        {
            continue;
        }
        let Ok(meta) = entry.metadata() else { continue };
        let path = entry.path();
        if meta.is_dir() {
            walk(&path, entries);
        } else if meta.is_file() {
            let s = stamp(&path, meta, false);
            entries.push((path, s));
        }
    }
}

#[cfg(test)]
mod publisher_tests;
#[cfg(test)]
mod tests;
