use super::*;

#[test]
fn compact_intrinsic_key_round_trips_all_solvers_and_extremes() {
    let solvers = [
        crate::Solver::Block,
        crate::Solver::Flex,
        crate::Solver::Grid,
        crate::Solver::Table,
        crate::Solver::Sticky,
        crate::Solver::Columns,
        crate::Solver::Shapes,
        crate::Solver::Balance,
    ];
    let extremes = [
        None,
        Some(LayoutUnit::from_raw(i32::MIN)),
        Some(LayoutUnit::ZERO),
        Some(LayoutUnit::from_raw(i32::MAX)),
    ];
    for solver in solvers {
        for b0 in extremes {
            for b1 in extremes {
                for db in extremes {
                    let input = IntrinsicInput {
                        writing: Writing {
                            mode: WritingMode::VerticalRl,
                            direction: Direction::Rtl,
                        },
                        epoch: Epoch(42),
                        env: EnvRevision(7),
                        percent_basis: [b0, b1],
                        orthogonal_flow: b1.is_some(),
                        stretch_fit: [None; 2],
                        definite_block: db,
                        ignore_preferred_inline_size: b0.is_some(),
                        ignore_preferred_block_size: b0 != b1,
                        ignore_inline_bounds: db.is_some(),
                        max_content_only: b0 == db,
                        fits_nested_table: b1 == db,
                        height_known: match (b1, db) {
                            (Some(_), None) => HeightKnown::Late,
                            (Some(_), Some(_)) => HeightKnown::Probed,
                            _ => HeightKnown::First,
                        },
                    };
                    for stretch_fit in [[None; 2], [b1, db]] {
                        let input = IntrinsicInput {
                            stretch_fit,
                            ..input
                        };
                        let packed = CompactIntrinsicKey::pack(solver, input);
                        assert_eq!(packed.unpack_input(), input);
                        assert!(packed.matches(solver, input));
                    }
                }
            }
        }
    }
}

#[test]
fn an_intrinsic_content_measurement_keeps_the_ignored_block_preference() {
    let arena = FragmentArena::default();
    let mut cache = NodeCache::new(&arena, NodeKey::default());
    let question = |ignore| {
        ConstraintSpace {
            ignore_own_size: [false, ignore],
            ..Default::default()
        }
        .intrinsic_input(Epoch(7), HeightKnown::First)
    };
    let content = question(true);
    let preferred = question(false);
    assert!(content.content_space().ignore_own_size[1]);
    assert!(!preferred.content_space().ignore_own_size[1]);
    let size = MinMaxSizes::fixed(LayoutUnit::from_raw(640));
    cache.store_intrinsic(crate::Solver::Flex, content, size);
    assert_eq!(cache.intrinsic(crate::Solver::Flex, preferred), None);
    assert_eq!(cache.intrinsic(crate::Solver::Flex, content), Some(size));
}

#[test]
fn a_width_answers_only_for_a_height_known_as_early() {
    use HeightKnown::{First, Late, Probed};
    let arena = FragmentArena::default();
    let question = |height_known| IntrinsicInput {
        percent_basis: [None, Some(LayoutUnit::from_raw(640))],
        height_known,
        ..IntrinsicInput::new(HeightKnown::First)
    };
    let size = MinMaxSizes::fixed(LayoutUnit::from_raw(640));
    for kept in [First, Late, Probed] {
        let mut cache = NodeCache::new(&arena, NodeKey::default());
        cache.store_intrinsic(crate::Solver::Grid, question(kept), size);
        for asked in [First, Late, Probed] {
            let found = cache.intrinsic(crate::Solver::Grid, question(asked));
            assert_eq!(found.is_some(), asked == kept);
        }
    }
}

#[test]
fn intrinsic_cache_distinguishes_stretch_room_at_the_same_percentage_basis() {
    use crate::Solver::{Flex, Grid};
    let arena = FragmentArena::default();
    let mut cache = NodeCache::new(&arena, NodeKey::default());
    let length = |v| Some(LayoutUnit::from_raw(v));
    let rooms = [
        [None; 2],
        [length(140), None],
        [length(180), None],
        [None, length(140)],
    ];
    let question = |stretch_fit, definite_block| IntrinsicInput {
        epoch: Epoch(7),
        percent_basis: [length(200); 2],
        stretch_fit,
        definite_block,
        ..IntrinsicInput::new(HeightKnown::First)
    };
    let blocks = [None, length(30)];
    for block in blocks {
        let answer = |i| MinMaxSizes {
            max_content: LayoutUnit::from_raw(120 + 40 * i as i32),
            ..Default::default()
        };
        for (i, room) in rooms.into_iter().enumerate() {
            assert_eq!(cache.intrinsic(Grid, question(room, block)), None);
            cache.store_intrinsic(Grid, question(room, block), answer(i));
        }
        for (i, room) in rooms.into_iter().enumerate() {
            assert_eq!(
                cache.intrinsic(Grid, question(room, block)),
                Some(answer(i))
            );
            assert_eq!(cache.intrinsic(Flex, question(room, block)), None);
        }
    }
    cache.evict_older_epochs(Epoch(8));
    for block in blocks {
        for room in rooms {
            assert_eq!(cache.intrinsic(Grid, question(room, block)), None);
        }
    }
}

#[test]
fn compact_node_cache_keeps_four_way_lru_and_single_slot_fast_paths() {
    let arena = FragmentArena::default();
    let node = NodeKey {
        index: 1,
        generation: 1,
    };
    let mut cache = NodeCache::new(&arena, node);
    let mk_frag = |w: i32| {
        let mut cs = ConstraintSpace::default();
        cs.available[0] = Available::Definite(LayoutUnit::from_raw(w));
        let space = arena.intern_space(&cs, &SubtreeDeps::default());
        let id = arena.insert(Fragment {
            node,
            key: (space, Epoch(1)),
            ..Fragment::default()
        });
        arena.release_space(space);
        (space, id)
    };
    let (s0, m0) = mk_frag(100);
    cache.store(crate::Solver::Flex, CacheKind::Measure, m0);
    assert!(cache.overflow.as_deref().is_some_and(|o| o.full.is_none()));
    assert_eq!(
        cache.lookup(crate::Solver::Flex, CacheKind::Measure, (s0, Epoch(1))),
        Some((m0, HeightProof::Unproved))
    );
    let mut ms = vec![(s0, m0)];
    for w in 101..105 {
        let (s, id) = mk_frag(w);
        cache.store(crate::Solver::Flex, CacheKind::Measure, id);
        ms.push((s, id));
    }
    assert!(cache
        .lookup(crate::Solver::Flex, CacheKind::Measure, (s0, Epoch(1)))
        .is_none());
    for &(s, id) in &ms[1..] {
        assert_eq!(
            cache.lookup(crate::Solver::Flex, CacheKind::Measure, (s, Epoch(1))),
            Some((id, HeightProof::Unproved))
        );
    }
    let mk_key = |e: u64| IntrinsicInput {
        epoch: Epoch(e),
        ..IntrinsicInput::new(HeightKnown::First)
    };
    let sz = |v: i32| MinMaxSizes {
        min_content: LayoutUnit::from_raw(v),
        max_content: LayoutUnit::from_raw(v * 2),
    };
    cache.store_intrinsic(crate::Solver::Flex, mk_key(1), sz(10));
    assert!(cache
        .intrinsics
        .as_deref()
        .is_some_and(|i| i.overflow.is_none()));
    for e in 2..=5 {
        cache.store_intrinsic(crate::Solver::Flex, mk_key(e), sz(e as i32 * 10));
    }
    assert_eq!(cache.intrinsic(crate::Solver::Flex, mk_key(1)), None);
    for e in 2..=5 {
        assert_eq!(
            cache.intrinsic(crate::Solver::Flex, mk_key(e)),
            Some(sz(e as i32 * 10))
        );
    }
    for (_, id) in ms {
        arena.release(id);
    }
}

/// The entry holds a digest of the space, which another space can have too.
#[test]
fn a_layout_answers_only_in_its_own_space() {
    let arena = FragmentArena::default();
    let mut cache = NodeCache::new(&arena, NodeKey::default());
    let space = |width| {
        let mut space = ConstraintSpace::default();
        space.available[0] = Available::Definite(LayoutUnit::from_raw(width));
        SpaceId::of(&space).unwrap()
    };
    let mut seen = std::collections::HashMap::new();
    let [one, other] = (0..)
        .find_map(|width| {
            let before = seen.insert(space(width).digest(), width)?;
            Some([space(before), space(width)])
        })
        .unwrap();
    let [one, other] = [one, other].map(|space| (space, Epoch(1)));
    let id = arena.insert(Fragment {
        key: one,
        ..Fragment::default()
    });
    for kind in [CacheKind::Layout, CacheKind::Measure] {
        cache.store(crate::Solver::Block, kind, id);
        assert!(cache.lookup(crate::Solver::Block, kind, one).is_some());
        assert!(cache.lookup(crate::Solver::Block, kind, other).is_none());
    }
    arena.release(id);
}

#[test]
fn rollback_frees_the_speculative_slot_without_evicting_a_live_offer() {
    check_rollback_slots([None; 2]);
    check_rollback_slots([Some(LayoutUnit::from_raw(140)), None]);
}

fn check_rollback_slots(stretch_fit: [Option<LayoutUnit>; 2]) {
    use crate::Solver;
    let arena = FragmentArena::default();
    let mut cache = NodeCache::new(&arena, NodeKey::default());
    let input = |epoch| IntrinsicInput {
        epoch,
        stretch_fit,
        ..IntrinsicInput::new(HeightKnown::First)
    };
    let store = |cache: &mut NodeCache, solver, epoch| {
        let id = arena.insert(Fragment {
            key: (SpaceId::default(), epoch),
            ..Fragment::default()
        });
        for kind in [CacheKind::Layout, CacheKind::Measure] {
            cache.store(solver, kind, id);
        }
        arena.release(id);
        cache.store_intrinsic(solver, input(epoch), MinMaxSizes::default());
    };
    let solvers = [Solver::Block, Solver::Grid, Solver::Flex, Solver::Table];
    for solver in solvers[..3].iter().copied() {
        store(&mut cache, solver, Epoch(1));
    }
    store(&mut cache, Solver::Block, Epoch(2));
    cache.evict_epochs(Epoch(1), core::cmp::Ordering::Greater);
    store(&mut cache, Solver::Table, Epoch(1));
    for solver in solvers {
        for kind in [CacheKind::Layout, CacheKind::Measure] {
            assert!(
                cache
                    .lookup(solver, kind, (SpaceId::default(), Epoch(1)))
                    .is_some(),
                "{solver:?} {kind:?}"
            );
            assert!(cache
                .lookup(solver, kind, (SpaceId::default(), Epoch(2)))
                .is_none());
        }
        assert!(cache.intrinsic(solver, input(Epoch(1))).is_some());
        assert!(cache.intrinsic(solver, input(Epoch(2))).is_none());
    }
    drop(cache);
    arena.release_queue().drain(usize::MAX);
    assert_eq!(arena.fragment_count(), 0);
}

#[test]
fn evict_epochs_releases_empty_overflow_and_intrinsic_boxes() {
    let arena = FragmentArena::default();
    let mut cache = NodeCache::new(&arena, NodeKey::default());
    for i in 0..4 {
        let space = arena.intern_space(
            &ConstraintSpace {
                available: [
                    Available::Definite(LayoutUnit::from_raw(100 + i)),
                    Available::MaxContent,
                ],
                ..Default::default()
            },
            &SubtreeDeps::default(),
        );
        let id = arena.insert(Fragment {
            key: (space, Epoch(1)),
            ..Default::default()
        });
        cache.store(crate::Solver::Block, CacheKind::Layout, id);
        cache.store(crate::Solver::Block, CacheKind::Measure, id);
        arena.release(id);
        arena.release_space(space);
    }
    for i in 0..3 {
        cache.store_intrinsic(
            crate::Solver::Flex,
            IntrinsicInput {
                epoch: Epoch(1),
                definite_block: Some(LayoutUnit::from_raw(50 + i)),
                ..IntrinsicInput::new(HeightKnown::First)
            },
            MinMaxSizes::default(),
        );
    }
    assert!(cache.overflow.as_deref().is_some_and(|o| o.full.is_some()));
    assert!(cache
        .intrinsics
        .as_deref()
        .is_some_and(|i| i.overflow.is_some()));

    cache.evict_older_epochs(Epoch(2));
    assert!(
        cache.overflow.is_none(),
        "empty overflow box must be dropped"
    );
    assert!(
        cache.intrinsics.is_none(),
        "empty intrinsic box must be dropped"
    );
    drop(cache);
    arena.release_queue().drain(usize::MAX);
    assert_eq!(arena.fragment_count(), 0);
}

#[test]
fn draining_the_last_release_frees_an_oversized_queue() {
    let mut pending = Pending::default();
    for i in 0..=QUEUED {
        pending.push_back(Release::Fragment(FragmentId(i as u32)));
    }
    for i in 0..=QUEUED {
        let Some(Release::Fragment(id)) = pending.pop_front() else {
            panic!("missing release {i}");
        };
        assert_eq!(id, FragmentId(i as u32));
    }
    assert!(pending.first.capacity() <= 256);
}
