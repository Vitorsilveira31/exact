//! A grid dropped before its layout ends.
use super::*;

/// The frame's lists of measured rows and of placed items go to the arena as they are,
/// and the arena releases each reference once: after any step, few items or many.
#[test]
fn a_grid_dropped_after_any_step_holds_no_item() {
    for count in [3, 40] {
        for steps in 0.. {
            let style = source(vec![length(20.); 4], Vec::new());
            let (mut tree, root, children) = fixture(style, count);
            for child in children {
                tree.set_text(child, "word".into());
            }
            let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
            let arena = job.arena().clone();
            job.start(root, ConstraintSpace::default(), Solver::Grid)
                .unwrap();
            let done = (0..steps).any(|_| matches!(job.step(&mut Budget::new(1)), Poll::Done(_)));
            let releases = job.retire();
            while !releases.step(&mut Budget::new(1)) {}
            assert_eq!(arena.fragment_count(), 0, "{count} items, {steps} steps");
            if done {
                assert!(steps > count, "a step an item at least");
                break;
            }
        }
    }
}
