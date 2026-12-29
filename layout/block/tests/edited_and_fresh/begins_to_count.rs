//! An item of a grid that kept its layout at the height of its row, and an edit that brings
//! something into it that does not allow this. The boxes above have to learn of it.
use super::heights_in_grids::{high, with, SHORT};
use super::*;

/// Which box of the target a style is for: the box itself, or the text in it.
#[derive(Clone, Copy, PartialEq)]
enum At {
    Outer,
    Text,
}

/// In a column, higher than the column: a lower basis would not show, as no item is lower than its
/// content.
fn higher_than_all() -> BoxStyle {
    with(style(Display::Block), |s| {
        s.flex_basis = LengthValue::Percent(1.5);
        s.flex_shrink = 0.;
    })
}

fn words() -> BoxStyle {
    with(style(Display::Block), |s| {
        s.leaf_sizing = LeafSizing::BlockText;
    })
}

/// One of each kind of style that has an item laid out again.
fn kinds() -> Vec<(&'static str, At, BoxStyle)> {
    use LengthValue::Percent;
    let wide = || Some(AspectRatio::new(2., 1.));
    let boxed = |edit: &dyn Fn(&mut BoxStyle)| (At::Outer, with(style(Display::Block), edit));
    let flowing = |edit: &dyn Fn(&mut BoxStyle)| (At::Text, with(words(), edit));
    let rows = |rows: Vec<GridTrackSize>| {
        boxed(&move |s| {
            s.display = Display::Grid;
            s.grid.rows = rows.clone();
        })
    };
    let all = [
        (
            "vertical text",
            flowing(&|s| s.writing.mode = WritingMode::VerticalRl),
        ),
        (
            "vertical box",
            boxed(&|s| s.writing.mode = WritingMode::VerticalRl),
        ),
        ("ratio", boxed(&|s| s.aspect_ratio = wide())),
        ("ratio of a text", flowing(&|s| s.aspect_ratio = wide())),
        ("percentage height", boxed(&|s| s.size[1] = Percent(0.5))),
        (
            "percentage height of a text",
            flowing(&|s| s.size[1] = Percent(0.5)),
        ),
        (
            "percentage minimum",
            boxed(&|s| s.min_size[1] = Percent(1.)),
        ),
        (
            "percentage maximum",
            boxed(&|s| s.max_size[1] = Percent(0.2)),
        ),
        (
            "stretch",
            boxed(&|s| s.size[1] = LengthValue::Keyword(SizeKeyword::Stretch)),
        ),
        (
            "percentage gap",
            boxed(&|s| {
                *s = column();
                s.gap[1] = Percent(0.2);
            }),
        ),
        ("percentage basis", boxed(&|s| *s = higher_than_all())),
        (
            "wrapping column",
            boxed(&|s| {
                *s = column();
                s.flex_wrap = FlexWrap::Wrap;
            }),
        ),
        (
            "capped wrapping column",
            boxed(&|s| {
                *s = column();
                s.flex_wrap = FlexWrap::Wrap;
                s.max_size[1] = Percent(0.3);
            }),
        ),
        ("flexible row", rows(vec![GridTrackSize::Fr(1.)])),
        ("less than a whole row", rows(vec![GridTrackSize::Fr(0.5)])),
        (
            "percentage row",
            rows(vec![GridTrackSize::Length(Percent(0.5))]),
        ),
        (
            "repeated rows",
            boxed(&|s| {
                s.display = Display::Grid;
                s.grid_container.auto_repeat[1] = Some(GridAutoRepeat {
                    at: 0,
                    tracks: vec![GridTrackSize::Length(px(12.))],
                    fit: false,
                });
            }),
        ),
        ("lanes", boxed(&|s| s.display = Display::GridLanes)),
        ("table", boxed(&|s| s.display = Display::Table)),
        ("float", boxed(&|s| s.float = FloatSide::Left)),
        ("floating text", flowing(&|s| s.float = FloatSide::Left)),
        ("fixed", boxed(&|s| s.position = Position::Fixed)),
        ("absolute", boxed(&|s| s.position = Position::Absolute)),
        (
            "absolute at the bottom",
            boxed(&|s| {
                s.position = Position::Absolute;
                s.inset[2] = px(0.);
            }),
        ),
        ("sticky", boxed(&|s| s.position = Position::Sticky)),
        (
            "relative offset",
            boxed(&|s| {
                s.position = Position::Relative;
                s.inset[0] = Percent(0.5);
            }),
        ),
        (
            "gutter",
            boxed(&|s| {
                s.overflow = [Overflow::Scroll; 2];
                s.scrollbar_gutter.right = LayoutUnit::from_raw(640);
            }),
        ),
        (
            "baseline",
            boxed(&|s| {
                *s = flex(FlexDirection::Row);
                s.align_items = AlignItems::Baseline;
            }),
        ),
        (
            "own baseline",
            flowing(&|s| s.align_self = AlignSelf::Baseline),
        ),
        (
            "last baseline",
            boxed(&|s| {
                *s = flex(FlexDirection::Row);
                s.align_items = AlignItems::LastBaseline;
            }),
        ),
        (
            "baseline in a grid",
            boxed(&|s| {
                s.display = Display::Grid;
                s.grid_container.align_items = GridAlignment::Safe(AlignSelf::Baseline);
            }),
        ),
        (
            "own baseline in a grid",
            flowing(&|s| s.grid_item.align_self = GridAlignment::Standard(AlignSelf::LastBaseline)),
        ),
    ];
    all.map(|(name, (at, s))| (name, at, s)).into()
}

fn count(at: &Node) -> usize {
    1 + at.2.iter().map(count).sum::<usize>()
}

/// The index of the box that is reached by these places among children, from the page.
fn index(mut at: &Node, path: &[usize]) -> usize {
    let mut index = 0;
    for &place in path {
        index += 1 + at.2[..place].iter().map(count).sum::<usize>();
        at = &at.2[place];
    }
    index
}

/// Boxes that the item keeps its layout with, though the tree counts percentages of both axes and a
/// box that is not plain in them. Beside them, one more changes no count from nothing.
fn counted() -> Node {
    let around = with(sized(px(9.), px(9.)), |s| s.position = Position::Relative);
    let placed = with(sized(px(20.), LengthValue::Auto), |s| {
        s.position = Position::Absolute;
        s.inset[2] = px(0.);
    });
    let part = sized(px(3.), LengthValue::Percent(0.5));
    let half = node(sized(LengthValue::Percent(0.5), px(4.)), vec![]);
    let grid = node(style(Display::Grid), vec![node(part, vec![half])]);
    node(around, vec![grid, node(placed, vec![])])
}

/// How the style gets into the item.
#[derive(Clone, Copy, Debug)]
enum Way {
    Styled,
    Added,
    Shown,
    MovedIn,
    UndoneBefore,
}

/// These boxes between two that keep the height and the baseline of a row, whatever they do.
fn between(mut inside: Vec<Node>) -> Vec<Node> {
    inside.insert(0, text(style(Display::Block), SHORT + 1));
    inside.push(node(sized(px(7.), px(60.)), vec![]));
    inside
}

/// The page with an item of the first of these styles, in it the boxes of the others, one in the
/// other, around the target, and the edits.
fn case(way: Way, around: &[BoxStyle], at: At, kind: &BoxStyle) -> (Node, Vec<Edit>) {
    // A new box or a shown one has to be told of even if nothing else in it counts.
    let was_there = matches!(way, Way::Styled | Way::UndoneBefore);
    let target = |outer: BoxStyle, inner: BoxStyle| {
        let mut inside = vec![Node(inner, SHORT + 5, vec![]), high(10.)];
        inside.extend(was_there.then(counted));
        node(outer, inside)
    };
    let plain = || style(Display::Block);
    let [outer, inner] = match at {
        At::Outer => [kind.clone(), words()],
        At::Text => [plain(), kind.clone()],
    };
    let there = match way {
        Way::Styled | Way::UndoneBefore => Some(target(plain(), words())),
        Way::Shown => Some(node(
            style(Display::None),
            vec![target(outer.clone(), inner.clone())],
        )),
        Way::Added | Way::MovedIn => None,
    };
    let mut inside: Vec<_> = there.into_iter().chain([counted()]).collect();
    let (item, around) = around.split_first().unwrap();
    for s in around {
        inside = vec![node(s.clone(), between(inside))];
    }
    let inside = between(inside);
    let parked = matches!(way, Way::MovedIn).then(|| target(outer.clone(), inner.clone()));
    let grid = node(style(Display::Grid), vec![node(item.clone(), inside)]);
    let beside = node(plain(), parked.into_iter().collect());
    let page = |width| sized(px(width), LengthValue::Auto);
    let tree = node(page(300.), vec![grid, beside]);
    let mut path = vec![0, 0];
    path.extend(vec![1; around.len()]);
    let parent = index(&tree, &path);
    let box_at = parent + 2;
    let begins = || match at {
        At::Outer => Edit::Style(box_at, kind.clone()),
        At::Text => Edit::Style(box_at + 1, kind.clone()),
    };
    let next = count(&tree);
    let edits = match way {
        Way::Styled => vec![begins()],
        Way::UndoneBefore => vec![Edit::Undone(vec![begins()]), begins()],
        Way::Shown => vec![Edit::Style(box_at, plain())],
        Way::Added => vec![Edit::AtOnce(vec![
            Edit::Add(parent, outer),
            Edit::Add(next, inner),
            Edit::Text(next + 1, SHORT + 5),
            Edit::Add(next, sized(LengthValue::Auto, px(10.))),
        ])],
        Way::MovedIn => vec![Edit::Move(index(&tree, &[1, 0]), parent, 1)],
    };
    (tree, edits)
}

/// Lays the page out after the edits. Gives its boxes, whether the item of the grid has the layout
/// that measured its row and whether the list allows this, and whether the tree counts a width in
/// it that follows a height.
fn after(tree: &Node, edits: &[Edit]) -> (Boxes, [bool; 2], bool) {
    let (job, all, mut boxes, _) = job_after(&in_width(320), tree, edits, Lay::Edited);
    let id = job.accepted_fragment(all[2]).unwrap();
    let key = job.arena().with(id, |f| f.key.0);
    let stands = job.arena().space(key).fixed[1].is_none();
    let allowed = settled_in_row(job.tree(), job.arena(), all[2]);
    let follows = job.tree().hints(all[2]).intrinsic_depends_on_block != 0;
    (boxes.pop().unwrap(), [stands, allowed], follows)
}

/// The item stands before the edits, unless a hidden box in it has a width that would follow its
/// height: the tree counts that too. After them it does only if the list allows it, and its boxes
/// are those of a fresh layout.
fn check(tree: &Node, edits: &[Edit]) -> Result<(), &'static str> {
    let (_, before, follows) = after(tree, &[]);
    if before != [!follows; 2] {
        return Err("is laid out twice before the edit");
    }
    let (edited, now, _) = after(tree, edits);
    if now == [true, false] {
        return Err("stands after the edit");
    }
    // A layout in steps keeps no item.
    for fresh in [Lay::Fresh, Lay::FreshInSteps] {
        if edited != turns(&in_width(320), tree, edits, fresh).0.remove(0) {
            return Err("has other boxes than in a fresh layout");
        }
    }
    Ok(())
}

fn boxes_around() -> [BoxStyle; 4] {
    [
        style(Display::Block),
        flex(FlexDirection::Row),
        column(),
        style(Display::Grid),
    ]
}

fn named(around: &[BoxStyle]) -> String {
    let kinds: Vec<_> = (around.iter().map(|s| (s.display, s.flex_direction))).collect();
    std::format!("{kinds:?}")
}

#[test]
fn an_edit_that_brings_a_height_reader_into_an_item_has_it_laid_out_again() {
    let mut alike = vec![];
    let mut mixed = vec![];
    for a in &boxes_around() {
        alike.extend((1..4).map(|depth| vec![a.clone(); depth]));
        for b in &boxes_around() {
            mixed.push(vec![a.clone(), b.clone()]);
            mixed.push(vec![a.clone(), b.clone(), b.clone()]);
        }
    }
    let ways = [
        (Way::Styled, &alike),
        (Way::Styled, &mixed),
        (Way::Added, &alike),
        (Way::Shown, &alike),
        (Way::MovedIn, &alike),
        (Way::UndoneBefore, &alike),
    ];
    let (mut wrong, mut cases) = (vec![], 0);
    for (name, at, kind) in kinds() {
        for (way, all) in ways {
            for around in all {
                cases += 1;
                let (tree, edits) = case(way, around, at, &kind);
                if let Err(what) = check(&tree, &edits) {
                    wrong.push(std::format!("{name}, {way:?}, {}: {what}", named(around)));
                }
            }
        }
    }
    assert!(wrong.is_empty(), "{} of {cases}: {wrong:#?}", wrong.len());
}

/// An edit that has an item laid out again though the box it changes is on the list before and
/// after, or already counts as one that reads its height. It takes away what a box in it stands by,
/// turns a container into a column, lets the height of a text follow the room it is offered, or
/// makes a percentage of an offset. Or it brings another length that reads a height to a box that
/// has a percentage height in a grid, or percentage rows and is a column, which has no use for them.
#[test]
fn an_edit_that_changes_what_a_box_in_an_item_counts_for_has_it_laid_out_again() {
    let relative = |s: BoxStyle| with(s, |s| s.position = Position::Relative);
    let low = with(sized(px(5.), px(5.)), |s| {
        s.position = Position::Absolute;
        s.inset[2] = px(0.);
    });
    let part = node(sized(px(3.), LengthValue::Percent(0.5)), vec![high(4.)]);
    let grid = || style(Display::Grid);
    let block = || style(Display::Block);
    let row = || flex(FlexDirection::Row);
    let to = |s: BoxStyle| Edit::Style(0, s);
    let follows = Edit::Text(1, images::loaded(4, 3));
    let mut rows = column();
    rows.grid.rows = vec![GridTrackSize::Length(LengthValue::Percent(0.25))];
    let mut gap = column();
    gap.gap[1] = LengthValue::Percent(0.1);
    let down = |top| with(relative(block()), |s| s.inset[0] = top);
    let words = || text(block(), SHORT + 2);
    let half = |basis| {
        with(higher_than_all(), |s| {
            s.size[1] = LengthValue::Percent(0.5);
            s.flex_basis = basis;
        })
    };
    let stretched = with(half(LengthValue::Auto), |s| {
        s.size[1] = LengthValue::Keyword(SizeKeyword::Stretch);
    });
    let shown_as = |s: &BoxStyle, display| with(s.clone(), |s| s.display = display);
    // The box, what is in it, and the edit.
    let cases = [
        ("no grid around", grid(), part, to(block())),
        (
            "no place",
            relative(block()),
            node(low, vec![]),
            to(block()),
        ),
        (
            "a column",
            row(),
            node(higher_than_all(), vec![high(4.)]),
            to(column()),
        ),
        ("a text", block(), words(), follows),
        ("a gap", rows.clone(), words(), to(gap)),
        (
            "rows",
            rows.clone(),
            words(),
            to(shown_as(&rows, Display::Grid)),
        ),
        (
            "rows of lanes",
            rows.clone(),
            words(),
            to(shown_as(&rows, Display::GridLanes)),
        ),
        (
            "an offset",
            down(px(1.)),
            words(),
            to(down(LengthValue::Percent(0.5))),
        ),
        (
            "a basis",
            grid(),
            node(
                column(),
                vec![node(half(LengthValue::Auto), vec![high(4.)])],
            ),
            Edit::Style(2, half(LengthValue::Percent(1.5))),
        ),
        (
            "a stretched height",
            grid(),
            node(half(LengthValue::Auto), vec![high(4.)]),
            Edit::Style(1, stretched),
        ),
    ];
    let mut wrong = vec![];
    for (name, changed, inside, edit) in cases {
        for item in boxes_around() {
            for depth in 0..3 {
                let target = node(changed.clone(), vec![inside.clone(), high(10.)]);
                let mut inner = between(vec![target, counted()]);
                for _ in 0..depth {
                    inner = between(vec![node(item.clone(), inner), counted()]);
                }
                let grid = node(grid(), vec![node(item.clone(), inner)]);
                let tree = node(sized(px(300.), LengthValue::Auto), vec![grid]);
                let edit = match edit.clone() {
                    Edit::Style(at, s) => Edit::Style(4 + 2 * depth + at, s),
                    _ => Edit::Text(5 + 2 * depth, images::loaded(4, 3)),
                };
                if let Err(what) = check(&tree, &[edit]) {
                    let around = named(&vec![item.clone(); depth + 1]);
                    wrong.push(std::format!("{name}, in {around}: {what}"));
                }
            }
        }
    }
    assert!(wrong.is_empty(), "{} of 120: {wrong:#?}", wrong.len());
}
