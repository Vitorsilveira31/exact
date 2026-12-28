use super::*;

#[test]
fn rollback_yields_between_batches_of_math_readers_and_inline_lines() {
    let shaper = Rc::new(RefCell::new(DeterministicShaper::default()));
    let driver = with_math(driver_all_with_inline(shaper), |_, env, _, _| {
        Some(LengthValue::Px(env.viewport[0]))
    })
    .unwrap();
    let mut driver = (driver as Box<dyn core::any::Any>)
        .downcast::<CoreLayoutDriver>()
        .unwrap();
    let root = SlotId::initial(0);
    let mut style = ComputedStyle::default();
    let space = Constraints::new(300 * 64, 3000 * 64);
    driver.begin();
    driver
        .mount(root, None, LayoutKind::Container, &style, "", Some(space))
        .unwrap();
    style.width = StyleValue::Math(1);
    for i in 1..=96 {
        assert!(driver
            .mount(
                SlotId::initial(i),
                Some(root),
                LayoutKind::Text,
                &style,
                "text",
                None
            )
            .unwrap());
    }
    driver
        .flush_sync(&TextSource::default(), &mut |_| Ok(()))
        .unwrap();
    let records = |d: &CoreLayoutDriver| {
        d.math.as_ref().unwrap().nodes.len() + d.inline.as_ref().unwrap().lines.len()
    };
    let mut remaining = records(&driver);
    assert_eq!(remaining, 192);
    loop {
        let done = driver.rollback_step(&mut Budget::new(1)).is_some();
        let next = records(&driver);
        assert!(
            remaining - next <= 32,
            "restored {} records in one step",
            remaining - next
        );
        remaining = next;
        if done {
            break;
        }
    }
    assert_eq!(remaining, 0);
}

#[test]
fn scalar_eligibility_agrees_with_the_calculation_tree() {
    use MathOp::*;
    let doc = LayoutEnv::default();
    let env = MathEnv::from(&doc);
    let check = |ops: &[MathOp]| {
        let root = (ops.len() - 1) as u16;
        let calc = eval_calc(ops, root, &env);
        let mut zero_percent = false;
        assert_eq!(
            scalar_check(ops, root, &mut zero_percent).is_some(),
            calc.as_ref()
                .is_some_and(|c| c.reads_basis() == zero_percent),
            "{ops:?}"
        );
    };
    for len in [0, 1, 31, 32, 33, 62, 63, 64] {
        for op in [Sum(0, len), Product(0, len), Min(0, len), Max(0, len)] {
            let mut ops = vec![Px(1.); usize::from(len)];
            ops.push(op);
            check(&ops);
        }
    }
    for leaf in [
        Number(2.),
        Px(2.),
        Percent(10.),
        Percent(0.),
        PercentF64(0.),
    ] {
        for op in [
            Sum(0, 2),
            Product(0, 2),
            Max(0, 2),
            Clamp(0, 1, 0),
            Clamp(u16::MAX, 0, 1),
        ] {
            check(&[Px(1.), leaf, op]);
        }
    }
    check(&[
        Px(1.),
        Px(2.),
        Invert(0),
        Product(1, 2),
        Number(1.),
        Sum(3, 2),
    ]);
}

#[test]
fn reusing_fixed_padding_drops_the_scroll_ports_safe_area_credit() {
    let mut driver = with_math(driver_all_without_inline(), |_, env, signed, intern| {
        eval_ops(&[MathOp::EnvInset(0)], 0, env, signed, intern)
    })
    .unwrap();
    let slot = SlotId::initial;
    let port = slot(1);
    let mut fixed = ComputedStyle::default();
    fixed.padding[0] = StyleValue::Length(640);
    let mut inset = fixed.clone();
    inset.padding[0] = StyleValue::Math(1);
    let space = Constraints::new(6400, 6400);
    let source = TextSource::default();
    driver.begin();
    driver.set_insets([640, 0, 0, 0]).unwrap();
    driver
        .mount(port, None, LayoutKind::Scroll, &inset, "", Some(space))
        .unwrap();
    driver.flush_sync(&source, &mut |_| Ok(())).unwrap();
    while !driver.commit() {}
    let before = driver.scroll_padding(port);
    assert_eq!(before.1[0], Some(640));

    driver.begin();
    driver
        .mount(slot(2), None, LayoutKind::Scroll, &fixed, "", Some(space))
        .unwrap();
    for i in 3..=20 {
        let mut row = ComputedStyle::default();
        row.height = StyleValue::Length(i as i32 * 64);
        driver
            .mount(
                slot(i),
                Some(slot(2)),
                LayoutKind::Container,
                &row,
                "",
                None,
            )
            .unwrap();
    }
    driver.set_style(port, &fixed).unwrap();
    driver.flush_sync(&source, &mut |_| Ok(())).unwrap();
    assert_eq!(driver.scroll_padding(port), (before.0, [None; 4]));
    while driver.rollback().is_none() {}
    assert_eq!(driver.scroll_padding(port), before);

    driver.begin();
    driver.set_insets([320, 0, 0, 0]).unwrap();
    driver.flush_sync(&source, &mut |_| Ok(())).unwrap();
    assert_eq!(driver.scroll_padding(port).1[0], Some(320));
    while !driver.commit() {}
}

#[test]
fn undefined_clamp_tracks_the_same_sources_as_the_calculation_tree() {
    use MathOp::*;
    let ops = [EnvInset(0), Px(1.), Segment(0, 1, 0), Clamp(0, 1, 2)];
    let doc = LayoutEnv::default();
    let reads = Cell::new(InsetReads::default());
    let env = MathEnv {
        read: Some(&reads),
        ..MathEnv::from(&doc)
    };
    assert!(eval_calc(&ops, 3, &env).is_none());
    let expected = reads.take().window;
    assert_eq!(expected, 1);
    assert!(eval_ops(&ops, 3, env, false, &mut |_| unreachable!()).is_none());
    assert_eq!(reads.get().window, expected);
}

/// A terminal's driver has no font to measure, and each of its lines is a row of 16 px.
#[test]
fn a_line_without_a_font_is_a_terminals_row() {
    let doc = LayoutEnv::default();
    let ops = [MathOp::Lh(2.)];
    let value = eval_ops(&ops, 0, &doc, false, &mut |_| unreachable!());
    assert_eq!(value, Some(LengthValue::Px(32.)));
}

#[test]
fn restyling_a_table_keeps_its_tracks_and_placed_parts() {
    let mut driver = with_math(driver_all_without_inline(), |_, env, _, _| {
        Some(LengthValue::Px(env.viewport[0] / 10.))
    })
    .unwrap();
    let [table, caption, row, cell] = [1, 2, 3, 4].map(SlotId::initial);
    let mut owner = ComputedStyle::default();
    owner.width = StyleValue::Length(200 * 64);
    owner.padding[3] = StyleValue::Math(1);
    let mut label = ComputedStyle::default();
    label.height = StyleValue::Length(20 * 64);
    let mut data = ComputedStyle::default();
    data.height = StyleValue::Math(1);
    let space = |w| Constraints::new(w * 64, 400 * 64);
    let mut frames = [Rect::default(); 5];
    driver.begin();
    for (id, parent, kind, style) in [
        (table, None, LayoutKind::Table, &owner),
        (caption, Some(table), LayoutKind::TableCaption, &label),
        (
            row,
            Some(table),
            LayoutKind::TableRow,
            &ComputedStyle::default(),
        ),
        (cell, Some(row), LayoutKind::TableCell, &data),
    ] {
        while !driver
            .mount(
                id,
                parent,
                kind,
                style,
                "",
                parent.is_none().then_some(space(300)),
            )
            .unwrap()
        {}
    }
    for (turn, width) in [300, 300, 400, 300].into_iter().enumerate() {
        if turn != 0 {
            driver.begin();
        }
        if turn == 1 {
            driver.set_covered(table, true).unwrap();
            driver.set_covered(table, false).unwrap();
        }
        driver.constrain_root(table, space(width)).unwrap();
        driver
            .flush_sync(&TextSource::default(), &mut |delta| {
                frames[delta.id.slot as usize] = delta.rect;
                Ok(())
            })
            .unwrap();
        while !driver.commit() {}
        assert_eq!(
            [frames[2].x, frames[2].width, frames[3].x, frames[3].height],
            [0, 200, width / 10 + 2, width / 10].map(|v| v * 64)
        );
    }
}

fn stored_calculations(driver: &CoreLayoutDriver) -> usize {
    let state = driver.state_text();
    let table = state.lines().find(|l| l.starts_with("calculations "));
    table.unwrap().matches("CalcExpression").count()
}

/// Two boxes hold `max(0px, 10% + input)`. A refused write leaves both as they were, a box
/// restyled with the value it has is unchanged, and values no box has any more leave no
/// entries behind.
#[test]
fn a_shared_calculation_outlives_a_refused_write_and_releases_old_values() {
    use MathOp::*;
    let mut driver = with_math(driver_all_without_inline(), |_, env, signed, intern| {
        let ops = [InputPx, PercentF64(10.), Sum(0, 2)];
        eval_ops(&ops, 2, env, signed, intern)
    })
    .unwrap();
    let driver = (&mut *driver as &mut dyn core::any::Any)
        .downcast_mut::<CoreLayoutDriver>()
        .unwrap();
    let boxes = [1, 2].map(SlotId::initial);
    let padded = |padding: StyleValue| {
        let mut style = ComputedStyle::default();
        style.padding[0] = padding;
        style
    };
    let live = |px: f64| padded(StyleValue::MathPx(1, px.to_le_bytes()));
    let flush = |driver: &mut CoreLayoutDriver| {
        let source = TextSource::default();
        driver.flush_sync(&source, &mut |_| Ok(())).unwrap();
    };
    let write = |driver: &mut CoreLayoutDriver, style: &ComputedStyle| {
        driver.begin();
        driver.set_style(boxes[0], style).unwrap();
        flush(driver);
        while !driver.commit() {}
    };
    let paddings = |driver: &CoreLayoutDriver| boxes.map(|id| driver.scroll_padding(id).0[0]);
    let space = Some(Constraints::new(390 * 64, 844 * 64));
    driver.begin();
    for id in boxes {
        driver
            .mount(id, None, LayoutKind::Scroll, &live(4.), "", space)
            .unwrap();
    }
    flush(driver);
    while !driver.commit() {}
    let one = stored_calculations(driver);
    write(driver, &live(8.));
    write(driver, &live(4.));
    let before = driver.state_text();
    assert_eq!(paddings(driver), [43 * 64; 2]);

    driver.begin();
    driver.set_style(boxes[0], &live(-500.)).unwrap();
    flush(driver);
    assert_eq!(paddings(driver), [0, 43 * 64]);
    while driver.rollback().is_none() {}
    assert_eq!(driver.state_text(), before);

    driver.begin();
    assert!(!driver.restyle_slot(boxes[1]).unwrap());
    while !driver.commit() {}
    for px in 5..100 {
        write(driver, &live(f64::from(px)));
        assert_eq!(paddings(driver), [(39 + px) * 64, 43 * 64]);
    }
    // The one the other box keeps, the value a turn replaces and the value it writes.
    assert_eq!(stored_calculations(driver), 3 * one);

    // A fixed calculation is converted once for the boxes styled alike. What is kept of
    // that conversion must not name a calculation released since.
    for length in [64, 128, 192, 64, -100 * 64] {
        let fixed = exact_core::style_ir::CalcExpr {
            length,
            basis_points: 1000,
        };
        write(driver, &padded(StyleValue::Calc(fixed)));
        assert_eq!(paddings(driver), [(39 * 64 + length).max(0), 43 * 64]);
    }
}

/// The limit at zero applies to the evaluated sum. It neither rounds the terms nor counts
/// toward the nodes of the calculation.
#[test]
fn a_size_is_its_signed_sum_limited_at_zero() {
    use MathOp::*;
    let used = |ops: &[MathOp], basis: i32| {
        [true, false].map(|signed| {
            let mut table = CalcTable::default();
            let doc = LayoutEnv::default();
            let intern = &mut |c| table.insert_value(c);
            let length = eval_ops(ops, ops.len() as u16 - 1, &doc, signed, intern)?;
            let basis = Some(LayoutUnit::from_raw(basis));
            Some(
                resolve_length(length, basis, &table)
                    .unwrap()
                    .unwrap()
                    .raw(),
            )
        })
    };
    for (ops, basis, offset) in [
        // Single precision gives one unit less.
        (
            &[PercentF64(100.), Px(-33.34), Sum(0, 2)][..],
            19_200_001,
            19_197_867,
        ),
        (&[Calc(100., 0.7)], 19_200_001, 19_200_045),
        (&[PercentF64(100.), Px(-33.34), Sum(0, 2)], 33 * 64, -21),
        (&[Calc(50., -200.)], 100 * 64, -150 * 64),
    ] {
        assert_eq!(
            used(ops, basis),
            [Some(offset), Some(offset.max(0))],
            "{ops:?}"
        );
    }
    // A sum of n terms has 2n - 1 nodes, so 32 terms are the most.
    let sum = |terms: u16| {
        let mut ops = vec![Px(1.); usize::from(terms)];
        ops[0] = PercentF64(50.);
        ops.push(Sum(0, terms));
        ops
    };
    assert_eq!(used(&sum(32), 100 * 64), [Some(81 * 64); 2]);
    assert_eq!(used(&sum(33), 100 * 64), [None; 2]);
}

/// A fixed calculation takes the same limit at zero where a box uses it.
#[test]
fn a_negative_fixed_size_is_zero_and_a_negative_offset_stays() {
    let negative = StyleValue::Calc(exact_core::style_ir::CalcExpr {
        length: -200 * 64,
        basis_points: 5000,
    });
    let mut root = ComputedStyle::default();
    root.width = StyleValue::Length(100 * 64);
    let mut child = ComputedStyle::default();
    child.width = negative;
    child.height = StyleValue::Length(10 * 64);
    child.margin[3] = negative;
    let ids = [1, 2].map(SlotId::initial);
    let space = Constraints::new(300 * 64, 300 * 64);
    let mut frame = Rect::default();
    let mut driver = driver_all_without_inline();
    driver.begin();
    let kind = LayoutKind::Container;
    driver
        .mount(ids[0], None, kind, &root, "", Some(space))
        .unwrap();
    driver
        .mount(ids[1], Some(ids[0]), kind, &child, "", None)
        .unwrap();
    driver
        .flush_sync(&TextSource::default(), &mut |delta| {
            if delta.id == ids[1] {
                frame = delta.rect;
            }
            Ok(())
        })
        .unwrap();
    assert_eq!([frame.x, frame.width], [-150 * 64, 0]);
}
