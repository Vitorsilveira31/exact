//! The store behind `exact:secrets` on Apple (LLP 1172.009.000 D3 to D5). Each kept name is a
//! generic password in the app's `exact.secrets` service, readable after the device's first
//! unlock and never moved to another device. A write takes the store's lease first, so a write
//! that names what its call saw changes nothing after another writer, in this process or another.
//! A locked Keychain can report a kept item absent, so the store answers `None` or removes an item
//! only once the Keychain has shown that it is unlocked. An app can show a failure, so no message
//! holds a name or a value. Each starts with the code that `exact-secrets` gives its cause (D1),
//! which this crate restates because an app without sign-in cannot link that one (P9).

use crate::guard::{Guard, Guarded, Protection, Unlock};
use crate::{
    identity, keep_readable, open_lease_directory, open_lease_file, unlocked, write_item, Item,
    SecOps, Unlocks, AUTH_FAILED, INTERACTION_NOT_ALLOWED, ITEM_NOT_FOUND, MISSING_ENTITLEMENT,
    USER_CANCELED,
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
const PRESENCE: &str = "secret EPRESENCE";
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
    unlocks: Unlocks,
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

/// What a failed Security call on a protected item means. The context that `authenticate` left
/// does not satisfy the item's access control, as after a change of enrolled biometry, or it
/// was cancelled, so the operation needs a new unlock.
fn guarded_refusal(status: i32, op: &str) -> String {
    match status {
        AUTH_FAILED | USER_CANCELED | INTERACTION_NOT_ALLOWED => {
            format!("{PRESENCE}: keychain {op}: the unlock does not satisfy the item's policy (OSStatus {status})")
        }
        _ => refusal(status, op),
    }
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
            unlocks: Unlocks::default(),
        })
    }

    /// The store, taking the unlocks of protected names from `unlocks`.
    pub fn with_unlocks(mut self, unlocks: Unlocks) -> Self {
        self.unlocks = unlocks;
        self
    }

    /// Keep `name` behind the presence policy of the words after it in its `secret.keep` line.
    /// No words leave it a plain secret. A refusal names the word this store cannot apply.
    pub fn protect(&self, name: &str, words: &str) -> Result<(), String> {
        check_name(name)?;
        let Some(protection) =
            Protection::from_words(words).map_err(|why| format!("{INVALID}: {why}"))?
        else {
            return Ok(());
        };
        self.unlocks.declare(name, protection);
        Ok(())
    }

    /// The protection of `name`, when its grant asks for a presence policy.
    pub fn protection(&self, name: &str) -> Option<Protection> {
        self.unlocks.policy(name)
    }

    /// The value kept as `name`, `None` when nothing is kept. A protected name takes the
    /// unlock that `authenticate` left for it.
    pub fn read(&self, name: &str) -> Result<Option<String>, String> {
        check_name(name)?;
        let Some(protection) = self.protection(name) else {
            return self.read_in(&self.ops, self.item(&self.service, name), refusal);
        };
        let unlock = self.unlock(name)?;
        let service = self.guarded_service(protection);
        let guarded = self.guarded(protection, &unlock);
        self.read_in(&guarded, self.item(&service, name), guarded_refusal)
    }

    /// Keep `value` as `name`, or remove it for `None`, under the lease. With `seen`, change the
    /// item only while it still holds that value: `Ok(false)` leaves another writer's. A
    /// protected name takes the unlock that `authenticate` left for it, for the whole write.
    pub fn write(
        &self,
        name: &str,
        seen: Option<Option<&str>>,
        value: Option<&str>,
    ) -> Result<bool, String> {
        check_name(name)?;
        let Some(protection) = self.protection(name) else {
            let item = self.item(&self.service, name);
            return self.write_in(&self.ops, item, seen, value, refusal);
        };
        let unlock = self.unlock(name)?;
        let service = self.guarded_service(protection);
        let guarded = self.guarded(protection, &unlock);
        self.write_in(
            &guarded,
            self.item(&service, name),
            seen,
            value,
            guarded_refusal,
        )
    }

    fn read_in(
        &self,
        ops: &impl SecOps,
        item: Item,
        refuse: fn(i32, &str) -> String,
    ) -> Result<Option<String>, String> {
        let copied = match ops.copy(item) {
            // The device can be unlocked after this answer, so only a later one means absent.
            Err(ITEM_NOT_FOUND) => {
                self.unlocked().map_err(|status| refusal(status, "read"))?;
                ops.copy(item)
            }
            copied => copied,
        };
        match copied {
            Ok(bytes) => String::from_utf8(bytes)
                .map(Some)
                .map_err(|_| format!("{IO}: keychain read: not UTF-8")),
            Err(ITEM_NOT_FOUND) => Ok(None),
            Err(status) => Err(refuse(status, "read")),
        }
    }

    fn write_in(
        &self,
        ops: &impl SecOps,
        item: Item,
        seen: Option<Option<&str>>,
        value: Option<&str>,
        refuse: fn(i32, &str) -> String,
    ) -> Result<bool, String> {
        let lease = self.hold()?;
        if let Some(seen) = seen {
            if self.read_in(ops, item, refuse)?.as_deref() != seen {
                return Ok(false);
            }
        }
        if value.is_none() {
            // A removal of an absent item succeeds, so a locked Keychain must not report one.
            self.unlocked()
                .map_err(|status| refusal(status, "forget"))?;
        }
        let held = || lease.held(&self.lease);
        write_item(ops, item, value, held, refuse).map(|()| true)
    }

    fn item<'a>(&self, service: &'a str, name: &'a str) -> Item<'a> {
        Item {
            service,
            account: name,
        }
    }

    /// The unlock for `name`, or the refusal of an operation that has none.
    fn unlock(&self, name: &str) -> Result<Unlock, String> {
        self.unlocks.take(name).ok_or_else(|| {
            format!(
                "{PRESENCE}: call `authenticate` with `secret` set to this name. Run the operation \
                 from its `then` action when the status is `authenticated`."
            )
        })
    }

    /// The service of the items under `protection`.
    fn guarded_service(&self, protection: Protection) -> String {
        format!("{}.{}", self.service, protection.service_suffix())
    }

    fn guarded<'a>(&'a self, protection: Protection, unlock: &'a Unlock) -> Guarded<'a, S> {
        Guarded {
            ops: &self.ops,
            guard: Guard { protection, unlock },
        }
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

fn check_name(name: &str) -> Result<(), String> {
    if !exact_grants::valid_name(name) {
        return Err(format!(
            "{INVALID}: a secret name is 1 to 64 of a-z, 0-9, `.`, `_` and `-`"
        ));
    }
    Ok(())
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
