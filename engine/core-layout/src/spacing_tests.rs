use super::*;
use exact_core::layout_seam::{LayoutDelta, LayoutDriver, TextSource};

/// A native bar that shows a header takes it out of its column, and a refused turn puts it back.
/// A page that another page covers leaves in the same way.
/// A fixed box between two others is no neighbor of theirs.
#[test]
fn a_covered_box_leaves_no_distance() {
    let mut driver = crate::driver_all_without_inline();
    let [column, header, button, fixed] = [1, 2, 3, 4].map(SlotId::initial);
    let flush = |driver: &mut Box<dyn LayoutDriver>, tops: &mut BTreeMap<SlotId, i32>| {
        let mut emit = |delta: LayoutDelta| {
            tops.insert(delta.id, delta.rect.y);
            Ok(())
        };
        driver
            .flush_sync(&TextSource::default(), &mut emit)
            .unwrap();
    };
    let space = Constraints::new(300 * 64, 400 * 64);
    let [mut spaced, mut tall] = [ComputedStyle::default(), ComputedStyle::default()];
    spaced.display = exact_core::style_ir::Display::Flex;
    spaced.flex_direction = FlexDirection::Column;
    spaced.gap = [StyleValue::SYSTEM_GAP; 2];
    tall.height = StyleValue::Length(20 * 64);
    let mut tops = BTreeMap::new();
    driver.begin();
    for (id, parent, kind, style, space) in [
        (column, None, LayoutKind::Container, &spaced, Some(space)),
        (
            header,
            Some(column),
            LayoutKind::Text,
            &Default::default(),
            None,
        ),
        (button, Some(column), LayoutKind::Container, &tall, None),
    ] {
        driver.mount(id, parent, kind, style, "", space).unwrap();
    }
    flush(&mut driver, &mut tops);
    while !driver.commit() {}
    let below = tops[&button];
    assert!(below > 0);
    tall.position = 4;
    driver.begin();
    driver
        .mount(fixed, Some(column), LayoutKind::Container, &tall, "", None)
        .unwrap();
    driver.place_before(fixed, column, Some(button)).unwrap();
    flush(&mut driver, &mut tops);
    while !driver.commit() {}
    assert_eq!(tops[&button], below);
    for held in [false, true] {
        let leave = |driver: &mut Box<dyn LayoutDriver>, out| {
            if held {
                driver.set_aside(header, out).unwrap();
            } else {
                driver.set_covered(header, out).unwrap();
            }
        };
        for refused in [true, false] {
            driver.begin();
            leave(&mut driver, true);
            flush(&mut driver, &mut tops);
            assert_eq!(tops[&button], 0, "held {held}");
            if refused {
                while driver.rollback().is_none() {}
            } else {
                while !driver.commit() {}
            }
        }
        driver.begin();
        leave(&mut driver, false);
        flush(&mut driver, &mut tops);
        while !driver.commit() {}
        assert_eq!(tops[&button], below, "held {held}");
    }
}

/// A row or a column stands from its neighbors as the text in it does, also after that text, or
/// the row around it, takes another style.
#[test]
fn a_stack_stands_apart_as_what_it_contains() {
    let text = |points: i32| {
        let mut style = ComputedStyle::default();
        style.font_size = points * 64;
        style
    };
    let stack = |direction| {
        let mut style = ComputedStyle::default();
        style.display = exact_core::style_ir::Display::Flex;
        style.flex_direction = direction;
        style
    };
    let row = || stack(FlexDirection::Row);
    let mut root = stack(FlexDirection::Column);
    root.gap = [StyleValue::SYSTEM_GAP; 2];
    let mut tall = ComputedStyle::default();
    tall.height = StyleValue::Length(20 * 64);
    let mut padded = row();
    padded.padding[0] = StyleValue::Length(64);
    // Between two boxes of 20 points stand the stacks, from the outside in, and their contents.
    let place = |stacks: &[ComputedStyle], leaves: &[(LayoutKind, ComputedStyle)]| {
        let mut driver = crate::driver_all_without_inline();
        let space = Constraints::new(300 * 64, 400 * 64);
        let [column, above, below] = [1, 2, 3].map(SlotId::initial);
        let container = LayoutKind::Container;
        driver.begin();
        driver
            .mount(column, None, container, &root, "", Some(space))
            .unwrap();
        driver
            .mount(above, Some(column), container, &tall, "", None)
            .unwrap();
        let mut parent = column;
        for (at, style) in stacks.iter().enumerate() {
            let id = SlotId::initial(4 + at as u32);
            driver
                .mount(id, Some(parent), container, style, "", None)
                .unwrap();
            parent = id;
        }
        for (at, (kind, style)) in leaves.iter().enumerate() {
            let id = SlotId::initial(20 + at as u32);
            driver
                .mount(id, Some(parent), *kind, style, "", None)
                .unwrap();
        }
        driver
            .mount(below, Some(column), container, &tall, "", None)
            .unwrap();
        let mut tops = BTreeMap::new();
        rects(&mut driver, &mut tops);
        while !driver.commit() {}
        (driver, tops)
    };
    fn rects(driver: &mut Box<dyn LayoutDriver>, tops: &mut BTreeMap<SlotId, i32>) {
        let mut emit = |delta: LayoutDelta| {
            tops.insert(delta.id, delta.rect.y);
            Ok(())
        };
        driver
            .flush_sync(&TextSource::default(), &mut emit)
            .unwrap();
    }
    let below = |tops: &BTreeMap<SlotId, i32>| tops[&SlotId::initial(3)];
    let leaf = |points| (LayoutKind::Text, text(points));
    let thing = (LayoutKind::Container, tall.clone());
    let [small, large] = [12, 28].map(|points| below(&place(&[], &[leaf(points)]).1));
    let boxed = below(&place(&[padded.clone()], &[leaf(12)]).1);
    assert!(small < large && boxed != small);
    let mut wrapped = row();
    wrapped.wrap = 1;
    assert_ne!(below(&place(&[wrapped], &[leaf(12)]).1), small);

    let column = || stack(FlexDirection::Column);
    for (stacks, leaves, expected) in [
        (vec![row()], vec![leaf(12)], small),
        (vec![column(), row()], vec![leaf(12)], small),
        (vec![row()], vec![leaf(12), leaf(28)], large),
    ] {
        assert_eq!(below(&place(&stacks, &leaves).1), expected);
    }
    let [plain, named] = [None, Some(22.)].map(|line| Edge::Text {
        size: 17.,
        line,
        laid: line,
    });
    assert_eq!(plain.beside(named), named);
    assert_eq!(named.beside(plain), named);
    // Text beside a box stands from a box as text does.
    let (_, mixed) = place(&[row()], &[leaf(12), thing.clone()]);
    let (_, plain) = place(&[row()], &[thing]);
    assert_eq!(
        mixed[&SlotId::initial(4)],
        place(&[], &[leaf(12)]).1[&SlotId::initial(20)]
    );
    assert!(mixed[&SlotId::initial(4)] < plain[&SlotId::initial(4)]);

    let (mut driver, mut tops) = place(&[column(), row()], &[leaf(12)]);
    let [outer, inner, words] = [4, 5, 20].map(SlotId::initial);
    for (id, style, expected) in [
        (words, text(28), large),
        (words, text(12), small),
        (inner, padded, boxed),
        (inner, row(), small),
    ] {
        driver.begin();
        driver.set_style(id, &style).unwrap();
        rects(&mut driver, &mut tops);
        while !driver.commit() {}
        assert_eq!(below(&tops), expected);
    }
    driver.begin();
    driver.unmount(words).unwrap();
    rects(&mut driver, &mut tops);
    while !driver.commit() {}
    assert_eq!(tops[&outer], 28 * 64, "an empty stack is a box");
}
