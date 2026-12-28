//! Vertical text with a percentage height, edited and fresh.
use super::*;
use exact_core::{
    style_ir::literal::{value, Literal},
    Turn,
};

type Page = Vec<(Option<usize>, &'static str, &'static str)>;

const TEXT: &str = "writing-mode: vertical-rl; height: 50%";
const COLUMN: &str = "display: flex; flex-direction: column";
const WORDS: &str = "one two six ten all";

fn css(declarations: &str) -> StyleSite {
    let rules: Vec<_> = declarations
        .split(';')
        .filter_map(|line| line.split_once(':'))
        .map(|(name, of)| {
            let property = match name.trim() {
                "align-items" => StylePropId::ALIGN,
                "align-self" => StylePropId::ALIGN_SELF,
                "display" => StylePropId::DISPLAY,
                "flex-direction" => StylePropId::FLEX_DIRECTION,
                "flex-grow" => StylePropId::FLEX_GROW,
                "flex-wrap" => StylePropId::WRAP,
                "height" => StylePropId::HEIGHT,
                "margin-top" => StylePropId::MARGIN_TOP,
                "max-height" => StylePropId::MAX_HEIGHT,
                "max-width" => StylePropId::MAX_WIDTH,
                "min-height" => StylePropId::MIN_HEIGHT,
                "min-width" => StylePropId::MIN_WIDTH,
                "padding-top" => StylePropId::PAD_TOP,
                "width" => StylePropId::WIDTH,
                "writing-mode" => StylePropId::WRITING_MODE,
                name => panic!("{name}"),
            };
            let of = of.trim();
            let literal = of.parse().map_or(Literal::Str(of), Literal::Number);
            (property, value(property, literal).unwrap())
        })
        .collect();
    site(&rules)
}

fn boxes(s: &CoreSession, ids: &[SlotId]) -> Vec<Rect> {
    ids.iter().map(|&id| rect(s, id)).collect()
}

fn lay_out(page: &Page, height: i32) -> (CoreSession, Vec<SlotId>) {
    let mut s = session();
    let ids = s.turn(|t| mount(t, page, height)).unwrap();
    (s, ids)
}

fn mount(t: &mut Turn<'_>, page: &Page, height: i32) -> Result<Vec<SlotId>, CoreFault> {
    let mut ids: Vec<SlotId> = Vec::new();
    for &(parent, text, style) in page {
        let (kind, space) = match (parent, text) {
            (None, _) => (LayoutKind::Container, window(height)),
            (_, "") => (LayoutKind::Container, NONE),
            _ => (LayoutKind::Text, NONE),
        };
        let parent = parent.map(|p| ids[p]);
        ids.push(t.layout_node(text, parent, kind, space, css(style))?);
    }
    Ok(ids)
}

fn window(height: i32) -> Constraints {
    Constraints::new(320 * 64, height * 64)
}

fn fresh(page: &Page, height: i32) -> Vec<Rect> {
    let (s, ids) = lay_out(page, height);
    boxes(&s, &ids)
}

/// A row of a grid is as high as the vertical text in it, not as that is wide, also after an
/// edit of the text below: the boxes of Chromium and Firefox.
#[test]
fn an_edit_below_vertical_text_in_a_grid_keeps_its_row() {
    use exact_core_layout::templates::{install, Breadth::Px, Track::Size};
    let mut s = CoreSession::new(1);
    let columns = [(1, vec![Size(Px(40.))])];
    let driver = install(driver_all_without_inline(), columns.into()).unwrap();
    s.set_layout_driver(Some(driver));
    let ids = s
        .turn(|t| {
            let grid = site(&[
                (StylePropId::DISPLAY, StyleValue::Display(Display::Grid)),
                (StylePropId::GRID_COLUMNS, StyleValue::GridTracks(1)),
            ]);
            let space = Constraints::new(320 * 64, 480 * 64);
            let page = t.layout_node("", None, LayoutKind::Container, space, css(""))?;
            let grid = t.layout_node("", Some(page), LayoutKind::Container, NONE, grid)?;
            let mut ids = vec![page];
            for style in ["", "", "writing-mode: vertical-rl", ""] {
                ids.push(t.layout_node("one", Some(grid), LayoutKind::Text, NONE, css(style))?);
            }
            Ok(ids)
        })
        .unwrap();
    s.turn(|t| t.set_text(ids[4], "one two")).unwrap();
    let rows = [(0, 16), (16, 16), (32, 24), (56, 32)].map(|(y, height)| in_px(0, y, 40, height));
    assert_eq!(
        boxes(&s, &ids),
        [&[in_px(0, 0, 320, 88)], &rows[..]].concat()
    );
}

/// CSS Grid 2 §12.1: columns are sized as if a row had its fixed maximum. The lines of vertical
/// text are no longer than that, and the column is as wide as they are. A percentage of its width
/// changes nothing, nor does an edit that adds it or takes it away: Chromium's boxes. In Firefox no
/// row counts, and all columns are 156px wide.
#[test]
fn a_column_is_as_wide_as_vertical_text_in_its_row() {
    use exact_core_layout::templates::{install, Breadth::*, Track::*};
    let vertical = "writing-mode: vertical-rl";
    let narrow = ["max-width: 50%", "width: 50%", "min-width: 10%"]
        .map(|size| format!("{vertical}; {size}").leak() as &str);
    // Two lines in a page 600px high.
    let long = [WORDS; 6].join(" ").leak() as &str;
    for (words, row, width, height) in [
        (WORDS, Size(Auto), 156, 152),
        (WORDS, Size(Percent(5000)), 156, 76),
        (WORDS, Size(Percent(15000)), 156, 228),
        (WORDS, Size(FitPx(100.)), 156, 152),
        (WORDS, Size(Px(100.)), 164, 100),
        (WORDS, MinMax(Px(40.), Px(100.)), 164, 100),
        (WORDS, MinMax(Auto, Px(100.)), 164, 100),
        (long, Size(Auto), 164, 600),
        (long, Size(Percent(5000)), 164, 300),
        (long, Size(Percent(15000)), 164, 900),
    ] {
        let edits = narrow.iter().flat_map(|&n| [(vertical, n), (n, vertical)]);
        for (before, after) in edits {
            let mut s = CoreSession::new(1);
            let tracks = [(1, vec![Size(Auto); 2]), (2, vec![row])];
            let driver = install(driver_all_without_inline(), tracks.into()).unwrap();
            s.set_layout_driver(Some(driver));
            let ids = s
                .turn(|t| {
                    let grid = site(&[
                        (StylePropId::DISPLAY, StyleValue::Display(Display::Grid)),
                        (StylePropId::GRID_COLUMNS, StyleValue::GridTracks(1)),
                        (StylePropId::GRID_ROWS, StyleValue::GridTracks(2)),
                    ]);
                    let (all, text) = (LayoutKind::Container, LayoutKind::Text);
                    let window = Constraints::new(320 * 64, 600 * 64);
                    let page = t.layout_node("", None, all, window, css(""))?;
                    let grid = t.layout_node("", Some(page), all, NONE, grid)?;
                    let cell = t.layout_node("", Some(grid), all, NONE, css(""))?;
                    let tall = t.layout_node(words, Some(cell), text, NONE, css(before))?;
                    let beside = t.layout_node("one", Some(grid), text, NONE, css(""))?;
                    Ok([cell, tall, beside])
                })
                .unwrap();
            let cells = [
                in_px(0, 0, width, height),
                in_px(width, 0, 320 - width, height),
            ];
            assert_eq!([rect(&s, ids[0]), rect(&s, ids[2])], cells, "{before}");
            s.turn(|t| t.set_layout_style(ids[1], css(after))).unwrap();
            assert_eq!([rect(&s, ids[0]), rect(&s, ids[2])], cells, "{after}");
        }
    }
}

/// The height of a grid does not cut what vertical text gives to its rows, neither alone in a
/// `max-content` row nor in a row that grows for an item over two: the boxes of Chromium and Firefox.
#[test]
fn a_row_takes_vertical_text_longer_than_its_grid() {
    use exact_core_layout::templates::{install, Breadth::*, Track::*};
    for (row, spanning, height) in [(MaxContent, 0, 152), (Auto, 0, 60), (Auto, 120, 64)] {
        let mut s = CoreSession::new(1);
        let tracks = [(1, vec![Size(Auto); 2]), (2, vec![Size(row), Size(Auto)])];
        let driver = install(driver_all_without_inline(), tracks.into()).unwrap();
        s.set_layout_driver(Some(driver));
        let text = s
            .turn(|t| {
                let (all, text) = (LayoutKind::Container, LayoutKind::Text);
                let grid = site(&[
                    (StylePropId::DISPLAY, StyleValue::Display(Display::Grid)),
                    (StylePropId::GRID_COLUMNS, StyleValue::GridTracks(1)),
                    (StylePropId::GRID_ROWS, StyleValue::GridTracks(2)),
                    (StylePropId::HEIGHT, px(60)),
                ]);
                let both = site(&[(
                    StylePropId::GRID_ROW,
                    StyleValue::GridPlacement([1 << 30 | 1, 1 << 30 | 3]),
                )]);
                let window = Constraints::new(320 * 64, 600 * 64);
                let page = t.layout_node("", None, all, window, css(""))?;
                let grid = t.layout_node("", Some(page), all, NONE, grid)?;
                let text = t.layout_node(
                    WORDS,
                    Some(grid),
                    text,
                    NONE,
                    css("writing-mode: vertical-rl; min-height: 8px"),
                )?;
                let beside = t.layout_node("", Some(grid), all, NONE, both)?;
                let tall = site(&[(StylePropId::HEIGHT, px(spanning))]);
                t.layout_node("", Some(beside), all, NONE, tall)?;
                Ok(text)
            })
            .unwrap();
        assert_eq!(rect(&s, text).height, height * 64, "{row:?} {spanning}");
    }
}

/// The first line of a list, which vertical text is not, gives the baseline for the text beside it,
/// also after an edit further down: Chromium's boxes. Firefox takes the upper edge of the
/// vertical text.
#[test]
fn a_text_beside_a_list_stays_on_its_first_horizontal_line() {
    let row = "display: flex; align-items: baseline";
    let mut page: Page = vec![(None, "", ""), (Some(0), "", row)];
    page.extend([(Some(1), "", "width: 80px"), (Some(1), "one", "")]);
    page.push((Some(2), "", "height: 10px"));
    page.push((Some(2), "one", "writing-mode: vertical-rl"));
    page.extend([(Some(2), "one", ""); 14]);
    let boxes = edited(page, &[(19, "one two six ten", "")]);
    assert_eq!(boxes[3], in_px(80, 34, 24, 16));
}

/// Vertical text that starts a wrapping row gives it its lower edge for a baseline, also after an
/// edit beside it: Chromium's boxes.
#[test]
fn a_text_beside_a_wrapping_row_stays_on_the_edge_of_its_vertical_text() {
    let row = "display: flex; align-items: baseline";
    let wraps = "display: flex; flex-wrap: wrap; width: 100px";
    let vertical = "writing-mode: vertical-rl; align-self: flex-start";
    let mut page: Page = vec![(None, "", ""), (Some(0), "", row)];
    page.extend([(Some(1), "", wraps), (Some(1), "one", "")]);
    page.push((Some(2), "one", vertical));
    page.extend([(Some(2), "", "width: 40px"); 15]);
    page.extend((5..20).map(|item| (Some(item), "one", "")));
    let boxes = edited(page, &[(20, "one two", "")]);
    assert_eq!(boxes[3], in_px(100, 12, 24, 16));
}

/// The boxes of the page after `edits`, each a turn, which are those of a fresh layout.
fn edited(mut page: Page, edits: &[(usize, &'static str, &'static str)]) -> Vec<Rect> {
    let (mut s, ids) = lay_out(&page, 480);
    for &(at, text, style) in edits {
        s.turn(|t| {
            if page[at].1 != text {
                t.set_text(ids[at], text)?;
            }
            t.set_layout_style(ids[at], css(style))
        })
        .unwrap();
        (page[at].1, page[at].2) = (text, style);
        assert_eq!(boxes(&s, &ids), fresh(&page, 480), "{page:?}");
    }
    boxes(&s, &ids)
}

/// A stretched block has a definite height for the text, and loses it again.
#[test]
fn a_row_that_stretches_a_block_changes_its_vertical_text() {
    let [start, stretch] = [
        "display: flex; align-items: flex-start",
        "display: flex; align-items: stretch",
    ];
    let page = vec![
        (None, "", ""),
        (Some(0), "", start),
        (Some(1), "", "width: 100px"),
        (Some(2), "one", TEXT),
    ];
    edited(page, &[(1, "", stretch), (1, "", start), (1, "", stretch)]);
}

/// Half of the block's maximum, in a row and in a column: 25px in Chromium and Firefox.
#[test]
fn vertical_text_keeps_half_of_a_maximum_when_a_row_becomes_a_column() {
    let page = vec![
        (None, "", COLUMN),
        (Some(0), "", ""),
        (Some(1), "", "display: flex; width: 50%"),
        (
            Some(2),
            "",
            "height: 100%; max-width: 25%; max-height: 50px",
        ),
        (Some(3), WORDS, TEXT),
    ];
    let column = "display: flex; flex-direction: column; max-width: 50%";
    let after = edited(page, &[(2, "", column)]);
    assert_eq!(after[4].height, 25 * 64);
}

/// A row with a height from its content gives none to the text.
#[test]
fn vertical_text_follows_the_text_beside_it_that_makes_the_row() {
    let page = vec![
        (None, "", COLUMN),
        (Some(0), "", "display: flex"),
        (Some(1), "", "width: 100px; height: 25%"),
        (Some(2), "one", TEXT),
        (Some(2), WORDS, ""),
    ];
    edited(page, &[(4, "one", ""), (4, WORDS, "")]);
}

/// A column's height from its content is no basis either: the text takes half of the page.
#[test]
fn vertical_text_in_a_column_is_half_as_high_as_the_page() {
    let page = vec![
        (None, "", ""),
        (Some(0), "", COLUMN),
        (Some(1), "", "flex-grow: 1"),
        (Some(2), "one", TEXT),
    ];
    let first = lay_out(&page, 480);
    let before = boxes(&first.0, &first.1);
    let after = edited(page, &[(3, WORDS, TEXT), (3, "one", TEXT)]);
    assert_eq!(after, before);
    assert_eq!(after[3].height, 240 * 64);
}

/// The boxes around a text from the outside, by the box that `{}` stands for: a block, a row and a
/// column of unstretched items, a stretching row, a grid of unstretched items and a stretching one.
const AROUND: [&str; 6] = [
    "",
    "display: flex; align-items: flex-start",
    "display: flex; flex-direction: column; align-items: flex-start",
    "display: flex",
    "display: grid; align-items: start",
    "display: grid",
];
/// A whole line and half of one, in a page that does not wrap it.
const LINE: i32 = -1;
const HALF: i32 = -2;
/// The text's height in Chromium with a window 600px high. Firefox's is the same but for two kinds:
/// a 150 is Firefox's where Chromium has 300, and a grid of `max-height: 800px` leaves its text
/// in one line there.
type Heights = [i32; 6];
const PART: [(&str, Heights); 10] = [
    ("{}", [300, 300, 300, 300, HALF, HALF]),
    ("{}; height: 200px", [100; 6]),
    ("{}; height: 25%", [300, 300, 300, 300, HALF, HALF]),
    ("{}; max-height: 200px", [100, 100, 100, 100, HALF, HALF]),
    ("{}; max-height: 800px", [300, 300, 300, 300, HALF, HALF]),
    ("{}; min-height: 200px", [300, 300, 300, 300, 100, 100]),
    ("height: 200px > {}; height: 50%", [50; 6]),
    (
        "height: 200px > {}; max-height: 50%",
        [300, 300, 100, 300, HALF, HALF],
    ),
    ("{}; height: 200px > ", [300, 300, 150, 100, 300, 150]),
    ("{}; max-height: 200px > ", [300, 300, 300, 100, 300, 150]),
];
const LONG: [(&str, Heights); 5] = [
    ("{}", [600, 600, LINE, 600, LINE, LINE]),
    ("{}; padding-top: 20px", [600, 600, LINE, 600, LINE, LINE]),
    ("{}; height: 800px", [800; 6]),
    ("{}; max-height: 800px", [600, 600, 800, 600, 800, 800]),
    ("{}; max-height: 200px > ", [600, 600, 600, 200, 600, 600]),
];

/// The page's boxes from the outside in, and the text in the last.
fn nested(boxes: &str, text: &'static str, style: &str) -> Page {
    let mut page: Page = vec![(None, "", "")];
    for style in boxes.split('>').chain([style]) {
        page.push((Some(page.len() - 1), "", style.to_owned().leak()));
    }
    page.last_mut().unwrap().1 = text;
    page
}

/// CSS Writing Modes 4 §7.3.1: a percentage of vertical text and the length of its lines are of
/// the page's height, where the box around it has neither a height nor a maximum. The boxes stay
/// those of a fresh layout as the window's height changes, also after an edit of the text and
/// after a turn that was rolled back.
#[test]
fn vertical_text_follows_the_height_of_the_window() {
    let long = "one two six ten all ".repeat(12);
    let long: &'static str = long.trim_end().to_owned().leak();
    let pages = PART.map(|row| (row, "one", "height: 50%"));
    for ((form, heights), text, style) in pages.into_iter().chain(LONG.map(|row| (row, long, ""))) {
        let style = format!("writing-mode: vertical-rl; {style}");
        let line = |s: &CoreSession, ids: &[SlotId]| rect(s, ids[2]).height;
        let (s, ids) = lay_out(&nested(AROUND[2], text, "writing-mode: vertical-rl"), 600);
        let line = line(&s, &ids);
        for (around, height) in AROUND.into_iter().zip(heights) {
            let mut page = nested(&form.replace("{}", around), text, &style);
            let (mut s, ids) = lay_out(&page, 600);
            let last = ids.len() - 1;
            let height = match height {
                LINE => line,
                HALF => line / 2,
                px => px * 64,
            };
            assert_eq!(rect(&s, ids[last]).height, height, "{page:?}");
            let same = |s: &CoreSession, page: &Page, height| {
                assert_eq!(boxes(s, &ids), fresh(page, height), "{height} {page:?}");
            };
            let resize = |s: &mut CoreSession, height| {
                s.turn(|t| t.constrain_root(ids[0], window(height)))
                    .unwrap();
            };
            resize(&mut s, 400);
            same(&s, &page, 400);
            page[last].1 = WORDS;
            s.turn(|t| t.set_text(ids[last], WORDS)).unwrap();
            same(&s, &page, 400);
            resize(&mut s, 600);
            same(&s, &page, 600);
            let back = s.turn(|t| {
                t.constrain_root(ids[0], window(500))?;
                t.set_text(ids[last], "one")?;
                Err::<(), _>(CoreFault::MalformedStyle)
            });
            assert!(back.is_err());
            same(&s, &page, 600);
            resize(&mut s, 500);
            same(&s, &page, 500);
        }
    }
}

/// Below a box of a given height, percentages of vertical text are of the page's height in both
/// browsers. They stay so as the window's width changes.
#[test]
fn a_narrower_window_leaves_the_height_of_vertical_text() {
    for (size, height) in [("height: 50%", 300), ("max-height: 50%", 152)] {
        let style = format!("writing-mode: vertical-rl; {size}");
        let boxes_around = "display: flex > width: 150px > height: 30px > > ";
        let page = nested(boxes_around, WORDS, &style);
        let (mut s, ids) = lay_out(&page, 600);
        let text = in_px(0, 0, 16, height);
        assert_eq!(rect(&s, ids[6]), text, "{size}");
        s.turn(|t| t.constrain_root(ids[0], Constraints::new(300 * 64, 600 * 64)))
            .unwrap();
        assert_eq!(rect(&s, ids[6]), text, "{size}");
    }
}

/// A box that was hidden as the window's height changed takes the new height when it is shown.
#[test]
fn a_box_shown_in_a_lower_window_has_its_height() {
    for around in AROUND {
        let mut page = nested(&format!("> {around}"), WORDS, "writing-mode: vertical-rl");
        page.push((Some(0), "one", TEXT));
        let (mut s, ids) = lay_out(&page, 600);
        s.turn(|t| t.set_layout_style(ids[1], css("display: none")))
            .unwrap();
        s.turn(|t| t.constrain_root(ids[0], window(60))).unwrap();
        s.turn(|t| t.set_layout_style(ids[1], css(""))).unwrap();
        assert_eq!(boxes(&s, &ids), fresh(&page, 60), "{around}");
    }
}

/// An edit of a long list lays out only some of its texts. The one that follows the window's
/// height is among them.
#[test]
fn a_lower_window_moves_the_lines_below_vertical_text_in_a_list() {
    for around in ["", COLUMN] {
        let mut page: Page = vec![(None, "", ""), (Some(0), "", around)];
        page.extend([(Some(1), "one", ""); 20]);
        page[12].2 = TEXT;
        let (mut s, ids) = lay_out(&page, 600);
        assert_eq!(rect(&s, ids[13]), in_px(0, 460, 320, 16), "{around}");
        s.turn(|t| t.constrain_root(ids[0], window(400))).unwrap();
        assert_eq!(boxes(&s, &ids), fresh(&page, 400), "{around}");
        assert_eq!(rect(&s, ids[13]), in_px(0, 360, 320, 16), "{around}");
    }
}

/// The width of a row's item follows the lines of the text in it, so the box after it moves.
#[test]
fn a_lower_window_moves_the_box_beside_vertical_text() {
    let page = vec![
        (None, "", ""),
        (Some(0), "", "display: flex"),
        (Some(1), "", "display: flex; flex-direction: column"),
        (Some(2), "", ""),
        (Some(3), WORDS, "writing-mode: vertical-rl"),
        (Some(1), "", "width: 10px; height: 10px"),
    ];
    let (mut s, ids) = lay_out(&page, 480);
    let before = rect(&s, ids[5]).x;
    s.turn(|t| t.constrain_root(ids[0], window(60))).unwrap();
    assert_eq!(boxes(&s, &ids), fresh(&page, 60));
    assert!(rect(&s, ids[5]).x > before);
}

/// Each text is of the page it is in.
#[test]
fn two_pages_of_one_session_have_their_own_heights() {
    let page = nested("", "one", TEXT);
    let mut s = session();
    let [low, high] = s
        .turn(|t| Ok([mount(t, &page, 200)?, mount(t, &page, 600)?]))
        .unwrap();
    let heights = |s: &CoreSession| [rect(s, low[2]).height / 64, rect(s, high[2]).height / 64];
    assert_eq!(heights(&s), [100, 300]);
    s.turn(|t| t.set_text(low[2], "two")).unwrap();
    assert_eq!(heights(&s), [100, 300]);
    s.turn(|t| t.constrain_root(high[0], window(400))).unwrap();
    assert_eq!(heights(&s), [100, 200]);
}

/// The content of a box of a given height is its automatic minimum in a column: Chromium's
/// boxes. In Firefox the page's height does not limit it.
#[test]
fn a_lower_window_shrinks_a_box_of_a_given_height_around_vertical_text() {
    let page = vec![
        (None, "", "display: block"),
        (
            Some(0),
            "",
            "display: flex; flex-direction: column; height: 18px",
        ),
        (Some(1), "", "display: block; height: 2000px"),
        (Some(2), "one", TEXT),
    ];
    let (mut s, ids) = lay_out(&page, 600);
    for (height, around, text) in [(600, 300, 150), (100, 50, 25), (400, 200, 100)] {
        s.turn(|t| t.constrain_root(ids[0], window(height)))
            .unwrap();
        let now = boxes(&s, &ids);
        assert_eq!(
            [now[2].height, now[3].height],
            [around, text].map(|v| v * 64)
        );
        assert_eq!(now, fresh(&page, height));
    }
}

/// A column shrinks a box to the least height of the vertical text in it. The lines then have the
/// smallest of the box's own height, its maximum and the page's as room; in a column the page's
/// limits only a percentage. Chromium's boxes. In Firefox the page's height limits none of them.
#[test]
fn the_page_limits_the_height_that_holds_vertical_text() {
    let long: &'static str = "word ".repeat(500).leak();
    for (style, height) in [
        ("height: 300px", 300),
        ("height: 600px", 600),
        ("height: 1800px", 1800),
        ("height: 1800px; max-height: 1200px", 1200),
        ("height: 1800px; max-height: 300px", 300),
    ] {
        for around in ["display: block", "display: flex", COLUMN] {
            let around: &'static str = format!("{around}; {style}; align-items: flex-start").leak();
            let page = |words, text| -> Page {
                let shrinks = "display: flex; flex-direction: column; height: 18px";
                vec![
                    (None, "", "display: block"),
                    (Some(0), "", shrinks),
                    (Some(1), "", around),
                    (Some(2), words, text),
                ]
            };
            for window_height in [600, 400] {
                let room = height.min(window_height);
                let lines = if around.starts_with(COLUMN) {
                    height
                } else {
                    room
                };
                let heights = |page: &Page| {
                    let (mut s, ids) = lay_out(page, 600);
                    s.turn(|t| t.constrain_root(ids[0], window(window_height)))
                        .unwrap();
                    let now = boxes(&s, &ids);
                    assert_eq!(now, fresh(page, window_height), "{around}");
                    [now[2].height / 64, now[3].height / 64]
                };
                let vertical = "writing-mode: vertical-rl";
                assert_eq!(heights(&page(long, vertical)), [lines; 2], "{around}");
                assert_eq!(
                    heights(&page("one", TEXT)),
                    [room / 2, room / 4],
                    "{around}"
                );
            }
        }
    }
}

/// The text first takes half of the page's height. A row that stretches the block makes that
/// height definite, and the text then takes half of it: the boxes of Chromium and Firefox.
#[test]
fn half_the_page_is_the_maximum_of_vertical_text_in_a_block_of_a_row() {
    const MOST: &str = "writing-mode: vertical-rl; max-height: 50%";
    for (row, text) in [
        ("display: flex", 50),
        ("display: flex; align-items: flex-start", 100),
    ] {
        let page = vec![
            (None, "", ""),
            (Some(0), "", row),
            (Some(1), "", ""),
            (Some(2), WORDS, MOST),
        ];
        let (mut s, ids) = lay_out(&page, 480);
        s.turn(|t| t.constrain_root(ids[0], window(200))).unwrap();
        let heights = boxes(&s, &ids[1..])
            .iter()
            .map(|r| r.height / 64)
            .collect::<Vec<_>>();
        assert_eq!(heights, [100, 100, text], "{row}");
        assert_eq!(boxes(&s, &ids), fresh(&page, 200));
    }
}

/// Text that turns starts and stops to read the page's height.
#[test]
fn text_that_turns_vertical_follows_the_window_from_then_on() {
    for around in AROUND {
        let mut page = nested(around, WORDS, "writing-mode: horizontal-tb");
        let (mut s, ids) = lay_out(&page, 600);
        for (height, style) in [
            (400, "writing-mode: vertical-rl; height: 50%"),
            (300, "writing-mode: horizontal-tb; height: 50%"),
            (200, "writing-mode: vertical-rl"),
            (50, "writing-mode: horizontal-tb"),
        ] {
            s.turn(|t| t.constrain_root(ids[0], window(height)))
                .unwrap();
            assert_eq!(boxes(&s, &ids), fresh(&page, height), "{page:?}");
            page[2].2 = style;
            s.turn(|t| t.set_layout_style(ids[2], css(style))).unwrap();
            assert_eq!(boxes(&s, &ids), fresh(&page, height), "{page:?}");
            s.turn(|t| t.constrain_root(ids[0], window(height + 90)))
                .unwrap();
            assert_eq!(boxes(&s, &ids), fresh(&page, height + 90), "{page:?}");
        }
    }
}

/// Text that reads the page's height leaves in the turn that changes the height.
#[test]
fn vertical_text_is_removed_as_the_window_changes() {
    for around in AROUND {
        let mut page = nested(around, "one", TEXT);
        page.push((Some(1), "two", TEXT));
        for gone in [2, 3] {
            let (mut s, mut ids) = lay_out(&page, 600);
            let mut left = page.clone();
            left.remove(gone);
            let gone = ids.remove(gone);
            let back = s.turn(|t| {
                t.constrain_root(ids[0], window(400))?;
                t.remove(gone)?;
                Err::<(), _>(CoreFault::MalformedStyle)
            });
            assert!(back.is_err());
            s.turn(|t| {
                t.constrain_root(ids[0], window(200))?;
                t.remove(gone)
            })
            .unwrap();
            assert_eq!(boxes(&s, &ids), fresh(&left, 200), "{left:?}");
            s.turn(|t| t.constrain_root(ids[0], window(500))).unwrap();
            assert_eq!(boxes(&s, &ids), fresh(&left, 500), "{left:?}");
        }
    }
}
