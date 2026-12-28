use super::*;

#[test]
fn tier2_multi_run_survives_display_none_clears_on_set_text_and_set_kind_and_syncs_style() {
    use exact_core::style_ir::{StyleIr, StyleOperand, StylePropId, StyleRule, StyleValue};
    let shaper_rc = Rc::new(RefCell::new(DeterministicShaper::default()));
    let mut driver = driver_all_with_inline(shaper_rc);
    let root = SlotId::initial(1);
    let text = SlotId::initial(2);
    let mut base = ComputedStyle::default();
    base.font_size = 16 * 64;
    let space = Constraints::new(120 * 64, 400 * 64);
    let make_runs = || {
        [("Hello ", 400), ("beautiful world", 700)].map(|(text, weight)| OwnedTextRun {
            text: text.into(),
            size: 16.,
            weight,
            ..Default::default()
        })
    };
    let source = TextSource::default();
    let flush = |d: &mut Box<dyn LayoutDriver>| -> Vec<LayoutDelta> {
        let mut out = Vec::new();
        d.flush_sync(&source, &mut |delta| {
            out.push(delta);
            Ok(())
        })
        .unwrap();
        out
    };

    let commit = |d: &mut Box<dyn LayoutDriver>| {
        while !d.commit() {}
    };

    driver.begin();
    assert!(driver
        .mount(root, None, LayoutKind::Container, &base, "", Some(space))
        .unwrap());
    assert!(driver
        .mount(text, Some(root), LayoutKind::Text, &base, "", None)
        .unwrap());
    driver
        .set_text_runs(text, Some(Box::new(make_runs())))
        .unwrap();
    let deltas = flush(&mut driver);
    commit(&mut driver);
    let shown_h = deltas
        .iter()
        .find(|d| d.id == text)
        .expect("initial multi-run delta")
        .rect
        .height;
    assert!(shown_h > 0, "multi-run text must have non-zero height");

    let keys = |driver: &dyn LayoutDriver| {
        let any = driver as &dyn core::any::Any;
        let layout = any.downcast_ref::<CoreLayoutDriver>().unwrap();
        let (job, key) = layout.solver_box(text).unwrap();
        job.tree().children(key).to_vec()
    };
    let original = keys(&*driver);
    assert_eq!(original.len(), 2);
    let wire = driver.glyph_lines(text).unwrap();
    driver.begin();
    let mut edited = make_runs();
    edited[0].text = "World ".into();
    driver.set_text_runs(text, Some(Box::new(edited))).unwrap();
    flush(&mut driver);
    assert_eq!(keys(&*driver), original);
    assert_ne!(driver.glyph_lines(text).unwrap(), wire);
    let [first, last] = make_runs();
    driver.set_text_runs(text, Some(Box::new([first]))).unwrap();
    assert_eq!(keys(&*driver), original[..1]);
    driver
        .set_text_runs(text, Some(Box::new([last.clone(), last])))
        .unwrap();
    flush(&mut driver);
    while driver.rollback().is_none() {}
    assert_eq!(keys(&*driver), original);
    assert_eq!(driver.glyph_lines(text).unwrap(), wire);

    // 1. Toggle display: none -> display: block and confirm multi-run text returns intact.
    let mut hidden = base.clone();
    hidden.display = exact_core::style_ir::Display::None;
    driver.begin();
    driver.set_style(text, &hidden).unwrap();
    let _ = flush(&mut driver);
    commit(&mut driver);
    assert!(driver.glyph_lines(text).is_none());

    driver.begin();
    driver.set_style(text, &base).unwrap();
    let restored = flush(&mut driver);
    commit(&mut driver);
    let restored_h = restored
        .iter()
        .find(|d| d.id == text)
        .expect("restored delta after display: none")
        .rect
        .height;
    assert_eq!(
        restored_h, shown_h,
        "multi-run paragraph must retain its height after display: none -> block"
    );
    assert!(
        driver.glyph_lines(text).is_some(),
        "glyph_lines must return after display: none -> block"
    );

    // 2. Paragraph style update (`white-space: nowrap`), which its runs inherit in the core.
    let wrapped_lines = exgl_v2_line_widths(&driver.glyph_lines(text).unwrap())
        .1
        .len();
    assert!(
        wrapped_lines >= 2,
        "expected wrapped multi-run lines at 120pt"
    );
    let mut style_session = exact_core::CoreSession::new(2);
    style_session.set_layout_driver(Some(driver_all_without_inline()));
    let nowrap_site = exact_core::style_ir::StyleSite::new(
        StyleIr::compile(&[
            StyleRule {
                selector: Default::default(),
                specificity: 0,
                order: 0,
                property: StylePropId::FONT_SIZE,
                operand: StyleOperand::Value(StyleValue::Length(16 * 64)),
            },
            StyleRule {
                selector: Default::default(),
                specificity: 0,
                order: 1,
                property: StylePropId::WHITE_SPACE,
                operand: StyleOperand::Value(StyleValue::Keyword(2)),
            },
        ])
        .unwrap(),
    );
    let nowrap_slot = style_session
        .turn(|t| {
            let r = t.layout_node(
                "",
                None,
                LayoutKind::Container,
                space,
                exact_core::style_ir::StyleSite::default(),
            )?;
            t.layout_node(
                "",
                Some(r),
                LayoutKind::Text,
                Constraints::default(),
                nowrap_site,
            )
        })
        .unwrap();
    let nowrap = style_session.computed_style(nowrap_slot).unwrap().clone();
    driver.begin();
    driver.set_style(text, &nowrap).unwrap();
    let mut runs = make_runs();
    runs.iter_mut().for_each(|run| run.whitespace = 2);
    driver.set_text_runs(text, Some(Box::new(runs))).unwrap();
    let _ = flush(&mut driver);
    commit(&mut driver);
    let nowrap_lines = exgl_v2_line_widths(&driver.glyph_lines(text).unwrap())
        .1
        .len();
    assert_eq!(nowrap_lines, 1, "runs with nowrap stay on one line");

    // 3. `set_text` removes old synthetic run children instead of leaving them orphaned.
    driver.begin();
    assert!(driver.set_text(text, "Hi").unwrap());
    let plain = flush(&mut driver);
    commit(&mut driver);
    let plain_doc = exact_scene::exgl::decode_base64(&driver.glyph_lines(text).unwrap()).unwrap();
    assert_eq!(plain_doc.lines.len(), 1);
    let plain_glyphs: usize = plain_doc.lines[0].runs.iter().map(|r| r.glyphs.len()).sum();
    assert_eq!(
        plain_glyphs, 2,
        "set_text must tear down old run_children so only 'Hi' shapes ({plain:?})"
    );

    // 4. `set_kind(Container)` tears down synthetic run children cleanly.
    driver.begin();
    driver
        .set_text_runs(text, Some(Box::new(make_runs())))
        .unwrap();
    let _ = flush(&mut driver);
    commit(&mut driver);
    driver.begin();
    driver.set_kind(text, LayoutKind::Container).unwrap();
    let container_deltas = flush(&mut driver);
    commit(&mut driver);
    assert!(driver.glyph_lines(text).is_none());
    let container_h = container_deltas
        .iter()
        .find(|d| d.id == text)
        .expect("container delta")
        .rect
        .height;
    assert_eq!(
        container_h, 0,
        "changing multi-run text to empty Container must drop synthetic run_children"
    );
}
