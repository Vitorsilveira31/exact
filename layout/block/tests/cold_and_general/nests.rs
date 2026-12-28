//! Boxes the fast path declines inside ones it takes, far down.
use super::*;

/// Columns and rows, blocks or grids inside each other, each beside an empty box. Every
/// `every`th also holds lines packed in reverse, which the fast path declines.
fn nest(levels: usize, every: usize, display: Display) -> Node {
    let small = || {
        let mut s = style(Display::Block);
        s.size = [px(20.), px(10.)];
        node(s, vec![])
    };
    let mut inner = small();
    for i in (1..=levels).rev() {
        let mut level = style(if i % 2 == 0 { display } else { Display::Flex });
        if i / 7 % 2 == 0 {
            level.flex_direction = FlexDirection::Column;
        }
        let mut children = vec![inner, small()];
        if i % every == 0 {
            let mut reverse = style(Display::Flex);
            reverse.flex_wrap = FlexWrap::WrapReverse;
            children.push(node(reverse, vec![small(), small()]));
        }
        inner = node(level, children);
    }
    inner
}

/// The work of a first layout, a resize, an edit of the innermost box and another resize.
fn costs(root_solver: Solver, nested: &Node) -> [u32; 4] {
    let mut tree = SimpleTree::default();
    let root = insert(&mut tree, None, nested);
    let mut innermost = root;
    while let Some(&next) = tree.children(innermost).first() {
        innermost = next;
    }
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    [(root, 300.), (root, 310.), (innermost, 30.), (root, 290.)].map(|(node, width)| {
        job.begin_txn();
        let mut style = job.tree().style(node).clone();
        style.size[0] = px(width);
        job.txn_set_style(node, style);
        let slices = LayoutCheckpoints::default();
        let roots = [(root, viewport(), root_solver)];
        let mut task = job.txn_revalidate_roots(&roots, &slices);
        let mut budget = Budget::new(u32::MAX);
        slices
            .run_to_completion(task.as_mut(), &mut budget)
            .unwrap();
        drop(task);
        while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
        budget.spent
    })
}

/// Apps lay out on small stacks.
fn fits_a_small_stack(root_solver: Solver, nested: impl FnOnce() -> Node + Send + 'static) {
    std::thread::Builder::new()
        .stack_size(STACK)
        .spawn(move || costs(root_solver, &nested()))
        .unwrap()
        .join()
        .unwrap();
}

/// Each answer for a declined box nests the general solver in the fast path.
#[test]
fn declined_boxes_inside_each_other_fit_a_small_stack() {
    for every in 1..=6 {
        for display in [Display::Flex, Display::Block, Display::Grid] {
            fits_a_small_stack(Solver::Flex, move || nest(200, every, display));
        }
    }
}

/// Blocks whose levels hold only blocks, or a row or a grid after every few.
#[test]
fn blocks_inside_each_other_fit_a_small_stack() {
    for (every, display) in [
        (usize::MAX, Display::Block),
        (2, Display::Flex),
        (2, Display::Grid),
        (13, Display::Flex),
        (13, Display::Grid),
        (14, Display::Flex),
    ] {
        // From 16 children on, a block changes its earlier layout.
        for beside in [1, 16] {
            let page = move || {
                let nest = || blocks(200, beside, every, display);
                // The row asks for the widths of its nest.
                let row = node(style(Display::Flex), vec![nest()]);
                node(style(Display::Block), vec![nest(), row])
            };
            fits_a_small_stack(Solver::Block, page);
        }
    }
}

/// `levels` blocks inside each other, each with `beside` more boxes. Every `every`th is a `display`.
fn blocks(levels: usize, beside: usize, every: usize, display: Display) -> Node {
    let small = || {
        let mut s = style(Display::Block);
        s.size = [LengthValue::Auto, px(10.)];
        node(s, vec![])
    };
    (1..=levels).rev().fold(small(), |inner, i| {
        let level = style(if i % every == 0 {
            display
        } else {
            Display::Block
        });
        let beside = (0..beside).map(|_| small());
        node(level, core::iter::once(inner).chain(beside).collect())
    })
}

/// The block solver goes as deep as the others, and hands no block over before that.
#[test]
fn a_level_of_blocks_costs_the_same_however_deep_it_is() {
    let costs = |above: usize| {
        let branch = || blocks(4, 1, usize::MAX, Display::Block);
        let branches = node(style(Display::Block), vec![branch(), branch(), branch()]);
        let page = (0..above).fold(branches, |inner, _| {
            node(style(Display::Block), vec![inner])
        });
        costs(Solver::Block, &page)
    };
    let (shallow, middle, deep) = (costs(1), costs(4), costs(10));
    for layout in [0, 1, 3] {
        assert_eq!(
            deep[layout] - middle[layout],
            2 * (middle[layout] - shallow[layout]),
            "of {shallow:?}, {middle:?} and {deep:?}"
        );
    }
}

/// An absolute box in a nest of blocks stands as many levels down as its block.
#[test]
fn absolute_boxes_inside_nested_blocks_fit_a_small_stack() {
    fits_a_small_stack(Solver::Block, || {
        (1..=200)
            .rev()
            .fold(node(style(Display::Block), vec![]), |inner, i| {
                let mut level = style(Display::Block);
                if i % 5 == 0 {
                    (level.position, level.inset) = (Position::Absolute, [px(0.); 4]);
                } else {
                    level.position = Position::Relative;
                }
                node(level, vec![inner])
            })
    });
}

/// A debug build's frames are several times as large.
const STACK: usize = if cfg!(debug_assertions) {
    2 << 20
} else {
    256 << 10
};

/// A row in a block of vertical text is as wide as its content (CSS Writing Modes 4 §7.3) and
/// stands at the block's right edge. The boxes are Chromium's and Firefox's.
#[test]
fn a_row_in_a_block_of_vertical_text_is_as_wide_as_its_content() {
    let mut block = style(Display::Block);
    block.writing.mode = WritingMode::VerticalRl;
    block.size[1] = px(100.);
    let mut item = style(Display::Block);
    item.size = [px(40.), px(10.)];
    let row = node(style(Display::Flex), vec![node(item, vec![])]);
    assert_boxes(
        node(style(Display::Block), vec![node(block, vec![row])]),
        &[
            [0., 0., 320., 10.],
            [0., 0., 100., 10.],
            [60., 0., 40., 10.],
            [0., 0., 40., 10.],
        ],
    );
}
