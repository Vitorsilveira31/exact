//! Columns and rows whose items' sizes depend on a width found from their content.

use super::*;

/// A text of `self.0` words, each 40 px wide on a 16 px line.
struct Text(i32);
impl MeasureLeaf for Text {
    fn natural_block_is_final(&self) -> bool {
        true
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        let word = px(40.).raw();
        let width = known[0].map_or(word * self.0, LayoutUnit::raw);
        let lines = |width: i32| {
            let on_a_line = (width / word).max(1);
            px(16. * ((self.0 + on_a_line - 1) / on_a_line) as f32)
        };
        let height = lines(width);
        let mut m = LeafMetrics::fixed([LayoutUnit::from_raw(width), known[1].unwrap_or(height)]);
        if known[0].is_none() {
            m.contributions[0].min_content = px(40.);
        }
        m.contributions[1] = MinMaxSizes::fixed(height);
        Ok(m)
    }
}

/// A flex box that neither shrinks nor has a minimum size.
fn flex(direction: FlexDirection, edit: impl Fn(&mut BoxStyle)) -> BoxStyle {
    let mut s = BoxStyle {
        display: Display::Flex,
        flex_direction: direction,
        flex_shrink: 0.,
        min_size: [LengthValue::Px(0.); 2],
        ..Default::default()
    };
    edit(&mut s);
    s
}
fn row(edit: impl Fn(&mut BoxStyle)) -> BoxStyle {
    flex(FlexDirection::Row, edit)
}
fn column(edit: impl Fn(&mut BoxStyle)) -> BoxStyle {
    flex(FlexDirection::Column, edit)
}
fn root() -> (SimpleTree, NodeKey) {
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, row(|s| s.size[0] = LengthValue::Px(300.)));
    (tree, root)
}
fn text(tree: &mut SimpleTree, parent: NodeKey, words: i32, edit: impl Fn(&mut BoxStyle)) {
    let mut style = row(edit);
    style.display = Display::Block;
    style.leaf_sizing = LeafSizing::BlockText;
    let leaf = tree.insert(Some(parent), style);
    tree.set_measured_leaf(leaf, tree.epoch(leaf), Some(std::rc::Rc::new(Text(words))))
        .unwrap();
}

/// The root's height, on which both solvers agree with every other box.
fn height(build: impl Fn() -> (SimpleTree, NodeKey)) -> LayoutUnit {
    let (fast, reference, _) = solve(build);
    assert_eq!(shapes(&fast), shapes(&reference));
    reference.fragments[reference.root.0 as usize].size.height
}

#[test]
fn a_column_narrowed_by_its_maximum_is_as_tall_as_its_wrapped_text() {
    let build = || {
        let (mut tree, root) = root();
        let outer = tree.insert(Some(root), column(|_| ()));
        let narrow = tree.insert(
            Some(outer),
            column(|s| s.max_size[0] = LengthValue::Px(50.)),
        );
        text(&mut tree, narrow, 2, |_| ());
        (tree, root)
    };
    assert_eq!(height(build), px(32.));
}

#[test]
fn a_column_is_as_tall_as_its_items_at_the_width_of_the_widest() {
    // The growing item is 30 px wide by itself, where its two words take two lines. The
    // 120 px text beside it in the column gives it room for one.
    let build = || {
        let (mut tree, root) = root();
        let outer = tree.insert(Some(root), row(|_| ()));
        let both = tree.insert(Some(outer), column(|_| ()));
        text(&mut tree, both, 3, |_| ());
        let line = tree.insert(Some(both), row(|_| ()));
        let grown = tree.insert(
            Some(line),
            column(|s| {
                s.size[0] = LengthValue::Px(30.);
                s.flex_grow = 1.;
            }),
        );
        text(&mut tree, grown, 2, |_| ());
        (tree, root)
    };
    assert_eq!(height(build), px(32.));
}

#[test]
fn a_percentage_width_set_by_an_edit_reads_the_width_of_the_widest_item() {
    // A column holds a 120 px text and an empty row, which an edit makes as wide as the
    // column. It went wrong only in a tree that already had a percentage, so
    // another box has one.
    let solvers = [flex_factory as SolverFactory, general_flex_factory];
    for (factory, whole) in solvers.into_iter().flat_map(|f| [(f, true), (f, false)]) {
        let (mut tree, root) = root();
        let half = row(|s| s.max_size[0] = LengthValue::Percent(0.5));
        tree.insert(Some(root), half);
        let both = tree.insert(Some(root), column(|_| ()));
        let line = tree.insert(Some(both), row(|_| ()));
        text(&mut tree, line, 3, |_| ());
        let empty = tree.insert(Some(both), row(|_| ()));
        let full = row(|s| s.size[0] = LengthValue::Percent(1.));
        let edited = edits::relaid_by(factory, whole, tree, root, &[(empty, full)]);
        let (_, size, _) = edited.iter().find(|s| s.0 == empty).unwrap();
        assert_eq!(size.width, px(120.));
    }
}

#[test]
fn a_stretched_item_shorter_at_the_width_of_the_line_shortens_its_column() {
    // The two words take two lines at 30 px and one at the 200 px of the box below them.
    let build = || {
        let (mut tree, root) = root();
        let both = tree.insert(Some(root), column(|s| s.min_size[0] = LengthValue::Auto));
        let line = tree.insert(Some(both), row(|_| ()));
        text(&mut tree, line, 2, |s| {
            s.size[0] = LengthValue::Px(30.);
            s.flex_grow = 1.;
        });
        tree.insert(Some(both), row(|s| s.size[0] = LengthValue::Px(200.)));
        (tree, root)
    };
    assert_eq!(height(build), px(16.));
}

#[test]
fn a_negative_margin_leaves_a_wrapping_row_as_wide_as_its_widest_item() {
    let build = || {
        let (mut tree, root) = root();
        let outer = tree.insert(Some(root), row(|_| ()));
        let wrapping = tree.insert(Some(outer), row(|s| s.flex_wrap = FlexWrap::Wrap));
        tree.insert(Some(wrapping), row(|s| s.margin[1] = LengthValue::Px(-3.)));
        text(&mut tree, wrapping, 1, |_| ());
        (tree, root)
    };
    let (fast, reference, _) = solve(build);
    assert_eq!(shapes(&fast), shapes(&reference));
    // The wrapping row comes third from last, before the two boxes around it.
    let wrapping = shapes(&reference).into_iter().rev().nth(2).unwrap();
    assert_eq!(wrapping.1.width, px(40.));
}
