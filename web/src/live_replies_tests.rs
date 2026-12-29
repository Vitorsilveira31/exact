use super::*;

/// Text that changes in the page keeps and leaves out the same colours as text known at build time.
#[test]
fn the_page_reads_the_colours_of_a_face_as_the_build_does() {
    let kept = [
        "red",
        " #123456 ",
        "rgb(1 2 3 / 50%)",
        "light-dark(red, #000)",
        "oklch(0.7 0.1 200)",
        "color(display-p3 1 0 0 / 0.5)",
        "light-dark(hwb(10 20% 30%), hsla(10, 20%, 30%, .5))",
        "lab(50% 1 2)",
        "lch(50% 1 2)",
        "oklab(0.5 0.1 0.1)",
        "hsl(10 20% 30%)",
        "rgba(1, 2, 3, .5)",
        "Canvas",
    ];
    let left_out = [
        "",
        " currentColor ",
        "light-dark(currentColor, red)",
        "color-mix(in srgb, currentColor 50%, red)",
        "color-mix(in srgb, red 50%, blue)",
        "rgb(from red r g b)",
        "rgb(calc(1 + 2) 0 0)",
        "contrast-color(red)",
        "inherit",
        "light-dark(inherit, red)",
        "initial",
        "unset",
        "revert",
        "revert-layer",
        "var(--x)",
        "env(safe-area-inset-top)",
        "attr(title)",
        "if(style(--x): red)",
        "red;position:fixed",
    ];
    for (colors, keeps) in [(&kept[..], true), (&left_out[..], false)] {
        for color in colors {
            let paint = |color: &str| {
                let atom = exact_markdown::AtomPiece {
                    color: color.into(),
                    ..Default::default()
                };
                !crate::read_atoms::paint(&atom).is_empty()
            };
            // The build writes a face's colour as `bridge::atom_face_paint` does.
            let mut wire = String::new();
            if let Some(color) = decorations::face_color(color) {
                use exact_kernel_style::gradient::{color_text, ColorText};
                color_text(&mut wire, color, ColorText::Wire);
            }
            let both = (paint(color), paint(&wire));
            assert_eq!(both, (keeps, keeps), "{color:?} {wire:?}");
        }
    }
}

#[test]
fn web_atom_refusals_name_the_supported_form() {
    let source = r#"atom mention prefix="@"
component Tokens:
  state draft = ""
  action pick(event: AtomEvent):
    draft = event.source
  action quote(selection: Selection):
    draft = selection.text
  view:
    textarea value=draft atoms="mention" aria-label="Draft"
"#;
    let (_temp, request) = crate::regressions_tests::fixture(source);
    let manifest =
        r#"{"name":"Test","app":{"id":"dev.exact.test","name":"Test"},"data":["markdown-source"]}"#;
    std::fs::write(request.app.join("app.json"), manifest).unwrap();
    let entry = request.app.join("app.contract");
    for (from, to, remedy) in [
        (
            "textarea value=draft atoms=\"mention\" aria-label=\"Draft\"",
            "text \"Hi\" atompress=pick",
            "`atompress` needs `atoms` on the same text",
        ),
        (
            "textarea value=draft",
            "column data-markdown-source=\"@a \" selectionchange=quote:\n      text \"@a \" markup=\"markdown\"",
            "Remove `atoms` from the text in it",
        ),
        ("prefix=\"@\"", "link=\"relative\"", "Use a prefix atom"),
        (
            "prefix=\"@\"",
            "prefix=\"@\" color=\"red\"",
            "Set color and backgroundColor",
        ),
    ] {
        let findings = crate::check_source(&entry, &source.replace(from, to));
        assert!(
            findings.iter().any(|d| d.message.contains(remedy)),
            "{findings:?}"
        );
    }
}

/// A page that draws atoms follows the colour scheme for a pair that a face can have. Words about a
/// pair do not count, and a page without atoms keeps its own scheme.
#[test]
fn only_a_page_with_atoms_follows_the_scheme_of_their_colours() {
    for (words, color, follows) in [
        ("light-dark(a, b) is a function", "#123456", false),
        ("Plain", " light-dark(#123456, #abcdef)", true),
    ] {
        let (_temp, mut request) = crate::regressions_tests::fixture(&format!(
            "routes nav:
  tab home \"/\" render=build:
    detail \"/detail\" render=build
  notfound render=build

atom mention prefix=\"@\"
component Tokens:
  state draft = \"@ada\"
  view:
    column:
      if top(nav).name == \"home\":
        text \"{words}\"
        textarea bind=draft atoms=\"mention\" atomFaces=[AtomFace(source=\"@ada\", label=\"\", icon=\"\", title=\"\", color=\"{color}\", backgroundColor=\"\", direction=\"\", ariaLabel=\"\")] aria-label=\"Draft\"
      if top(nav).name == \"detail\":
        text \"Detail\"
"
        ));
        // The routes of a development build share one script, and with it one scheme.
        request.development = false;
        let result = crate::build(&request);
        assert_eq!(result.exit_code, 0, "{:?}", result.findings);
        for (file, follows) in [("index.html", follows), ("detail/index.html", false)] {
            let html = std::fs::read_to_string(request.out.join(file)).unwrap();
            assert_eq!(
                html.contains("color-scheme:light dark"),
                follows,
                "{file}: {html}"
            );
        }
    }
}

/// Only Markdown draws task boxes. Neither field needs the indexed search for font ranges.
#[test]
fn atom_fields_link_only_the_editor_features_they_use() {
    for (markup, linked) in [(" markup=\"markdown\"", true), ("", false)] {
        let (_temp, request) = crate::regressions_tests::fixture(&format!(
            "atom mention prefix=\"@\"
component Tokens:
  state draft = \"\"
  view:
    textarea bind=draft atoms=\"mention\"{markup} aria-label=\"Draft\"
"
        ));
        let result = crate::build(&request);
        assert_eq!(result.exit_code, 0, "{:?}", result.findings);
        let page: String = std::fs::read_dir(&request.out)
            .unwrap()
            .map(|file| {
                String::from_utf8_lossy(&std::fs::read(file.unwrap().path()).unwrap()).into_owned()
            })
            .collect();
        assert!(page.contains("function styledEditor("));
        assert!(!page.contains("runs[first]"));
        assert_eq!(page.contains("function boxAt("), linked);
        assert_eq!(page.contains("'mousedown'"), linked);
    }
}

#[test]
fn a_page_names_the_format_of_each_http_stream_and_of_no_socket() {
    let app = tempfile::tempdir().unwrap();
    let manifest = serde_json::json!({
        "app": {"id": "dev.exact.mixed", "name": "Mixed"},
        "grants": ["net.websocket wss://stream.example"],
        "event_streams": {
            "line": {"on_event": "record"},
            "event": {"on_event": "record"},
            "message": {"on_event": "record"}
        }
    });
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let entry = app.path().join("app.contract");
    let source = r#"source lines() -> string:
  url "https://api.example/lines"
  header "Accept" "application/x-ndjson"
source events() -> string:
  url "https://api.example/events"
source book() -> string:
  url "wss://stream.example/ws"
component App:
  state count = 0
  resource line = lines() as shape string else empty()
  resource event = events() as shape string else empty()
  resource message = book() as shape string else empty()
  action record:
    count = count + 1
  view:
    text `${count} ${line} ${event} ${message}`
"#;
    std::fs::write(&entry, source).unwrap();
    let (compiled, map) = contract::compile_path_mapped_with_omissions(&entry, false).unwrap();
    let mut plan = Plan::new(&compiled);
    plan.facts.replies = Replies::read(&manifest, &plan, &map, false).unwrap();
    let js = stream_callbacks(&plan, &mut Census::default());
    let fields: Vec<_> = js
        .split("idle:")
        .map(|row| row.rsplit(":{").next().unwrap())
        .collect();
    assert_eq!(
        fields[..3],
        [
            "ndjson:true,media:\"application/x-ndjson\",",
            "media:\"text/event-stream\",",
            "socket:true,"
        ],
        "{js}"
    );
}

/// Only a text that reports its selection separates the cells of its tables.
#[test]
fn a_table_beside_another_selection_links_no_cell_separators() {
    for (on_text, on_field, linked) in [
        (" user-select=\"text\" selectionchange=quote", "", true),
        ("", " selectionchange=note", false),
    ] {
        let (_temp, request) = crate::regressions_tests::fixture(&format!(
            "component Notes:
  state draft = \"\"
  action quote(selection: Selection):
    draft = selection.text
  action note(event: InputEvent):
    draft = event.value
  view:
    column:
      text draft markup=\"markdown\" data-markdown-tables=\"true\"{on_text}
      textarea aria-label=\"Draft\"{on_field}
"
        ));
        let manifest = r#"{"name":"Test","app":{"id":"dev.exact.test","name":"Test"},"data":["markdown-tables"],"web_live_markdown":true}"#;
        std::fs::write(request.app.join("app.json"), manifest).unwrap();
        let result = crate::build(&request);
        assert_eq!(result.exit_code, 0, "{:?}", result.findings);
        let page = std::fs::read_to_string(request.out.join("index.html")).unwrap();
        assert!(page.contains("function attachSelection("));
        assert_eq!(page.contains("cell.prepend("), linked);
    }
}
