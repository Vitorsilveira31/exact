//! A protected item carries a `SecAccessControl` built from its policy (LLP 1172.009.000 D4).
//! Each operation supplies the `LAContext` evaluated for that name with interaction disabled.
//! A missing or rejected unlock returns `PresenceRequired` without opening a prompt.

use crate::{Item, SecOps};
use std::ffi::c_void;
use std::fmt;

/// `SecAccessControlCreateFlags` for each policy.
const USER_PRESENCE: u64 = 1 << 0;
const BIOMETRY_ANY: u64 = 1 << 1;
const BIOMETRY_CURRENT_SET: u64 = 1 << 3;
const DEVICE_PASSCODE: u64 = 1 << 4;

/// When a protected item can be read, besides its policy.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Accessible {
    /// After the device's first unlock, on this device only: the store's default.
    AfterFirstUnlock,
    /// While the device is unlocked, on this device only.
    WhenUnlocked,
    /// While a passcode is set, on this device only. Removing the passcode deletes the item.
    WhenPasscodeSet,
}

/// The protection a `secret.keep` line asks for.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Protection {
    /// The `SecAccessControlCreateFlags` of the policy.
    pub flags: u64,
    pub accessible: Accessible,
}

impl Protection {
    /// The protection of the words after a `secret.keep` name, `None` for a plain secret, or
    /// why this store cannot apply them.
    pub fn from_words(words: &str) -> Result<Option<Self>, String> {
        let words: Vec<&str> = words.split_whitespace().collect();
        exact_grants::presence_words(&words)?
            .map(Self::from_presence)
            .transpose()
    }

    pub(crate) fn from_presence(presence: exact_grants::Presence) -> Result<Self, String> {
        if let Some(word) = exact_grants::apple_unapplied(&presence) {
            return Err(format!("the Apple Keychain store cannot apply `{word}`"));
        }
        let flags = match presence.policy {
            exact_grants::Policy::UserPresence => USER_PRESENCE,
            exact_grants::Policy::BiometryAny => BIOMETRY_ANY,
            exact_grants::Policy::BiometryCurrentSet => BIOMETRY_CURRENT_SET,
            exact_grants::Policy::DeviceCredential => DEVICE_PASSCODE,
        };
        let accessible = if presence.has("apple.accessible=whenUnlockedThisDeviceOnly") {
            Accessible::WhenUnlocked
        } else if presence.has("apple.accessible=whenPasscodeSetThisDeviceOnly") {
            Accessible::WhenPasscodeSet
        } else {
            Accessible::AfterFirstUnlock
        };
        Ok(Self { flags, accessible })
    }

    /// The part of the Keychain service that names this protection. An item made under one
    /// protection is never read or replaced under another, so a changed policy starts the
    /// name empty instead of keeping the value under the weaker one.
    pub(crate) fn service_suffix(&self) -> String {
        let accessible = match self.accessible {
            Accessible::AfterFirstUnlock => "",
            Accessible::WhenUnlocked => ".unlocked",
            Accessible::WhenPasscodeSet => ".passcode",
        };
        format!("presence.{}{accessible}", self.flags)
    }
}

/// One unlock that `authenticate` left for a name: a retained, evaluated `LAContext` that
/// allows no interaction. It serves one operation of the store and ends when it drops.
pub struct Unlock {
    context: *const c_void,
    end: Option<Box<dyn FnOnce(*const c_void) + Send + Sync>>,
}

// SAFETY: An `LAContext` may be used and invalidated from any thread. `Unlock` only hands the
// pointer to Security calls, and only its drop invalidates the context.
unsafe impl Send for Unlock {}
// SAFETY: As above; a shared `Unlock` gives out the pointer and nothing else.
unsafe impl Sync for Unlock {}

impl Unlock {
    /// An unlock of `context`, which `end` invalidates and releases.
    ///
    /// # Safety
    /// For the Security backend, `context` must be a retained, noninteractive
    /// `LAContext` evaluated for the item, valid until `end` releases it.
    pub unsafe fn new(
        context: *const c_void,
        end: impl FnOnce(*const c_void) + Send + Sync + 'static,
    ) -> Self {
        Self {
            context,
            end: Some(Box::new(end)),
        }
    }

    /// The `LAContext`, for `kSecUseAuthenticationContext`.
    pub fn context(&self) -> *const c_void {
        self.context
    }

    /// Transfer the retained context back to the caller, who must invalidate and release it.
    pub fn into_context(mut self) -> *const c_void {
        self.end = None;
        self.context
    }
}

impl fmt::Debug for Unlock {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_struct("Unlock").finish_non_exhaustive()
    }
}

impl Drop for Unlock {
    fn drop(&mut self) {
        if let Some(end) = self.end.take() {
            end(self.context);
        }
    }
}

/// What a protected item's Security calls add to the query.
#[derive(Clone, Copy, Debug)]
pub struct Guard<'a> {
    pub protection: Protection,
    pub unlock: &'a Unlock,
}

/// `SecOps` over a protected item: each call goes to its guarded form with `guard`.
pub(crate) struct Guarded<'a, S> {
    pub ops: &'a S,
    pub guard: Guard<'a>,
}

impl<S: SecOps> SecOps for Guarded<'_, S> {
    fn copy(&self, item: Item) -> Result<Vec<u8>, i32> {
        self.ops.copy_guarded(item, &self.guard)
    }

    fn add(&self, item: Item, data: &[u8]) -> Result<(), i32> {
        self.ops.add_guarded(item, &self.guard, data)
    }

    fn update(&self, item: Item, data: &[u8]) -> Result<(), i32> {
        self.ops.update_guarded(item, &self.guard, data)
    }

    fn delete(&self, item: Item) -> Result<(), i32> {
        self.ops.delete_guarded(item, &self.guard)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn each_policy_takes_its_own_flags_and_service() {
        let flags = |words| Protection::from_words(words).unwrap().unwrap().flags;
        assert_eq!(flags("user-presence"), USER_PRESENCE);
        assert_eq!(flags("biometry-any"), BIOMETRY_ANY);
        assert_eq!(flags("biometry-current-set"), BIOMETRY_CURRENT_SET);
        assert_eq!(flags("device-credential"), DEVICE_PASSCODE);
        let suffix = |words| {
            Protection::from_words(words)
                .unwrap()
                .unwrap()
                .service_suffix()
        };
        let services = [
            suffix("user-presence"),
            suffix("biometry-any"),
            suffix("user-presence apple.accessible=whenUnlockedThisDeviceOnly"),
            suffix("user-presence apple.accessible=whenPasscodeSetThisDeviceOnly"),
        ];
        for (i, a) in services.iter().enumerate() {
            for b in &services[i + 1..] {
                assert_ne!(a, b);
            }
        }
        assert_eq!(Protection::from_words(""), Ok(None));
        let refused = Protection::from_words("user-presence optional").unwrap_err();
        assert!(refused.contains("`optional`"), "{refused}");
    }

    #[test]
    fn an_unlock_ends_once_when_it_drops() {
        use std::sync::atomic::{AtomicUsize, Ordering};
        use std::sync::Arc;
        let ended = Arc::new(AtomicUsize::new(0));
        let counter = ended.clone();
        // SAFETY: The test drops the placeholder without calling Security.
        let unlock = unsafe {
            Unlock::new(std::ptr::null(), move |_| {
                counter.fetch_add(1, Ordering::SeqCst);
            })
        };
        assert_eq!(ended.load(Ordering::SeqCst), 0);
        drop(unlock);
        assert_eq!(ended.load(Ordering::SeqCst), 1);
    }
}
