//! A windowed list whose items follow each other from left to right (LLP 1070).
use super::*;
use exact_core::layout_seam::Constraints;

fn admit(source: &str) -> (exact_plan::Plan, crate::Links) {
    let plan = contract::compile(source).unwrap();
    let mut links = crate::DYNAMIC;
    links.regions.as_mut().unwrap().hostless_lists = true;
    (plan, links)
}

fn boot(source: &str) -> Session {
    let (plan, links) = admit(source);
    let space = Constraints::new(390 * 64, 800 * 64);
    crate::boot_selected(&plan, 1, space, "/", 0., links).unwrap()
}

/// A strip of `count` items 390 points wide, with the attributes and the body of an item.
fn strip(count: usize, attributes: &str, item: &str) -> String {
    format!(
        r#"component App
  state count = {count}
  state gap = 8
  state hidden = -1
  action space(n: number)
    gap = n
  action hide(n: number)
    hidden = n
  view
    list id="strip" testId="strip" listStyle="none" virtualized=true display="flex" width=390 {attributes}
      for i in range(count) key=i
        {item}
"#
    )
}

const SQUARE: &str = "view width=96 height=96";
const FIXED: &str = "height=96 gap=8 estimated-item-width=96";

fn settle(s: &mut Session, id: SlotId, mut at: f64) -> f64 {
    for _ in 0..20 {
        let f = s.report_window(id, at).unwrap();
        if f.measured && f.offset == at {
            return at;
        }
        at = f.offset;
    }
    panic!("items did not settle");
}

/// The mounted items with their left edge and width in the list's content.
fn items(s: &Session, id: SlotId) -> Vec<(usize, f64, f64)> {
    let mounted = &s.list(id).unwrap().mounted;
    let rows = mounted.iter().filter_map(|m| match m.child {
        Child::Row(row) => Some((row, m.slot?)),
        Child::Space(..) => None,
    });
    rows.map(|(row, slot)| {
        let [x, _, width, _] = s.core.reader_frame(slot).unwrap().map(f64::from);
        (row, x, width)
    })
    .collect()
}

#[test]
fn a_strip_mounts_only_the_items_near_the_port() {
    let mut s = boot(&strip(2000, FIXED, SQUARE));
    let id = s.target("strip").unwrap();
    let end = 2000. * 104. - 8. - 390.;
    settle(&mut s, id, 0.);
    assert_eq!(s.window_position(id), Some((0., end)));
    for at in [0., 100_000., end] {
        settle(&mut s, id, at);
        assert_eq!(s.window_position(id), Some((at, end)));
        let items = items(&s, id);
        assert!(items.len() < 20, "{} items at {at}", items.len());
        // Every item stands where a strip that builds them all puts it, and they cover the port.
        assert!(items.iter().all(|&(row, x, _)| x == row as f64 * 104.));
        assert!(items[0].1 <= at && items.last().unwrap().1 + 96. >= at + 390.);
    }
    let port = s.core.scroll_port(id).unwrap();
    assert_eq!((port.horizontal_maximum, port.maximum), (end, 0.));
}

#[test]
fn unequal_items_stay_under_the_finger_on_the_way_back() {
    let item = "view width=(40 + (i * 37) % 160) height=96";
    let mut s = boot(&strip(2000, FIXED, item));
    let id = s.target("strip").unwrap();
    settle(&mut s, id, 0.);
    let key = Value::Number(1500.);
    assert!(s.seek_window_by_id("strip", &key).unwrap());
    let mut at = s.window_position(id).unwrap().0;
    at = settle(&mut s, id, at);
    let on_screen = |s: &Session, row, at| {
        let (_, x, _) = items(s, id).into_iter().find(|item| item.0 == row)?;
        Some(x - at)
    };
    assert_eq!(on_screen(&s, 1500, at), Some(0.));
    for _ in 0..13 {
        let finger = items(&s, id);
        let (row, x, _) = *finger.iter().find(|(_, x, w)| x + w > at).unwrap();
        let before = x - at;
        settle_near(&mut s, id, at - 30.);
        at = s.window_position(id).unwrap().0;
        let after = on_screen(&s, row, at).expect("the item under the finger stays");
        assert!(
            (after - before - 30.).abs() <= 0.5,
            "item {row} jumped to {after}"
        );
    }
}

/// Report as a host does while a finger drags: the corrected offset is where the next drag starts.
fn settle_near(s: &mut Session, id: SlotId, at: f64) {
    let mut frame = s.report_window(id, at).unwrap();
    while !frame.measured {
        frame = s.report_window(id, frame.offset).unwrap();
    }
}

#[test]
fn the_gap_follows_its_value_and_leaves_out_hidden_items() {
    let item = r#"view width=(i == 23 ? 0 : 96) height=96 display=(i == hidden ? "none" : "flex")"#;
    let mut s = boot(&strip(40, "height=96 gap=gap", item));
    let id = s.target("strip").unwrap();
    settle(&mut s, id, 0.);
    // The default estimate of 32 is corrected on the way.
    s.seek_window_by_id("strip", &Value::Number(20.)).unwrap();
    let start = s.window_position(id).unwrap().0;
    settle(&mut s, id, start + 5.);
    let item = |s: &Session, row| items(s, id).into_iter().find(|i| i.0 == row).unwrap();
    let before = item(&s, 20).1 - s.window_position(id).unwrap().0;
    s.action(exact_plan::ActionsId(0), &[Value::Number(20.)])
        .unwrap();
    let at = s.window_position(id).unwrap().0;
    settle(&mut s, id, at);
    assert_eq!(item(&s, 21).1 - item(&s, 20).1, 116.);
    // Without a width it keeps its gap, as in CSS.
    assert_eq!(item(&s, 24).1 - item(&s, 22).1, 136.);
    assert_eq!(item(&s, 20).1 - s.window_position(id).unwrap().0, before);
    s.action(exact_plan::ActionsId(1), &[Value::Number(21.)])
        .unwrap();
    let at = s.window_position(id).unwrap().0;
    settle(&mut s, id, at);
    assert_eq!(item(&s, 22).1 - item(&s, 20).1, 116.);
}

#[test]
fn a_new_gap_follows_an_item_without_width_out_of_view() {
    let item = r#"view width=(i == 1 ? 0 : 96) height=96 display=(i == 2 ? "none" : "flex")"#;
    let attributes = "height=96 gap=(gap - 8) estimated-item-width=96";
    let mut s = boot(&strip(60, attributes, item));
    let id = s.target("strip").unwrap();
    settle(&mut s, id, 0.);
    settle(&mut s, id, 3000.);
    s.action(exact_plan::ActionsId(0), &[Value::Number(28.)])
        .unwrap();
    let at = s.window_position(id).unwrap().0;
    settle(&mut s, id, at);
    assert!(items(&s, id)[0].0 > 3);
    // 58 items of 96 and the gap after each displayed item but the last.
    let end = 58. * 96. + 58. * 20. - 390.;
    assert_eq!(s.window_position(id).unwrap().1, end);
}

#[test]
fn a_strip_whose_items_set_their_order_builds_them_all() {
    for (item, windowed) in [
        (
            "view width=96 height=96 order=(i == hidden ? -1 : 0)",
            false,
        ),
        (SQUARE, true),
    ] {
        // `exact test` boots with these links.
        let (plan, mut links) = admit(&strip(40, FIXED, item));
        links.theme.as_mut().unwrap().contextual = true;
        let space = Constraints::new(390 * 64, 800 * 64);
        let s = crate::boot_selected(&plan, 1, space, "/", 0., links).unwrap();
        let id = s.target("strip").unwrap();
        assert_eq!(s.list(id).is_some(), windowed, "{item}");
        let built = s.core.reader().child_order(id).len();
        assert_eq!(built == 40, !windowed, "{built} for {item}");
    }
}

#[test]
fn an_item_stands_across_the_strip_as_in_a_flex_row() {
    let height = |attributes: &str, item: &str| {
        let mut s = boot(&strip(40, attributes, item));
        let id = s.target("strip").unwrap();
        settle(&mut s, id, 0.);
        let row = s.list(id).unwrap().mounted[0].slot.unwrap();
        let item = s.core.reader().child_order(row).get(0).unwrap();
        let [_, y, _, h] = s.core.reader_frame(item).unwrap();
        let [_, top, _, _] = s.core.reader_frame(row).unwrap();
        (top + y, h)
    };
    assert_eq!(height("height=120", "view width=96"), (0., 120.));
    assert_eq!(
        height("height=120", r#"view width=96 height="100%""#),
        (0., 120.)
    );
    assert_eq!(height("height=120", "view width=96 height=40"), (0., 40.));
    let center = r#"height=120 align-items="center""#;
    assert_eq!(height(center, "view width=96 height=40"), (40., 40.));
    let count = "height=(gap * 10)";
    assert_eq!(height(count, "view width=96"), (0., 80.));
}

#[test]
fn a_page_takes_the_width_of_the_strip() {
    let page = r#"view width="100%" height=96"#;
    let mut s = boot(&strip(
        500,
        r#"height=96 box-sizing="border-box" padding-inline=20 gap=8"#,
        page,
    ));
    let id = s.target("strip").unwrap();
    settle(&mut s, id, 0.);
    assert_eq!(items(&s, id)[..2], [(0, 20., 350.), (1, 378., 350.)]);
    s.seek_window_by_id("strip", &Value::Number(300.)).unwrap();
    let at = s.window_position(id).unwrap().0;
    settle(&mut s, id, at);
    assert!(items(&s, id).len() < 20);
}

#[test]
fn a_strip_names_the_width_it_cannot_measure() {
    let missing = |attributes: &str, item: &str| {
        let (plan, links) = admit(&strip(40, attributes, item));
        let missing = links.admit(&plan).unwrap().missing;
        missing.into_keys().collect::<Vec<_>>()
    };
    assert!(missing(FIXED, SQUARE).is_empty());
    assert_eq!(
        missing("height=96 estimated-item-width=count", SQUARE),
        ["list.estimate"]
    );
    let half = r#"view width="50%" height=96"#;
    assert_eq!(missing("height=96", half), ["list.row-percentage-width"]);
}
