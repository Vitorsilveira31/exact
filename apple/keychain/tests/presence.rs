//! Kept names behind a presence policy over a Security double (LLP 1172.009.000 D4): each
//! operation takes one unlock that `authenticate` left, never prompts, and fails with
//! `PresenceRequired` without one or with one the item's policy no longer accepts.
use exact_apple_keychain::{
    Guard, Item, KeptStore, SecOps, Unlock, Unlocks, AUTH_FAILED, DUPLICATE_ITEM,
    INTERACTION_NOT_ALLOWED, ITEM_NOT_FOUND,
};
use std::collections::BTreeMap;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};

const KEY: &str = "JBSWY3DPEHPK3PXP";
const NAME: &str = "totp.entries";

/// A Keychain in memory whose protected items keep their access-control flags. A plain call
/// cannot use a protected item, and a guarded call fails while `refuse` is set, as after a
/// change of enrolled biometry.
/// Each item by service and account: its value and, when protected, its access-control flags.
type Items = BTreeMap<(String, String), (Vec<u8>, Option<u64>)>;

#[derive(Clone, Default)]
struct Keychain {
    items: Arc<Mutex<Items>>,
    refuse: Arc<AtomicBool>,
    locked: Arc<AtomicBool>,
    /// The context each guarded call was given.
    contexts: Arc<Mutex<Vec<usize>>>,
}

impl Keychain {
    fn key(item: Item) -> (String, String) {
        (item.service.to_owned(), item.account.to_owned())
    }

    fn guarded(&self, guard: &Guard) -> Result<(), i32> {
        let context = guard.unlock.context() as usize;
        self.contexts.lock().unwrap().push(context);
        match self.refuse.load(Ordering::SeqCst) {
            true => Err(AUTH_FAILED),
            false => Ok(()),
        }
    }

    fn put(&self, item: Item, data: &[u8], flags: Option<u64>, add: bool) -> Result<(), i32> {
        let mut items = self.items.lock().unwrap();
        let key = Self::key(item);
        match (items.get_mut(&key), add) {
            (Some(_), true) => Err(DUPLICATE_ITEM),
            (None, true) => {
                items.insert(key, (data.to_vec(), flags));
                Ok(())
            }
            (Some(found), false) if found.1 == flags => {
                found.0 = data.to_vec();
                Ok(())
            }
            (Some(_), false) => Err(INTERACTION_NOT_ALLOWED),
            (None, false) => Err(ITEM_NOT_FOUND),
        }
    }

    fn get(&self, item: Item, flags: Option<u64>) -> Result<Vec<u8>, i32> {
        let items = self.items.lock().unwrap();
        match items.get(&Self::key(item)) {
            Some((data, kept)) if *kept == flags => Ok(data.clone()),
            Some(_) => Err(INTERACTION_NOT_ALLOWED),
            None => Err(ITEM_NOT_FOUND),
        }
    }

    fn remove(&self, item: Item) -> Result<(), i32> {
        let mut items = self.items.lock().unwrap();
        items
            .remove(&Self::key(item))
            .map(drop)
            .ok_or(ITEM_NOT_FOUND)
    }

    fn holds(&self, value: &str) -> bool {
        let items = self.items.lock().unwrap();
        items.values().any(|(data, _)| data == value.as_bytes())
    }
}

impl SecOps for Keychain {
    fn copy(&self, item: Item) -> Result<Vec<u8>, i32> {
        if self.locked.load(Ordering::SeqCst) {
            return Err(INTERACTION_NOT_ALLOWED);
        }
        self.get(item, None)
    }

    fn add(&self, item: Item, data: &[u8]) -> Result<(), i32> {
        self.put(item, data, None, true)
    }

    fn update(&self, item: Item, data: &[u8]) -> Result<(), i32> {
        self.put(item, data, None, false)
    }

    fn delete(&self, item: Item) -> Result<(), i32> {
        self.remove(item)
    }

    fn copy_guarded(&self, item: Item, guard: &Guard) -> Result<Vec<u8>, i32> {
        self.guarded(guard)?;
        if self.locked.load(Ordering::SeqCst) {
            return Err(ITEM_NOT_FOUND);
        }
        self.get(item, Some(guard.protection.flags))
    }

    fn add_guarded(&self, item: Item, guard: &Guard, data: &[u8]) -> Result<(), i32> {
        self.guarded(guard)?;
        self.put(item, data, Some(guard.protection.flags), true)
    }

    fn update_guarded(&self, item: Item, guard: &Guard, data: &[u8]) -> Result<(), i32> {
        self.guarded(guard)?;
        self.put(item, data, Some(guard.protection.flags), false)
    }

    fn delete_guarded(&self, item: Item, guard: &Guard) -> Result<(), i32> {
        self.guarded(guard)?;
        self.remove(item)
    }
}

/// The unlocks `authenticate` left: how many were granted, and how many ended.
#[derive(Clone, Default)]
struct Unlocker {
    slot: Unlocks,
    granted: Arc<AtomicUsize>,
    ended: Arc<AtomicUsize>,
}

impl Unlocker {
    fn grant(&self, name: &str) {
        let id = self.granted.fetch_add(1, Ordering::SeqCst) + 1;
        let ended = self.ended.clone();
        // SAFETY: Only the double receives these identifiers. It never dereferences them.
        let unlock = unsafe {
            Unlock::new(id as *const _, move |_| {
                ended.fetch_add(1, Ordering::SeqCst);
            })
        };
        assert!(self.slot.swap(name, &mut Some(unlock)).is_some());
    }
}

fn store(ops: &Keychain, unlocks: &Unlocker, dir: &std::path::Path) -> KeptStore<Keychain> {
    let store = KeptStore::in_directory(ops.clone(), "com.exact.vault", dir).unwrap();
    store.with_unlocks(unlocks.slot.clone())
}

/// A refusal that needs a new unlock, and says neither the name nor the value.
fn needs_presence<T: std::fmt::Debug>(outcome: Result<T, String>) -> String {
    let why = outcome.unwrap_err();
    assert!(
        why.starts_with("secret EPRESENCE: ") && !why.contains(NAME) && !why.contains(KEY),
        "{why}"
    );
    why
}

#[test]
fn a_protected_name_takes_one_unlock_for_each_operation() {
    let (ops, unlocks, dir) = (
        Keychain::default(),
        Unlocker::default(),
        tempfile::tempdir().unwrap(),
    );
    let store = store(&ops, &unlocks, dir.path());
    store.protect(NAME, "biometry-current-set").unwrap();
    let refused = needs_presence(store.read(NAME));
    assert!(
        ["`authenticate`", "`secret`", "`then`", "authenticated"]
            .iter()
            .all(|word| refused.contains(word)),
        "{refused}"
    );
    needs_presence(store.write(NAME, None, Some(KEY)));
    assert!(
        ops.contexts.lock().unwrap().is_empty(),
        "no Keychain call without an unlock"
    );
    assert!(ops.items.lock().unwrap().is_empty());

    unlocks.grant(NAME);
    assert_eq!(store.write(NAME, None, Some(KEY)), Ok(true));
    assert_eq!(
        unlocks.ended.load(Ordering::SeqCst),
        1,
        "the unlock ends with its write"
    );
    needs_presence(store.read(NAME));
    unlocks.grant(NAME);
    assert_eq!(store.read(NAME), Ok(Some(KEY.into())));
    assert_eq!(unlocks.ended.load(Ordering::SeqCst), 2);
    let contexts = ops.contexts.lock().unwrap().clone();
    assert!(contexts.iter().all(|&c| c == 1 || c == 2), "{contexts:?}");

    unlocks.grant(NAME);
    assert_eq!(store.write(NAME, None, None), Ok(true));
    unlocks.grant(NAME);
    assert_eq!(store.read(NAME), Ok(None));
}

#[test]
fn a_guarded_read_before_first_unlock_reports_a_locked_store() {
    let ops = Keychain::default();
    let unlocks = Unlocker::default();
    let dir = tempfile::tempdir().unwrap();
    let store = store(&ops, &unlocks, dir.path());
    store.protect(NAME, "user-presence").unwrap();
    unlocks.grant(NAME);
    assert_eq!(store.write(NAME, None, Some(KEY)), Ok(true));

    ops.locked.store(true, Ordering::SeqCst);
    unlocks.grant(NAME);
    let why = store.read(NAME).unwrap_err();
    assert!(why.starts_with("secret EUNAVAILABLE_LOCKED: "), "{why}");

    ops.locked.store(false, Ordering::SeqCst);
    unlocks.grant(NAME);
    assert_eq!(store.read(NAME), Ok(Some(KEY.into())));
}

#[test]
fn a_write_that_names_what_it_saw_reads_and_changes_with_the_same_unlock() {
    let (ops, unlocks, dir) = (
        Keychain::default(),
        Unlocker::default(),
        tempfile::tempdir().unwrap(),
    );
    let store = store(&ops, &unlocks, dir.path());
    store.protect(NAME, "user-presence").unwrap();
    unlocks.grant(NAME);
    assert_eq!(store.write(NAME, Some(None), Some(KEY)), Ok(true));
    assert_eq!(unlocks.granted.load(Ordering::SeqCst), 1);
    let contexts = ops.contexts.lock().unwrap().clone();
    assert!(
        contexts.len() >= 2 && contexts.iter().all(|&c| c == 1),
        "{contexts:?}"
    );
}

#[test]
fn an_unlock_the_item_no_longer_accepts_needs_presence_and_keeps_the_item() {
    let (ops, unlocks, dir) = (
        Keychain::default(),
        Unlocker::default(),
        tempfile::tempdir().unwrap(),
    );
    let store = store(&ops, &unlocks, dir.path());
    store.protect(NAME, "biometry-current-set").unwrap();
    unlocks.grant(NAME);
    assert_eq!(store.write(NAME, None, Some(KEY)), Ok(true));
    ops.refuse.store(true, Ordering::SeqCst);
    unlocks.grant(NAME);
    needs_presence(store.read(NAME));
    unlocks.grant(NAME);
    needs_presence(store.write(NAME, None, Some("other")));
    unlocks.grant(NAME);
    needs_presence(store.write(NAME, None, None));
    assert!(ops.holds(KEY), "the item stays as it was");
    ops.refuse.store(false, Ordering::SeqCst);
    unlocks.grant(NAME);
    assert_eq!(store.read(NAME), Ok(Some(KEY.into())));
}

#[test]
fn a_changed_policy_starts_the_name_empty_and_never_weakens_it() {
    let (ops, unlocks, dir) = (
        Keychain::default(),
        Unlocker::default(),
        tempfile::tempdir().unwrap(),
    );
    let plain = store(&ops, &unlocks, dir.path());
    assert_eq!(plain.write(NAME, None, Some("plain")), Ok(true));
    let unlocks = Unlocker::default();
    let strict = store(&ops, &unlocks, dir.path());
    strict.protect(NAME, "biometry-current-set").unwrap();
    unlocks.grant(NAME);
    assert_eq!(
        strict.read(NAME),
        Ok(None),
        "the plain value is not under the policy"
    );
    unlocks.grant(NAME);
    assert_eq!(strict.write(NAME, None, Some(KEY)), Ok(true));
    let unlocks = Unlocker::default();
    let looser = store(&ops, &unlocks, dir.path());
    looser.protect(NAME, "user-presence").unwrap();
    unlocks.grant(NAME);
    assert_eq!(
        looser.read(NAME),
        Ok(None),
        "a weaker policy does not read the stricter item"
    );
    assert_eq!(plain.read(NAME), Ok(Some("plain".into())));
}

#[test]
fn a_policy_this_store_cannot_apply_is_refused() {
    let (ops, unlocks, dir) = (
        Keychain::default(),
        Unlocker::default(),
        tempfile::tempdir().unwrap(),
    );
    let store = store(&ops, &unlocks, dir.path());
    for words in [
        "user-presence optional",
        "biometry-any apple.orWatch",
        "user-presence apple.orCompanion",
    ] {
        let refused = store.protect(NAME, words);
        assert!(
            matches!(refused, Err(ref why) if why.starts_with("secret EINVAL: ")),
            "{words}: {refused:?}"
        );
    }
    assert_eq!(store.protection(NAME), None);
    assert_eq!(store.protect(NAME, ""), Ok(()));
    assert_eq!(store.protection(NAME), None, "no words keep a plain secret");
}
