use super::*;
use alloc::{format, string::ToString, vec};

fn site(map: &mut Instances<u32>, key: &str) {
    map.bind(key, 0, &Context::default());
}

#[test]
fn a_row_reads_the_nearest_property_and_still_sees_higher_outer_slots() {
    let mut live = Instances::<u32>::default();
    let component = |outer, start, values| Frame {
        outer,
        component_use: Some((0, start, values)),
        ..Frame::default()
    };
    let parent = live.push_frame(component(Context::default(), 20, Rc::from([1, 2])));
    let child = live.push_frame(component(parent, 19, Rc::from([3, 4])));
    let row = live.push_frame(Frame {
        outer: child,
        index: Some(0),
        ..Frame::default()
    });
    assert_eq!(row.component_prop(18), None);
    assert_eq!(row.component_prop(20), Some(&4));
    assert_eq!(row.component_prop(21), Some(&2));
    assert_eq!(row.component_prop(22), None);
    // The bound answers before any frame is read.
    let closed = Context(Some(Rc::new(Frame {
        component_use: Some((0, 20, Rc::from([1u32]))),
        prop_end: 20,
        ..Frame::default()
    })));
    assert_eq!(closed.component_prop(20), None);
}

#[test]
fn staged_fields_keep_the_rendered_entries() {
    let mut live = Instances::default();
    let mut render = Instances::default();
    for slot in 0..64 {
        live.set_fields(SlotId::initial(slot), vec![(Field::Role, Some(slot))]);
    }
    for slot in 32..96 {
        render.set_fields(SlotId::initial(slot), vec![(Field::Role, Some(slot + 100))]);
    }
    let old = SlotId::initial(7);
    let fresh = SlotId {
        generation: 1,
        ..old
    };
    let updated = SlotId::initial(35);
    render.set_fields(fresh, vec![(Field::Role, Some(107))]);
    let staged = live.staged(&[], &[old, updated], render.clone());
    assert!(staged.fields(old).is_empty());
    assert_eq!(live.fields(old)[0].1, Some(7));
    assert_eq!(live.fields(updated)[0].1, Some(35));
    assert_eq!(staged.fields(fresh)[0].1, Some(107));
    assert_eq!(staged.fields(updated)[0].1, Some(135));
    for (key, entry) in render.fields.iter() {
        assert!(core::ptr::eq(staged.fields.get(key).unwrap(), entry));
    }
}

/// A patch removes what a replaced prefix holds, a path separator apart, but for what
/// the render holds, and keeps keys that only share the prefix's text.
#[test]
fn a_patch_replaces_under_its_prefixes_only() {
    let mut live = Instances::default();
    for key in [
        "/0:3:a/b",
        "/0:3:a/b/1",
        "/0:3:a/b/1/0:2:k1/0",
        "/0:3:a/bc",
        "/0/2",
    ] {
        site(&mut live, key);
    }
    let mut render = Instances::default();
    site(&mut render, "/0:3:a/b/1");
    let before = live.clone();
    live.patch(&["/0:3:a/b".into()], &[], render);
    let held: Vec<_> = live.sites.keys().map(|k| format!("{k}")).collect();
    assert_eq!(held, ["/0/2", "/0:3:a/b/1", "/0:3:a/bc"]);
    assert_eq!(
        before.sites.len(),
        5,
        "the instances a patch began from stand"
    );
}

/// Cost law: staging one occurrence's render over n held occurrences copies at most
/// 2·(1.45 log2 n + 2) index nodes, at 1,000 and at 8,000 occurrences, and shares
/// every other. The seed stages by copying every entry, and the same check refuses it.
#[test]
fn staging_one_occurrence_copies_only_its_paths() {
    for seed in [false, true] {
        let mut refused = 0;
        for n in [1_000usize, 8_000] {
            let mut live = Instances::<u32>::default();
            for i in 0..n {
                site(&mut live, &format!("/0:{}:{i}/0", i.to_string().len()));
            }
            let id = (n / 2).to_string();
            let key = format!("/0:{}:{id}/0", id.len());
            let mut render = Instances::default();
            site(&mut render, &key);
            let replaced = vec![format!("/0:{}:{id}", id.len())];
            let next = if seed {
                let mut copied = Instances::default();
                for (k, v) in live.sites.iter() {
                    copied.sites.insert(Rc::from(&**k), v.clone());
                }
                copied.patch(&replaced, &[], render);
                copied
            } else {
                live.staged(&replaced, &[], render)
            };
            let log = usize::BITS - n.leading_zeros();
            let bound = 2 * (log as usize * 3 / 2 + 2);
            if next.copied_from(&live) > bound {
                refused += 1;
            }
            assert_eq!(next.sites.len(), n);
        }
        assert_eq!(refused, if seed { 2 } else { 0 }, "seed={seed}");
    }
}

#[test]
fn patches_share_the_local_address_and_preserve_other_sites() {
    let mut live = Instances::<u32>::default();
    let writes = LocalWrites::new();
    let root = Context::default();
    let address = "/0:1:a/2";
    for i in 0..7 {
        let key = format!("/0:1:a/{i}");
        let ctx = live
            .enter(&Instances::default(), &writes, &root, &key, None, i, || {
                Ok::<_, ()>(BTreeMap::from([(0, i as u32)]))
            })
            .unwrap();
        live.bind(&key, i as u32, &ctx);
    }
    site(&mut live, "/0:1:b/0");
    live.make("/0:1:tab");

    let mut render = Instances::default();
    let ctx = render
        .enter(&live, &writes, &root, address, None, 0, || {
            Err("reinitialized a retained local")
        })
        .unwrap();
    render.bind(address, 2, &ctx);
    let next = live.staged(&["/0:1:a".into(), "/0:1:b".into()], &[], render);
    let (key, _) = next.frames.get_key_value(address).unwrap();
    let (owner, value) = next.site(address).unwrap().1.owner_slot(0).unwrap();
    assert_eq!((owner, *value), (address, 2));
    assert!(
        core::ptr::eq(owner, &**key),
        "frame still holds a second address"
    );
    assert_eq!(next.sites.len(), 1);
    assert_eq!(next.frames.len(), 2);
    assert!(next.made("/0:1:tab"));
    assert_eq!(live.sites.len(), 8);

    let retained = live.frames.get(address).unwrap().locals.as_ref().unwrap();
    let current = next.frames.get(address).unwrap().locals.as_ref().unwrap();
    assert!(Rc::ptr_eq(retained, current));
    let writes = LocalWrites::from([(address.into(), BTreeMap::from([(0, 42)]))]);
    let (_, updated) = next.locals(address, &writes, || Err("lost local")).unwrap();
    let updated = updated.unwrap();
    assert_eq!(updated.len(), 1);
    assert_eq!(*updated[0].1.value.borrow(), 42);
    assert_eq!(*retained[0].1.value.borrow(), 2);
}

#[test]
fn patch_handles_partially_empty_target_tables() {
    let ctx = Context::default();
    let mut base = Instances::<u32>::default();
    base.make("/0/panel");
    let mut render = Instances::<u32>::default();
    for i in 0..8u32 {
        render.bind(&format!("/0/row/{i}"), i, &ctx);
    }
    let next = base.staged(&[], &[], render.clone());
    assert_eq!(next.sites.copied_from(&render.sites), 0);
    assert!(next.made("/0/panel"));
    assert_eq!(next.sites.len(), 8);
    for i in 0..8u32 {
        assert_eq!(next.site(&format!("/0/row/{i}")).map(|(v, _)| *v), Some(i));
    }

    let mut base2 = Instances::<u32>::default();
    site(&mut base2, "/0/keep/0");
    let mut render2 = Instances::<u32>::default();
    render2.make("/0/fresh");
    let next2 = base2.staged(&[], &[], render2.clone());
    assert_eq!(next2.frames.copied_from(&render2.frames), 0);
    assert!(next2.made("/0/fresh"));
    assert_eq!(next2.sites.len(), 1);
}

#[test]
fn only_a_timer_reading_the_visit_walks_the_outer_frames() {
    let mut live = Instances::<u32>::default();
    let outer = live.push_frame(Frame {
        address: Some("visit".into()),
        locals: Some(Rc::from([(0, Local::new(1))])),
        ..Frame::default()
    });
    for id in 0..64 {
        live.push_frame(Frame {
            address: Some(format!("visit:row{id}").into()),
            locals: Some(Rc::from([(1, Local::new(0))])),
            outer: outer.clone(),
            component_use: Some((id, 0, Rc::from([]))),
            ..Frame::default()
        });
    }
    let writes = LocalWrites::from([("visit".into(), BTreeMap::from([(0, 42)]))]);

    let timers = |id| (id < 2).then_some((id, id == 0));
    let values: Vec<_> = live
        .component_uses(&writes, timers)
        .map(|(_, _, context)| *context.owner_slot(0).unwrap().1)
        .collect();
    assert_eq!(values, [42, 1]);
    let visits = &outer.0.as_ref().unwrap().pending_visits;
    assert_eq!(visits.replace(0), 1);

    // Even if every row has a gated timer, one row write concerns only that row.
    let row = LocalWrites::from([("visit:row1".into(), BTreeMap::from([(1, 9)]))]);
    let sum: u32 = live
        .component_uses(&row, |_| Some(((), true)))
        .map(|(_, _, context)| *context.owner_slot(1).unwrap().1)
        .sum();
    assert_eq!(sum, 9);
    assert_eq!(visits.get(), 0);

    let both = writes.into_iter().chain(row).collect();
    let (_, _, first) = live
        .component_uses(&both, |id| (id == 1).then_some(((), true)))
        .next()
        .unwrap();
    assert_eq!(*first.owner_slot(0).unwrap().1, 42);
    assert_eq!(*first.owner_slot(1).unwrap().1, 9);
    assert_eq!(visits.get(), 1);
}
