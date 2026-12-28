use exact_core_plan::vocab::NodeType;
use exact_linux_api::{decode, describe, encode};
use std::fs;

fn frame(src: &str, sandbox: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        "component App:\n  view:\n    iframe \"{src}\" sandbox=\"{sandbox}\" width=480\n"
    ))
    .unwrap()
}

fn check(handlers: &str) -> exact_plan::Plan {
    moving(handlers, false)
}

/// The same app, which can also take its page elsewhere.
fn moving(handlers: &str, moves: bool) -> exact_plan::Plan {
    let go = r#"  action go:
    navigate("page", "https://example.invalid/more")
    traverseHistory("page", -1)
    stopLoading("page")
"#;
    let go = if moves { go } else { "" };
    contract::compile(&format!(
        r#"component App:
  state seen = 0
  action loaded:
    seen = seen + 1
  action received(text: string):
    seen = seen + text.length
  action moved:
    seen = seen + 1
  action stopped:
    preventDefault()
  action send:
    postMessage("Hi", "page")
  action again:
    reload("page")
{go}  view:
    column:
      iframe {handlers} id="page" width=240 height=200
      button "Send" press=send
      button "Again" press=again
"#
    ))
    .unwrap()
}

#[test]
fn seeded_a_window_opens_with_the_documents_and_pages_it_can_show() {
    let root = tempfile::tempdir().unwrap();
    let root = root.path();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"org.example.notes","name":"Notes"}}"#,
    )
    .unwrap();
    fs::write(root.join("note.html"), "<p>Draft</p>").unwrap();
    let data = "data:text/html;charset=utf-8;base64,SGk=";
    for (handlers, files) in [
        (r#""/note.html" sandbox="" load=loaded"#.to_owned(), 1),
        (
            r#""/note.html" sandbox="allow-scripts" message=received close=loaded"#.into(),
            1,
        ),
        (format!(r#""{data}" sandbox="""#), 0),
        (
            r#""https://example.invalid/" sandbox="" load=loaded"#.into(),
            0,
        ),
        (
            r#""https://example.invalid/" sandbox="allow-scripts" navigate=moved currententrychange=moved navigatesuccess=moved navigateerror=moved"#.into(),
            0,
        ),
        (
            r#""https://example.invalid/" sandbox="allow-scripts allow-same-origin""#.into(),
            0,
        ),
        (
            r#""https://example.invalid/" sandbox="allow-popups allow-forms""#.into(),
            0,
        ),
    ] {
        let plan = moving(&handlers, handlers.contains("https:"));
        let app = describe(root, &plan, false).unwrap_or_else(|e| panic!("{handlers}: {e}"));
        // The files travel with the app.
        let (app, _) = decode(&encode(&app, &plan).unwrap()).unwrap();
        let shipped: Vec<_> = app.images.documents.into_values().collect();
        assert_eq!(shipped, vec!["<p>Draft</p>"; files], "{handlers}");
    }
}

#[test]
fn seeded_a_window_refuses_a_page_it_cannot_show() {
    let root = tempfile::tempdir().unwrap();
    let root = root.path();
    let refused = |plan: &exact_plan::Plan, reason: &str| {
        let message = describe(root, plan, false).map(drop).unwrap_err();
        assert!(message.contains(reason), "{message}");
    };
    let file = frame("/note.html", "");
    refused(&file, "cannot read");
    fs::write(root.join("note.html"), [0xff]).unwrap();
    refused(&file, "UTF-8");
    fs::write(root.join("note.html"), "x".repeat(4 * 1024 * 1024 + 1)).unwrap();
    refused(&file, "at most 4 MB");
    fs::write(root.join("note.html"), "<p>Draft</p>").unwrap();
    refused(
        &frame("note.html", "allow-scripts"),
        "with a message handler",
    );
    for src in [
        "../note.html",
        "http://example.invalid/note.html",
        "file:///etc/passwd",
        "data:text/plain,Hi",
    ] {
        refused(&frame(src, ""), "local HTML");
    }
    let web = "https://example.invalid/";
    refused(&frame(web, "allow-modals"), "with a web page needs");
    // Without an id, two apps would share the cookies that their pages keep.
    refused(&frame(web, "allow-same-origin"), "set app.id");
    refused(
        &check(r#""note.html" sandbox="" close=moved"#),
        "sandbox=\"\"",
    );
    for handler in ["message=received", "close=moved"] {
        let plan = check(&format!(r#""{web}" sandbox="allow-scripts" {handler}"#));
        refused(&plan, handler.split('=').next().unwrap());
    }
    // Only a web page goes somewhere, and it follows a link at once.
    let note = r#""note.html" sandbox="""#;
    for event in ["navigate", "currententrychange", "navigateerror"] {
        let plan = check(&format!("{note} {event}=moved"));
        refused(&plan, &format!("`{event}=` only of a web page"));
    }
    refused(&moving(note, true), "This app has none");
    let stops = check(&format!(r#""{web}" sandbox="" navigate=stopped"#));
    refused(&stops, "Remove `preventDefault()`");
    fs::write(root.join("delivery.json"), "{}").unwrap();
    refused(&file, "delivery.json");
    fs::remove_file(root.join("delivery.json")).unwrap();
    let collection = |view: &str| {
        let source = format!(
            r#"type Note = {{
  id: string,
}}
collection notes: Note key id origin:
  order (id)
component App:
  view:
    column:
      list virtualized=true height=384 estimated-item-height=48:
        for note in notes:
          text note.id
      {view}
"#
        );
        let file = root.join("app.contract");
        fs::write(&file, source).unwrap();
        let compiled = contract::compile_path_collection_mapped(&file).unwrap();
        exact_linux_api::origin::describe(root, compiled.envelope, false).map(drop)
    };
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"org.example.notes","name":"Notes"}}"#,
    )
    .unwrap();
    collection(r#"text "End""#).unwrap();
    let message = collection(r#"iframe "/note.html" sandbox="""#).unwrap_err();
    assert!(message.contains("has no `iframe`"), "{message}");
}

#[test]
fn seeded_a_package_holds_a_document_only_for_the_frame_that_names_it() {
    let root = tempfile::tempdir().unwrap();
    let root = root.path();
    let app = r#"{"app":{"id":"org.example.notes","name":"Notes"}}"#;
    fs::write(root.join("app.json"), app).unwrap();
    fs::write(root.join("note.html"), "<p>Draft</p>").unwrap();
    fs::write(root.join("deck.html"), "<p>Deck</p>").unwrap();
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      text "Above"
      iframe "/note.html" sandbox=""
      iframe "/deck.html" sandbox=""
      iframe "data:text/html,Hi" sandbox=""
      iframe "https://example.invalid/" sandbox="" height=200
"#,
    )
    .unwrap();
    let mut app = describe(root, &plan, false).unwrap();
    let packed = app.images.documents.clone();
    let [note, deck]: [u32; 2] = Vec::from_iter(packed.keys().copied()).try_into().unwrap();
    let nodes = (1..).zip(plan.nodes.iter());
    let frames = nodes.filter(|(_, n)| n.node_type == NodeType::WebView as u8);
    let frames: Vec<u32> = frames.map(|(site, _)| site).collect();
    assert_eq!((frames.len(), &frames[..2]), (4, &[note, deck][..]));
    let mut read = |documents| {
        app.images.documents = documents;
        let read = decode(&encode(&app, &plan).unwrap());
        read.map(|(app, _)| app.images.documents)
    };
    assert_eq!(read(packed.clone()), Ok(packed.clone()));
    // Another element, a source with its own text, a web page and no element at all.
    for wrong in [1, frames[2], frames[3], 0, 9999] {
        let mut moved = packed.clone();
        let html = moved.remove(&note).unwrap();
        moved.insert(wrong, html.clone());
        assert_eq!(read(moved.clone()), Err("missing Linux document".into()));
        moved.insert(note, html);
        assert_eq!(read(moved), Err("unexpected Linux document".into()));
    }
}
