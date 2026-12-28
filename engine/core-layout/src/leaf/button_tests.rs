use super::*;

fn pt(n: i32) -> LayoutUnit {
    LayoutUnit::from_raw(n * 64)
}

#[test]
fn the_receipt_replaces_both_allowances_before_constraints() {
    let calls = Rc::new(Cell::new(0));
    let count = calls.clone();
    let metrics = ButtonMetrics::new(1, move |r| {
        count.set(count.get() + 1);
        assert_eq!(r.configuration, [1, 1]);
        assert_eq!(r.symbol, [0; 2]);
        assert_eq!(r.title, "i");
        match r.width {
            None => [10., 9., 7.],
            Some(0) => [5., 18., 7.],
            Some(384) => [6., 18., 7.],
            other => panic!("unexpected offer {other:?}"),
        }
    });
    let leaf = ButtonLeaf::new([1, 1], metrics, "i".into(), None, None);
    let initial = leaf.measure([None; 2]).unwrap();
    assert_eq!(initial.size, [pt(10), pt(9)]);
    assert_eq!(initial.baseline, Some(pt(7)));
    assert_eq!(initial.contributions[0].min_content, pt(5));
    let wrapped = leaf.measure([Some(pt(6)), None]).unwrap();
    assert_eq!(wrapped.size, [pt(6), pt(18)]);
    assert_eq!(wrapped.baseline, Some(pt(7)));
    let fixed = leaf.measure([Some(pt(6)), Some(pt(22))]).unwrap();
    assert_eq!(fixed.size, [pt(6), pt(22)]);
    assert_eq!(fixed.baseline, Some(pt(9)));
    assert_eq!(leaf.first_line(), 9 * 64);
    assert_eq!(calls.get(), 3);
}

#[test]
fn a_warm_face_reuses_only_an_identical_configuration_caption_symbol_and_offer() {
    let calls = Rc::new(Cell::new(0));
    let count = calls.clone();
    let metrics = ButtonMetrics::new(4, move |r| {
        count.set(count.get() + 1);
        let width = r.symbol[0] as f32 / 64.;
        let gap = if width > 0. && !r.title.is_empty() {
            3.
        } else {
            0.
        };
        [4. + width + gap + r.title.len() as f32 * 5., 10., 8.]
    });
    for (index, (configuration, title, symbol, expected)) in [
        ([1, 1], "", None, 4),
        ([1, 1], "", Some((8., 7.)), 12),
        ([1, 1], "Go", Some((8., 7.)), 25),
        ([1, 1], "Go", Some((8., 9.)), 25),
        ([1, 1], "Go", Some((9., 9.)), 26),
        ([6, 1], "Go", Some((9., 9.)), 26),
        ([6, 3], "Go", Some((9., 9.)), 26),
        ([6, 3], "No", Some((9., 9.)), 26),
    ]
    .into_iter()
    .enumerate()
    {
        for _ in 0..2 {
            let leaf = ButtonLeaf::new(configuration, metrics.clone(), title.into(), None, symbol);
            assert_eq!(
                leaf.measure([None; 2]).unwrap().size,
                [pt(expected), pt(10)]
            );
        }
        assert_eq!(calls.get(), 2 * (index + 1));
    }
}

#[test]
fn a_pass_pins_its_generation_and_an_invalid_face_never_falls_back() {
    let old = ButtonMetrics::new(1, |_| [12., 11., 8.]);
    let retained = Rc::downgrade(&old);
    let face = |metrics| ButtonLeaf::new([9, 2], metrics, "OK".into(), None, None);
    let previous = face(old);
    let latest = face(ButtonMetrics::new(2, |_| [19., 17., 11.]));
    assert_eq!(latest.measure([None; 2]).unwrap().size, [pt(19), pt(17)]);
    assert_eq!(previous.measure([None; 2]).unwrap().size, [pt(12), pt(11)]);
    drop(previous);
    assert!(retained.upgrade().is_none());
    for bad in [[f32::NAN; 3], [10., -1., 0.], [10., 10., 11.]] {
        let leaf = face(ButtonMetrics::new(3, move |_| bad));
        assert!(matches!(
            leaf.measure([None; 2]),
            Err(LeafFailure::InvalidReply)
        ));
    }
}

#[test]
fn like_buttons_keep_separate_receipts_at_each_text_size() {
    use exact_core::layout_seam::measured_button_size;
    let calls = Rc::new(Cell::new(0));
    let count = calls.clone();
    let metrics = ButtonMetrics::new(1, move |request| {
        count.set(count.get() + 1);
        let [style, size] = request.configuration;
        assert_eq!(style, 4);
        let height = match size {
            3 => 48.,
            n if n == measured_button_size(3, 7) => 42.,
            n if n == measured_button_size(3, 4) => 34.,
            _ => panic!("unexpected size {size}"),
        };
        [64., height, height - 10.]
    });
    for (limit, height) in [(0, 48), (7, 42), (4, 34), (7, 42), (0, 48)] {
        let size = measured_button_size(3, limit);
        let leaf =
            ButtonLeaf::try_new([4, size], metrics.clone(), "1×".into(), None, None).unwrap();
        let answer = leaf.measure([None; 2]).unwrap();
        assert_eq!(answer.size[1], pt(height));
        assert_eq!(answer.baseline, Some(pt(height - 10)));
    }
    assert_eq!(calls.get(), 6, "natural and minimum once per size");
}
