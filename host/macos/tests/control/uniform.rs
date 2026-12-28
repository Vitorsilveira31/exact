//! An app that chooses the uniform renderer, in its window (LLP 1172.023.007 D11).
use super::*;

#[test]
#[ignore = "drives a hidden development window through its control socket"]
fn the_uniform_renderer_draws_the_page_beneath_its_views() {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/control/uniform");
    let cache = workspace_root().join("target/macos-drawn");
    let host = exact_macos::build::build_or_stamp_dev_host(&app, &cache).unwrap();
    let out = tempfile::tempdir().unwrap();
    for (scheme, paper) in [("light", 255), ("dark", 0)] {
        let window = Control::start(&host.executable, &["--exact-appearance", scheme]);
        window.send(r#"{"op":"resize","width":300,"height":240}"#);
        let (paper, ink) = ([paper; 3], [255 - paper; 3]);
        let shows = |what: &str, at: &[((usize, usize), [u8; 3])]| {
            let png = out.path().join("page.png");
            let request = json!({"op": "snapshot", "path": png}).to_string();
            let shown = || {
                assert_eq!(window.send(&request)["ok"], true);
                let picture = Picture::read(&png);
                // The screen's profile moves a colour a little.
                let full = |channel: u8| if channel > 127 { 255 } else { 0 };
                let points = at.iter().map(|((x, y), _)| picture.pixel(*x, *y).map(full));
                points.collect::<Vec<_>>()
            };
            let wanted: Vec<_> = at.iter().map(|(_, colour)| *colour).collect();
            let asked = Instant::now();
            // The GPU draws a page after the reply to what changed it.
            while shown() != wanted && asked.elapsed() < Duration::from_secs(5) {
                std::thread::sleep(Duration::from_millis(20));
            }
            assert_eq!(shown(), wanted, "{scheme}, {what}");
        };
        // The middle of the card, a corner that its clip cuts, the rows, beside them all, a
        // gradient, a picture, two letters of the platform's fonts, and where a box moves to and
        // from.
        let (red, green, blue) = ([0, 0, 255], [0, 255, 0], [255, 0, 0]);
        let page = |card, row| {
            let points = [
                (50, 40),
                (3, 3),
                (50, 130),
                (200, 40),
                (260, 20),
                (260, 80),
                (250, 140),
                (260, 190),
                (150, 200),
                (150, 150),
            ];
            let colours = [
                card,
                paper,
                row,
                paper,
                blue,
                [255, 0, 255],
                red,
                green,
                blue,
                paper,
            ];
            points.into_iter().zip(colours).collect::<Vec<_>>()
        };
        shows("at launch", &page(ink, red));
        window.send(r#"{"op":"scroll","testId":"rows","offset":100}"#);
        shows("scrolled", &page(ink, ink));
        window.send(r#"{"op":"press","testId":"card"}"#);
        shows("pressed", &page(paper, ink));
        // A dialog opens and closes without a new scene.
        window.send(r#"{"op":"press","testId":"open"}"#);
        shows("a dialog", &[((100, 30), green)]);
        window.send(r#"{"op":"press","testId":"close"}"#);
        shows("closed", &page(paper, ink));
        // A field is the platform's own.
        let typed = window.send(r#"{"op":"type","testId":"name","text":"Ada"}"#);
        assert_eq!(typed["ok"], true, "{typed}");
    }
}

#[test]
#[ignore = "builds a release app and reads its window"]
fn the_uniform_renderer_draws_what_an_engine_on_its_own_thread_says() {
    let dir = tempfile::tempdir().unwrap();
    let file = |name: &str| dir.path().join(name);
    std::fs::write(
        file("app.json"),
        r#"{"name": "Rows", "app": {"id": "com.example.rows", "name": "Rows"}, "renderer": "uniform"}"#,
    )
    .unwrap();
    // The letters are of the platform's fonts, which the engine's thread finds.
    let rows = r##"component Rows:
  state on = true
  action flip:
    on = !on
  view:
    column width="100%" height="100%" background-color="#ffffff":
      list virtualized=true testId="rows" width="100%" height=200:
        for i in range(80) key=i:
          row height=40:
            text (on ? "🟥" : "🟩") font-size=40 line-height=1
            text "█" font-size=40 line-height=1 font-family="monospace" color=(on ? "#0000ff" : "#00ff00")
      button testId="flip" press=flip:
        text "Flip"
"##;
    std::fs::write(file("app.contract"), rows).unwrap();
    let options = crate::release_in(workspace_root().join("target/macos-drawn-rows"));
    let app = exact_macos::build_app(dir.path(), &options).unwrap();
    for (script, colours) in [
        (None, [[0, 0, 255], [255, 0, 0]]),
        (Some("press:flip"), [[0, 255, 0], [0, 255, 0]]),
    ] {
        let png = file("rows.png");
        let picture = ["--exact-snapshot-png", png.to_str().unwrap()];
        crate::run_with_probe_and_options(&app.executable, &file("probe.json"), script, &picture);
        let picture = Picture::read(&png);
        let full = |channel: u8| if channel > 127 { 255 } else { 0 };
        // The second row's emoji and block, in blue, green and red.
        let shown = [(20, 60), (62, 60)].map(|(x, y)| picture.pixel(x, y).map(full));
        assert_eq!(shown, colours, "{script:?}");
    }
}

#[test]
#[ignore = "builds a release app and asks its window for what a reader and a press need"]
fn the_uniform_renderer_gives_a_text_a_view_when_one_is_asked_for() {
    let page = r#"component Page:
  state on = false
  action flip:
    on = !on
  view:
    column width="100%" height="100%" padding=20 background-color="canvas":
      text (on ? "New title" : "Title") testId="title" font-size=20
      text "A note to select" testId="note"
      list virtualized=true testId="list" width="100%" height=60:
        for i in range(8) key=i:
          row height=20:
            text `Row ${i}` testId=(i == 0 ? "row" : "")
      button testId="flip" press=flip:
        text "Flip" testId="caption"
      if on:
        text "Later" testId="later"
"#;
    let app = tempfile::tempdir().unwrap();
    let id = json!({"id": "com.example.texts", "name": "Texts"});
    let manifest = json!({"name": "Texts", "app": id, "renderer": "uniform"});
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    std::fs::write(app.path().join("app.contract"), page).unwrap();
    let out = workspace_root().join("target/macos-drawn-texts");
    let exercise = include_str!("UniformTexts.swift");
    crate::exercise_window(app.path(), &out, "Texts", exercise, false);
}
