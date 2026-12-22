//! A root's first layout records no observations until it settles (LLP 1186.006).
#![forbid(unsafe_code)]
mod common;
use common::{block, px, registry, sized, space};
use exact_layout::*;

fn revalidated(job: &mut LayoutJob, root: NodeKey) -> RevalidationResult {
    let slices = LayoutCheckpoints::default();
    let roots = [(root, space(600), Solver::Block)];
    let mut fut = job.txn_revalidate_roots(&roots, &slices);
    loop {
        if let std::task::Poll::Ready(res) = slices.poll(fut.as_mut(), &mut Budget::new(u32::MAX)) {
            return res.unwrap();
        }
    }
}

/// Every box of a first layout answers, and the root settles to the same geometry
/// before an edit, which then holds at the box it changed.
#[test]
fn a_first_layout_settles_to_the_same_geometry_before_an_edit() {
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, block());
    let rows: Vec<_> = (0..8)
        .map(|_| {
            let row = tree.insert(Some(root), block());
            tree.insert(Some(row), sized(100., 10.));
            row
        })
        .collect();
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    revalidated(&mut job, root);
    let first = job.accepted_root().unwrap();
    for &row in &rows {
        let id = job.accepted_fragment(row).expect("a box of a first layout");
        assert_eq!(job.arena().get(id).size.height, px(10));
    }
    let geometry = canonicalize_fragment_tree(job.arena(), first);
    job.settle();
    let settled = job.accepted_root().unwrap();
    assert_ne!(settled, first);
    assert_eq!(canonicalize_fragment_tree(job.arena(), settled), geometry);
    job.begin_txn();
    let leaf = job.tree().children(rows[3])[0];
    job.txn_set_style(leaf, sized(50., 10.));
    let held = revalidated(&mut job, root);
    assert_eq!((held.full_roots, held.short_circuits), (0, 1));
}
