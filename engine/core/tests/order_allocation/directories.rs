//! The directories of the order tree and values without a size.
use super::*;

#[test]
fn dense_directories_pack_entries_and_iterate_without_allocating() {
    fn requests<T: Clone>(value: impl Fn(u32) -> T) -> (usize, usize) {
        let mut dir = exact_core::Directory::default();
        REQUEST.set(Some((0, usize::MAX)));
        for i in 0..1024 {
            dir.put(u64::from(i), value(i));
        }
        let (_, left) = REQUEST.replace(Some((0, usize::MAX))).unwrap();
        let ordered = dir.iter().map(|(key, _)| key).eq(0..1024);
        let (_, remaining) = REQUEST.replace(None).unwrap();
        assert!(ordered);
        (usize::MAX - left, usize::MAX - remaining)
    }

    let bits = requests(|_| ());
    let slots = requests(SlotId::initial);
    assert!(bits.0 <= 32 && slots.0 <= 512, "{bits:?} {slots:?}");
    assert_eq!((bits.1, slots.1), (0, 0));
}

#[test]
fn zero_sized_values_with_destructors_live_until_their_key_is_removed() {
    thread_local! {
        static DROPS: Cell<usize> = const { Cell::new(0) };
    }
    #[derive(Clone)]
    struct Token;
    impl Drop for Token {
        fn drop(&mut self) {
            DROPS.set(DROPS.get() + 1);
        }
    }
    let mut dir = exact_core::Directory::default();
    DROPS.set(0);
    dir.put(0, Token);
    dir.put(1, Token);
    assert_eq!(DROPS.get(), 0);
    dir.remove(1);
    assert_eq!(DROPS.get(), 1);
    drop(dir);
    assert_eq!(DROPS.get(), 2);
}
