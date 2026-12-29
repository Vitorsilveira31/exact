//! What a new text measures, saves and solves.

use super::*;

#[test]
fn text_replacements_save_only_the_old_label_until_another_property_changes() {
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
    registry.register_measured_leaves();
    let mut driver = crate::CoreLayoutDriver::new(registry, None);
    let id = SlotId::initial(0);
    driver.begin();
    assert!(driver
        .mount(
            id,
            None,
            LayoutKind::Text,
            &ComputedStyle::default(),
            "before",
            Some(Constraints::new(6400, 6400)),
        )
        .unwrap());
    while !driver.commit() {}
    // Start with a fixed label waiting for its next measurement.
    let key = crate::slot_key(id);
    driver.nodes.find_mut(&key).unwrap().leaf_stale = true;
    let before = driver.state_text();
    driver.begin();
    for text in ["first", "", "last"] {
        assert!(driver.set_text(id, text).unwrap());
    }
    assert!(
        driver.meta_saved.is_empty(),
        "a text edit cloned the whole box"
    );
    assert_eq!(driver.undo.len(), 1);
    assert!(!driver.nodes.find(&key).unwrap().leaf_stale);
    driver.set_kind(id, LayoutKind::AbsentText).unwrap();
    assert!(driver.set_text(id, "after kind change").unwrap());
    assert_eq!(driver.undo.len(), 2);
    while driver.rollback().is_none() {}
    assert_eq!(driver.state_text(), before);
    assert!(driver.nodes.find(&key).unwrap().leaf_stale);

    driver.begin();
    driver.set_kind(id, LayoutKind::AbsentText).unwrap();
    assert!(driver.set_text(id, "covered by the box").unwrap());
    assert_eq!(driver.undo.len(), 1);
    while driver.rollback().is_none() {}
    assert_eq!(driver.state_text(), before);
}

#[test]
fn a_text_replacement_matching_the_only_offer_avoids_a_solve() {
    for (hide_parent, clamp) in [(false, 0), (true, 2)] {
        let attempts = Rc::new(Cell::new(0));
        let errors = attempts.clone();
        let measure = Rc::new(move |r: &TextRequest<'_>| {
            assert_eq!(r.typography.clamp, clamp);
            if r.text == "hidden" {
                return [0., f32::NAN, 0.];
            }
            if r.text == "refuse once" {
                let n = errors.get();
                errors.set(n + 1);
                if n == 0 {
                    return [0., f32::NAN, 0.];
                }
            }
            let height = match r.text {
                "second" if r.width < 60. => 32.,
                "taller" => 24.,
                _ => 16.,
            };
            let baseline = if r.text == "raised" { 12. } else { 14. };
            [r.text.len() as f32 * 10., height, baseline]
        });
        let mut session = SessionInputs {
            measure: Some(measure),
            ..SessionInputs::from(1)
        }
        .session();
        session.set_layout_driver(Some(
            with_typography(crate::driver_block_without_inline()).unwrap(),
        ));
        let mut root = SlotId::initial(0);
        let mut text = SlotId::initial(0);
        session
            .turn(|turn| {
                root = turn.layout_node(
                    "root",
                    None,
                    LayoutKind::Container,
                    Constraints::new(200 * 64, 100 * 64),
                    Default::default(),
                )?;
                text = turn.layout_node(
                    "text",
                    Some(root),
                    LayoutKind::Text,
                    Constraints::default(),
                    Default::default(),
                )?;
                if clamp != 0 {
                    turn.set_style_value(
                        text,
                        StylePropId::LINE_CLAMP,
                        Some(StyleOperand::Value(StyleValue::Integer(clamp))),
                    )?;
                }
                turn.set_text(text, "first")
            })
            .unwrap();
        let before = session.layout_output(text).unwrap();
        session.turn(|turn| turn.set_text(text, "second")).unwrap();
        assert_eq!(session.layout_output(text).unwrap(), before);
        // A release build counts nothing.
        #[cfg(debug_assertions)]
        {
            let work = session.layout_counters();
            assert_eq!(work.host_measurements, 1);
            assert_eq!(work.solver_work, 0, "matched text repeated its solve");
        }
        assert!(session
            .turn(|turn| turn.set_text(text, "refuse once"))
            .is_err());
        assert_eq!(attempts.get(), 1);
        assert_eq!(session.layout_output(text).unwrap(), before);

        // The previous replacement must still be installed after rollback.
        for (width, height) in [(50, 32), (200, 16)] {
            session
                .turn(|turn| turn.constrain_root(root, Constraints::new(width * 64, 100 * 64)))
                .unwrap();
            let out = session.layout_output(text).unwrap();
            assert_eq!(out.rect.width, width * 64);
            assert_eq!(out.rect.height, height * 64);
        }
        session.turn(|turn| turn.set_text(text, "raised")).unwrap();
        assert_eq!(session.layout_output(text).unwrap().baseline, 12 * 64);
        // The fresh source has a single offer again. A baseline change alone
        // needs a new fragment, even at the same width and height.
        session.turn(|turn| turn.set_text(text, "normal")).unwrap();
        #[cfg(debug_assertions)]
        assert!(session.layout_counters().solver_work > 0);
        assert_eq!(session.layout_output(text).unwrap().baseline, 14 * 64);
        session.turn(|turn| turn.set_text(text, "taller")).unwrap();
        assert_eq!(session.layout_output(text).unwrap().rect.height, 24 * 64);

        session.turn(|turn| turn.set_text(text, "first")).unwrap();
        // The old width would fit the next label on one line. A changed
        // constraint in the same turn gives the label a different offer.
        session
            .turn(|turn| {
                turn.set_text(text, "second")?;
                turn.constrain_root(root, Constraints::new(50 * 64, 100 * 64))
            })
            .unwrap();
        assert_eq!(session.layout_output(text).unwrap().rect.height, 32 * 64);

        // Once a node leaves the accepted layout, its old offer is stale.
        session
            .turn(|turn| {
                turn.set_style_value(
                    if hide_parent { root } else { text },
                    StylePropId::DISPLAY,
                    Some(StyleOperand::Value(StyleValue::Display(
                        exact_core::style_ir::Display::None,
                    ))),
                )
            })
            .unwrap();
        session.turn(|turn| turn.set_text(text, "hidden")).unwrap();
        #[cfg(debug_assertions)]
        assert_eq!(session.layout_counters().host_measurements, 0);
    }
}

#[test]
fn a_second_width_an_intrinsic_answer_or_a_line_past_the_box_disqualifies_a_text_offer() {
    let u = |n| LayoutUnit::from_raw(n * 64);
    let leaf = || {
        CoreLeaf::new(
            LayoutKind::Text,
            DriverText::from_owned("a b c".into()),
            font_size(LayoutKind::Text, &ComputedStyle::default()),
            Default::default(),
            Default::default(),
        )
    };
    let wide = leaf();
    wide.measure([Some(u(10)), None]).unwrap();
    assert!(wide.text_offer(None).unwrap().is_some());
    let (width, mut line) = wide.at_width.get().unwrap();
    line.width = width + 2;
    wide.at_width.set(Some((width, line)));
    assert!(wide.text_offer(None).unwrap().is_none());
    for second in [Some(u(90)), None] {
        let leaf = leaf();
        assert!(leaf.text_offer(None).unwrap().is_none());
        let width = Some(u(100));
        let natural = leaf.measure([width, None]).unwrap();
        leaf.measure([width, Some(u(1))]).unwrap();
        let offer = leaf.text_offer(None).unwrap().unwrap();
        assert_eq!(offer, [u(100), natural.size[1], natural.baseline.unwrap()]);
        leaf.measure([second, None]).unwrap();
        leaf.measure([width, None]).unwrap();
        assert!(leaf.text_offer(None).unwrap().is_none());
    }
}

#[test]
fn text_offers_cannot_alias_saved_rows_across_flushes() {
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
    registry.register_measured_leaves();
    let mut driver = crate::CoreLayoutDriver::new(registry, None);
    let [root, a, b] = [0, 1, 2].map(SlotId::initial);
    let source = TextSource::default();
    driver.begin();
    driver
        .mount(
            root,
            None,
            LayoutKind::Container,
            &ComputedStyle::default(),
            "",
            Some(Constraints::new(6400, 6400)),
        )
        .unwrap();
    let mut label = ComputedStyle::default();
    label.width = StyleValue::Length(100 * 64);
    for (id, text) in [(a, "A"), (b, "B\nB")] {
        driver
            .mount(id, Some(root), LayoutKind::Text, &label, text, None)
            .unwrap();
    }
    driver.flush_sync(&source, &mut |_| Ok(())).unwrap();
    while !driver.commit() {}
    driver.settle();
    let post = |driver: &mut crate::CoreLayoutDriver, id, text: &str| {
        let (_, key) = driver.solver_box(id).unwrap();
        let leaf = CoreLeaf::new(
            LayoutKind::Text,
            DriverText::from_owned(text.into()),
            font_size(LayoutKind::Text, &label),
            driver.measurer.clone(),
            driver.asked.clone(),
        );
        driver.job.txn_set_leaf(key, Some(Rc::new(leaf)));
    };
    let before = driver.state_text();
    for repeat in [false, true] {
        driver.begin();
        post(&mut driver, a, "first");
        if !repeat {
            post(&mut driver, b, "two\nlines");
            let stats = driver.flush_sync(&source, &mut |_| Ok(())).unwrap();
            assert_eq!(stats.solver_work, 0);
        }
        post(&mut driver, b, "one");
        if repeat {
            post(&mut driver, a, "last");
        }
        let mut deltas = Vec::new();
        let stats = driver
            .flush_sync(&source, &mut |delta| {
                deltas.push(delta);
                Ok(())
            })
            .unwrap();
        assert!(stats.solver_work > 0);
        assert!(deltas.iter().any(|d| d.id == b));
        while driver.rollback().is_none() {}
        assert_eq!(driver.state_text(), before);
    }
}

#[test]
fn a_fitting_flex_label_defers_its_minimum_until_shrink() {
    let requests = Rc::new(RefCell::new(Vec::new()));
    let seen = requests.clone();
    let mut session = SessionInputs {
        measure: Some(Rc::new(move |r: &TextRequest<'_>| {
            seen.borrow_mut().push((r.min_content, r.width));
            if r.text == "not valid" && r.min_content {
                [f32::NAN, 40., 15.]
            } else if r.min_content || r.width < 96. {
                [48., 40., 15.]
            } else {
                [96., 20., 15.]
            }
        })),
        ..SessionInputs::from(1)
    }
    .session();
    session.set_layout_driver(Some(Box::new(crate::inspectable_driver())));
    let mut row = SlotId::initial(0);
    let mut text = row;
    let width = |n: f32| Some(StyleOperand::Value(StyleValue::Points(n.to_bits())));
    session
        .turn(|t| {
            row = t.layout_node(
                "row",
                None,
                LayoutKind::ButtonBox,
                Constraints::new(240 * 64, 80 * 64),
                Default::default(),
            )?;
            t.set_style_value(
                row,
                StylePropId::DISPLAY,
                Some(StyleOperand::Value(StyleValue::Display(
                    exact_core::style_ir::Display::Flex,
                ))),
            )?;
            t.set_style_value(row, StylePropId::WIDTH, width(200.))?;
            text = t.layout_node(
                "text",
                Some(row),
                LayoutKind::Text,
                Constraints::default(),
                Default::default(),
            )?;
            t.set_text(text, "word word")
        })
        .unwrap();
    assert_eq!(session.layout_output(text).unwrap().rect.width, 96 * 64);
    assert_eq!(*requests.borrow(), [(false, f32::INFINITY)]);
    session
        .turn(|t| t.set_style_value(row, StylePropId::WIDTH, width(30.)))
        .unwrap();
    assert_eq!(session.layout_output(text).unwrap().rect.width, 48 * 64);
    assert_eq!(session.layout_output(text).unwrap().rect.height, 40 * 64);
    assert!(requests.borrow().iter().any(|request| request.0));
    assert_eq!(
        requests
            .borrow()
            .iter()
            .filter(|request| request.1.is_infinite())
            .count(),
        1
    );
    session
        .turn(|t| t.set_style_value(row, StylePropId::WIDTH, width(200.)))
        .unwrap();
    assert_eq!(session.layout_output(text).unwrap().rect.width, 96 * 64);
    session
        .turn(|t| t.set_style_value(text, StylePropId::MAX_WIDTH, width(70.)))
        .unwrap();
    assert_eq!(session.layout_output(text).unwrap().rect.width, 70 * 64);
    session
        .turn(|t| t.set_style_value(text, StylePropId::MIN_WIDTH, width(100.)))
        .unwrap();
    let prior = session.layout_output(text).unwrap();
    assert_eq!(prior.rect.width, 100 * 64);
    let result = session.turn(|t| {
        t.set_style_value(text, StylePropId::MIN_WIDTH, None)?;
        t.set_style_value(text, StylePropId::MAX_WIDTH, None)?;
        t.set_style_value(row, StylePropId::WIDTH, width(30.))?;
        t.set_text(text, "not valid")
    });
    assert!(result.is_err());
    assert_eq!(session.layout_output(text).unwrap(), prior);
}
