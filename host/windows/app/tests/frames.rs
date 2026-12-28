//! What the window is told about each `iframe` (LLP 1271.009). No WebView2 runs here.
#![cfg(feature = "web")]
mod support;
use exact_linux::{
    host::pages::{Ask, At, Told},
    Rect,
};
use exact_plan::EventKind::*;
use exact_windows::{
    frames::{Content, Heard, Measured, Shown},
    Display, Held, Input,
};
use exact_windows_api::describe;
use exact_windows_app::Standard;
use std::{path::Path, sync::Arc, time::Duration};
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

fn html(shown: &Shown) -> &str {
    match &shown.content {
        Content::Html(html) => html,
        other => panic!("{other:?}"),
    }
}

fn measure(display: &mut Display<Standard>, shown: &Shown, height: f32) {
    let (document, width) = (shown.document, shown.width);
    let measured = Measured {
        document,
        width,
        height,
    };
    hear(display, Heard::Measured(measured));
}

fn hear(display: &mut Display<Standard>, heard: Heard) {
    let message = display.targets().heard(heard);
    display.deliver(message, |frame, _| Ok(frame)).unwrap();
}

const fn held(shift: bool) -> Held {
    Held {
        shift,
        control: false,
        alt: false,
        meta: false,
    }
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
    let text = html(&terms);
    assert!(text.starts_with(
        "<!doctype html><meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none';"
    ));
    assert!(text.contains("Terms of use"), "{text}");
    let note = shown(&mut app, "note");
    assert!(html(&note).ends_with("<p>First note"));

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
    assert!(html(&next).ends_with("<p>Second note"));
    // The first document has gone, so what the window measured there says nothing.
    measure(&mut app, &note, 60.);
    assert!(says(&mut app, "Notes 1"));
    measure(&mut app, &next, 60.);
    assert!(says(&mut app, "Notes 2"));

    // A computed address opens nothing outside the app.
    click(&mut app, "spoil");
    assert_eq!(shown(&mut app, "note").content, Content::Nothing);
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
    let text = html(&talk);
    assert!(text.contains("script-src 'unsafe-inline'") && text.contains("chrome.webview"));
    let still = shown(&mut app, "still");
    assert!(talk.scripts && !still.scripts);
    assert!(!html(&still).contains("script"));

    hear(&mut app, Heard::Said(talk.document, "ready".into()));
    assert!(says(&mut app, "Last: ready") && says(&mut app, "Heard 1"));
    click(&mut app, "greet");
    let post = |document, text: &str| (document, Ask::Post(text.into()));
    assert_eq!(app.asks(), [post(talk.document, "hello")]);
    assert!(app.asks().is_empty());

    // What one action posts goes to the document that it opens. One without scripts hears nothing.
    let first = shown(&mut app, "note").document;
    click(&mut app, "replace");
    let posts = app.asks();
    let second = shown(&mut app, "note").document;
    assert_ne!(first, second);
    assert_eq!(posts, [post(second, "one"), post(second, "two")]);
    hear(&mut app, Heard::Said(first, "late".into()));
    assert!(says(&mut app, "Heard 1"));
    hear(&mut app, Heard::Said(second, "new".into()));
    assert!(says(&mut app, "Last: new"));
    click(&mut app, "spoil");
    let spoiled = shown(&mut app, "note");
    assert!(spoiled.content == Content::Nothing && !spoiled.scripts);
    assert!(app.asks().is_empty());

    hear(&mut app, Heard::Closed(talk.document));
    assert!(says(&mut app, "Ended 1"));
}

#[test]
fn seeded_the_app_loads_a_page_again_and_moves_it() {
    let mut app = open("pages");
    let page = shown(&mut app, "page");
    assert_eq!(page.content, Content::Web("https://pages.test/one".into()));
    assert!(page.scripts);
    hear(&mut app, Heard::Loaded(page.document));
    assert!(says(&mut app, "Loaded 1"));

    // The browser knows where the person has gone since, so the window reloads the page.
    click(&mut app, "again");
    click(&mut app, "fresh");
    let ask = |whole| (page.document, Ask::Reload { whole });
    assert_eq!(app.asks(), [ask(false), ask(true)]);
    assert_eq!(shown(&mut app, "page"), page);
    hear(&mut app, Heard::Loaded(page.document));
    assert!(says(&mut app, "Loaded 2"));

    // Only the web page moves, and only to an address of the web.
    for name in ["go", "far", "halt"] {
        click(&mut app, name);
    }
    let to = Ask::Navigate("https://pages.test/two".into());
    let moves = [to, Ask::Refused, Ask::Traverse(-2), Ask::Stop];
    let moves = moves.map(|ask| (page.document, ask));
    assert_eq!(app.asks(), moves);
    assert_eq!(shown(&mut app, "page"), page);

    click(&mut app, "second");
    let next = shown(&mut app, "page");
    assert_ne!(next.document, page.document);
    hear(&mut app, Heard::Loaded(page.document));
    assert!(says(&mut app, "Loaded 2"));

    // A document of the app opens anew.
    let note = shown(&mut app, "note");
    measure(&mut app, &note, 40.);
    assert!(says(&mut app, "Notes 1"));
    click(&mut app, "renote");
    assert!(app.asks().is_empty());
    let again = shown(&mut app, "note");
    assert!(again.document != note.document && again.content == note.content);
    measure(&mut app, &again, 40.);
    assert!(says(&mut app, "Notes 2"));
}

#[test]
fn seeded_tab_goes_through_the_documents_of_a_page() {
    const TAB: Input = Input::Stroke("Tab", held(false), false);
    const BACK: Input = Input::Stroke("Tab", held(true), false);
    let mut app = open("tab");
    let turn = |app: &mut Display<Standard>, name: &str| {
        let entry = shown(app, name).entry?;
        Some((entry.turn, entry.at))
    };
    let focus = |app: &Display<Standard>, name: &str| app.host.focus() == app.host.find(name);
    let links = shown(&mut app, "links").document;
    let empty = shown(&mut app, "empty").document;
    let left = |document, back| Heard::Left { document, back };
    send(&mut app, TAB);
    assert!(focus(&app, "before") && turn(&mut app, "links").is_none());
    send(&mut app, TAB);
    assert_eq!(turn(&mut app, "links"), Some((1, At::Start)));
    hear(&mut app, Heard::Entered(links));
    hear(&mut app, left(links, false));
    assert_eq!(turn(&mut app, "links"), None);
    assert_eq!(turn(&mut app, "empty"), Some((2, At::Start)));
    hear(&mut app, left(empty, false));
    assert!(focus(&app, "after"));
    send(&mut app, BACK);
    assert_eq!(turn(&mut app, "empty"), Some((3, At::End)));
    hear(&mut app, left(empty, true));
    hear(&mut app, left(links, true));
    assert!(focus(&app, "before"));

    // Tab has left the document, and the person has already pressed something else.
    hear(&mut app, Heard::Entered(links));
    click(&mut app, "after");
    hear(&mut app, left(links, false));
    assert!(focus(&app, "after"));

    // A click gives a document the keyboard. A dialog takes it and gives it back.
    hear(&mut app, Heard::Entered(links));
    assert_eq!(turn(&mut app, "links"), Some((4, At::End)));
    assert_eq!(app.host.page_chords(), ["F8", "Control+K"]);
    send(&mut app, Input::Stroke("F8", held(false), false));
    assert!(focus(&app, "yes") && turn(&mut app, "links").is_none());
    // Tab stays in the dialog.
    send(&mut app, TAB);
    assert!(focus(&app, "yes"));
    send(&mut app, Input::Stroke("Enter", held(false), false));
    assert_eq!(turn(&mut app, "links"), Some((5, At::Last)));

    // The one stop of a page: the page has the keyboard until the next Tab.
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/tab");
    let source = r#"component App:
  view:
    column:
      iframe src="pages/links.html" sandbox="" width=300 height=60 testId="links"
      iframe src="pages/empty.html" sandbox="" tabindex=-1 width=300 height=60
      box inert=true:
        iframe src="pages/empty.html" sandbox="" width=300 height=60
"#;
    let plan = contract::compile(source).unwrap();
    let mut app = launch(&root, describe(&root, false).unwrap(), plan, None, || {});
    let links = shown(&mut app, "links").document;
    send(&mut app, TAB);
    hear(&mut app, left(links, false));
    assert_eq!(turn(&mut app, "links"), Some((1, At::Start)));
    send(&mut app, TAB);
    assert_eq!(turn(&mut app, "links"), Some((2, At::Start)));
}

#[test]
fn seeded_tab_out_of_a_document_opens_the_hint_of_the_next_button() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/tab");
    let source = r#"component App:
  view:
    column:
      button "Before" testId="before"
      iframe src="pages/links.html" sandbox="" width=300 height=60 testId="links"
      button "After" interestfor="tip" testId="after"
      text "Comes after" id="tip" popover="hint"
"#;
    let plan = contract::compile(source).unwrap();
    let mut app = launch(&root, describe(&root, false).unwrap(), plan, None, || {});
    let document = shown(&mut app, "links").document;
    // No key comes before this Tab.
    click(&mut app, "before");
    hear(&mut app, Heard::Entered(document));
    assert!(app.hint(Duration::ZERO, true, true).is_none());
    let left = Heard::Left {
        document,
        back: false,
    };
    hear(&mut app, left);
    assert!(app.host.focus() == app.host.find("after"));
    assert!(app.hint(Duration::ZERO, true, true).is_none());
    let hint = app.hint(Duration::from_millis(500), true, true);
    assert_eq!(hint.unwrap().text, "Comes after");
}

#[test]
fn seeded_the_app_hears_what_a_web_page_does() {
    let mut app = open("browse");
    let page = shown(&mut app, "page");
    assert!(page.listens && !shown(&mut app, "quiet").listens);
    let told = |event, title: &str| Told {
        event,
        url: "https://pages.test/two".into(),
        title: title.into(),
        back: true,
        forward: false,
        loading: true,
        destination: String::new(),
        error: "",
        message: String::new(),
    };
    let tell = |app: &mut Display<Standard>, all: Vec<Told>| {
        let targets = app.targets();
        let sent = all
            .into_iter()
            .filter_map(|told| targets.told(page.document, told));
        let mut sent: Vec<_> = sent.collect();
        // One message is enough for all of them.
        assert_eq!(sent.len(), 1);
        let message = sent.pop().unwrap();
        app.deliver(message, |frame, _| Ok(frame)).unwrap();
    };
    let link = Told {
        destination: "https://pages.test/one".into(),
        ..told(Navigate, "Last")
    };
    // Of changes in a row that the app has not read, the last one counts.
    tell(
        &mut app,
        vec![
            told(Currententrychange, "First"),
            told(Currententrychange, "Last"),
            told(Navigatesuccess, "Last"),
            link,
        ],
    );
    assert!(says(&mut app, "Trail +, 1 arrived"));
    assert!(says(
        &mut app,
        r#"At https://pages.test/two "Last" back true forward false loading true"#
    ));
    let link = "Link https://pages.test/one from https://pages.test/two";
    assert!(says(&mut app, link));
    let broken = Told {
        error: "NetworkError",
        message: "HTTP 404".into(),
        back: false,
        forward: true,
        loading: false,
        ..told(Navigateerror, "")
    };
    tell(&mut app, vec![broken]);
    assert!(says(&mut app, "Problem NetworkError: HTTP 404, back false"));
    assert!(says(
        &mut app,
        r#"At https://pages.test/two "" back false forward true loading false"#
    ));

    // The queue was full, so the message for this report is lost. Any other one is as good.
    drop(app.targets().told(page.document, told(Navigatesuccess, "")));
    show(&mut app);
    assert!(says(&mut app, "Trail +, 2 arrived"));

    // An action has named another page. What the last one did since says nothing.
    let leaves = Told {
        destination: "https://pages.test/leave".into(),
        ..told(Navigate, "")
    };
    tell(&mut app, vec![leaves, told(Navigatesuccess, "")]);
    assert!(says(&mut app, "2 links"));
    let next = shown(&mut app, "page");
    assert_ne!(next.document, page.document);
    tell(&mut app, vec![told(Navigatesuccess, "")]);
    assert!(says(&mut app, "Trail +, 2 arrived"));

    // An address that no web page has goes to the window, which says so in its turn.
    click(&mut app, "refuse");
    assert_eq!(app.asks(), [(next.document, Ask::Refused)]);
}

#[test]
fn seeded_a_frame_can_come_before_an_earlier_button() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/tab");
    let source = r#"component App:
  view:
    column:
      button "Before" testId="before"
      iframe src="pages/links.html" sandbox="" tabindex=1 width=300 height=60 border="1px solid black" testId="links"
      iframe src="pages/empty.html" sandbox="" tabindex=0 width=300 height=0 border="1px solid black" testId="hidden"
      button "After" testId="after" tabindex=2
"#;
    let plan = contract::compile(source).unwrap();
    let mut app = launch(&root, describe(&root, false).unwrap(), plan, None, || {});
    let links = shown(&mut app, "links").document;
    assert!(shown(&mut app, "hidden").area.is_empty());
    for (back, at, next) in [(false, At::Start, "after"), (true, At::End, "before")] {
        send(&mut app, Input::Stroke("Tab", held(back), false));
        assert_eq!(shown(&mut app, "links").entry.unwrap().at, at);
        hear(
            &mut app,
            Heard::Left {
                document: links,
                back,
            },
        );
        assert_eq!(app.host.focus(), app.host.find(next));
    }
}

#[test]
fn seeded_a_dialog_opens_at_a_frame_only_when_its_document_has_room() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/tab");
    for (height, first) in [(60, "frame"), (0, "after")] {
        let source = format!(
            r#"component App:
  view:
    column:
      button "Ask" testId="open" commandfor="ask" command="show-modal"
      dialog id="ask" aria-label="Ask":
        iframe src="pages/links.html" sandbox="" tabindex=0 width=300 height={height} border="1px solid black" testId="frame"
        button "After" testId="after"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut app = launch(&root, describe(&root, false).unwrap(), plan, None, || {});
        click(&mut app, "open");
        assert_eq!(app.host.focus(), app.host.find(first), "{height}");
    }
}
