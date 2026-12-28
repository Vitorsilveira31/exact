use super::*;

#[test]
fn list_length_selects_a_calculated_width_on_mount_and_update() {
    const WITH: Links = include!(concat!(env!("OUT_DIR"), "/card-width.with.rs"));
    const WITHOUT: Links = include!(concat!(env!("OUT_DIR"), "/card-width.without.rs"));
    let plan = Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/card-width.plan"))).unwrap();

    fn check(mut engine: impl Engine) {
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        drain_scene(&mut engine, &mut scene);
        let cards = find(&mut engine, "cards");
        assert!(scene.item(cards).unwrap().children.is_empty());
        for (action, count, width) in [("show", 2, 294.), ("shrink", 1, 342.)] {
            let node = find(&mut engine, action);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted, "{action}");
            drain_scene(&mut engine, &mut scene);
            let rows = &scene.item(cards).unwrap().children;
            assert_eq!(rows.len(), count);
            for &row in rows {
                assert_eq!(scene.item(row).unwrap().node.width, width);
            }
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
    assert_eq!(WITH.selection() ^ WITHOUT.selection(), GUARD_CALLS);
}

#[test]
fn computed_box_math_mounts_a_fixed_template_without_other_styles() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/row-math.links.rs"));
    let plan = Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/row-math.plan"))).unwrap();
    let mut product = CoreEngine::<
        { L.data.is_some() },
        { edits(&L) },
        { routes(&L) },
        { L.selection() },
    >::product(&plan, 7, measured(), L)
    .unwrap();
    product.open("/").unwrap();
    let mut scene = Snapshot::default();
    drain_scene(&mut product, &mut scene);
    let row = find(&mut product, "row");
    assert_eq!(scene.item(row).unwrap().node.width, 226.);
}

#[test]
fn computed_box_math_matches_dynamic_layout_on_mount_and_update() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/box-math.links.rs"));
    let plan = Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/box-math.plan"))).unwrap();
    assert_eq!(plan.component_uses.len(), 2);
    let mut dynamic = CoreEngine::new(&plan, 7, measured()).unwrap();
    let mut product = CoreEngine::<
        { L.data.is_some() },
        { edits(&L) },
        { routes(&L) },
        { L.selection() },
    >::product(&plan, 7, measured(), L)
    .unwrap();

    let mut scenes = [Snapshot::default(), Snapshot::default()];
    for step in 0..2 {
        fn advance(engine: &mut impl Engine, scene: &mut Snapshot, step: usize) {
            fn press(engine: &mut impl Engine, id: &str) {
                let node = find(engine, id);
                assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                assert_eq!(engine.run(), Verdict::Accepted);
            }
            if step == 0 {
                engine.open("/").unwrap();
            } else {
                press(engine, "update");
            }
            drain_scene(engine, scene);
            press(engine, "save");
            press(engine, "join");
            drain_scene(engine, scene);
        }
        advance(&mut dynamic, &mut scenes[0], step);
        advance(&mut product, &mut scenes[1], step);
        for (id, widths) in [
            ("third", [97.453125, 0.]),
            ("eighth", [48., 35.]),
            ("cap", [9.1875, 106.65625]),
            ("root", [7.796875, 0.]),
            ("first", [169.1875, 301.6875]),
            ("after", [142.796875, 10.296875]),
            ("derive", [70.796875, 0.]),
            ("call", [5., 5.]),
            ("zero", [9.1875, 141.6875]),
            ("compare", [0., 0.]),
            ("bounds", [9.1875, 106.65625]),
            ("precision", [1., 0.]),
            ("choice", [184., 17.]),
            ("saved", [95., 113.]),
            ("local", [100., 143.]),
            ("option", [158., 145.]),
            ("scale", [304., 15.]),
            ("guard", [161.1875, 151.390625]),
            ("local-guard", [166.59375, 156.796875]),
            ("matched", [174., 161.]),
            ("second", [183.59375, 170.59375]),
            ("nested", [180.390625, 167.390625]),
            ("selected", [186.796875, 10.]),
            ("field", [158., 145.]),
            ("pane", [198., 185.]),
            ("child", [238., 225.]),
            ("filtered", [158., 145.]),
            ("received", [158., 145.]),
            ("inner", [176., 136.]),
            ("unit", [13., 28.]),
            ("arm", [32., 141.6875]),
            ("function", [2., 32.]),
            ("late", [10., 141.796875]),
            ("joined", [158., 145.]),
            ("percent", [30., 238.]),
            ("rem", [32., 253.]),
            ("viewport", [7.796875, 58.5]),
            ("points", [3.65625, 21.]),
            ("lines", [41.796875, 307.]),
            ("columns", [16., 120.]),
            ("zero-percent", [40., 40.]),
            ("zero-scaled", [40., 40.]),
            ("bare-percent", [40., 40.]),
            ("quotient", [160., 21.328125]),
            ("factor", [16., 120.]),
            ("margin", [92., 105.]),
            ("basis", [12., 25.]),
            ("indefinite", [40., 40.]),
            ("title", [40., 40.]),
            ("bound", [158., 145.]),
            ("release", [298., 285.]),
            ("release-cap", [29.1875, 132.]),
        ] {
            let frame = |scene: &Snapshot, key| {
                let n = scene.item(key).unwrap().node;
                [n.x, n.y, n.width, n.height]
            };
            let want = frame(&scenes[0], find(&mut dynamic, id));
            let got = frame(&scenes[1], find(&mut product, id));
            assert_eq!(got, want, "{id} at step {step}");
            assert_eq!(got[2], widths[step], "{id} at step {step}");
            match id {
                "call" => assert_eq!(got[..2], [[150.796875, 1.], [18.296875, -131.5]][step]),
                "zero" => assert_eq!(got[3], [16., 19.][step]),
                "indefinite" | "title" | "zero-percent" | "zero-scaled" | "bare-percent" => {
                    assert_eq!(got[3], 32.)
                }
                "bounds" => assert_eq!(got[3], [8., 15.][step]),
                "compare" => assert_eq!(got[3], [9.1875, 141.6875][step]),
                _ => {}
            }
        }
    }
}

// Hostless native builds select UIKit through the iOS column.
#[cfg(not(exact_native))]
#[test]
fn a_chosen_theme_length_in_an_ios_product_is_as_long_as_a_written_one() {
    const LINKS: Links = include!(concat!(env!("OUT_DIR"), "/theme-choice.with.rs"));
    let plan = include_bytes!(concat!(env!("OUT_DIR"), "/theme-choice.plan"));
    let plan = Plan::decode(plan).unwrap();
    let ios = Links {
        native: Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST),
        ..LINKS.in_column(StyleColumn::Ios)
    };
    for (links, length) in [
        (ios, 20.),
        (exact_core_link::apple_window(false, false), 20.),
        (exact_core_link::dynamic(StyleColumn::Web), 24.),
    ] {
        let mut inputs = measured();
        inputs.column = links.style_column.unwrap();
        let mut engine = CoreEngine::selected(&plan, 7, inputs, links).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        drain_scene(&mut engine, &mut scene);
        for id in ["written", "closed", "open", "sum"] {
            let node = find(&mut engine, id);
            let height = length + if id == "sum" { 1. } else { 0. };
            assert_eq!(scene.item(node).unwrap().node.height, height, "{id}");
        }
    }
}

#[test]
fn computed_scroll_padding_credits_only_the_safe_area() {
    const LINKS: Links = include!(concat!(env!("OUT_DIR"), "/scroll-padding.with.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/scroll-padding.plan"
    )))
    .unwrap();
    let mut engine = CoreEngine::<
        { LINKS.data.is_some() },
        { edits(&LINKS) },
        { routes(&LINKS) },
        { LINKS.selection() },
    >::product(&plan, 7, measured(), LINKS)
    .unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    drain_scene(&mut engine, &mut scene);
    let port = find(&mut engine, "port");
    let mut sample = ViewportSample::from_viewport(VIEWPORT);
    sample.safe_area.top = 34.;
    assert_eq!(engine.resize_with_sample(sample), Verdict::Accepted);
    drain_scene(&mut engine, &mut scene);
    let value = engine
        .navigation_clearance(scene.header.revision, port)
        .unwrap();
    assert_eq!(
        (value.padding.top, value.credit.top, value.edges),
        (41., 34., 1)
    );
}

/// Open the app and press each button in turn, reading one coordinate of the nodes after each step.
fn trace(
    mut engine: impl Engine,
    presses: &[&str],
    ids: &[&str],
    read: fn(&Snapshot, Node) -> f32,
) -> Vec<Vec<f32>> {
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut steps = Vec::new();
    for press in std::iter::once(None).chain(presses.iter().map(Some)) {
        if let Some(id) = press {
            let node = find(&mut engine, id);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted, "{id}");
        }
        drain_scene(&mut engine, &mut scene);
        steps.push(
            ids.iter()
                .map(|id| read(&scene, find(&mut engine, id)))
                .collect(),
        );
    }
    steps
}

/// A product keeps the number apart from the written terms, and must add them in the same order
/// and precision as the parser that reads the finished text.
#[test]
fn terms_near_the_largest_number_match_the_full_engine() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/extreme-math.links.rs"));
    let plan = include_bytes!(concat!(env!("OUT_DIR"), "/extreme-math.plan"));
    let plan = Plan::decode(plan).unwrap();
    let presses = ["small", "uneven", "huge", "negative", "small"];
    let ids = [
        "inset",
        "ordered",
        "clamped",
        "undefined",
        "between",
        "both",
        "relative",
        "infinite",
        "zeroed",
        "percent",
        "below",
        "signed",
    ];
    let top = |scene: &Snapshot, node| scene.item(node).unwrap().node.y;
    const LARGEST: f32 = 33554432.;
    let expected = [
        [16., 0., 40., 0., 0., 23., 0., 0., 5., 19., 20., 4.],
        [4., 0., 40., 0., 0., 10., 0., 0., 5., 6., 33., 4.],
        [LARGEST, 0., 40., 0., 0., LARGEST, 0., 0., 5., 39., 2., 4.],
        [
            LARGEST, LARGEST, 40., 0., 0., LARGEST, LARGEST, 40., 0., 39., 2., 0.,
        ],
        [4., 0., 1., 0., 0., 0., 0., 0., 5., 0., 39., 0.],
        [4., 0., 40., 0., 0., 10., 0., 0., 5., 6., 33., 4.],
    ];
    let full = CoreEngine::new(&plan, 7, measured()).unwrap();
    assert_eq!(trace(full, &presses, &ids, top), expected);
    let product = || {
        CoreEngine::<{ L.data.is_some() }, { edits(&L) }, { routes(&L) }, { L.selection() }>::product(
            &plan,
            7,
            measured(),
            L,
        )
        .unwrap()
    };
    assert_eq!(trace(product(), &presses, &ids, top), expected);

    let mut engine = product();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    for step in 0..=presses.len() {
        drain_scene(&mut engine, &mut scene);
        let label = find(&mut engine, "count");
        assert_eq!(
            scene.name(label).as_deref(),
            Some(&*format!("Count {step}"))
        );
        if let Some(press) = presses.get(step) {
            let node = find(&mut engine, press);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted, "{press}");
        }
    }
}

/// The Mac takes `compact` with its ordinary spacing, however the list reaches it.
#[test]
fn a_compact_mac_list_keeps_its_top_space_when_a_class_restores_it() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/compact-top.links.rs"));
    let plan = include_bytes!(concat!(env!("OUT_DIR"), "/compact-top.plan"));
    let plan = Plan::decode(plan).unwrap();
    let product = CoreEngine::<
        { L.data.is_some() },
        { edits(&L) },
        { routes(&L) },
        { L.selection() },
    >::product(&plan, 7, measured(), L.in_column(StyleColumn::Web))
    .unwrap();
    let top = |scene: &Snapshot, node| {
        let above = std::iter::successors(Some(node), |&node| scene.parent(node));
        above.map(|node| scene.item(node).unwrap().node.y).sum()
    };
    let steps = trace(product, &["toggle", "toggle"], &["written", "chosen"], top);
    // Each card starts 35 points into its list. Only Padded adds 50 points above it.
    assert_eq!(steps, [[79., 199.], [79., 249.], [79., 199.]]);
}

/// A generic product reads a chosen theme length in the column that it is emitted for. The hosts
/// that open one use a column with the same spacing.
#[test]
fn a_choice_between_a_theme_length_and_a_live_one_follows_state() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/theme-or-live.links.rs"));
    let plan = include_bytes!(concat!(env!("OUT_DIR"), "/theme-or-live.plan"));
    let plan = Plan::decode(plan).unwrap();
    let presses = ["toggle", "grow", "toggle"];
    let ids = ["sum", "number"];
    let width = |scene: &Snapshot, node| scene.item(node).unwrap().node.width;
    let expected = [[24., 24.], [11., 10.], [31., 30.], [24., 24.]];
    for column in [
        StyleColumn::Web,
        StyleColumn::Neutral,
        StyleColumn::Material,
    ] {
        let host = || HostInputs {
            column,
            ..measured()
        };
        let full = CoreEngine::new(&plan, 7, host()).unwrap();
        assert_eq!(trace(full, &presses, &ids, width), expected, "{column:?}");
        let product = CoreEngine::<
            { L.data.is_some() },
            { edits(&L) },
            { routes(&L) },
            { L.selection() },
        >::product(&plan, 7, host(), L.in_column(column))
        .unwrap();
        assert_eq!(
            trace(product, &presses, &ids, width),
            expected,
            "{column:?}"
        );
    }
}

/// One sum can hold two live numbers in one unit.
#[test]
fn a_sum_of_two_live_numbers_follows_both() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/live-lengths.links.rs"));
    let plan = include_bytes!(concat!(env!("OUT_DIR"), "/live-lengths.plan"));
    let plan = Plan::decode(plan).unwrap();
    let presses = ["first", "second", "both"];
    let ids = ["sum", "rest", "scaled", "single"];
    let width = |scene: &Snapshot, node| scene.item(node).unwrap().node.width;
    let expected = [[10., 4.], [30., 4.], [30., -6.], [12., 8.]].map(|[n, m]| {
        let rem = 17.;
        [n + m, 390. - n - m, 2. * (n - m) * rem, n]
    });
    let full = CoreEngine::new(&plan, 7, measured()).unwrap();
    assert_eq!(trace(full, &presses, &ids, width), expected);
    let product = CoreEngine::<
        { L.data.is_some() },
        { edits(&L) },
        { routes(&L) },
        { L.selection() },
    >::product(&plan, 7, measured(), L.in_column(StyleColumn::Web))
    .unwrap();
    assert_eq!(trace(product, &presses, &ids, width), expected);
}

fn copied_length(engine: &mut impl Engine, steps: &[(&[&str], f32)]) {
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    drain_scene(engine, &mut scene);
    for &(presses, x) in steps {
        for id in presses {
            let node = find(engine, id);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted, "{id}");
            drain_scene(engine, &mut scene);
        }
        let mut bounds = |id: &str| {
            let b = scene.item(find(engine, id)).unwrap().node;
            [b.x, b.y, b.width, b.height]
        };
        let literal = bounds(&format!("literal-{x}"));
        assert_eq!(literal[0], x);
        assert_eq!(bounds("box"), literal);
    }
}

const DATA: Links = include!(concat!(env!("OUT_DIR"), "/copied-insets.with.rs"));

fn data_insets(
) -> CoreEngine<{ DATA.data.is_some() }, { edits(&DATA) }, { routes(&DATA) }, { DATA.selection() }>
{
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/copied-insets.plan"
    )))
    .unwrap();
    CoreEngine::product(&plan, 7, measured(), DATA).unwrap()
}

#[test]
fn copied_length_from_record() {
    copied_length(
        &mut data_insets(),
        &[(&["record"], 40.), (&["record"], 41.)],
    );
}

#[test]
fn copied_length_from_list() {
    let mut engine = data_insets();
    copied_length(&mut engine, &[(&["list"], 42.), (&["list"], 43.)]);
    // The build cannot tell that the action reaches the entry without a reader.
    let node = find(&mut engine, "list");
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::CommitRefused);
    let error = engine.turn_error(Verdict::CommitRefused);
    assert!(
        error.contains("`left`") && error.contains("testId \"box\""),
        "{error}"
    );
}

#[test]
fn copied_length_from_picker() {
    const L: Links = include!(concat!(env!("OUT_DIR"), "/picker-inset.with.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/picker-inset.plan"
    )))
    .unwrap();
    let mut product = CoreEngine::<
        { L.data.is_some() },
        { edits(&L) },
        { routes(&L) },
        { L.selection() },
    >::product(&plan, 7, measured(), L)
    .unwrap();
    copied_length(
        &mut product,
        &[(&["pick", "first"], 44.), (&["pick", "second"], 45.)],
    );
}

#[test]
fn an_invalid_height_clears_only_the_declaration() {
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/invalid-height.plan"
    )))
    .unwrap();

    fn check(engine: &mut impl Engine, kind: &str) {
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        drain_scene(engine, &mut scene);
        let label = find(engine, "label");
        let boxes = ["box", "pixels", "number"].map(|id| find(engine, id));
        for (press, name, heights, font) in [
            ("grow", "Size 2", [34., 2., 2.], 34.),
            ("negative", "Size -1", [13., 12., 11.], 19.),
            ("restore", "Size 3", [51., 3., 3.], 51.),
        ] {
            let node = find(engine, press);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted, "{kind} {press}");
            drain_scene(engine, &mut scene);
            assert_eq!(scene.name(label).as_deref(), Some(name), "{kind} {press}");
            assert_eq!(
                boxes.map(|node| scene.item(node).unwrap().node.height),
                heights,
                "{kind} {press}"
            );
            assert_eq!(
                scene.row::<exact_scene::Font>(label).unwrap().0.size,
                font,
                "{kind} {press}"
            );
        }
    }

    let mut full = CoreEngine::new(&plan, 7, measured()).unwrap();
    check(&mut full, "full");
    assert_eq!(full.journal_lines().len(), 4);
    macro_rules! product {
        ($file:literal, $column:expr) => {{
            const L: Links = include!(concat!(env!("OUT_DIR"), "/invalid-height.", $file, ".rs"));
            let host = HostInputs {
                column: $column,
                ..measured()
            };
            let mut product = CoreEngine::<
                { L.data.is_some() },
                { edits(&L) },
                { routes(&L) },
                { L.selection() },
            >::product(&plan, 7, host, L)
            .unwrap();
            check(&mut product, $file);
            assert_eq!(product.journal_lines(), full.journal_lines());
            L
        }};
    }
    product!("links", StyleColumn::Ios);
    product!("mac", StyleColumn::Web);
    let android = product!("android", StyleColumn::Web);

    // A missing reader must still refuse the value, even when the text starts with a minus.
    use exact_core_plan::{vocab::StyleId, BindingKey};
    use exact_plan::Value;
    let binding = plan
        .bindings
        .iter()
        .find(|b| b.is_style(StyleId::Height) && exact_core_plan::literal_value(&plan, b).is_none())
        .unwrap();
    let read = |v: &Value| (android.styles.unwrap().parse)(&plan, &binding, v);
    let fractional = Value::str("-0.5px");
    let expected = exact_core_link::parse_style(&plan, &binding, &fractional).unwrap();
    assert_eq!(read(&fractional), Some(expected));
    for text in ["-unknown", "-1qu", "calc(1px + 1vw)", "-0.001%"] {
        assert_eq!(read(&Value::str(text)), None, "{text}");
    }
}
