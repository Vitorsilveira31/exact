use super::*;
use crate::incremental::{Chunked, CHUNK};

#[test]
fn the_last_bookmark_releases_its_table() {
    let arena = FragmentArena::default();
    let mut marks = Bookmarks::default();
    let node = NodeKey {
        index: 1,
        generation: 0,
    };
    marks.keep(&arena, node, FragmentId(0), 1, None);
    assert!(marks.get(&node).is_some());
    marks.remove(&arena, &node);
    assert!(marks.0.is_none());
}

/// A removed box's number goes to a new box. Each finds its own bookmark, whichever goes first.
#[test]
fn a_bookmark_is_found_beside_one_of_the_same_box_number() {
    let arena = FragmentArena::default();
    let at = |index, generation| NodeKey { index, generation };
    let [low, old, new, none] = [at(3, 0), at(200, 0), at(200, 1), at(9_000, 0)];
    for (first, second) in [(old, new), (new, old)] {
        let mut marks = Bookmarks::default();
        for (node, serial) in [(low, 2), (old, 1), (new, 3)] {
            marks.keep(&arena, node, FragmentId(0), serial, None);
        }
        assert!(marks.get(&none).is_none() && marks.get(&at(67, 0)).is_none());
        marks.remove(&arena, &first);
        assert!(marks.get(&first).is_none());
        assert!(marks.get(&low).is_some() && marks.get_mut(&second).is_some());
        marks.overlay(&second, 4);
        assert!(marks.get(&second).unwrap().overlays.contains(&4));
        marks.remove(&arena, &second);
        marks.remove(&arena, &low);
        assert!(marks.0.is_none());
    }
}

#[test]
fn settling_a_bulk_list_releases_both_buffers() {
    let mut list = Chunked::default();
    for i in 0..CHUNK * (CHUNK + 2) {
        list.push(i);
    }
    while list.pop().is_some() {}
    list.settle();
    assert_eq!((list.full.capacity(), list.top.capacity()), (0, 0));
}
