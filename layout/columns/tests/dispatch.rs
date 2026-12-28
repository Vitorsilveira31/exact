#[path = "../../api/tests/support/allocations.rs"]
mod allocations;

use exact_layout::*;
use std::num::NonZeroU16;

fn fixture(columns: bool, linked: bool) -> (LayoutSession, NodeKey) {
    let mut tree = SimpleTree::default();
    let mut style = BoxStyle {
        display: Display::Block,
        size: [LengthValue::Px(63.), LengthValue::Px(15.)],
        ..BoxStyle::default()
    };
    if columns {
        style.column_style_mut().count = NonZeroU16::new(2);
        style.column_style_mut().fill = ColumnFill::Auto;
    }
    let root = tree.insert(None, style);
    for _ in 0..2 {
        tree.insert(
            Some(root),
            BoxStyle {
                display: Display::Block,
                size: [LengthValue::Auto, LengthValue::Px(15.)],
                ..BoxStyle::default()
            },
        );
    }
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory);
    if linked {
        exact_layout_columns::register_columns(&mut registry);
    }
    (
        LayoutReleases::default().into_job(1, 1, tree, registry),
        root,
    )
}

fn run(job: &mut LayoutJob, root: NodeKey) -> Result<AcceptedLayout, LayoutRefusal> {
    let space = ConstraintSpace::root([Available::MaxContent; 2], EnvRevision(0));
    job.start(root, space, Solver::Block)?;
    for _ in 0..1024 {
        match job.step(&mut Budget::new(1)) {
            Poll::Done(layout) => return Ok(layout),
            Poll::Refused(reason) => return Err(reason),
            Poll::Yielded => (),
            other => panic!("{other:?}"),
        }
    }
    panic!("layout did not finish");
}

#[test]
fn only_a_multicol_container_selects_the_optional_factory() {
    let make = |columns, linked| {
        let (mut job, root) = fixture(columns, linked);
        let layout = run(&mut job, root)?;
        let fragment = job.arena().get(layout.root);
        let second = fragment.children.get(1).unwrap();
        Ok(second.offset)
    };
    assert_eq!(make(false, false), make(false, true));
    assert_eq!(
        make(true, false),
        Err(LayoutRefusal::UnlinkedSolver("columns"))
    );
    let second = make(true, true).unwrap();
    assert!(second.x > LayoutUnit::ZERO);
    assert_eq!(second.y, LayoutUnit::ZERO);
}

/// A decimal percentage gap resolves as its `calc()` spelling does (LLP 1186 §1.1), and
/// the gaps are summed before the one division. 9% of 60 px is 345.6 units a gap, so five
/// gaps are 1,728 units; 25 gaps of 3.5% of 58 px are 3,248, which puts the last column
/// at 3,688. A gap rounded before it is multiplied gives 1,727 and 3,247.
#[test]
fn an_authored_percentage_gap_equals_its_calc_spelling() {
    let offsets = |width: f32, columns: u16, percent: &str, calc: bool| {
        let mut tree = SimpleTree::default();
        let percent: AuthoredPercentage = percent.parse().unwrap();
        let gap = if calc {
            LengthValue::Calc(tree.calc.insert(CalcExpression {
                percent,
                ..Default::default()
            }))
        } else {
            LengthValue::AuthoredPercent(percent)
        };
        let mut style = BoxStyle {
            display: Display::Block,
            size: [LengthValue::Px(width), LengthValue::Px(15.)],
            ..BoxStyle::default()
        };
        style.column_style_mut().count = NonZeroU16::new(columns);
        style.column_style_mut().fill = ColumnFill::Auto;
        style.column_style_mut().gap = gap;
        let root = tree.insert(None, style);
        for _ in 0..columns {
            tree.insert(
                Some(root),
                BoxStyle {
                    display: Display::Block,
                    size: [LengthValue::Auto, LengthValue::Px(15.)],
                    ..BoxStyle::default()
                },
            );
        }
        let mut registry = SolverRegistry::new(exact_layout_block::block_factory);
        exact_layout_columns::register_columns(&mut registry);
        let releases = LayoutReleases::default();
        let mut job = releases.job(1, 1, tree, registry);
        let layout = run(&mut job, root).unwrap();
        let fragment = job.arena().get(layout.root);
        let column = |i| fragment.children.get(i).unwrap().offset.x.raw();
        (0..usize::from(columns)).map(column).collect::<Vec<_>>()
    };
    for calc in [false, true] {
        assert_eq!(offsets(60., 5, "9", calc), [0, 837, 1674, 2512, 3349]);
        assert_eq!(offsets(58., 25, "3.5", calc)[24], 3688);
    }
}

#[derive(Clone, Copy, Debug)]
enum Gap {
    Fixed,
    Percent,
    Calc,
}

fn px(value: f32) -> LengthValue {
    LengthValue::Px(value)
}

fn block(width: LengthValue, height: LengthValue) -> BoxStyle {
    BoxStyle {
        display: Display::Block,
        size: [width, height],
        ..Default::default()
    }
}

/// Two columns with a 10 px box each, in a root of `width`. If `wraps`, they are the second
/// line of a wrapping flex column that takes its width from its content.
fn gap_fixture(gap: Gap, wraps: bool, width: f32) -> (LayoutSession, NodeKey) {
    let auto = LengthValue::Auto;
    let mut tree = SimpleTree::default();
    let root = tree.insert(
        None,
        BoxStyle {
            position: Position::Relative,
            ..block(px(width), auto)
        },
    );
    let mut parent = root;
    if wraps {
        parent = tree.insert(
            Some(root),
            BoxStyle {
                display: Display::Flex,
                position: Position::Absolute,
                flex_direction: FlexDirection::Column,
                flex_wrap: FlexWrap::Wrap,
                max_size: [auto, px(40.)],
                ..Default::default()
            },
        );
        tree.insert(Some(parent), block(px(60.), px(35.)));
    }
    let mut style = block(auto, auto);
    style.column_style_mut().count = NonZeroU16::new(2);
    style.column_style_mut().gap = match gap {
        Gap::Fixed => px(10.),
        Gap::Percent => LengthValue::Percent(0.1),
        Gap::Calc => LengthValue::Calc(tree.calc.insert(CalcExpression {
            px: 4.,
            fraction: 0.1,
            ..Default::default()
        })),
    };
    let columns = tree.insert(Some(parent), style);
    for _ in 0..2 {
        tree.insert(Some(columns), block(px(100.), px(10.)));
    }
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory);
    exact_layout_flex::register_flex(&mut registry);
    exact_layout_columns::register_columns(&mut registry);
    let job = LayoutReleases::default().into_job(1, 1, tree, registry);
    (job, root)
}

/// The width of the multicolumn box and the offset of its second column.
fn columns(job: &mut LayoutJob, root: NodeKey) -> Result<[f64; 2], LayoutRefusal> {
    let layout = run(job, root)?;
    let mut id = layout.root;
    loop {
        let fragment = job.arena().get(id);
        let last = fragment.children.iter().last().unwrap();
        if job.tree().style(fragment.node).establishes_columns() {
            return Ok([fragment.size.width.to_f64(), last.offset.x.to_f64()]);
        }
        id = last.fragment;
    }
}

#[test]
fn a_column_gap_follows_the_width_after_a_resize() {
    for (gap, wide, narrow) in [
        (Gap::Fixed, 155., 80.),
        (Gap::Percent, 165., 82.5),
        (Gap::Calc, 167., 84.5),
    ] {
        let (mut job, root) = gap_fixture(gap, false, 300.);
        assert_eq!(columns(&mut job, root), Ok([300., wide]), "{gap:?}");
        for (width, second) in [(150., narrow), (300., wide)] {
            let resized = job.write(move |tree| {
                let mut style = tree.style(root).clone();
                style.size[0] = px(width);
                tree.set_style(root, style);
            });
            assert_eq!(resized, WriteDisposition::Applied);
            let edited = columns(&mut job, root);
            assert_eq!(edited, Ok([width.into(), second]), "{gap:?}");
            let (mut fresh, root) = gap_fixture(gap, false, width);
            assert_eq!(edited, columns(&mut fresh, root), "{gap:?}");
        }
    }
}

/// The wrapping column measures the item at its content width only if the item's
/// dependencies say that a percentage inside it reads a width.
#[test]
fn a_percentage_column_gap_counts_as_a_width_dependency() {
    for (gap, expected) in [
        (Gap::Percent, [200., 110.]),
        (Gap::Calc, [204., 114.203125]),
    ] {
        let (mut job, root) = gap_fixture(gap, true, 300.);
        assert_eq!(columns(&mut job, root), Ok(expected), "{gap:?}");
    }
}

#[test]
fn paint_order_sorts_multi_fragment_column_boxes_by_index() {
    let mut tree = SimpleTree::default();
    let mut root_style = BoxStyle {
        display: Display::Block,
        size: [LengthValue::Px(300.0), LengthValue::Px(60.0)],
        ..Default::default()
    };
    root_style.column_style_mut().count = NonZeroU16::new(3);
    root_style.column_style_mut().fill = ColumnFill::Auto;
    let root = tree.insert(None, root_style);
    let tall = tree.insert(
        Some(root),
        BoxStyle {
            display: Display::Block,
            size: [LengthValue::Auto, LengthValue::Px(150.0)],
            ..Default::default()
        },
    );

    let mut registry = SolverRegistry::new(exact_layout_block::block_factory);
    exact_layout_columns::register_columns(&mut registry);
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry);
    let (layout, calls, bytes, _) = allocations::measure(|| run(&mut job, root).unwrap());
    println!("split into columns {calls} allocations, {bytes} bytes");
    assert!(calls < 76, "{calls} allocations for a three-column split");
    let borrowed = job.arena().borrow(layout.root);
    assert_eq!(*borrowed, *job.arena().get(layout.root));

    let ordered = job.paint_order(|_| PaintStyle::default()).unwrap();
    let tall_frags: Vec<u32> = ordered
        .iter()
        .filter(|f| f.node == tall)
        .map(|f| f.index)
        .collect();
    assert_eq!(tall_frags, [0, 1, 2]);
}
