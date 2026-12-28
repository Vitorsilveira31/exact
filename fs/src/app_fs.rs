//! Host-selected data, cache, and temporary directories pinned by OS directory handles.

#[cfg(unix)]
#[path = "app_fs_unix.rs"]
mod implementation;
#[cfg(windows)]
#[path = "app_fs_windows.rs"]
mod implementation;
#[cfg(any(unix, windows))]
pub use implementation::*;
#[cfg(any(unix, windows))]
pub(crate) use implementation::{atomic_native, document, document_file};

#[cfg(unix)]
pub(crate) use implementation::{
    create_below, remove_native, run_below, with_cstr_bytes, Below, BelowParts, RootFd,
};

#[cfg(any(unix, windows))]
use crate::FsError;

/// The folder of an app, for a file that `name` names as `app:/data/<path>`, by its exact path.
#[cfg(any(unix, windows))]
fn data_folder(folder: &std::path::Path, name: &str) -> Result<AppDirectories, FsError> {
    let mut parts = name.strip_prefix("app:/data/").unwrap_or("").split('/');
    if parts.any(|part| matches!(part, "" | "." | "..") || part.contains(['\\', '%'])) {
        return Err(FsError::InvalidArgument(
            "name the file by its exact path below app:/data/, without `..`, `%` or `\\`.".into(),
        ));
    }
    // The system can keep the app's folder behind a link. Below it, this opens each folder
    // from the one before it, and no link, device or stream.
    let canonical = folder.canonicalize();
    let folder = canonical.map_err(|e| FsError::from_io("the app's folder", e))?;
    AppDirectories::snapshot(&folder, &folder, &folder)
}

/// Open the regular file that `app:/data/<path>` names below `folder`.
#[cfg(any(unix, windows))]
pub fn open_data_file(folder: &std::path::Path, name: &str) -> Result<std::fs::File, FsError> {
    open_granted_file(folder, "fs.read app:/data", name)
}

/// As [`open_data_file`], for a file that the `fs.read` lines of `grants` cover.
#[cfg(any(unix, windows))]
pub fn open_granted_file(
    folder: &std::path::Path,
    grants: &str,
    name: &str,
) -> Result<std::fs::File, FsError> {
    let grants = exact_grants::GrantSet::parse(grants).map_err(FsError::failed)?;
    data_folder(folder, name)?.open_file(&grants, name)
}

/// Start the file that will replace the one `app:/data/<path>` names below `folder`. This makes
/// the folders above it, because app.ts cannot.
#[cfg(any(unix, windows))]
pub fn stage_data_file(folder: &std::path::Path, name: &str) -> Result<Staged, FsError> {
    let grant = exact_grants::GrantSet::parse("fs.write app:/data").map_err(FsError::failed)?;
    std::fs::create_dir_all(folder).map_err(|e| FsError::from_io("the app's folder", e))?;
    let app = data_folder(folder, name)?;
    if let Some((parent, _)) = name.rsplit_once('/') {
        app.run(&grant, None, crate::FsOp::Mkdir, parent, None, None)?;
    }
    app.stage(&grant, name)
}

#[cfg(not(any(unix, windows)))]
mod implementation {
    use crate::fs::{FsOp, FsResult};
    use crate::fs_more::LockTable;
    use crate::FsError;
    use exact_grants::GrantSet;
    use std::path::{Path, PathBuf};

    fn unsupported() -> FsError {
        FsError::Unavailable("app filesystem requires native directory capabilities".into())
    }

    #[derive(Clone, Debug)]
    pub struct AppDirectories;

    impl AppDirectories {
        pub fn new(
            _data: impl AsRef<Path>,
            _cache: impl AsRef<Path>,
            _tmp: impl AsRef<Path>,
        ) -> Result<Self, FsError> {
            Err(unsupported())
        }

        pub fn snapshot(
            _data: impl AsRef<Path>,
            _cache: impl AsRef<Path>,
            _tmp: impl AsRef<Path>,
        ) -> Result<Self, FsError> {
            Err(unsupported())
        }

        pub(crate) fn run(
            &self,
            _grants: &GrantSet,
            _locks: Option<&LockTable>,
            _op: FsOp,
            _path: &str,
            _destination: Option<&str>,
            _data: Option<&[u8]>,
        ) -> Result<FsResult, FsError> {
            Err(unsupported())
        }

        pub(crate) fn copy_in<G>(
            &self,
            _grants: &GrantSet,
            _destination: &str,
            _source: impl FnOnce() -> Result<(std::fs::File, G), FsError>,
        ) -> Result<FsResult, FsError> {
            Err(unsupported())
        }

        pub fn prepare_atomic(
            &self,
            _grants: &GrantSet,
            _path: &str,
        ) -> Result<AtomicTarget, FsError> {
            Err(unsupported())
        }

        pub fn open_file(&self, _grants: &GrantSet, _path: &str) -> Result<std::fs::File, FsError> {
            Err(unsupported())
        }

        pub fn read_capped(
            &self,
            _grants: &GrantSet,
            _path: &str,
            _cap: u64,
        ) -> Result<Vec<u8>, FsError> {
            Err(unsupported())
        }

        pub fn read_bounded(
            &self,
            _grants: &GrantSet,
            _path: &str,
            _cap: u64,
            _canceled: &dyn Fn() -> bool,
        ) -> Result<Vec<u8>, FsError> {
            Err(unsupported())
        }

        pub fn stage(&self, _grants: &GrantSet, _path: &str) -> Result<Staged, FsError> {
            Err(unsupported())
        }

        pub fn publish_file(
            &self,
            _grants: &GrantSet,
            _path: &str,
            _source: &Path,
        ) -> Result<bool, FsError> {
            Err(unsupported())
        }
    }

    pub(crate) fn document(
        _root: &std::fs::File,
        _path: &str,
        _op: FsOp,
        _data: Option<&[u8]>,
    ) -> std::io::Result<FsResult> {
        Err(std::io::Error::new(
            std::io::ErrorKind::Unsupported,
            "document filesystem unsupported",
        ))
    }

    pub(crate) fn document_file(
        _root: &std::fs::File,
        _path: &str,
    ) -> std::io::Result<std::fs::File> {
        Err(std::io::Error::new(
            std::io::ErrorKind::Unsupported,
            "document filesystem unsupported",
        ))
    }

    pub struct Staged;
    impl Staged {
        pub fn write_all(&mut self, _bytes: &[u8]) -> Result<(), FsError> {
            Err(unsupported())
        }
        pub fn publish_if(
            self,
            _admit: impl FnOnce() -> Result<(), FsError>,
        ) -> Result<(), FsError> {
            Err(unsupported())
        }
        pub fn publish(self) -> Result<(), FsError> {
            Err(unsupported())
        }
    }

    pub struct AtomicTarget;
    impl AtomicTarget {
        pub fn write(self, _data: &[u8]) -> Result<(), FsError> {
            Err(unsupported())
        }
        pub fn extended(self, _extension: &str) -> Self {
            self
        }
    }

    pub fn resolve_sqlite(
        _grants: &GrantSet,
        _directories: Option<&AppDirectories>,
        _path: &str,
    ) -> Result<PathBuf, FsError> {
        Err(unsupported())
    }

    pub(crate) fn atomic_native(_path: &Path, _data: &[u8]) -> Result<FsResult, FsError> {
        Err(unsupported())
    }
}

#[cfg(not(any(unix, windows)))]
pub use implementation::*;
#[cfg(not(any(unix, windows)))]
pub(crate) use implementation::{atomic_native, document, document_file};
