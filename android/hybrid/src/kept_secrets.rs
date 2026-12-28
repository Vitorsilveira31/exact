//! The store behind `exact:secrets` on Android (LLP 1172.009.000 D3 to D5). Each kept name is
//! one file in the app's `noBackupFilesDir`, sealed with AES-GCM under a key that the Android
//! Keystore holds and never exports. A file restored to another device, or after the app's data
//! was cleared, therefore cannot be opened. A write takes the store's lease first, so a write
//! that names what its call saw changes nothing after another writer, in this process or
//! another. Only an app whose bytecode keeps a secret links this store (P9). An app can show a
//! failure, so no message holds a name or a value. Each starts with the code that
//! `exact-secrets` gives its cause (D1).

use std::fs::{self, File, OpenOptions, TryLockError};
use std::io::{ErrorKind, Write};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

const IO: &str = "secret EIO";
const INVALID: &str = "secret EINVAL";
/// The file a write locks, so writers in this process and others exclude each other.
const LEASE: &str = ".lease";
/// How long a write waits for another holder of the lease.
const WAIT: Duration = Duration::from_secs(2);

/// Seals and opens values with the app's Keystore key. The name is the AES-GCM associated
/// data, so a sealed value opens only as the name it was kept under.
pub(crate) trait Cipher: Send + Sync {
    fn seal(&self, name: &str, value: &[u8]) -> Result<Vec<u8>, String>;
    fn open(&self, name: &str, sealed: &[u8]) -> Result<Option<Vec<u8>>, String>;
}

/// The kept secrets of one app, in `directory`.
pub(crate) struct KeptFiles<C> {
    cipher: C,
    directory: PathBuf,
    wait: Duration,
}

impl<C: Cipher> KeptFiles<C> {
    pub(crate) fn new(cipher: C, directory: PathBuf) -> Self {
        Self {
            cipher,
            directory,
            wait: WAIT,
        }
    }

    /// The value kept as `name`, `None` when nothing is kept.
    pub(crate) fn read(&self, name: &str) -> Result<Option<String>, String> {
        let path = self.path(name)?;
        let sealed = match fs::read(&path) {
            Ok(sealed) => sealed,
            Err(e) if e.kind() == ErrorKind::NotFound => return Ok(None),
            Err(e) => return Err(format!("{IO}: read a kept secret: {e}")),
        };
        let Some(value) = self.cipher.open(name, &sealed)? else {
            return Ok(None);
        };
        String::from_utf8(value)
            .map(Some)
            .map_err(|_| format!("{IO}: read a kept secret: not UTF-8"))
    }

    /// Keep `value` as `name`, or remove it for `None`, under the lease. With `seen`, change the
    /// item only while it still holds that value: `Ok(false)` leaves another writer's.
    pub(crate) fn write(
        &self,
        name: &str,
        seen: Option<Option<&str>>,
        value: Option<&str>,
    ) -> Result<bool, String> {
        let path = self.path(name)?;
        let _lease = self.hold()?;
        if let Some(seen) = seen {
            if self.read(name)?.as_deref() != seen {
                return Ok(false);
            }
        }
        match value {
            Some(value) => {
                let sealed = self.cipher.seal(name, value.as_bytes())?;
                self.replace(&path, &sealed)?;
            }
            None => match fs::remove_file(&path) {
                Ok(()) => self.sync_directory()?,
                Err(e) if e.kind() == ErrorKind::NotFound => {}
                Err(e) => return Err(format!("{IO}: forget a kept secret: {e}")),
            },
        }
        Ok(true)
    }

    /// The file of `name`. The prefix keeps a name such as `..` from naming a directory.
    fn path(&self, name: &str) -> Result<PathBuf, String> {
        if !exact_grants::valid_name(name) {
            return Err(format!(
                "{INVALID}: a secret name is 1 to 64 of a-z, 0-9, `.`, `_` and `-`"
            ));
        }
        Ok(self.directory.join(format!("k-{name}")))
    }

    /// Write `sealed` beside `path` and rename it over, so a reader or a crash finds the old
    /// value or the new one, never part of one.
    fn replace(&self, path: &Path, sealed: &[u8]) -> Result<(), String> {
        let file_name = path
            .file_name()
            .and_then(|name| name.to_str())
            .unwrap_or("k");
        let staged = self.directory.join(format!(".staged-{file_name}"));
        let written = File::create(&staged)
            .and_then(|mut file| file.write_all(sealed).and_then(|()| file.sync_all()))
            .and_then(|()| fs::rename(&staged, path));
        if let Err(e) = written {
            let _ = fs::remove_file(&staged);
            return Err(format!("{IO}: keep a secret: {e}"));
        }
        self.sync_directory()
    }

    fn sync_directory(&self) -> Result<(), String> {
        File::open(&self.directory)
            .and_then(|dir| dir.sync_all())
            .map_err(|e| format!("{IO}: keep a secret: {e}"))
    }

    fn hold(&self) -> Result<File, String> {
        fs::create_dir_all(&self.directory)
            .map_err(|e| format!("{IO}: open the kept-secret directory: {e}"))?;
        let lease = OpenOptions::new()
            .create(true)
            .truncate(false)
            .write(true)
            .open(self.directory.join(LEASE))
            .map_err(|e| format!("{IO}: open the kept-secret lease: {e}"))?;
        let deadline = Instant::now() + self.wait;
        loop {
            match lease.try_lock() {
                Ok(()) => return Ok(lease),
                Err(TryLockError::WouldBlock) if Instant::now() < deadline => {
                    std::thread::sleep(Duration::from_millis(10));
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
}

#[cfg(exact_app_secrets)]
mod installed {
    use super::{Cipher, KeptFiles};
    use exact_core_engine::ibex_carrier::capsec_secrets::SecretStore;
    use exact_core_engine::ibex_carrier::IbexAppCarrier;
    use std::path::PathBuf;
    use std::sync::{Arc, OnceLock};

    type Seal = dyn Fn(bool, &str, &[u8]) -> Result<Option<Vec<u8>>, String> + Send + Sync;

    /// The Keystore cipher that Kotlin installs before the first window opens.
    struct Keystore(Arc<Seal>);

    impl Cipher for Keystore {
        fn seal(&self, name: &str, value: &[u8]) -> Result<Vec<u8>, String> {
            (self.0)(true, name, value)?.ok_or_else(|| "secret EIO: keystore seal failed".into())
        }

        fn open(&self, name: &str, sealed: &[u8]) -> Result<Option<Vec<u8>>, String> {
            (self.0)(false, name, sealed)
        }
    }

    // The standalone JNI entry has no AndroidApp, and the HTTP worker opens its own carrier.
    // Install only the package directory and stateless JNI callback before either carrier opens.
    static INSTALL: OnceLock<(PathBuf, Arc<Seal>)> = OnceLock::new();

    pub(crate) fn install(directory: PathBuf, seal: Arc<Seal>) {
        let _ = INSTALL.set((directory, seal));
    }

    impl SecretStore for KeptFiles<Keystore> {
        fn read(&self, name: &str) -> Result<Option<String>, String> {
            KeptFiles::read(self, name)
        }

        fn write(
            &self,
            name: &str,
            seen: Option<Option<&str>>,
            value: Option<&str>,
        ) -> Result<bool, String> {
            KeptFiles::write(self, name, seen, value)
        }
    }

    /// Back `carrier`'s `exact:secrets` with the installed store.
    pub(crate) fn keep(carrier: IbexAppCarrier) -> Result<IbexAppCarrier, String> {
        let (directory, seal) = INSTALL.get().ok_or_else(|| {
            "secret EUNAVAILABLE: the Keystore store was not installed".to_owned()
        })?;
        let files = KeptFiles::new(Keystore(seal.clone()), directory.clone());
        carrier.with_secret_store(Arc::new(files))
    }
}

#[cfg(exact_app_secrets)]
pub(crate) use installed::{install, keep};

#[cfg(test)]
#[path = "kept_secrets_tests.rs"]
mod tests;
