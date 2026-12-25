//! What the window is told about each `iframe` (LLP 1271.009). No WebView2 runs here.
#![cfg(feature = "web")]
mod support;
use exact_linux::Rect;
use exact_windows::{
    frames::{Heard, Measured, Shown},
    Display, Input,
};
use exact_windows_api::describe;
use exact_windows_app::Standard;
use std::{path::Path, sync::Arc};
use support::*;

fn page() -> Display<Standard> {
    open("frame")
}

fn open(fixture: &str) -> Display<Standard> {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures");
    let root = root.join(fixture);
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let plan = contract::compile(&source).unwrap();
    launch(&root, describe(&root, false).unwrap(), plan, None, || {})
}

fn shown(display: &mut Display<Standard>, name: &str) -> Shown {
    let node = display.host.find(name).unwrap();
    let all: Arc<[Shown]> = display.frames();
    all.iter().find(|s| s.node == node).unwrap().clone()
}

fn measure(display: &mut Display<Standard>, shown: &Shown, height: f32) {
    let (document, width) = (shown.document, shown.width);
    let inside = (shown.area.w as f32, height);
    let measured = Measured {
        document,
        width,
        inside,
    };
    hear(display, Heard::Measured(measured));
}

fn hear(display: &mut Display<Standard>, heard: Heard) {
    let message = display.targets().heard(heard);
    display.deliver(message, |frame, _| Ok(frame)).unwrap();
}

fn says(display: &mut Display<Standard>, text: &str) -> bool {
    let watch = display.targets().watch();
    show(display);
    let tree = watch.tree();
    tree.items.iter().any(|e| e.name == text)
}

#[test]
fn seeded_a_frame_shows_its_document_where_the_page_puts_it() {
    let mut app = page();
    let terms = shown(&mut app, "terms");
    let [x, y, w, _] = bounds(&app, "terms");
    // The web view is inside the border.
    assert_eq!(
        (terms.area.x, terms.area.y, terms.area.w),
        (x + 1, y + 1, w - 2)
    );
    assert_eq!(terms.width, w as f32);
    let html = terms.html.unwrap();
    assert!(html.starts_with(
        "<!doctype html><meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none';"
    ));
    assert!(html.contains("Terms of use"), "{html}");
    let note = shown(&mut app, "note");
    assert!(note.html.unwrap().ends_with("<p>First note"));

    // The scroll port cuts the frame. Moving it opens nothing again.
    send(&mut app, Input::Wheel(50, 50, 30.));
    let moved = shown(&mut app, "terms");
    assert_eq!(
        (moved.area.y, moved.document),
        (terms.area.y - 30, terms.document)
    );
    let bottom = moved.area.y + moved.area.h;
    assert_eq!(
        moved.clip,
        Rect {
            y: 0,
            h: bottom,
            ..moved.area
        }
    );
}

#[test]
fn seeded_load_runs_once_for_each_document() {
    let mut app = page();
    let terms = shown(&mut app, "terms");
    measure(&mut app, &terms, 384.);
    assert!(says(&mut app, "Terms are ready"));
    // Without a `height`, the frame takes that of its document inside the border.
    assert_eq!(bounds(&app, "terms")[3], 386);
    assert_eq!(shown(&mut app, "terms").document, terms.document);

    let note = shown(&mut app, "note");
    measure(&mut app, &note, 40.);
    measure(&mut app, &note, 50.);
    assert!(says(&mut app, "Notes 1"));
    assert_eq!(bounds(&app, "note")[3], 120);

    click(&mut app, "replace");
    let next = shown(&mut app, "note");
    assert_ne!(next.document, note.document);
    assert!(next.html.as_ref().unwrap().ends_with("<p>Second note"));
    // The first document has gone, so what the window measured there says nothing.
    measure(&mut app, &note, 60.);
    assert!(says(&mut app, "Notes 1"));
    measure(&mut app, &next, 60.);
    assert!(says(&mut app, "Notes 2"));

    // A computed address opens nothing outside the app.
    click(&mut app, "spoil");
    assert_eq!(shown(&mut app, "note").html, None);
}

#[test]
fn seeded_what_lies_over_a_frame_is_cut_out_of_it() {
    let mut app = page();
    let terms = shown(&mut app, "terms");
    measure(&mut app, &terms, 384.);
    let terms = shown(&mut app, "terms");
    let [x, y, w, h] = bounds(&app, "replace");
    let button = Rect { x, y, w, h }.intersect(terms.clip);
    assert!(
        !button.is_empty() && terms.covers.contains(&button),
        "{terms:?}"
    );
    let before = [terms.area.x, terms.area.y];
    assert!(!terms
        .covers
        .iter()
        .any(|r| r.contains(before[0], before[1])));

    click(&mut app, "ask-button");
    // Nobody can use the page behind a dialog. Its documents load all the same.
    let note = shown(&mut app, "note");
    assert!(shown(&mut app, "terms").area.is_empty() && note.area.is_empty());
    let placed = Shown {
        area: Rect {
            w: 300,
            ..note.area
        },
        ..note
    };
    measure(&mut app, &placed, 40.);
    click(&mut app, "yes");
    assert_eq!(shown(&mut app, "terms"), terms);
    assert!(says(&mut app, "Notes 1"));
}

#[test]
fn seeded_a_document_with_scripts_talks_with_the_app() {
    let mut app = open("talk");
    let talk = shown(&mut app, "talk");
    let html = talk.html.unwrap();
    assert!(html.contains("script-src 'unsafe-inline'") && html.contains("chrome.webview"));
    let still = shown(&mut app, "still");
    assert!(talk.scripts && !still.scripts);
    assert!(!still.html.unwrap().contains("script"));

    hear(&mut app, Heard::Said(talk.document, "ready".into()));
    assert!(says(&mut app, "Last: ready") && says(&mut app, "Heard 1"));
    click(&mut app, "greet");
    assert_eq!(app.posts(), [(talk.document, "hello".to_owned())]);
    assert!(app.posts().is_empty());

    // What one action posts goes to the document that it opens. One without scripts hears nothing.
    let first = shown(&mut app, "note").document;
    click(&mut app, "replace");
    let posts = app.posts();
    let second = shown(&mut app, "note").document;
    assert_ne!(first, second);
    assert_eq!(
        posts,
        [(second, "one".to_owned()), (second, "two".to_owned())]
    );
    hear(&mut app, Heard::Said(first, "late".into()));
    assert!(says(&mut app, "Heard 1"));
    hear(&mut app, Heard::Said(second, "new".into()));
    assert!(says(&mut app, "Last: new"));
    click(&mut app, "spoil");
    let spoiled = shown(&mut app, "note");
    assert!(spoiled.html.is_none() && !spoiled.scripts);
    assert!(app.posts().is_empty());

    hear(&mut app, Heard::Closed(talk.document));
    assert!(says(&mut app, "Ended 1"));
}
