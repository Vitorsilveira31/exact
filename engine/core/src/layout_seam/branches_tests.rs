use super::*;

pub(super) fn declared_branches() -> (CoreSession, SlotId, SlotId, SlotId) {
    use crate::keyed::{instances::Instances, text::Row, tree, KeyedEdit, KeyedReceipt};
    use alloc::{string::String, vec};

    let node = |children: Vec<tree::Node<String>>| tree::Node {
        row: Row {
            key: "same".into(),
            text: None,
            test_id: None,
        },
        declaration: 0,
        kind: LayoutKind::Container,
        fields: vec![],
        children,
    };
    let mut s = CoreSession::new(31);
    s.set_layout_driver(Some(Box::new(MockDriver::default())));
    let parent = s
        .turn(|t| {
            let p = t.layout_node(
                "",
                None,
                LayoutKind::Container,
                Constraints::new(64000, 64000),
                StyleSite::default(),
            )?;
            tree::attach(t, p)?;
            let branch = node((0..40).map(|_| node(vec![node(vec![])])).collect());
            tree::reconcile(
                t,
                p,
                vec![branch, node(vec![])],
                &Instances::default(),
                &mut Instances::default(),
                String::as_str,
                String::eq,
                |_, _, _, _| unreachable!(),
            )?;
            Ok(p)
        })
        .unwrap();
    let revision = s.take_revision().unwrap();
    s.acknowledge(revision.epoch).unwrap();
    let roots = rows(&s, parent);
    // A pending move and a static sibling change the order to clear before the next take.
    let first = rows(&s, roots[0])[0];
    let sibling = s
        .turn(|t| {
            let layout = &t.session.layout;
            let before = layout.output_reads.get();
            assert_eq!(t.declaration(first), Some(0));
            assert_eq!(t.document_order(first)?, [0, 0]);
            assert_eq!(
                layout.output_reads.get(),
                before,
                "read style for row identity"
            );
            assert_eq!(layout.output(first).unwrap().parent, Some(roots[0]));
            assert_eq!(layout.output_reads.get(), before + 1);
            t.apply_keyed(KeyedReceipt {
                base: t.collection(roots[0]).unwrap().base(),
                edits: vec![KeyedEdit::Move {
                    id: first,
                    dest_after_removal: 39,
                }],
            })?;
            t.layout_node(
                "kept",
                Some(roots[0]),
                LayoutKind::Text,
                Constraints::default(),
                StyleSite::default(),
            )
        })
        .unwrap();
    (s, parent, first, sibling)
}

#[test]
fn retiring_a_declared_branch_visits_its_children_without_matching_their_keys() {
    use crate::keyed::{KeyedEdit, KeyedReceipt};
    use alloc::vec;
    let (mut s, parent, first, sibling) = declared_branches();
    let roots = rows(&s, parent);
    let children = rows(&s, roots[0]);
    assert_eq!(children.last(), Some(&first));
    let leaves: Vec<_> = children.iter().map(|&id| rows(&s, id)[0]).collect();
    s.turn(|t| t.set_local_count(parent, roots[1], 23)).unwrap();
    let delete = KeyedReceipt {
        base: s.collection(parent).unwrap().base(),
        edits: vec![KeyedEdit::Delete(roots[0])],
    };
    let refused = s.turn(|t| {
        t.apply_keyed(delete.clone())?;
        t.apply_keyed(delete.clone())
    });
    assert_eq!(
        refused,
        Err(CoreVerdict::Refused(RefusalCause::Fault(
            CoreFault::StaleBase
        )))
    );
    assert_eq!(rendered(&s, parent), roots);
    let mut mixed = children.clone();
    mixed.push(sibling);
    assert_eq!(rendered(&s, roots[0]), mixed);
    assert_eq!(rows(&s, parent), roots);
    assert_eq!(rows(&s, roots[0]), children);
    for (&child, &leaf) in children.iter().zip(&leaves) {
        assert_eq!(rows(&s, child), [leaf]);
        assert!(s.reader().get(leaf).is_some());
    }
    let before = s.table_work().read().keys_compared;
    s.turn(|t| {
        let before = t.session.layout.output_reads.get();
        t.apply_keyed(delete)?;
        assert_eq!(t.declaration(first), None);
        assert_eq!(t.document_order(first), Err(CoreFault::StaleSlot));
        assert_eq!(
            t.session.layout.output_reads.get(),
            before,
            "read style for row retirement"
        );
        let scratch = &t.session.scratch;
        let retired = scratch.writes.iter().filter_map(|w| match w {
            crate::journal::Write::Remove(id) => Some(*id),
            _ => None,
        });
        let branch = children
            .iter()
            .zip(&leaves)
            .flat_map(|(&child, &leaf)| [child, leaf]);
        assert!(retired.eq([roots[0]].into_iter().chain(branch)));
        let edits: Vec<_> = scratch
            .splices
            .iter()
            .filter(|b| b.parent == roots[0])
            .flat_map(|b| &b.edits)
            .collect();
        assert_eq!(edits.len(), 1, "the retiring parent needs one child splice");
        assert!(matches!(edits[0], crate::splices::SpliceEdit::Replace {
            index: 0, remove: 41, insert
        } if insert.is_empty()));
        Ok(())
    })
    .unwrap();
    assert_eq!(s.reader().get(sibling).unwrap().text, "kept");
    assert!(rendered(&s, roots[0]).is_empty());
    assert_eq!(rendered(&s, parent), [roots[1]]);
    assert_eq!(rows(&s, parent), [roots[1]]);
    assert_eq!(
        s.collection(parent)
            .unwrap()
            .row(roots[1])
            .unwrap()
            .local_count,
        23
    );
    assert!(s.reader().get(roots[1]).is_some());
    for id in [roots[0]].into_iter().chain(children).chain(leaves) {
        assert!(s.reader().get(id).is_none());
        assert!(s.collection(id).is_none());
    }
    assert_eq!(s.table_work().read().keys_compared - before, 0);
}
