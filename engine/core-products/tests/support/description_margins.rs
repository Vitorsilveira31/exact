//! The margins that a description list gives its descriptions.

use super::*;

fn check_margin_refusal<const DATA: bool, const SELECT: u32, const HOST: u32>(
    links: Links,
    plan: &Plan,
) {
    let mut links = links.in_column(StyleColumn::Web);
    let plain = links.admit_linked::<DATA, SELECT>(plan).unwrap();
    links.property_mask |= CONTROLS;
    let host = links.admit_linked::<DATA, HOST>(plan).unwrap();
    assert_eq!(
        plain.missing.get("regions.style-binding.computed"),
        Some(&1)
    );
    assert_eq!(host.missing, plain.missing);
}

#[test]
fn descriptions_between_conditions_keep_their_margins() {
    const WITH: Links = include!(concat!(env!("OUT_DIR"), "/descriptions-between.with.rs"));
    const WITHOUT: Links = include!(concat!(env!("OUT_DIR"), "/descriptions-between.without.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/descriptions-between.plan"
    )))
    .unwrap();
    let mut product = CoreEngine::<
        { WITH.data.is_some() },
        { edits(&WITH) },
        { routes(&WITH) },
        { WITH.selection() },
    >::product(&plan, 7, measured(), WITH)
    .unwrap();
    let mut full = CoreEngine::new(&plan, 7, measured()).unwrap();
    product.open("/").unwrap();
    full.open("/").unwrap();
    let (mut actual, mut expected) = (Snapshot::default(), Snapshot::default());
    for (turn, (index, y, x)) in [(2, 36., 40.), (1, 24., 16.), (2, 36., 40.)]
        .into_iter()
        .enumerate()
    {
        drain_scene(&mut product, &mut actual);
        drain_scene(&mut full, &mut expected);
        let frames = |s: &Snapshot| {
            let root = s.item(s.tables().roots[0]).unwrap();
            let dl = s.item(root.children[index]).unwrap();
            (dl.node.y, s.item(dl.children[1]).unwrap().node.x)
        };
        assert_eq!(frames(&expected), (y, x));
        assert_eq!(frames(&actual), frames(&expected));
        assert_eq!(actual.tables(), expected.tables());
        if turn == 2 {
            break;
        }
        let node = *actual
            .item(actual.tables().roots[0])
            .unwrap()
            .children
            .last()
            .unwrap();
        assert_eq!(product.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(full.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(product.run(), Verdict::Accepted);
        assert_eq!(full.run(), Verdict::Accepted);
    }
    assert_eq!(WITH.selection(), WITHOUT.selection());
    assert_ne!(WITH.selection() & MOUNTED_STYLE, 0);
    const UNMOUNTED: u32 = WITH.selection() & !MOUNTED_STYLE;
    check_margin_refusal::<{ WITH.data.is_some() }, UNMOUNTED, { UNMOUNTED | CONTROLS }>(
        WITH, &plan,
    );
    assert!(WITH.regions.unwrap().descriptions.is_some());
    assert!(WITHOUT.regions.unwrap().descriptions.is_none());
    let mut stripped = WITH;
    stripped.regions.as_mut().unwrap().descriptions = None;
    let missing = stripped
        .in_column(StyleColumn::Web)
        .admit_linked::<{ WITH.data.is_some() }, { WITH.selection() }>(&plan)
        .unwrap()
        .missing;
    for tag in ["dl", "dd"] {
        assert_eq!(
            missing.get(&format!("value.prop.semanticTag.{tag}")),
            Some(&1),
            "{missing:?}"
        );
    }
}

#[test]
fn a_computed_clear_restores_the_implied_description_margin() {
    const WITH: Links = include!(concat!(env!("OUT_DIR"), "/description-clear.with.rs"));
    const SCALAR: Links = include!(concat!(env!("OUT_DIR"), "/description-clear.without.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/description-clear.plan"
    )))
    .unwrap();
    fn check(mut engine: impl Engine) {
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        for (turn, x) in [12., 40., 12.].into_iter().enumerate() {
            if turn != 0 {
                let node = find(&mut engine, "apply");
                assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                assert_eq!(engine.run(), Verdict::Accepted);
            }
            drain_scene(&mut engine, &mut scene);
            let node = find(&mut engine, "detail");
            assert_eq!(scene.item(node).unwrap().node.x, x);
        }
    }
    check(CoreEngine::new(&plan, 7, measured()).unwrap());
    check(
        CoreEngine::<
            { WITH.data.is_some() },
            { edits(&WITH) },
            { routes(&WITH) },
            { WITH.selection() },
        >::product(&plan, 7, measured(), WITH)
        .unwrap(),
    );
    assert_eq!(SCALAR.selection() & MOUNTED_STYLE, 0);
    assert_eq!(WITH.selection() ^ SCALAR.selection(), MOUNTED_STYLE);
    const UNMOUNTED: u32 = WITH.selection() & !MOUNTED_STYLE;
    check_margin_refusal::<{ WITH.data.is_some() }, UNMOUNTED, { UNMOUNTED | CONTROLS }>(
        WITH, &plan,
    );
    let mut alternative = plan;
    let index = alternative
        .strings
        .iter()
        .position(|s| s == "UNSET")
        .unwrap();
    alternative.strings.set(index, "1em");
    check_margin_refusal::<
        { WITH.data.is_some() },
        { WITH.selection() },
        { WITH.selection() | CONTROLS },
    >(WITH, &alternative);
    alternative.strings.set(index, "unset");
    check(
        CoreEngine::<
            { SCALAR.data.is_some() },
            { edits(&SCALAR) },
            { routes(&SCALAR) },
            { SCALAR.selection() },
        >::product(&alternative, 7, measured(), SCALAR)
        .unwrap(),
    );
}

#[test]
fn delivered_tab_descriptions_keep_their_indent() {
    const LINKS: Links = include!(concat!(env!("OUT_DIR"), "/descriptions.with.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/descriptions.plan"
    )))
    .unwrap();
    assert_ne!(LINKS.property_mask & exact_core_plan::DELIVERED, 0);
    assert_eq!(exact_core_plan::tab_panels(&plan), 1);
    let links = LINKS.in_column(StyleColumn::Web);
    let admission = links
        .admit_linked::<{ LINKS.data.is_some() }, { LINKS.selection() }>(&plan)
        .unwrap();
    assert!(admission.missing.is_empty(), "{:?}", admission.missing);
    assert_eq!(LINKS.selection() & MOUNTED_STYLE, 0);
    fn check(mut engine: impl Engine) {
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        drain_scene(&mut engine, &mut scene);
        let work = engine.take_work();
        assert_eq!(work.len(), 1);
        assert_eq!(
            engine.deliver(
                &work[0].capability,
                Reply::Response {
                    status: 200,
                    headers: vec![],
                    body: b"[1,2]".to_vec(),
                },
            ),
            Verdict::Accepted
        );
        for (turn, shown) in [true, false, true].into_iter().enumerate() {
            if turn != 0 {
                let node = find(&mut engine, "apply");
                assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                assert_eq!(engine.run(), Verdict::Accepted);
            }
            drain_scene(&mut engine, &mut scene);
            for id in ["detail-1", "detail-2"] {
                let Answered::Node(item) =
                    engine.sync(Question::Find { test_id: id.into() }).unwrap()
                else {
                    panic!("missing result for {id}");
                };
                assert_eq!(item.is_some(), shown, "{id} on turn {turn}");
                if let Some(node) = item {
                    let frame = &scene.item(node).unwrap().node;
                    assert_eq!((frame.x, frame.width), (40., 160.));
                }
            }
        }
    }
    check(CoreEngine::new(&plan, 7, measured()).unwrap());
    check(
        CoreEngine::<
            { LINKS.data.is_some() },
            { edits(&LINKS) },
            { routes(&LINKS) },
            { LINKS.selection() },
        >::product(&plan, 7, measured(), LINKS)
        .unwrap(),
    );
}
