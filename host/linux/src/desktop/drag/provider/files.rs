//! Materialize an ordered file list on its first read. Receivers may
//! open the paths after the drag and the originating process have ended.
use super::{decode, Store};
use std::{
    fs::{self, File},
    io::{self, Read, Write},
    os::unix::fs::{DirBuilderExt, MetadataExt, OpenOptionsExt},
    path::{Path, PathBuf},
    sync::{Arc, OnceLock},
    time::Duration,
};

const MIB: u64 = 1024 * 1024;
/// What one drag can carry, and what the cache holds of all drags in `LIFETIME`.
const DRAG_BYTES: u64 = 512 * MIB;
const CACHE_BYTES: u64 = 1024 * MIB;
const APP_FILES: usize = 20;
const LIFETIME: Duration = Duration::from_secs(3600);

pub(super) enum Content {
    Bytes(Arc<[u8]>),
    /// An app file, open since the drag began. The app can replace or remove it meanwhile.
    #[cfg_attr(not(feature = "script-http"), allow(dead_code))]
    Open(File, u64),
}

impl Content {
    fn len(&self) -> u64 {
        match self {
            Self::Bytes(bytes) => bytes.len() as u64,
            Self::Open(_, len) => *len,
        }
    }
}

struct Item {
    name: String,
    content: Content,
}

struct Published {
    paths: Vec<PathBuf>,
    _lease: File,
}

pub(super) struct Collection {
    items: Vec<Item>,
    total: u64,
    published: OnceLock<io::Result<Published>>,
}

fn filename(path: &str, title: &str) -> Option<String> {
    if title.trim().is_empty()
        || title.starts_with('.')
        || title.contains(['/', ':', '\\'])
        || title.chars().any(char::is_control)
    {
        return None;
    }
    let mut name = title.to_owned();
    // The app names its own files in full. A picture keeps the type that it was packaged with.
    if !path.starts_with("app:/")
        && exact_linux_api::photos::mime(path) != exact_linux_api::photos::mime(title)
    {
        name.push('.');
        name.push_str(&path.rsplit_once('.')?.1.to_ascii_lowercase());
    }
    (name.len() <= 255).then_some(name)
}

impl Collection {
    /// Open every file, so that a drag begins with all of them or not at all.
    pub fn read(paths: &str, names: &str, store: &Store) -> Result<Self, String> {
        let list = |encoded| decode(encoded).ok_or("a path or a name is damaged");
        let (paths, names) = (list(paths)?, list(names)?);
        if paths.is_empty() || paths.len() != names.len() {
            return Err("each file needs one name".into());
        }
        if paths.iter().filter(|p| p.starts_with("app:/")).count() > APP_FILES {
            return Err(format!("a drag carries at most {APP_FILES} app files"));
        }
        let mut items = Vec::new();
        let mut total = 0;
        for (path, title) in paths.iter().zip(&names) {
            let name = filename(path, title)
                .ok_or_else(|| format!("{path}: {title:?} cannot name a file"))?;
            let content = store.open(path).map_err(|why| format!("{path}: {why}"))?;
            total += content.len();
            if total > DRAG_BYTES {
                return Err(format!("{path}: a drag carries at most 512 MiB"));
            }
            items.push(Item { name, content });
        }
        Ok(Self {
            items,
            total,
            published: OnceLock::new(),
        })
    }

    pub fn paths(&self) -> Result<Vec<PathBuf>, String> {
        self.paths_in(&gtk4::glib::user_cache_dir().join("exact-transfers-v1"))
    }

    fn paths_in(&self, root: &Path) -> Result<Vec<PathBuf>, String> {
        self.published
            .get_or_init(|| self.stage(root))
            .as_ref()
            .map(|p| p.paths.clone())
            .map_err(|e| e.to_string())
    }

    fn stage(&self, root: &Path) -> io::Result<Published> {
        fs::DirBuilder::new()
            .recursive(true)
            .mode(0o700)
            .create(root)?;
        let info = root.symlink_metadata()?;
        if !info.is_dir()
            || info.mode() & 0o077 != 0
            || info.uid() != rustix::process::getuid().as_raw()
        {
            return Err(io::Error::other("expected a private transfer cache"));
        }
        let guard = File::open(root)?;
        guard.lock()?;
        room(root, self.total)?;
        let dir = tempfile::Builder::new()
            .prefix(&format!("drag-{}-", self.total))
            .tempdir_in(root)?;
        let lease = File::open(dir.path())?;
        lease.lock()?;
        let mut paths = Vec::new();
        for (index, item) in self.items.iter().enumerate() {
            // Independent directories also preserve equal basenames.
            let folder = dir.path().join(index.to_string());
            fs::DirBuilder::new().mode(0o700).create(&folder)?;
            let path = folder.join(&item.name);
            // A file manager gives its copy the same mode. The person can edit an app file.
            let mode = match item.content {
                Content::Bytes(_) => 0o400,
                Content::Open(..) => 0o600,
            };
            let mut file = File::options()
                .write(true)
                .create_new(true)
                .mode(mode)
                .open(&path)?;
            match &item.content {
                Content::Bytes(bytes) => file.write_all(bytes)?,
                Content::Open(source, len) => {
                    if io::copy(&mut source.take(*len), &mut file)? != *len {
                        return Err(io::Error::other("an app file became shorter during a drag"));
                    }
                }
            }
            paths.push(path);
        }
        let _ = dir.keep();
        Ok(Published {
            paths,
            _lease: lease,
        })
    }
}

// Serialize reclamation and accounting across windows and app instances.
// The per-export lock outlives the directory lock and protects active reads.
fn room(root: &Path, mut bytes: u64) -> io::Result<()> {
    let mut count = 0;
    for entry in fs::read_dir(root)? {
        let entry = entry?;
        let name = entry.file_name();
        let Some(size) = name
            .to_str()
            .and_then(|s| s.strip_prefix("drag-"))
            .and_then(|s| s.split_once('-'))
            .and_then(|(size, _)| size.parse::<u64>().ok())
        else {
            continue;
        };
        if !entry.file_type()?.is_dir() {
            continue;
        }
        let dir = File::open(entry.path())?;
        if dir
            .metadata()?
            .modified()?
            .elapsed()
            .is_ok_and(|t| t >= LIFETIME)
            && dir.try_lock().is_ok()
        {
            fs::remove_dir_all(entry.path())?;
        } else {
            bytes = bytes.saturating_add(size);
            count += 1;
        }
    }
    if count >= 128 || bytes > CACHE_BYTES {
        return Err(io::Error::other(
            "the cache of dragged files is full for the next hour",
        ));
    }
    Ok(())
}

#[cfg(test)]
#[path = "files_tests.rs"]
mod tests;
