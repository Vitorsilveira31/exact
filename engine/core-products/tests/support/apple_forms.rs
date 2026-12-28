use super::*;

#[path = "dials.rs"]
mod dials;
#[path = "modes.rs"]
mod modes;
#[path = "number_tokens.rs"]
mod number_tokens;

#[cfg(exact_native)]
#[test]
fn rotation_guard_selects_only_the_matching_keyed_arrow() {
    const WITH: Links = include!(concat!(env!("OUT_DIR"), "/rotation-query.with.rs"));
    const WITHOUT: Links = include!(concat!(env!("OUT_DIR"), "/rotation-query.without.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/rotation-query.plan"
    )))
    .unwrap();
    assert_eq!(WITH.selection() ^ WITHOUT.selection(), GUARD_CALLS);
    let inputs = || HostInputs {
        column: StyleColumn::Ios,
        ..measured()
    };
    let rejected = CoreEngine::<
        { WITHOUT.data.is_some() },
        { edits(&WITHOUT) },
        { routes(&WITHOUT) },
        { WITHOUT.selection() },
    >::product(&plan, 1, inputs(), WITHOUT)
    .err()
    .unwrap();
    assert!(rejected.contains("value.style.rotate"), "{rejected}");
    let mut selected = CoreEngine::<
        { WITH.data.is_some() },
        { edits(&WITH) },
        { routes(&WITH) },
        { WITH.selection() },
    >::product(&plan, 1, inputs(), WITH)
    .unwrap();
    let mut full = CoreEngine::new(&plan, 1, inputs()).unwrap();
    selected.open("/").unwrap();
    full.open("/").unwrap();
    let (mut actual, mut expected) = (Snapshot::default(), Snapshot::default());
    fn toggle(engine: &mut impl Engine) {
        let node = find(engine, "toggle");
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
    }
    for (turn, active) in ["North", "South", "North"].into_iter().enumerate() {
        if turn > 0 {
            toggle(&mut selected);
            toggle(&mut full);
        }
        drain_scene(&mut selected, &mut actual);
        drain_scene(&mut full, &mut expected);
        assert_eq!(actual.tables(), expected.tables());
        for name in ["North", "South"] {
            let node = find(&mut selected, name);
            let pose = actual
                .row::<exact_scene::Transform>(node)
                .map(|(r, _)| r.angle);
            assert_eq!(pose, (name == active).then_some(90.));
        }
    }
}

#[test]
fn grouped_button_uses_both_colours_of_a_computed_disabled_or_destructive() {
    use exact_kernel_style::style::roles;
    macro_rules! check {
        ($links:literal, $column:expr) => {
            check!(include!(concat!(env!("OUT_DIR"), $links)), $links, $column)
        };
        ($of:expr, $links:literal, $column:expr) => {{
            const LINKS: Links = $of;
            let plan = Plan::decode(include_bytes!(concat!(
                env!("OUT_DIR"),
                "/grouped-button.plan"
            )))
            .unwrap();
            let mut host = measured();
            host.column = $column;
            let mut engine = CoreEngine::<
                { LINKS.data.is_some() },
                { edits(&LINKS) },
                { routes(&LINKS) },
                { LINKS.selection() },
            >::product(&plan, 7, host, LINKS.in_column(StyleColumn::Web))
            .unwrap();
            engine.open("/").unwrap();
            let mut scene = Snapshot::default();
            let disabled = "-exact-tertiary-label";
            let mut heights = Vec::new();
            for (step, name) in [disabled, "AccentColor", disabled].into_iter().enumerate() {
                if step > 0 {
                    let node = find(&mut engine, ["toggle", "remove"][step - 1]);
                    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                    assert_eq!(engine.run(), Verdict::Accepted);
                }
                drain_scene(&mut engine, &mut scene);
                let mut ink = |id| {
                    let label = scene.item(find(&mut engine, id)).unwrap().children[0];
                    let (colour, _) = scene.row::<exact_scene::TextColour>(label).unwrap();
                    (colour.light, colour.dark)
                };
                let role = roles::role_of(roles::role(name).unwrap()).unwrap();
                assert_eq!(ink("send"), (role.light, role.dark), "{} {name}", $links);
                assert_eq!(ink("send") == ink("toggle"), name != disabled, "{}", $links);
                let red = roles::role_of(roles::role("-exact-system-red").unwrap()).unwrap();
                let (plain, remove) = (ink("toggle"), ink("remove"));
                let expected = [plain, (red.light, red.dark)][step % 2];
                assert_eq!(remove, expected, "{} {step}", $links);
                let mut height = |id| scene.item(find(&mut engine, id)).unwrap().node.height;
                assert_eq!(height("remove"), height("toggle"), "{} {step}", $links);
                heights.push(height("remove"));
            }
            heights
        }};
    }
    let release = check!("/grouped-button.links.rs", StyleColumn::Ios);
    let development = check!("/grouped-button.ios-development.rs", StyleColumn::Web);
    assert_eq!(development, release);
    let shared = check!(
        exact_core_link::apple_window(false, true),
        "the shared iOS host",
        StyleColumn::Web
    );
    assert_eq!(shared, release);
    let release = check!("/grouped-button.mac.rs", StyleColumn::Web);
    let development = check!("/grouped-button.mac-development.rs", StyleColumn::Web);
    assert_eq!(development, release);
    let shared = check!(
        exact_core_link::apple_window(true, true),
        "the shared Mac host",
        StyleColumn::Web
    );
    assert_eq!(shared, release);
}

/// Generated links read the opening gap of an optional header and the closing
/// gap of a windowed section with an optional footer.
#[test]
fn products_space_a_windowed_section_with_an_optional_footer() {
    macro_rules! check {
        ($links:literal, $column:expr) => {{
            const LINKS: Links = include!(concat!(env!("OUT_DIR"), $links));
            let plan = Plan::decode(include_bytes!(concat!(
                env!("OUT_DIR"),
                "/optional-footer.plan"
            )))
            .unwrap();
            let mut host = measured();
            host.column = $column;
            let mut engine = CoreEngine::<
                { LINKS.data.is_some() },
                { edits(&LINKS) },
                { routes(&LINKS) },
                { LINKS.selection() },
            >::product(&plan, 7, host, LINKS.in_column(StyleColumn::Web))
            .unwrap();
            engine.open("/").unwrap();
            let mut scene = Snapshot::default();
            drain_scene(&mut engine, &mut scene);
            // The second day has the footer, and then the last one has it. The space below the last
            // day is the margin that its footer chose.
            for (step, below) in [17.328125, 0.].into_iter().enumerate() {
                if step > 0 {
                    let node = find(&mut engine, "choose-2");
                    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                    assert_eq!(engine.run(), Verdict::Accepted);
                    drain_scene(&mut engine, &mut scene);
                }
                let frames = [0, 1, 2].map(|day| {
                    let node = find(&mut engine, &format!("day-{day}"));
                    let (_, y, _, height) = scene.window_frame(node).unwrap();
                    [y, y + height]
                });
                let list = find(&mut engine, "days");
                let (_, top, ..) = scene.window_frame(list).unwrap();
                let (extent, _) = scene.row::<exact_scene::ScrollExtent>(list).unwrap();
                let read = [
                    frames[1][0] - frames[0][1],
                    frames[2][0] - frames[1][1],
                    top + extent.height - frames[2][1],
                ];
                assert_eq!(read, [35., 35., below], "{} {step}", $links);
                let details = find(&mut engine, "details");
                let summary = find(&mut engine, "summary");
                let gap =
                    scene.window_frame(summary).unwrap().1 - scene.window_frame(details).unwrap().1;
                assert_eq!(gap, [35.328125, 0.][step], "{} {step}", $links);
            }
        }};
    }
    check!("/optional-footer.links.rs", StyleColumn::Ios);
    // Mac and Android sessions open in the web column.
    check!("/optional-footer.mac.rs", StyleColumn::Web);
    check!("/optional-footer.android.rs", StyleColumn::Web);
}

#[test]
fn identical_filter_arms_need_no_guard_calls() {
    const LINKS: Links = include!(concat!(env!("OUT_DIR"), "/blur-identical.with.rs"));
    let plan = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/blur-identical.plan"
    )))
    .unwrap();
    assert_eq!(LINKS.selection() & GUARD_CALLS, 0);
    let uikit = Links {
        native: Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST),
        ..LINKS
    };
    let gaps = uikit
        .admit_linked::<{ LINKS.data.is_some() }, { LINKS.selection() }>(&plan)
        .unwrap()
        .missing;
    assert!(gaps.is_empty(), "{gaps:?}");
}

#[test]
fn the_blur_guard_follows_keyed_labels_across_remounts() {
    const WITH: Links = include!(concat!(env!("OUT_DIR"), "/blur-query.with.rs"));
    const PLAIN: Links = include!(concat!(env!("OUT_DIR"), "/blur-query.without.rs"));
    let plan = Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/blur-query.plan"))).unwrap();
    assert_eq!(plan.component_uses.len(), 2);
    assert_eq!(WITH.selection() ^ PLAIN.selection(), GUARD_CALLS);
    let uikit = Links {
        native: Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST),
        ..WITH
    };
    assert!(PLAIN.styles.unwrap().display_scope.is_none());
    // Both bodies are linked. Only the empty prefix fits beside two names.
    let mut oversized = plan.clone();
    let prefix = plan
        .derives
        .iter()
        .position(|d| plan.str(d.name) == "prefix")
        .unwrap();
    let names = plan
        .slots
        .iter()
        .find(|s| plan.str(s.name) == "names")
        .unwrap();
    oversized.derives[prefix].body = names.init;
    let oversized = Plan::decode(&oversized.encode()).unwrap();
    let gaps = uikit
        .admit_linked::<{ WITH.data.is_some() }, { WITH.selection() }>(&oversized)
        .unwrap()
        .missing;
    assert_eq!(gaps, [("style-binding.computed".into(), 1)].into());
    const NONE: &exact_core_plan::StyleUnit = &exact_core_plan::StyleUnit {
        display_scope: None,
        ..*WITH.styles.unwrap()
    };
    const DISPLAY: &exact_core_plan::StyleUnit = &exact_core_plan::StyleUnit {
        display_scope: Some(exact_core_plan::display_in_scope::<false>),
        ..*NONE
    };
    for (styles, valid) in [
        (WITH.styles.unwrap(), true),
        (NONE, false),
        (DISPLAY, false),
    ] {
        let entry = Links {
            styles: Some(styles),
            ..uikit
        };
        let gaps = entry
            .admit_linked::<{ WITH.data.is_some() }, { WITH.selection() }>(&plan)
            .unwrap()
            .missing;
        if valid {
            assert!(gaps.is_empty(), "{gaps:?}");
        } else {
            assert_eq!(gaps.get("style-binding.computed"), Some(&2), "{gaps:?}");
        }
    }
    let missing = uikit
        .admit_linked::<{ WITH.data.is_some() }, { WITH.selection() & !GUARD_CALLS }>(&plan)
        .unwrap()
        .missing;
    assert_eq!(
        missing.get("style-binding.computed"),
        Some(&2),
        "{missing:?}"
    );
    #[cfg(exact_native)]
    {
        let mut inputs = measured();
        inputs.column = StyleColumn::Ios;
        let mut engine = CoreEngine::<
            { WITH.data.is_some() },
            { edits(&WITH) },
            { routes(&WITH) },
            { WITH.selection() },
        >::product(&plan, 1, inputs, uikit)
        .unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        for (press, radii) in [
            (None, Some([4., 0., 0., 0.])),
            (Some("swap"), Some([0., 4., 0., 0.])),
            (Some("change"), Some([0., 0., 0., 3.])),
            (Some("toggle"), None),
            (Some("change"), None),
            (Some("toggle"), Some([0., 4., 0., 0.])),
        ] {
            let keys = |engine: &mut _| ["Lake", "Peak"].map(|name| find(engine, name));
            let before = (press == Some("swap")).then(|| keys(&mut engine));
            if let Some(id) = press {
                let node = find(&mut engine, id);
                assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                assert_eq!(engine.run(), Verdict::Accepted);
            }
            drain_scene(&mut engine, &mut scene);
            if let Some(before) = before {
                assert_eq!(keys(&mut engine), before);
            }
            for (i, name) in ["Lake", "Peak", "Fixed", "Live"].into_iter().enumerate() {
                let q = Question::Find {
                    test_id: name.into(),
                };
                let Answered::Node(node) = engine.sync(q).unwrap() else {
                    panic!("missing result for {name}")
                };
                let actual = node.map(|id| {
                    scene
                        .row::<exact_scene::ForegroundBlur>(id)
                        .unwrap()
                        .0
                        .radius
                });
                assert_eq!(actual, radii.map(|r| r[i]), "{name} after {press:?}");
            }
        }
    }
}

#[test]
fn apple_grouped_cards_retain_the_window_ground_and_authored_fills() {
    const MAC: Links = include!(concat!(env!("OUT_DIR"), "/apple-form-mac.rs"));
    const IOS: Links = include!(concat!(env!("OUT_DIR"), "/apple-form-ios.rs"));
    const DEVELOPMENT: Links = include!(concat!(env!("OUT_DIR"), "/apple-form-mac-development.rs"));
    const SHARED: Links = exact_core_link::apple_window(true, true);
    let plan = Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/apple-form.plan"))).unwrap();
    const THEMED: Links = include!(concat!(env!("OUT_DIR"), "/apple-form-themed.rs"));
    let theme = Plan::decode(include_bytes!(concat!(
        env!("OUT_DIR"),
        "/apple-themed.plan"
    )))
    .unwrap();
    let solid = (0xffffffff, 0x1c1c1eff, 26.);
    let grey = (0xf2f2f7ff, 0x000000ff, 0.);
    let overlay = (0x00000008, 0xffffff08, 10.);
    for (plan, links, expected, ground) in [
        (
            &theme,
            Some(THEMED),
            (0xc8102eff, 0xc8102eff, 10.),
            (0xabcdeeff, 0xabcdeeff, 0.),
        ),
        (&plan, Some(IOS), solid, grey),
        (&plan, Some(MAC), overlay, (0, 0, 0.)),
        (&plan, Some(DEVELOPMENT), overlay, (0, 0, 0.)),
        (&plan, Some(SHARED), overlay, (0, 0, 0.)),
        (&plan, None, overlay, (0, 0, 0.)),
    ] {
        let mut inputs = measured();
        let mut engine = if let Some(links) = links {
            CoreEngine::product(plan, 1, inputs, links.in_column(StyleColumn::Web))
        } else {
            inputs.column = StyleColumn::Mac;
            CoreEngine::new(plan, 1, inputs)
        }
        .unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        drain_scene(&mut engine, &mut scene);
        let paint = |id| {
            scene
                .row::<exact_scene::Paint>(id)
                .map_or((0, 0, 0.), |(p, _)| {
                    (p.background_light, p.background_dark, p.top_left_x)
                })
        };
        let card = scene.parent(find(&mut engine, "item")).unwrap();
        let bare = scene.parent(find(&mut engine, "bare")).unwrap();
        assert_eq!(paint(card), expected);
        assert_eq!(paint(bare), (0, 0, 0.));
        assert_eq!(paint(find(&mut engine, "form")), ground);
        assert_eq!(paint(find(&mut engine, "custom")), grey);
        assert_eq!(paint(find(&mut engine, "authored")), solid);
    }
}

#[test]
fn uikit_length_aliases_match_the_direct_scale_in_generated_and_dynamic_links() {
    const DIRECT: Links = include!(concat!(env!("OUT_DIR"), "/direct.links.rs"));
    const ALIAS: Links = include!(concat!(env!("OUT_DIR"), "/alias.links.rs"));
    const OVERRIDE: Links = include!(concat!(env!("OUT_DIR"), "/override.links.rs"));
    let direct = include_bytes!(concat!(env!("OUT_DIR"), "/direct.plan"));
    let alias = include_bytes!(concat!(env!("OUT_DIR"), "/alias.plan"));
    let overridden = include_bytes!(concat!(env!("OUT_DIR"), "/override.plan"));

    for (column, radius, inset) in [(StyleColumn::Web, 12., 4.), (StyleColumn::Ios, 26., 5.)] {
        if cfg!(exact_native) && column == StyleColumn::Web {
            // Hostless native builds select UIKit through the iOS column.
            continue;
        }
        for (bytes, generated, expected) in [
            (direct.as_slice(), DIRECT, radius),
            (alias.as_slice(), ALIAS, radius),
            (overridden.as_slice(), OVERRIDE, 18.),
        ] {
            let plan = Plan::decode(bytes).unwrap();
            for links in [
                generated.in_column(column),
                exact_core_link::dynamic(column),
            ] {
                #[cfg(not(exact_native))]
                let links = Links {
                    native: Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST),
                    ..links
                };
                let mut inputs = measured();
                inputs.column = StyleColumn::Ios;
                let mut engine = CoreEngine::selected(&plan, 1, inputs, links).unwrap();
                engine.open("/").unwrap();
                let mut scene = Snapshot::default();
                for size in [16., 80.] {
                    let viewport = Viewport {
                        width: size,
                        height: size,
                        ..VIEWPORT
                    };
                    assert_eq!(engine.resize(viewport), Verdict::Accepted);
                    drain_scene(&mut engine, &mut scene);
                    let root = scene.roots()[0];
                    let card = scene.item(root).unwrap();
                    assert_eq!([card.node.width, card.node.height], [size; 2]);
                    assert_eq!(scene.item(card.children[0]).unwrap().node.x, inset);
                    let (paint, _) = scene.row::<exact_scene::Paint>(root).unwrap();
                    let corners = [
                        [paint.top_left_x, paint.top_left_y],
                        [paint.top_right_x, paint.top_right_y],
                        [paint.bottom_right_x, paint.bottom_right_y],
                        [paint.bottom_left_x, paint.bottom_left_y],
                    ];
                    assert_eq!(corners, [[expected; 2]; 4], "{column:?} at {size}");
                }
            }
        }
    }
}
