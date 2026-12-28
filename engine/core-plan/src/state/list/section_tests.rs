//! A windowed section shows what the whole list shows, wherever the reader is.
use super::*;
use exact_core::scene_delta::StringProperty;

const PORT: f64 = 300.;
const WHOLE: f64 = 400_000.;

/// A group's key, its rows and whether they are taller. A row's key also picks its height, and
/// a row above ten thousand is a taller one with the key of the rest.
type Groups = Vec<(u32, Vec<u32>, bool)>;
type Boxes = BTreeMap<String, [f64; 2]>;

const LIST: &str = r#"list id="list" listStyle="STYLE" virtualized=true height=HEIGHT width=(narrow ? 170 : 240) testId="list"
  for g in groups key=g.id
    section testId=`s${g.id}`
      header
        text `Group ${g.id}` height=(18 + g.id * 4) testId=`h${g.id}`
ROWS      footer
        text "End" height=13 testId=`f${g.id}`
"#;
const ROWS: &str = r#"      for r in g.rows key=(r % 10000)
        row min-height=((dense ? 20 : 30) + (r >= 10000 ? 13 : r % 7 * 6) + (g.id % 2 == 1 && grown == g.id ? 11 : 0) + (g.tall ? 9 : 0)) flex-wrap="wrap" testId=`r${r % 10000}`
          for k in range(r % 5) key=k
            view height=22 width=60
"#;

/// The rows in three loops, the second under a condition, between other content of their card.
fn joined() -> String {
    let part = |rows: &str, by: &str| {
        let rows = ROWS.replace("g.rows", &format!("g.rows.filter(r => {rows})"));
        rows.lines()
            .map(|line| format!("{by}{line}\n"))
            .collect::<String>()
    };
    [
        "      if noted\n        text \"Note\" height=17 testId=`a${g.id}`\n",
        &part("r % 10 < 4", ""),
        "      if open\n",
        &part("r % 10 >= 4 && r % 10 < 8", "  "),
        "      else\n        text \"Closed\" height=21 testId=`b${g.id}`\n",
        &part("r % 10 >= 8", ""),
        "      view height=15 testId=`c${g.id}`\n",
    ]
    .concat()
}

const TABS: &str = r#"main navigationKey="none" navigationBack="back"
  row role="tablist"
    button height=24 role="tab" aria-controls="panel" aria-selected=(tab == "a") aria-label="A"
  column position="static" role="tabpanel" id="panel"
"#;

/// A list in a port of this height. A port taller than the content builds every row.
fn boot(height: f64) -> (Session, SlotId) {
    boot_in(ROWS, "inset-grouped", false, height)
}

fn boot_in(rows: &str, style: &str, tabs: bool, height: f64) -> (Session, SlotId) {
    let list = LIST.replace("ROWS", rows).replace("STYLE", style);
    let list = list.replace("HEIGHT", &height.to_string());
    let indented = |text: &str, by: &str| -> String {
        text.lines().map(|line| format!("{by}{line}\n")).collect()
    };
    let view = match tabs {
        true => indented(TABS, "    ") + &indented(&list, "        "),
        false => indented(&list, "    "),
    };
    let source = format!(
        r#"type Group = {{ id: number, rows: number[], tall: bool }}
component App
  state tab = "a"
  state groups: Group[] = []
  state dense = false
  state narrow = false
  state grown = 0
  state open = true
  state noted = false
  action show(next: Group[])
    groups = next
  action pack
    dense = !dense
  action resize
    narrow = !narrow
  action grow(section: number)
    grown = section
  action turn
    open = !open
  action note
    noted = !noted
  view
{view}"#
    );
    let plan = contract::compile(&source).unwrap();
    let size = Constraints::new(240 * 64, height as i32 * 64);
    let mut links = crate::tests::DYNAMIC;
    if tabs {
        links.regions = Some(crate::TAB_REGIONS);
        links.columns = Some(&crate::columns::TAB_COLUMNS);
    }
    let s = crate::boot_selected(&plan, 1, size, "/", 0., links).unwrap();
    let id = s.target("list").unwrap();
    (s, id)
}

fn show(s: &mut Session, groups: &Groups) {
    let number = |n: &u32| Value::Number(f64::from(*n));
    let group = |(id, rows, tall): &(u32, Vec<u32>, bool)| {
        Value::record(vec![
            number(id),
            Value::list(rows.iter().map(number).collect()),
            Value::Bool(*tall),
        ])
    };
    let groups = Value::list(groups.iter().map(group).collect());
    s.action(ActionsId(0), &[groups]).unwrap();
}

/// Show the last revision. For a host that moves the clip itself, the engine measures an edit
/// before it publishes it, and the host answers a request to move. Returns where it moved to.
fn present(s: &mut Session, id: SlotId) -> Option<f64> {
    use exact_scroll_placement::{Ack, Payload};
    for _ in 0..8 {
        if let Some((at, target)) = s.list_preparation(id) {
            s.measure_window(id, at, target).unwrap();
        }
    }
    let list = s.list(id).unwrap();
    assert!(
        list.deferred_offset().is_none() || list.sections_measured(),
        "a move is published before layout measured the rows"
    );
    while let Some(revision) = s.take_revision() {
        s.acknowledge(revision.epoch).unwrap();
    }
    s.publish_list(id, PLACEMENT_PIXEL, false);
    let request = s.list_request(id)?;
    let Payload::Delta { run, total } = request.payload else {
        panic!("{request:?}");
    };
    let (offset, _) = s.window_position(id).unwrap();
    let ack = Ack {
        sequence: request.sequence,
        epoch: 0,
        run,
        applied: total,
        offset,
        cancelled: false,
    };
    s.acknowledge_list(id, ack);
    Some(offset)
}

/// Report as a host does until the rows at the clip are measured.
fn settle(s: &mut Session, id: SlotId, mut at: f64) {
    for _ in 0..20 {
        if places(s, id) {
            let (_, end) = s.window_position(id).unwrap();
            at = s.report_list(id, at, end, false, PLACEMENT_PIXEL);
        }
        let feedback = s.report_window(id, at).unwrap();
        let moved = present(s, id);
        if feedback.measured && moved.unwrap_or(feedback.offset) == at {
            return;
        }
        at = moved.unwrap_or(feedback.offset);
    }
    panic!("the window did not settle at {at}");
}

/// Whether the host moves the clip itself, as UIKit does.
fn places(s: &Session, id: SlotId) -> bool {
    let list = s.list(id).unwrap();
    list.placement.planner.host_offset().is_some()
}

fn refresh(s: &mut Session, id: SlotId) {
    present(s, id);
    let (at, _) = s.window_position(id).unwrap();
    settle(s, id, at);
}

/// The top, from the start of the content, and the height of every named node under `id`.
fn boxes(s: &Session, id: SlotId) -> Boxes {
    fn walk(s: &Session, id: SlotId, top: f64, out: &mut Boxes) {
        for child in s.core.collection(id).into_iter().flat_map(|c| c.iter()) {
            let [_, y, _, height] = s.core.reader_frame(child).unwrap().map(f64::from);
            let reader = s.reader();
            let row = reader.get(child).unwrap();
            if let Some(name) = row.properties.string(StringProperty::TestId) {
                name.with_str(|name| out.insert(name.to_owned(), [top + y, height]));
            }
            walk(s, child, top + y, out);
        }
    }
    let mut out = Boxes::new();
    walk(s, id, 0., &mut out);
    out
}

fn is_row(name: &str) -> bool {
    name.starts_with('r')
}

/// The port at `at` shows the same boxes as the whole list around the same row. Returns how
/// far the estimates above the port are off.
fn agree_at(window: &Session, id: SlotId, whole: &Session, all: SlotId, at: f64) -> f64 {
    let (seen, truth) = (boxes(window, id), boxes(whole, all));
    let port = |[top, height]: [f64; 2], at: f64| top + height > at && top < at + PORT;
    let shown = seen
        .iter()
        .filter(|(name, span)| !name.starts_with('s') && port(**span, at));
    let Some((first, [top, _])) = shown.min_by(|a, b| a.1[0].total_cmp(&b.1[0])) else {
        assert!(truth.is_empty(), "nothing is shown at {at}");
        return 0.;
    };
    let shift = truth[first][0] - top;
    for (name, [top, height]) in &truth {
        let expected = [top - shift, *height];
        if !port(expected, at) {
            continue;
        }
        let found = seen.get(name).copied();
        if name.starts_with('s') {
            // A section's edges count where the port shows them.
            let found = found.unwrap_or_else(|| panic!("{name} is missing at {at}"));
            let bottom = |[top, height]: [f64; 2]| top + height;
            assert!(expected[0] < at || found[0] == expected[0], "{name} top");
            if bottom(expected) <= at + PORT {
                assert_eq!(bottom(found), bottom(expected), "{name} bottom at {at}");
            }
        } else {
            assert_eq!(found, Some(expected), "{name} at {at}");
        }
    }
    assert!(
        seen.keys().filter(|name| is_row(name)).count() < 90,
        "{} rows stand",
        seen.len()
    );
    shift
}

/// The port agrees where the reader is and as far as a host moves without a report.
fn agree(window: &Session, id: SlotId, whole: &Session, all: SlotId) -> f64 {
    let (at, end) = window.window_position(id).unwrap();
    let parts = window.core.collection(id).unwrap().iter();
    let bottoms = parts.map(|part| {
        let [_, y, _, height] = window.core.reader_frame(part).unwrap();
        f64::from(y + height)
    });
    let bottom = bottoms.fold(0., f64::max);
    assert_eq!(
        end,
        (bottom - PORT).max(0.),
        "the list is as tall as its parts"
    );
    if let Some((from, to)) = window.window_quiet_interval(id) {
        agree_at(window, id, whole, all, from.max(0.));
        agree_at(window, id, whole, all, to.min(end));
    }
    agree_at(window, id, whole, all, at)
}

/// The rows in the port from the one at its top edge, by key, and how far each is from it.
fn reading(s: &Session, id: SlotId) -> Vec<(u32, f64)> {
    let (at, _) = s.window_position(id).unwrap();
    let boxes = boxes(s, id);
    let rows = boxes.iter().filter(|(name, _)| is_row(name));
    let shown = rows.filter(|(_, [top, height])| top + height > at && *top < at + PORT);
    let mut shown: Vec<_> = shown
        .map(|(name, [top, _])| (name[1..].parse().unwrap(), top - at))
        .collect();
    shown.sort_by(|a, b| a.1.total_cmp(&b.1));
    if shown.first().is_some_and(|(_, top)| *top > 0.) {
        shown.clear();
    }
    shown
}

pub(super) struct Dice(pub(super) u64);
impl Dice {
    pub(super) fn below(&mut self, n: usize) -> usize {
        self.0 = (self.0.wrapping_mul(6_364_136_223_846_793_005))
            .wrapping_add(1_442_695_040_888_963_407);
        ((self.0 >> 33) % n as u64) as usize
    }
}

fn groups(sizes: &[u32]) -> Groups {
    let mut next = 0;
    let rows = |size: &u32| {
        next += size;
        (next - size..next).collect()
    };
    let rows: Vec<Vec<u32>> = sizes.iter().map(rows).collect();
    (0..)
        .zip(rows)
        .map(|(id, rows)| (id, rows, false))
        .collect()
}

#[test]
fn random_moves_and_edits_show_the_same_rows_as_the_whole_list() {
    random_moves(12, ROWS, 14);
}

#[test]
fn random_moves_and_edits_show_the_same_rows_when_a_card_has_several_loops() {
    random_moves(24, &joined(), 16);
}

/// A key that reads the section too is worked out again in every render.
#[test]
fn random_moves_and_edits_show_the_same_rows_when_every_render_reads_the_keys_again() {
    let again = |card: &str| card.replace("key=(r % 10000)", "key=(r % 10000 + g.id * 0)");
    random_moves(12, &again(ROWS), 14);
    random_moves(12, &again(&joined()), 16);
}

/// The last two of sixteen edits turn the conditions of a card with several loops.
fn random_moves(seeds: u64, card: &str, edits: usize) {
    const THREADS: u64 = 6;
    std::thread::scope(|scope| {
        for first in 0..THREADS {
            scope.spawn(move || {
                for seed in (first..seeds).step_by(THREADS as usize) {
                    random_moves_from(seed, card, edits);
                }
            });
        }
    });
}

fn random_moves_from(seed: u64, card: &str, edits: usize) {
    let mut dice = Dice(seed);
    let mut data = groups(&[3, 120, 17, 40, 0, 16]);
    let mut fresh = 1_000;
    let style = ["inset-grouped", "plain", "grouped"][seed as usize % 3];
    let tabs = seed % 4 > 1;
    let (mut window, id) = boot_in(card, style, tabs, PORT);
    let (mut whole, all) = boot_in(card, style, tabs, WHOLE);
    show(&mut window, &data);
    show(&mut whole, &data);
    settle(&mut window, id, 0.);
    settle(&mut whole, all, 0.);
    if seed % 2 == 1 {
        let (at, end) = window.window_position(id).unwrap();
        window.report_list(id, at, end, false, PLACEMENT_PIXEL);
    }
    for _ in 0..60 {
        let (at, end) = window.window_position(id).unwrap();
        let before = reading(&window, id);
        let old = boxes(&whole, all);
        // Half of the edits are near the reader's row.
        let near = before.first().and_then(|(row, _)| {
            let mut groups = data
                .iter()
                .map(|(_, rows, _)| rows.iter().position(|r| r == row));
            let group = groups.position(|at| at.is_some())?;
            Some((group, data[group].1.iter().position(|r| r == row)?))
        });
        let reader = near.map(|(group, _)| data[group].0);
        let near = near.filter(|_| dice.below(2) == 0);
        let group = near.map_or_else(|| dice.below(data.len()), |(group, _)| group);
        let section = data[group].0;
        let rows = &mut data[group].1;
        let row = |dice: &mut Dice, rows: &[u32]| match near {
            Some((_, at)) => at.saturating_sub(dice.below(4)),
            None => dice.below(rows.len()),
        };
        // An empty section has no row to remove or to move; the reader scrolls instead.
        let edit = match dice.below(edits) {
            2 | 4 if rows.is_empty() => 9,
            edit => edit,
        };
        match edit {
            0 => settle(&mut window, id, end * dice.below(100) as f64 / 99.),
            1 => {
                let place = dice.below(rows.len() + 1);
                let count = 1 + dice.below(25) as u32;
                rows.splice(place..place, fresh..fresh + count);
                fresh += count;
            }
            2 => {
                let place = row(&mut dice, rows);
                let count = (1 + dice.below(12)).min(rows.len() - place);
                rows.drain(place..place + count);
            }
            3 => {
                let other = dice.below(data.len());
                data.swap(group, other);
            }
            4 => {
                let (from, by) = (row(&mut dice, rows), dice.below(rows.len()));
                rows[from.min(by)..].rotate_left(1);
            }
            5..=7 | 14 | 15 => {
                let grown = Value::Number(f64::from(section));
                let (action, args) = match edit {
                    5 => (3, &[grown][..]),
                    14 | 15 => (edit as u32 - 10, &[][..]),
                    _ => (edit as u32 - 5, &[][..]),
                };
                for s in [&mut window, &mut whole] {
                    s.action(ActionsId(action), args).unwrap();
                }
                refresh(&mut window, id);
                settle(&mut whole, all, 0.);
            }
            8 => data[group].2 ^= true,
            _ => {
                let step = dice.below(500) as f64 - 200.;
                settle(&mut window, id, (at + step).clamp(0., end));
            }
        }
        if matches!(edit, 1..=4 | 8) {
            show(&mut window, &data);
            show(&mut whole, &data);
            refresh(&mut window, id);
            settle(&mut whole, all, 0.);
        }
        agree(&window, id, &whole, all);
        let (now, end) = window.window_position(id).unwrap();
        // Of the rows in view that are still in the reader's section, the one that an edit
        // moved least inside it stays in place. If only heights changed, the first one does.
        if !matches!(edit, 1 | 2 | 4..=8 | 14 | 15) {
            continue;
        }
        let new = boxes(&whole, all);
        let same = |(row, _): &&(u32, f64)| {
            let mut groups = data.iter().filter(|(section, ..)| Some(*section) == reader);
            groups.any(|(_, rows, _)| rows.contains(row)) && new.contains_key(&format!("r{row}"))
        };
        let inside = |boxes: &Boxes, row: &u32| {
            boxes[&format!("r{row}")][0] - boxes[&format!("s{}", reader.unwrap())][0]
        };
        let by = |(row, _): &&(u32, f64)| match edit {
            1 | 2 | 4 | 14 => (inside(&new, row) - inside(&old, row)).abs(),
            _ => 0.,
        };
        let rows = before.iter().filter(same);
        if let Some((row, distance)) = rows.min_by(|a, b| by(a).total_cmp(&by(b))) {
            let wanted = boxes(&window, id)[&format!("r{row}")][0] - distance;
            if at > 0. && wanted > 0. && wanted < end {
                let by = wanted - now;
                assert!(
                    by.abs() < 1e-6,
                    "{row} moved by {by} after {edit}, seed {seed}"
                );
            }
        }
    }
    // Once every row has been measured, the whole content stands where it should.
    let mut at = 0.;
    settle(&mut window, id, at);
    while at < window.window_position(id).unwrap().1 {
        at = (at + 90.).min(window.window_position(id).unwrap().1);
        settle(&mut window, id, at);
    }
    assert_eq!(agree(&window, id, &whole, all), 0.);
    // The rows that an edit moves keep their heights.
    let (section, rows, _) = data
        .iter_mut()
        .max_by_key(|(_, rows, _)| rows.len())
        .unwrap();
    let [top, height] = boxes(&whole, all)[&format!("s{section}")];
    settle(&mut window, id, top + height / 2.);
    rows.drain(..3);
    show(&mut window, &data);
    show(&mut whole, &data);
    refresh(&mut window, id);
    settle(&mut whole, all, 0.);
    assert_eq!(agree(&window, id, &whole, all), 0.);
}

#[test]
fn a_key_reveals_a_row_in_a_section_that_was_never_built() {
    let (mut s, id) = boot(PORT);
    let (mut whole, all) = boot(WHOLE);
    let data = groups(&[90, 3, 200, 12]);
    show(&mut s, &data);
    show(&mut whole, &data);
    settle(&mut s, id, 0.);
    settle(&mut whole, all, 0.);
    assert!(s.target("s2").is_none());
    let number = |n: u32| Value::Number(f64::from(n));
    let reveal = |s: &mut Session, row: u32, section: Option<u32>| {
        let outer = section.map(number);
        let shown = s.reveal_row(
            "list",
            &number(row),
            ["start"; 2],
            outer.as_ref(),
            None,
            false,
        );
        let (slot, _) = shown.unwrap().expect("the row is there");
        assert_eq!(s.target(&format!("r{row}")), Some(slot));
        // The host aligns the row that it finds in the scene, and then reports.
        let (_, end) = s.window_position(id).unwrap();
        let [top, height] = boxes(s, id)[&format!("r{row}")];
        agree_at(s, id, &whole, all, top.min(end));
        settle(s, id, top.min(end));
        agree(s, id, &whole, all);
        let geometry = s.window_row("list", &number(row), None).unwrap();
        let [top, _] = boxes(s, id)[&format!("r{row}")];
        assert_eq!((geometry.0, geometry.2), (id, height));
        assert!(
            (geometry.1 - top).abs() < 1e-6,
            "{} is not {top}",
            geometry.1
        );
    };
    for (row, section) in [
        (250, None),
        (5, None),
        (290, Some(2)),
        (299, None),
        (88, None),
        (200, None),
    ] {
        reveal(&mut s, row, section);
    }
    // The port of the last built row has rows that are not built yet.
    let built = boxes(&s, id).into_keys().filter(|name| is_row(name));
    let last = built.map(|name| name[1..].parse().unwrap()).max().unwrap();
    assert!((201..250).contains(&last), "{last}");
    reveal(&mut s, last, None);
    let absent = s.reveal_row(
        "list",
        &number(5),
        ["start"; 2],
        Some(&number(2)),
        None,
        false,
    );
    assert!(absent.unwrap().is_none());
}

#[test]
fn a_section_that_comes_in_above_the_reader_starts_with_its_last_rows() {
    let (mut s, id) = boot(PORT);
    show(&mut s, &groups(&[20, 200, 90, 40]));
    settle(&mut s, id, 0.);
    let (_, mut at) = s.window_position(id).unwrap();
    settle(&mut s, id, at);
    for (section, last) in [("s2", "r309"), ("s1", "r219")] {
        while s.target(section).is_none() {
            at = s.window_position(id).unwrap().0 - 60.;
            assert!(at > 0., "{section} never came");
            s.report_window(id, at).unwrap();
            if let Some(revision) = s.take_revision() {
                s.acknowledge(revision.epoch).unwrap();
            }
        }
        assert!(s.target(last).is_some(), "{last}");
        settle(&mut s, id, at);
    }
}

#[test]
fn a_reader_who_jumps_or_stands_at_the_start_stays_there() {
    let (mut s, id) = boot(PORT);
    show(&mut s, &groups(&[3, 400]));
    settle(&mut s, id, 0.);
    let (_, end) = s.window_position(id).unwrap();
    settle(&mut s, id, end / 2.);
    // The few rows above that a page builds with it are taller or lower than expected.
    let moved = s.window_position(id).unwrap().0 - end / 2.;
    assert!(moved.abs() < 30., "moved by {moved}");

    // The reader is above the rows of a section, where its header is.
    let mut data = groups(&[3, 400]);
    settle(&mut s, id, 0.);
    let [top, _] = boxes(&s, id)["s1"];
    settle(&mut s, id, top + 5.);
    let at = s.window_position(id).unwrap().0;
    data[1].1.splice(0..0, 900..903);
    show(&mut s, &data);
    refresh(&mut s, id);
    assert_eq!(s.window_position(id).unwrap().0, at);

    let bare = r#"component App
  state first = 100
  action earlier
    first = 0
  view
    list id="list" listStyle="STYLE" virtualized=true height=300 width=240 padding=0 testId="list"
      for g in ["a"] key=g
        section
          for r in range(300).slice(first, 300) key=r
            view height=40 testId=`r${r}`
"#;
    for style in ["grouped", "plain"] {
        let plan = contract::compile(&bare.replace("STYLE", style)).unwrap();
        let mut s = crate::boot(&plan, 1, Constraints::new(240 * 64, 300 * 64)).unwrap();
        let id = s.target("list").unwrap();
        settle(&mut s, id, 0.);
        let [top, _] = boxes(&s, id)["r100"];
        s.action(ActionsId(0), &[]).unwrap();
        refresh(&mut s, id);
        assert_eq!(s.window_position(id).unwrap().0, 0., "{style}");
        assert_eq!(boxes(&s, id)["r0"][0], top, "{style}");
    }
}

/// Every loop of a card builds the rows near the reader, across the places where the loops join.
#[test]
fn each_loop_of_a_card_builds_the_rows_near_the_reader() {
    let each = |name: &str, by: &str| {
        format!("{by}for r in range(200) key=r\n{by}  view height=50 testId=`{name}${{r}}`\n")
    };
    let (one, two, inner) = (each("r", ""), each("q", ""), each("q", "  "));
    let part = "view height=20 testId=\"part\"\n";
    for (card, rows) in [
        (one.clone(), 200),
        (format!("{part}{one}"), 200),
        (format!("{one}{two}"), 400),
        (format!("{one}{part}{two}"), 400),
        (format!("if on\n{inner}"), 200),
        (format!("{one}if on\n{inner}else\n  {part}"), 400),
        ("Rows()\n".into(), 200),
        ("Rows()\nRows()\n".into(), 400),
        (format!("if on\n  Rows()\n{two}"), 400),
    ] {
        let lines = card.lines().map(|line| format!("          {line}\n"));
        let source = format!(
            r#"component App
  state on = true
  action turn
    on = !on
  view
    list id="list" listStyle="grouped" virtualized=true height=300 width=240 testId="list"
      for g in ["a"] key=g
        section testId="s"
{}component Rows()
  view
    for r in range(200) key=r
      view height=50 testId=`r${{r}}`
"#,
            lines.collect::<String>()
        );
        let plan = contract::compile_at_tier(&source, contract::ComponentTier::Frames).unwrap();
        let mut s = crate::boot(&plan, 1, Constraints::new(240 * 64, 300 * 64)).unwrap();
        let id = s.target("list").unwrap();
        settle(&mut s, id, 0.);
        let built = |s: &Session| {
            let nodes = s.core.collection(id).unwrap().iter();
            let mut nodes: Vec<_> = nodes.collect();
            let (mut rows, mut at) = (Vec::new(), 0);
            while let Some(&node) = nodes.get(at) {
                nodes.extend(s.core.collection(node).into_iter().flat_map(|c| c.iter()));
                // The sheet adds the borders of a row.
                let height = s.core.reader_frame(node).unwrap()[3];
                rows.extend((height == 52.).then_some(node));
                at += 1;
            }
            assert!((6..30).contains(&rows.len()), "{} rows: {card}", rows.len());
            rows
        };
        let (_, end) = s.window_position(id).unwrap();
        assert!(end >= f64::from(rows) * 50. - 300., "{end}: {card}");
        let (mut at, mut last) = (0., built(&s));
        let mut seen: BTreeSet<_> = last.iter().copied().collect();
        while at < end {
            at = (at + 80.).min(end);
            settle(&mut s, id, at);
            let next = built(&s);
            assert!(next.iter().any(|row| last.contains(row)), "{at}: {card}");
            seen.extend(&next);
            last = next;
        }
        assert!(seen.len() >= rows as usize, "{} rows: {card}", seen.len());
        // The rows that a condition below them turns off leave the ones in view as they are.
        settle(&mut s, id, 0.);
        let before = s.target("r0").filter(|_| card.starts_with("for"));
        for _ in 0..2 {
            s.action(ActionsId(0), &[]).unwrap();
            present(&mut s, id);
            let at = s.window_position(id).unwrap().0;
            settle(&mut s, id, at);
            assert!(before.is_none() || s.target("r0") == before, "{card}");
        }
        built(&s);
    }
}

#[test]
fn the_rows_in_view_stay_when_unseen_rows_come_in_above_them() {
    let (mut s, id) = boot(PORT);
    let mut data = groups(&[400]);
    show(&mut s, &data);
    settle(&mut s, id, 0.);
    settle(&mut s, id, 9_000.);
    let (row, distance) = reading(&s, id)[2];
    // Every row above that was ever built goes, and the first two in view with them.
    data[0].1.drain(row as usize - 40..row as usize);
    show(&mut s, &data);
    refresh(&mut s, id);
    let after = stays(&s, id, row, distance);
    assert!(after[0].0 < row - 40, "{after:?}");

    // The rows above come back with another height than the reader saw there before.
    settle(&mut s, id, 0.);
    for at in 0..20 {
        settle(&mut s, id, f64::from(at) * 150.);
    }
    s.action(ActionsId(1), &[]).unwrap();
    refresh(&mut s, id);
    let (row, distance) = reading(&s, id)[2];
    data[0].1.drain(row as usize - 20..row as usize);
    show(&mut s, &data);
    refresh(&mut s, id);
    let after = stays(&s, id, row, distance);
    assert!(after[0].0 < row - 20, "{after:?}");
}

#[test]
fn a_move_past_the_built_rows_keeps_them_in_place_below_the_new_ones() {
    let (mut s, id) = boot(PORT);
    let mut data = groups(&[400]);
    show(&mut s, &data);
    for at in 0..40 {
        settle(&mut s, id, f64::from(at) * 200.);
    }
    settle(&mut s, id, 14_000.);
    data[0].2 = true;
    show(&mut s, &data);
    refresh(&mut s, id);
    // The heights known at the first place are too small now. No row is known at the second.
    for at in [5_000., 11_000.] {
        settle(&mut s, id, at);
        let built = boxes(&s, id).into_iter().filter(|(name, _)| is_row(name));
        let built = built.map(|(name, [top, _])| (name, top));
        let (name, top) = built.min_by(|a, b| a.1.total_cmp(&b.1)).unwrap();
        settle(&mut s, id, top - 100.);
        let (now, _) = s.window_position(id).unwrap();
        assert_eq!(boxes(&s, id)[&name][0] - now, 100., "{name}");
    }
}

#[test]
fn what_stands_above_the_first_row_stays_in_view_when_rows_come_in_below_it() {
    let source = r#"component App
  state first: number[] = []
  state above = 0
  action lift
    above = 5
  view
    list id="list" listStyle="grouped" virtualized=true height=300 width=240 testId="list"
      for g in ["a"] key=g
        section
          for f in first key=f
            view height=40
          view height=200 testId="note"
          for r in range(60 + above) key=(r - above)
            view height=40 testId=`r${r - above}`
"#;
    let plan = contract::compile(source).unwrap();
    let mut s = crate::boot(&plan, 1, Constraints::new(240 * 64, 300 * 64)).unwrap();
    let id = s.target("list").unwrap();
    settle(&mut s, id, 0.);
    settle(&mut s, id, 100.);
    let note = |s: &Session| boxes(s, id)["note"][0] - s.window_position(id).unwrap().0;
    let before = note(&s);
    s.action(ActionsId(0), &[]).unwrap();
    refresh(&mut s, id);
    assert_eq!(note(&s), before);
}

#[test]
fn an_unmeasured_section_above_does_not_take_the_rows_along() {
    let (mut s, id) = boot(PORT);
    let mut data = groups(&[3, 40, 60]);
    data[2].2 = true;
    show(&mut s, &data);
    settle(&mut s, id, 0.);
    let (at, end) = s.window_position(id).unwrap();
    s.report_list(id, at, end, false, PLACEMENT_PIXEL);
    settle(&mut s, id, 300.);
    let [top, _] = boxes(&s, id)["s1"];
    settle(&mut s, id, top + 160.);
    data.swap(0, 2);
    show(&mut s, &data);
    refresh(&mut s, id);
    // Four rows leave, so the top edge shows rows of the section above that were never built.
    let rows = reading(&s, id);
    let (row, distance) = *rows.iter().find(|(row, _)| *row == 7).unwrap();
    data[1].1.drain(..4);
    show(&mut s, &data);
    refresh(&mut s, id);
    let after = stays(&s, id, row, distance);
    assert!(after[0].0 > 43, "{after:?}");
}

#[test]
fn sections_that_move_below_the_reader_do_not_take_the_rows_along() {
    let (mut s, id) = boot(PORT);
    let mut data = groups(&[0, 40, 1, 1, 1]);
    data.remove(0);
    show(&mut s, &data);
    settle(&mut s, id, 0.);
    let (at, end) = s.window_position(id).unwrap();
    s.report_list(id, at, end, false, PLACEMENT_PIXEL);
    while s.target("s4").is_none() {
        let (at, _) = s.window_position(id).unwrap();
        settle(&mut s, id, at + 100.);
    }
    let [top, height] = boxes(&s, id)["s1"];
    settle(&mut s, id, top + height - 120.);
    let (row, distance) = reading(&s, id)[0];
    // Rows leave above the reader, and one below. The two sections below move further up.
    data[0].1.retain(|r| !(5..25).contains(r) && *r != 39);
    show(&mut s, &data);
    refresh(&mut s, id);
    stays(&s, id, row, distance);
}

#[test]
fn a_reader_at_the_end_of_a_tall_section_stays_there_and_empty_rows_take_no_space() {
    let source = r#"component App
  state rows = 100
  state empty = 0
  state tall = false
  state above = 0
  action add
    rows = rows + 60
  action clear
    empty = 50
  action grow
    tall = true
  action lift
    above = 40
  view
    list id="list" listStyle="grouped" virtualized=true scrollFollowEnd=true height=(tall ? 1200 : 300) width=240 padding=0 testId="list"
      for g in ["a", "b"] key=g
        section
          for r in range(rows + above) key=(r - above)
            if r - above < 20 || r - above >= empty
              view height=(r - above < 100 ? 300 : 60) testId=`r${g}${r - above}`
"#;
    let plan = contract::compile(source).unwrap();
    let boot = || crate::boot(&plan, 1, Constraints::new(240 * 64, 1_200 * 64)).unwrap();
    let mut s = boot();
    let id = s.target("list").unwrap();
    settle(&mut s, id, 0.);
    for _ in 0..3 {
        let (_, end) = s.window_position(id).unwrap();
        settle(&mut s, id, end);
    }
    let (at, end) = s.window_position(id).unwrap();
    assert_eq!(at, end);
    for live in [true, false] {
        s.report_list(id, at, end, live, PLACEMENT_PIXEL);
    }
    s.publish_list(id, PLACEMENT_PIXEL, false);
    assert!(s.list(id).unwrap().placement.planner.from_end());
    // Rows come in at the end and at the start, and then a taller port shows more rows.
    for (action, port) in [(0, PORT), (3, PORT), (2, 1_200.)] {
        s.action(ActionsId(action), &[]).unwrap();
        for _ in 0..20 {
            if let Some((at, target)) = s.list_preparation(id) {
                s.measure_window(id, at, target).unwrap();
            }
        }
        assert!(s.list_preparation(id).is_none());
        assert!(s.list(id).unwrap().sections_measured());
        let [top, height] = boxes(&s, id)["rb159"];
        assert_eq!(height, 60.);
        let (at, end) = s.window_position(id).unwrap();
        assert!(at == end && top + height > at && top < at + port, "{at}");
    }

    // The reader jumps to rows that are all empty, in a section that was never built.
    let many = source
        .replace(r#"["a", "b"]"#, "range(40)")
        .replace("padding=0", "padding=0 estimated-item-height=30000");
    let plan = contract::compile(&many).unwrap();
    let mut s = crate::boot(&plan, 1, Constraints::new(240 * 64, 1_200 * 64)).unwrap();
    let id = s.target("list").unwrap();
    s.action(ActionsId(1), &[]).unwrap();
    settle(&mut s, id, 0.);
    let top = |s: &Session, row| {
        let shown = s.window_row("list", &Value::Number(row), Some(&Value::Number(30.)));
        shown.unwrap().1
    };
    for row in [30., 19.] {
        let at = top(&s, row);
        settle(&mut s, id, at);
        assert!(boxes(&s, id).len() < 12, "{:?}", boxes(&s, id));
        // The rows after the empty ones, which nobody has seen, keep their estimate.
        assert_eq!(top(&s, 99.) - top(&s, 60.), 11_700.);
    }
    let [first, last, next] = [0., 19., 50.].map(|row| top(&s, row));
    assert_eq!([last - first, next - first], [5_700., 6_000.]);
}

/// The port as it is now, where this row still has its distance from the top edge.
fn stays(s: &Session, id: SlotId, row: u32, distance: f64) -> Vec<(u32, f64)> {
    let after = reading(s, id);
    let (_, now) = after.iter().find(|(key, _)| *key == row).unwrap();
    let by = now - distance;
    assert!(by.abs() < 1e-6, "{row} moved by {by}");
    after
}

#[test]
fn rows_out_of_the_scene_are_measured_again_after_a_change_of_their_section() {
    let changes = [
        "a value that they read",
        "the item of the section",
        "the rows",
    ];
    // Two sections are in the scene, or the reader is back at rows whose heights are known.
    for (change, back) in changes.iter().flat_map(|&c| [(c, 0.), (c, 400.)]) {
        let (mut s, id) = boot(PORT);
        let (mut whole, all) = boot(WHOLE);
        let mut data = groups(&[0, 60, 9]);
        data.remove(0);
        show(&mut s, &data);
        show(&mut whole, &data);
        settle(&mut whole, all, 0.);
        settle(&mut s, id, 0.);
        while s.target("s2").is_none() {
            let (at, _) = s.window_position(id).unwrap();
            settle(&mut s, id, at + 100.);
        }
        let (at, _) = s.window_position(id).unwrap();
        settle(&mut s, id, at - back);
        let (row, distance) = reading(&s, id)[0];
        match change {
            "the rows" => data[0].1.iter_mut().for_each(|row| *row += 10_000),
            _ => data[0].2 = change == "the item of the section",
        }
        let invalidations = s.list(id).unwrap().whole_invalidations;
        for s in [&mut s, &mut whole] {
            match change {
                "a value that they read" => {
                    s.action(ActionsId(3), &[Value::Number(1.)]).unwrap();
                }
                _ => show(s, &data),
            }
        }
        refresh(&mut s, id);
        settle(&mut whole, all, 0.);
        if back == 0. {
            let now = s.list(id).unwrap().whole_invalidations;
            assert_eq!(now, invalidations, "{change}");
        }
        stays(&s, id, row, distance);
        for _ in 0..5 {
            let (at, _) = s.window_position(id).unwrap();
            let before = reading(&s, id);
            settle(&mut s, id, at - 250.);
            agree(&s, id, &whole, all);
            let (now, _) = s.window_position(id).unwrap();
            let boxes = boxes(&s, id);
            // The first row that was in view keeps its place while the rows above it come in.
            let (row, distance) = before[0];
            if let Some([top, _]) = boxes.get(&format!("r{row}")) {
                assert_eq!(top - now, distance + 250., "{change}: row {row}");
            }
        }
    }
}

#[test]
fn a_change_of_every_row_builds_no_more_of_a_tall_section() {
    let (mut s, id) = boot(PORT);
    let mut data = groups(&[400]);
    show(&mut s, &data);
    settle(&mut s, id, 0.);
    let rows = |s: &Session| boxes(s, id).keys().filter(|name| is_row(name)).count();
    assert!((6..30).contains(&rows(&s)), "{}", rows(&s));
    data[0].1.iter_mut().for_each(|row| *row += 400);
    show(&mut s, &data);
    refresh(&mut s, id);
    assert!((6..30).contains(&rows(&s)), "{}", rows(&s));
    assert!(s.target("r400").is_some());
    let (_, end) = s.window_position(id).unwrap();
    settle(&mut s, id, end);
    assert!(s.target("r799").is_some() && s.target("r400").is_none());
    assert!((6..30).contains(&rows(&s)), "{}", rows(&s));
    // A jump starts with the rows close to the port.
    s.report_window(id, end / 2.).unwrap();
    assert_eq!(
        s.window_quiet_interval(id),
        None,
        "its rows are not measured"
    );
    let revision = s.take_revision().unwrap();
    assert!((6..14).contains(&rows(&s)), "{}", rows(&s));
    s.acknowledge(revision.epoch).unwrap();
    // The section is measured as it stands, but the rows that a move brings are not.
    settle(&mut s, id, end / 2.);
    s.report_window(id, end).unwrap();
    let list = s.list(id).unwrap();
    let index = list.index.borrow();
    assert!(index.range_measured(0..1) && !placement::end_measured(list, &index, PORT));
    drop(index);
    settle(&mut s, id, end);
    let list = s.list(id).unwrap();
    assert!(placement::end_measured(list, &list.index.borrow(), PORT));
    // The list forgets a section that left.
    data[0].0 = 7;
    show(&mut s, &data);
    let known = |key| s.list(id).unwrap().sections.get(key).is_some();
    assert!(known("n:7") && !known("n:0"));
    data.push((8, vec![900], false));
    show(&mut s, &data);
    settle(&mut s, id, 0.);
    settle(&mut s, id, end);
    let known = |s: &Session| s.list(id).unwrap().sections.get("n:8").is_some();
    assert!(known(&s));
    data.pop();
    show(&mut s, &data);
    assert!(!known(&s));
}
