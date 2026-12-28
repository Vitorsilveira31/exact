//! The owner-only files a Keychain store keeps beside its items: a lease directory that one
//! handle locks at a time, opened afresh by each lease so two handles in one process exclude each
//! other as two processes do, and kept readable before first unlock. Nothing here holds a secret.

use std::fs::{self, DirBuilder, File, OpenOptions};
use std::io::{self, ErrorKind};
use std::path::Path;

/// A file's device and inode, or `None` when they cannot be read.
pub fn identity(metadata: &io::Result<fs::Metadata>) -> Option<(u64, u64)> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::MetadataExt;
        metadata.as_ref().ok().map(|m| (m.dev(), m.ino()))
    }
    #[cfg(not(unix))]
    {
        metadata.as_ref().ok().map(|_| (0, 0))
    }
}

/// Asks `fcntl` to keep `file` readable before first unlock: data protection class D
/// (`NSFileProtectionNone`). A lease's files hold no secret, so before first unlock the lease
/// opens and the Keychain itself answers for the records it guards. A volume without data
/// protection classes refuses the request, which leaves nothing to keep readable.
#[cfg(unix)]
pub fn keep_readable_with(file: &File, fcntl: impl FnOnce(i32, i32, i32) -> i32) -> io::Result<()> {
    use std::os::fd::AsRawFd;
    /// `F_SETPROTECTIONCLASS` and `PROTECTION_CLASS_D` in Apple's `<sys/fcntl.h>`.
    const SET_PROTECTION_CLASS: i32 = 64;
    const CLASS_D: i32 = 4;
    if fcntl(file.as_raw_fd(), SET_PROTECTION_CLASS, CLASS_D) == 0 {
        return Ok(());
    }
    let error = io::Error::last_os_error();
    match error.raw_os_error() {
        Some(libc::ENOTSUP | libc::EINVAL | libc::ENOTTY) => Ok(()),
        _ => Err(error),
    }
}

pub fn keep_readable(file: &File) -> io::Result<()> {
    #[cfg(target_vendor = "apple")]
    // SAFETY: `fcntl` reads only its integer arguments for this command.
    return keep_readable_with(file, |fd, command, class| unsafe {
        libc::fcntl(fd, command, class)
    });
    #[cfg(not(target_vendor = "apple"))]
    {
        let _ = file;
        Ok(())
    }
}

/// Opens the directory at `path` itself, never a symbolic link standing there.
pub fn open_directory(path: &Path) -> io::Result<File> {
    let mut options = OpenOptions::new();
    options.read(true);
    #[cfg(unix)]
    std::os::unix::fs::OpenOptionsExt::custom_flags(
        &mut options,
        libc::O_DIRECTORY | libc::O_NOFOLLOW | libc::O_CLOEXEC,
    );
    options.open(path)
}

/// Opens the lease file at `path`, created owner-only, never a symbolic link.
pub fn open_lease_file(path: &Path) -> io::Result<File> {
    let mut options = OpenOptions::new();
    options.read(true).write(true).create(true).truncate(false);
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt;
        options
            .mode(0o600)
            .custom_flags(libc::O_NOFOLLOW | libc::O_CLOEXEC);
    }
    options.open(path)
}

/// Creates `path` owner-only unless it is there.
pub fn create_private(path: &Path, recursive: bool) -> io::Result<()> {
    let mut builder = DirBuilder::new();
    builder.recursive(recursive);
    #[cfg(unix)]
    std::os::unix::fs::DirBuilderExt::mode(&mut builder, 0o700);
    match builder.create(path) {
        Err(e) if e.kind() == ErrorKind::AlreadyExists => Ok(()),
        created => created,
    }
}

/// Opens the lease directory at `lease`, created owner-only with its parent and kept readable
/// before first unlock.
pub fn open_lease_directory(lease: &Path) -> io::Result<File> {
    let parent = lease.parent().unwrap_or(Path::new("."));
    create_private(parent, true)?;
    create_private(lease, false)?;
    let anchor = open_directory(lease)?;
    keep_readable(&anchor)?;
    Ok(anchor)
}
