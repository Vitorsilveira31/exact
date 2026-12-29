//! The lines between grouped rows, which each row draws at its foot.
use super::*;

pub(super) fn plan(source: &str) -> exact_plan::Plan {
    let root = tempfile::tempdir().unwrap();
    let path = root.path().join("app.contract");
    std::fs::write(&path, source).unwrap();
    match contract::compile_path_ported_for_target(&path, "linux") {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
        Ok(_) => panic!("expected an ordinary plan"),
        Err(e) => panic!("{} {}", e[0].id, e[0].message),
    }
}

/// The controls with a line: where it is in the list, and where it starts and ends.
fn lines(frame: &Frame) -> Vec<(String, [i32; 4])> {
    let place = |c: &Control| {
        let (mut x, mut y, mut up) = (c.rect.x, c.rect.y, c.parent);
        while let Some(parent) = up.and_then(|t| frame.controls.iter().find(|c| c.target == t)) {
            (x, y, up) = (x + parent.rect.x, y + parent.rect.y, parent.parent);
        }
        (x, y)
    };
    let drawn = frame.controls.iter().filter_map(|c| {
        let r = c.row?.line?.rect(c.rect.w, c.rect.h);
        let (x, y) = place(c);
        let name = c.meta.test_id.clone().unwrap_or_default();
        Some((name, [x + r.x, y + r.y, r.w, r.h]))
    });
    drawn.collect()
}

fn frames(view: &str, actions: impl IntoIterator<Item = &'static str>) -> Vec<Frame> {
    let source = format!(
        "component App:\n  state open = false\n  state last = true\n  action turn(e: ToggleEvent):\n    open = e.newState == \"open\"\n  action flip:\n    open = !open\n  action drop:\n    last = !last\n  view:\n    column width=300 height=400:\n      button \"Flip\" press=flip testId=\"flip\"\n      button \"Drop\" press=drop testId=\"drop\"\n      list listStyle=\"inset-grouped\" width=\"100%\" height=300:\n        section:\n{view}"
    );
    let plan = plan(&source);
    let links = api::window_links(&plan);
    let host: Host = Host::boot_product(plan, "/", (), (), (300, 400), links).unwrap();
    let mut events = vec![Action::Presented(1)];
    for (i, name) in actions.into_iter().enumerate() {
        events.push(Action::Press(target(&host, name)));
        events.push(Action::Presented(i as u64 + 2));
    }
    events.push(Action::End);
    replies(host, events)
}

#[test]
fn a_line_stands_between_two_rows_and_starts_at_their_text() {
    let rows = "          row testId=\"a\":\n            text \"One\" testId=\"one\"\n          if last:\n            row testId=\"b\":\n              text \"Two\"\n";
    let frames = frames(rows, ["drop"]);
    let row = |name: &str| {
        let id = |c: &&Control| c.meta.test_id.as_deref() == Some(name);
        frames[0].controls.iter().find(id).unwrap().rect
    };
    // Without an `intersect` action the window reports no page scrolls.
    assert!(!frames[0].observed);
    let drawn = lines(&frames[0]);
    assert_eq!(drawn.len(), 1, "{drawn:?}");
    let (name, [_, _, width, height]) = &drawn[0];
    assert_eq!((name.as_str(), *height), ("a", 1));
    assert_eq!(*width, row("a").w - row("one").x);
    assert!(row("one").x > 0);
    assert_eq!(lines(&frames[1]), []);
}

/// The line stands below what a disclosure shows, and at its summary once that closes.
#[test]
fn a_disclosure_keeps_one_line_at_its_foot() {
    let rows = "          row testId=\"above\":\n            text \"Above\"\n          details open=open toggle=turn testId=\"more\":\n            summary:\n              text \"More\"\n            text \"Inside\" height=60\n          row testId=\"below\":\n            text \"Below\"\n";
    let frames = frames(rows, ["flip", "flip"]);
    let [closed, open, again] = [0, 1, 2].map(|i| lines(&frames[i]));
    assert_eq!(closed.len(), 2, "{closed:?}");
    assert_eq!(open.len(), 2, "{open:?}");
    assert_eq!(again, closed);
    assert_eq!(open[0], closed[0]);
    let [from, to] = [&closed[1], &open[1]];
    assert_eq!((&from.0, from.1[0], from.1[2]), (&to.0, to.1[0], to.1[2]));
    assert!(to.1[1] >= from.1[1] + 60, "{closed:?} {open:?}");
    // Every line has the inset of a row.
    assert!(from.1[0] >= closed[0].1[0] && from.1[0] > 0);
}

#[test]
fn a_border_of_the_app_replaces_the_line() {
    let rows = "          row border-bottom-width=(open ? 0 : none):\n            text \"One\"\n          row testId=\"b\":\n            text \"Two\"\n          button border-top-width=0 press=flip:\n            text \"Three\"\n          row:\n            view width=36 height=36 testId=\"art\"\n            text \"Four\" testId=\"four\"\n          row:\n            text \"Five\"\n";
    let frames = frames(rows, ["flip"]);
    let [plain, open] = [0, 1].map(|i| lines(&frames[i]));
    // None under "Two", whose neighbour hides its top edge.
    assert_eq!(plain.len(), 3, "{plain:?}");
    assert_eq!(open.len(), 2, "{open:?}");
    assert_eq!(plain[1..], open[..]);
    // After artwork the line starts at the title.
    let four = |c: &&Control| c.meta.test_id.as_deref() == Some("four");
    let title = frames[0].controls.iter().find(four).unwrap();
    let mut rows = frames[0].controls.iter();
    let control = rows.find(|c| Some(c.target) == title.parent).unwrap();
    assert!(title.rect.x > 36);
    assert_eq!(control.row.unwrap().line.unwrap().left, title.rect.x);
}

/// What the window draws: one line between two rows, in both colour schemes, and none after the
/// disclosure closes.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_window_draws_the_lines_of_its_rows() {
    let rows = "          row testId=\"above\" height=40 opacity=0.5:\n            text \"Above\"\n          details open=open toggle=turn testId=\"more\":\n            summary:\n              text \"More\"\n            text \"Inside\" height=60\n          button press=drop testId=\"below\" height=40:\n            text \"Below\"\n          row height=40:\n            text \"End\"\n";
    let mut state = opacity::window();
    let mut previous = Vec::new();
    for frame in frames(rows, ["flip", "flip"]) {
        let mut expected = lines(&frame);
        // A row that fades stands after its neighbours in the scene.
        expected.sort_by_key(|(_, line)| line[1]);
        assert_eq!(expected.len(), 3);
        state.present(frame).unwrap();
        state.window.present();
        composition::wait_for_editor_frame(&state.window);
        let seen = opacity::shot(&state);
        // Beside the text, at the end of the rows, only a line changes the colour of the card.
        let x = (expected[0].1[0] + expected[0].1[2] - 20) as usize;
        let last = expected[2].1[1] as usize;
        let card = seen(x, expected[0].1[1] as usize - 10);
        let from = expected[0].1[1] as usize - 20;
        let drawn: Vec<_> = (from..last + 20).filter(|&y| seen(x, y) != card).collect();
        let places: Vec<_> = expected.iter().map(|(_, line)| line[1] as usize).collect();
        assert_eq!(drawn, places);
        previous.push(places);
    }
    assert_eq!(previous[0], previous[2]);
    assert_ne!(previous[0], previous[1]);
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn lines_show_over_row_content_and_under_buttons_and_links() {
    let rows = r##"          row height=52 padding=0 testId="parent":
            view width="100%" height=52 background-color="#00aa44"
          button press=flip testId="pair":
            text "Pair"
            text "Value"
          link href="https://example.com" testId="link":
            text "Link"
          if last:
            row:
              text "End"
"##;
    let mut state = opacity::window();
    let frames = frames(rows, ["drop", "drop"]);
    assert_eq!(frames.len(), 3);
    let mut link = None;
    for (frame, count) in frames.into_iter().zip([3, 2, 3]) {
        let expected = lines(&frame);
        assert_eq!(expected.len(), count);
        state.present(frame).unwrap();
        state.window.present();
        composition::wait_for_editor_frame(&state.window);
        let seen = opacity::shot(&state);
        for (name, [x, y, width, _]) in expected {
            let (x, y) = ((x + width - 15) as usize, y as usize);
            if name == "parent" {
                assert_eq!(seen(x, y - 1), [0, 170, 68]);
            }
            if name == "link" {
                link = Some((x, y));
            }
            assert_ne!(seen(x, y), seen(x, y - 1), "{name}");
        }
        if count == 2 {
            let (x, y) = link.unwrap();
            assert_eq!(seen(x, y), seen(x, y - 1));
        }
    }
}
