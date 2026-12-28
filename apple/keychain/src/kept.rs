//! The store behind `exact:secrets` on Apple (LLP 1172.009.000 D3 to D5). Each kept name is a
//! generic password in the app's `exact.secrets` service, readable after the device's first
//! unlock and never moved to another device. A write takes the store's lease first, so a write
//! that names what its call saw changes nothing after another writer, in this process or another.
//! A locked Keychain can report a kept item absent, so the store answers `None` or removes an item
//! only once the Keychain has shown that it is unlocked. An app can show a failure, so no message
//! holds a name or a value. Each starts with the code that `exact-secrets` gives its cause (D1),
//! which this crate restates because an app without sign-in cannot link that one (P9).

use crate::{
    identity, keep_readable, open_lease_directory, open_lease_file, unlocked, write_item, Item,
    SecOps, INTERACTION_NOT_ALLOWED, ITEM_NOT_FOUND, MISSING_ENTITLEMENT,
};
use std::fmt;
use std::fs::{self, File, TryLockError};
use std::io::{self, ErrorKind};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

/// The Keychain service of the kept names, under the app's bundle identifier.
const SERVICE: &str = "exact.secrets";
/// An item in a service of its own that holds nothing. Reading or adding it shows whether the
/// Keychain is unlocked.
const MARK: &str = "lease.mark";
/// The empty file a held lease keeps in its directory, so the directory cannot be removed.
const LEASE_FILE: &str = "lease";
const LOCKED: &str = "secret EUNAVAILABLE_LOCKED";
const UNAVAILABLE: &str = "secret EUNAVAILABLE";
const IO: &str = "secret EIO";
const INVALID: &str = "secret EINVAL";
/// How long a write waits for another holder of the lease.
const WAIT: Duration = Duration::from_secs(2);
/// How many times a lease opens its directory again when it was replaced under the lock.
const REOPENS: usize = 4;

/// The kept secrets of one app.
pub struct KeptStore<S> {
    ops: S,
    service: String,
    marks: String,
    lease: PathBuf,
    wait: Duration,
}

impl<S> fmt::Debug for KeptStore<S> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("KeptStore")
            .field("service", &self.service)
            .finish_non_exhaustive()
    }
}

/// What a failed Security call means. Before first unlock the Keychain is locked, and a process
/// without the Keychain entitlement may not use it.
fn refusal(status: i32, op: &str) -> String {
    let code = match status {
        INTERACTION_NOT_ALLOWED => LOCKED,
        MISSING_ENTITLEMENT => UNAVAILABLE,
        _ => IO,
    };
    format!("{code}: keychain {op}: OSStatus {status}")
}

impl<S: SecOps> KeptStore<S> {
    /// The store for `app_id` over `ops`, leased in the app's one support directory,
    /// `Library/Application Support/<app_id>` under `HOME` (the app's container on iOS).
    pub fn for_app(ops: S, app_id: &str) -> Result<Self, String> {
        let home = std::env::var_os("HOME")
            .filter(|home| Path::new(home).is_absolute())
            .ok_or_else(|| format!("{UNAVAILABLE}: no home directory to lease kept secrets in"))?;
        let root = Path::new(&home).join("Library/Application Support");
        Self::in_directory(ops, app_id, &root.join(app_id))
    }

    /// The store for `app_id` over `ops`, leased under `directory`: for a test, or a tool that
    /// keeps its own root. Handles that must exclude each other share the directory.
    pub fn in_directory(ops: S, app_id: &str, directory: &Path) -> Result<Self, String> {
        if app_id.is_empty() || app_id.starts_with('.') || app_id.contains(['/', '\0']) {
            return Err(format!("{INVALID}: name the app by its bundle identifier"));
        }
        let service = format!("{app_id}/{SERVICE}");
        Ok(Self {
            ops,
            marks: format!("{service}/lease"),
            service,
            lease: directory.join(format!(".{app_id}.{SERVICE}.kept.lease")),
            wait: WAIT,
        })
    }

    /// The value kept as `name`, `None` when nothing is kept.
    pub fn read(&self, name: &str) -> Result<Option<String>, String> {
        let item = self.item(name)?;
        let copied = match self.ops.copy(item) {
            // The device can be unlocked after this answer, so only a later one means absent.
            Err(ITEM_NOT_FOUND) => self.unlocked().and_then(|()| self.ops.copy(item)),
            copied => copied,
        };
        match copied {
            Ok(bytes) => String::from_utf8(bytes)
                .map(Some)
                .map_err(|_| format!("{IO}: keychain read: not UTF-8")),
            Err(ITEM_NOT_FOUND) => Ok(None),
            Err(status) => Err(refusal(status, "read")),
        }
    }

    /// Keep `value` as `name`, or remove it for `None`, under the lease. With `seen`, change the
    /// item only while it still holds that value: `Ok(false)` leaves another writer's.
    pub fn write(
        &self,
        name: &str,
        seen: Option<Option<&str>>,
        value: Option<&str>,
    ) -> Result<bool, String> {
        let item = self.item(name)?;
        let lease = self.hold()?;
        if let Some(seen) = seen {
            if self.read(name)?.as_deref() != seen {
                return Ok(false);
            }
        }
        if value.is_none() {
            // A removal of an absent item succeeds, so a locked Keychain must not report one.
            self.unlocked()
                .map_err(|status| refusal(status, "forget"))?;
        }
        let held = || lease.held(&self.lease);
        write_item(&self.ops, item, value, held, refusal).map(|()| true)
    }

    fn item<'a>(&'a self, name: &'a str) -> Result<Item<'a>, String> {
        if !exact_grants::valid_name(name) {
            return Err(format!(
                "{INVALID}: a secret name is 1 to 64 of a-z, 0-9, `.`, `_` and `-`"
            ));
        }
        Ok(Item {
            service: &self.service,
            account: name,
        })
    }

    fn mark_item(&self) -> Item<'_> {
        Item {
            service: &self.marks,
            account: MARK,
        }
    }

    fn unlocked(&self) -> Result<(), i32> {
        unlocked(&self.ops, self.mark_item())
    }

    /// What a refusal of the lease's files means: before first unlock when data protection
    /// refused them and the Keychain is locked; an ordinary failure otherwise.
    fn refused(&self, error: io::Error, what: &str) -> String {
        match error.kind() {
            ErrorKind::PermissionDenied if self.unlocked() == Err(INTERACTION_NOT_ALLOWED) => {
                format!("{LOCKED}: {what}: {error}")
            }
            _ => format!("{IO}: {what}: {error}"),
        }
    }

    fn hold(&self) -> Result<Lease, String> {
        let deadline = Instant::now() + self.wait;
        for _ in 0..REOPENS {
            let anchor = open_lease_directory(&self.lease)
                .map_err(|e| self.refused(e, "open the kept-secret lease"))?;
            wait(&anchor, deadline)?;
            // A directory moved between the open and the lock is no longer the store's lease, so
            // its lock excludes no one: open the path again.
            let locked = identity(&anchor.metadata());
            if locked.is_none() || locked != identity(&fs::symlink_metadata(&self.lease)) {
                continue;
            }
            open_lease_file(&self.lease.join(LEASE_FILE))
                .and_then(|file| keep_readable(&file))
                .map_err(|e| self.refused(e, "keep the kept-secret lease file"))?;
            return Ok(Lease {
                _anchor: anchor,
                identity: locked,
            });
        }
        Err(format!("{IO}: the kept-secret lease directory keeps being replaced; leave the app's support directory to the app"))
    }
}

/// Locks `anchor`, retrying until `deadline` while another handle holds it.
fn wait(anchor: &File, deadline: Instant) -> Result<(), String> {
    loop {
        match anchor.try_lock() {
            Ok(()) => return Ok(()),
            Err(TryLockError::WouldBlock) if Instant::now() < deadline => {
                let remaining = deadline.saturating_duration_since(Instant::now());
                std::thread::sleep(remaining.min(Duration::from_millis(10)));
            }
            Err(TryLockError::WouldBlock) => {
                return Err("secret EBUSY: another writer holds the kept-secret lease".into());
            }
            Err(TryLockError::Error(e)) => {
                return Err(format!("{IO}: lock the kept-secret lease: {e}"));
            }
        }
    }
}

/// The store's lease: the lock on a freshly opened lease directory, released when it drops.
struct Lease {
    _anchor: File,
    identity: Option<(u64, u64)>,
}

impl Lease {
    /// Whether the locked directory is still the lease at `path`. Once it was moved, another
    /// handle can lock the directory now there, so this lease acts no more.
    fn held(&self, path: &Path) -> Result<(), String> {
        if identity(&fs::symlink_metadata(path)) != self.identity {
            return Err(format!(
                "{IO}: the kept-secret lease directory was replaced while held"
            ));
        }
        Ok(())
    }
}

#[cfg(test)]
#[path = "kept_tests.rs"]
mod tests;
