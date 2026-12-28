//! The Keychain credential store (LLP 1172.009 E5, E11). Every item is a generic password
//! scoped by its app and service and named by its record, readable after the device's first
//! unlock and never moved to another device. Only `errSecItemNotFound` is absent: a Keychain
//! that cannot be read before first unlock answers `UnavailableBeforeFirstUnlock`, never a
//! signed-out `None`. A write replaces the item in place, so a failed write keeps the prior
//! value. The OAuth records sit in their own service under the account's lease: a lock on a
//! directory named for the app and service in the app's one support directory, opened afresh by
//! each lease, so two handles in one process exclude each other as two processes do. A lease
//! holds only while its locked directory is the one at that path, and it checks again after its
//! permit and before it writes. No refusal names a value.

use exact_apple_keychain::{
    create_private, identity, keep_readable, open_lease_directory, open_lease_file, write_item,
};
pub use exact_apple_keychain::{
    Item, SecOps, DUPLICATE_ITEM, INTERACTION_NOT_ALLOWED, ITEM_NOT_FOUND, MISSING_ENTITLEMENT,
};
use exact_secrets::{
    check_name, wait_for_lease, CredentialLease, Flight, LeasedBackend, SecretError, TypedBackend,
    LEASE_WAIT,
};
use std::fmt;
use std::fs::{self, File, TryLockError};
use std::io::{self, ErrorKind};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Instant;

/// How many times a lease opens its directory again when it was replaced under the lock.
const REOPENS: usize = 4;
/// The empty file a held lease keeps in its directory, so the directory cannot be removed.
pub const LEASE_FILE: &str = "lease";
/// A flight's lock file prefix/suffix under the lease root, `.<app>.<service>.flight-<name>~`:
/// kept outside the lease directory so moving the lease directory never splits a held flight.
pub const FLIGHT_FILE: [&str; 2] = [".flight-", "~"];
/// The record that confirms the credential service is readable after first unlock.
pub const LEASE_MARK: &str = "lease.mark";

/// The lease directory for `app_id`'s `service`: the namespace names it, so two handles on one
/// namespace under one root lock one directory.
pub fn lease_directory(app_id: &str, service: &str) -> String {
    format!(".{app_id}.{service}.lease")
}

/// The flight lock filename for `app_id`'s `service` and `name`.
pub fn flight_file(app_id: &str, service: &str, name: &str) -> String {
    let [prefix, suffix] = FLIGHT_FILE;
    format!(".{app_id}.{service}{prefix}{name}{suffix}")
}

/// What a failed Security call means for record `name`. The message names the operation, the
/// record and the status, never a value.
pub fn refusal(status: i32, op: &str, name: &str) -> SecretError {
    let message = format!("keychain {op} {name}: OSStatus {status}");
    match status {
        INTERACTION_NOT_ALLOWED => SecretError::UnavailableBeforeFirstUnlock(message),
        MISSING_ENTITLEMENT => SecretError::Unavailable(message),
        _ => SecretError::Io(message),
    }
}

/// A read's answer: the value, `None` only for `errSecItemNotFound`, else its refusal.
pub fn read_answer(
    copied: Result<Vec<u8>, i32>,
    name: &str,
) -> Result<Option<String>, SecretError> {
    match copied {
        Ok(bytes) => String::from_utf8(bytes)
            .map(Some)
            .map_err(|_| SecretError::InvalidData(format!("keychain read {name}: not UTF-8"))),
        Err(ITEM_NOT_FOUND) => Ok(None),
        Err(status) => Err(refusal(status, "read", name)),
    }
}

fn write(ops: &impl SecOps, item: Item, value: Option<&str>) -> Result<(), SecretError> {
    write_checked(ops, item, value, || Ok(()))
}

fn write_checked(
    ops: &impl SecOps,
    item: Item,
    value: Option<&str>,
    check: impl Fn() -> Result<(), SecretError>,
) -> Result<(), SecretError> {
    write_item(ops, item, value, check, |status, op| {
        refusal(status, op, item.account)
    })
}

/// The Keychain store for one app and service.
pub struct KeychainBackend<S> {
    ops: S,
    app_id: String,
    service_name: String,
    service: String,
    credentials: String,
    lease: PathBuf,
    marked: AtomicBool,
}

impl<S> fmt::Debug for KeychainBackend<S> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("KeychainBackend")
            .field("service", &self.service)
            .finish_non_exhaustive()
    }
}

impl<S: SecOps> KeychainBackend<S> {
    /// The store for `app_id`'s `service` over `ops`, leased in the app's one support directory,
    /// `Library/Application Support/<app_id>` under `HOME` (the app's container on iOS). No caller
    /// names the directory, so every handle on one app and service locks the same one.
    pub fn for_app(ops: S, app_id: &str, service: &str) -> Result<Self, SecretError> {
        let home = std::env::var_os("HOME")
            .filter(|home| Path::new(home).is_absolute())
            .ok_or_else(|| SecretError::Unavailable("no home directory to lease in".into()))?;
        let root = Path::new(&home).join("Library/Application Support");
        Self::in_directory(ops, app_id, service, &root.join(app_id))
    }

    /// The store for `app_id`'s `service` over `ops`, leased under `directory` instead of the
    /// app's support directory: for a test, or a tool that keeps its own root. Handles that
    /// must exclude each other share the directory; the lease is named for the app and service,
    /// so apps and services under one directory never contend.
    pub fn in_directory(
        ops: S,
        app_id: &str,
        service: &str,
        directory: &Path,
    ) -> Result<Self, SecretError> {
        check_name(service)?;
        if app_id.is_empty() || app_id.starts_with('.') || app_id.contains(['/', '\0']) {
            return Err(SecretError::InvalidName(
                "name the app by its bundle identifier".into(),
            ));
        }
        let lease = directory.join(lease_directory(app_id, service));
        let full_service = format!("{app_id}/{service}");
        Ok(Self {
            ops,
            app_id: app_id.to_owned(),
            service_name: service.to_owned(),
            credentials: format!("{full_service}/credentials"),
            lease,
            service: full_service,
            marked: AtomicBool::new(false),
        })
    }

    /// The directory a lease locks.
    pub fn lease_path(&self) -> &Path {
        &self.lease
    }

    /// The flight lock file path for `name`, beside the lease directory so moving the lease
    /// directory never splits a held flight.
    pub fn flight_path(&self, name: &str) -> PathBuf {
        let parent = self.lease.parent().unwrap_or(Path::new("."));
        parent.join(flight_file(&self.app_id, &self.service_name, name))
    }

    fn hold(&self, deadline: Instant) -> Result<KeychainLease<'_, S>, SecretError> {
        for _ in 0..REOPENS {
            let anchor = self.open_lease()?;
            wait_for_lease(deadline, || match anchor.try_lock() {
                Ok(()) => Ok(Some(())),
                Err(TryLockError::WouldBlock) => Ok(None),
                Err(TryLockError::Error(e)) => {
                    Err(SecretError::Io(format!("lock the credential lease: {e}")))
                }
            })?;
            // A directory moved between the open and the lock is no longer the namespace's
            // lease, so its lock excludes no one: open the path again.
            let locked = identity(&anchor.metadata());
            if locked.is_none() || locked != identity(&fs::symlink_metadata(&self.lease)) {
                continue;
            }
            // While the file is in it the directory cannot be removed, only moved, which the
            // lease sees. Unlinking or replacing the file frees nothing: the directory is locked.
            open_lease_file(&self.lease.join(LEASE_FILE))
                .and_then(|file| keep_readable(&file))
                .map_err(|e| self.refused(e, "keep the credential lease file"))?;
            self.mark()
                .map_err(|status| refusal(status, "check", LEASE_MARK))?;
            return Ok(KeychainLease {
                store: self,
                _anchor: anchor,
                identity: locked,
            });
        }
        Err(SecretError::Io(
            "the credential lease directory keeps being replaced; leave the app's support directory to the app".into(),
        ))
    }

    /// The lease directory, created owner-only and kept readable before first unlock.
    fn open_lease(&self) -> Result<File, SecretError> {
        open_lease_directory(&self.lease).map_err(|e| self.refused(e, "open the credential lease"))
    }

    // An empty Keychain reads as missing even before first unlock. Probing a denied
    // directory can therefore leave a lease mark on an unlocked device.
    fn refused(&self, error: io::Error, what: &str) -> SecretError {
        let message = format!("{what}: {error}");
        if error.kind() == ErrorKind::PermissionDenied
            && self.probe() == Err(INTERACTION_NOT_ALLOWED)
        {
            return SecretError::UnavailableBeforeFirstUnlock(message);
        }
        SecretError::Io(message)
    }

    fn probe(&self) -> Result<(), i32> {
        exact_apple_keychain::unlocked(
            &self.ops,
            Item {
                service: &self.credentials,
                account: LEASE_MARK,
            },
        )
    }

    /// After first unlock the service stays readable until the next boot.
    fn mark(&self) -> Result<(), i32> {
        if !self.marked.load(Ordering::Relaxed) {
            self.probe()?;
            self.marked.store(true, Ordering::Relaxed);
        }
        Ok(())
    }

    fn item<'a>(service: &'a str, name: &'a str) -> Result<Item<'a>, SecretError> {
        check_name(name)?;
        Ok(Item {
            service,
            account: name,
        })
    }
}

impl<S: SecOps> TypedBackend for KeychainBackend<S> {
    fn read_typed(&self, name: &str) -> Result<Option<String>, SecretError> {
        let item = Self::item(&self.service, name)?;
        read_answer(self.ops.copy(item), name)
    }

    fn write_typed(&self, name: &str, value: Option<&str>) -> Result<(), SecretError> {
        write(&self.ops, Self::item(&self.service, name)?, value)
    }
}

impl<S: SecOps> LeasedBackend for KeychainBackend<S> {
    fn lease(&self) -> Result<impl CredentialLease + '_, SecretError> {
        self.hold(Instant::now() + LEASE_WAIT)
    }

    fn try_lease(&self) -> Result<impl CredentialLease + '_, SecretError> {
        self.hold(Instant::now())
    }

    /// An exclusive lock on the flight's own file beside the namespace's lease directory, taken
    /// once and inode-verified: the platform lets it go with the file, or with its process. Because
    /// the flight file sits beside the lease directory rather than inside it, moving the lease
    /// directory never splits a held flight, and neither lock waits for the other.
    fn try_flight(&self, name: &str) -> Result<Flight, SecretError> {
        check_name(name)?;
        let parent = self.lease.parent().unwrap_or(Path::new("."));
        let path = self.flight_path(name);
        for _ in 0..REOPENS {
            create_private(parent, true)
                .map_err(|e| self.refused(e, "open the credential flight directory"))?;
            let file = open_lease_file(&path)
                .and_then(|file| keep_readable(&file).map(|()| file))
                .map_err(|e| self.refused(e, "open the credential flight"))?;
            match file.try_lock() {
                Ok(()) => {}
                Err(TryLockError::WouldBlock) => return Err(SecretError::Busy),
                Err(TryLockError::Error(e)) => {
                    return Err(SecretError::Io(format!("lock the credential flight: {e}")));
                }
            }
            let locked = identity(&file.metadata());
            if locked.is_some() && locked == identity(&fs::symlink_metadata(&path)) {
                return Ok(Flight::new(file));
            }
        }
        Err(SecretError::Io(
            "the credential flight file keeps being replaced; leave the app's support directory to the app".into(),
        ))
    }
}

/// The account's lease: the lock on a freshly opened lease directory, released when it drops.
struct KeychainLease<'a, S> {
    store: &'a KeychainBackend<S>,
    _anchor: File,
    identity: Option<(u64, u64)>,
}

impl<S: SecOps> KeychainLease<'_, S> {
    /// Whether the locked directory is still the lease at the namespace's path. Once it was
    /// moved, another handle can lock the directory now there, so this lease acts no more.
    fn held(&self) -> Result<(), SecretError> {
        if identity(&fs::symlink_metadata(&self.store.lease)) != self.identity {
            return Err(SecretError::Io(
                "the credential lease directory was replaced while held; take the lease again"
                    .into(),
            ));
        }
        Ok(())
    }

    /// The record `name` in the account's service, while the lease holds.
    fn item<'n>(&'n self, name: &'n str) -> Result<Item<'n>, SecretError> {
        let item = KeychainBackend::<S>::item(&self.store.credentials, name)?;
        self.held()?;
        Ok(item)
    }
}

impl<S: SecOps> CredentialLease for KeychainLease<'_, S> {
    fn read_credential(&self, name: &str) -> Result<Option<String>, SecretError> {
        read_answer(self.store.ops.copy(self.item(name)?), name)
    }

    fn write_credential(&self, name: &str, value: Option<&str>) -> Result<(), SecretError> {
        let item = self.item(name)?;
        write_checked(&self.store.ops, item, value, || self.held())
    }

    /// The Keychain stages nothing, so the permit is asked just before the write; a refusal
    /// leaves the item as it was. The lease is checked again after the permit and before every
    /// Keychain mutation step (including `add` and duplicate-add retry).
    fn write_credential_if(
        &self,
        name: &str,
        value: Option<&str>,
        permit: &mut dyn FnMut() -> bool,
    ) -> Result<bool, SecretError> {
        let item = self.item(name)?;
        if !permit() {
            return Ok(false);
        }
        write_checked(&self.store.ops, item, value, || self.held()).map(|()| true)
    }

    /// A Security call that succeeded is already durable.
    fn confirm_durability(&self) -> Result<(), SecretError> {
        Ok(())
    }
}
