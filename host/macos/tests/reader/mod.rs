use super::{exercise_window, fs, workspace_root};

#[test]
#[ignore = "builds a signed macOS reader and exercises WebKit and Core layout"]
fn bundled_reader_resizes_and_blocks_scripts() {
    exercise_reader(false);
}

#[test]
#[ignore = "builds an AppKit mailbox and measures bundled and changing WebKit bodies"]
fn list_reader_resizes_and_blocks_scripts_on_worker() {
    exercise_reader(true);
}

fn exercise_reader(worker: bool) {
    let out = workspace_root().join(if worker {
        "target/macos-worker-reader-window"
    } else {
        "target/macos-reader-window"
    });
    let app = tempfile::tempdir().unwrap();
    fs::write(
        app.path().join("app.json"),
        r#"{"app":{"name":"Reader","id":"org.example.reader"},"host":{"macos":{"prewarmReader":true}}}"#,
    )
    .unwrap();
    let mut source = r#"component App:
  state loads = 0
  state showing = true
  state active = false
  state answer = ""
  state finished = 0
  state letter = "<script>parent.postMessage('first ✓','*')</script>"
  action start:
    active = true
  action reply:
    letter = "<script>parent.postMessage('second','*')</script>"
  action heard(data: string):
    answer = answer + data
  action finishedLoad:
    finished = finished + 1
  action closed:
    active = false
  state talking = false
  state talk = ""
  action begin:
    talking = true
    postMessage("on ✓", "talk")
    postMessage("two", "talk")
  action again:
    reload("talk")
    postMessage("three", "talk")
  action leave:
    talking = false
    postMessage("four", "talk")
  action said(data: string):
    talk = `${talk}${data}|`
  state body = "data:text/html,<style>body{margin:0;height:90px}@media(max-width:500px){body{height:480px}}</style>Hello <a href='https://example.com/'>a link</a>"
  state last = ""
  action went(e: FrameNavigation):
    last = `${e.url}|${e.destination}|${e.navigationId}`
    preventDefault()
    openURL(e.destination)
  action reveal:
    loads = loads + 1
  state losses = ""
  action broke(e: FrameNavigation):
    losses = `${losses}${e.error} ${e.recovering}|`
  action retry:
    reload("inline")
  action next:
    body = "data:text/html;charset=utf-8,%3Cstyle%3Ebody{margin:0;height:218px}%3C/style%3EReply%20%E2%9C%93%3Cscript%3Edocument.body.innerText='ran'%3C/script%3E"
  action invalid:
    body = "https://example.invalid/remote"
  action reset:
    body = "data:text/html;base64,PHN0eWxlPmJvZHl7bWFyZ2luOjA7aGVpZ2h0OjYycHh9PC9zdHlsZT5SZXNldA=="
  action toggle:
    showing = !showing
  view:
    column width="100%":
      button press=toggle testId="toggle":
        text "Toggle"
      button press=next testId="next":
        text "Next"
      button press=invalid testId="invalid":
        text "Unsupported"
      button press=reset testId="reset":
        text "Reset"
      text `${loads}` testId="loads"
      text last testId="last"
      text losses testId="losses"
      button press=retry testId="retry":
        text "Retry"
      iframe src=body sandbox="" width="100%" frame-sizing="content-height" max-height=240 id="inline" testId="inline" load=reveal navigate=went navigateerror=broke
      if showing:
        iframe "/message.html" sandbox="" width="100%" testId="message"
      button press=start testId="start":
        text "Start"
      button press=reply testId="reply":
        text "Reply"
      text answer testId="answer"
      text `${finished}` testId="finished"
      if active:
        iframe `data:text/html;charset=utf-8,${encodeURIComponent(letter)}` sandbox="allow-scripts" message=heard close=closed load=finishedLoad testId="guest" width=320 height=64
      button press=begin testId="begin":
        text "Begin"
      button press=again testId="again":
        text "Again"
      button press=leave testId="leave":
        text "Leave"
      text talk testId="talk"
      if talking:
        iframe "/talk.html" id="talk" sandbox="allow-scripts" message=said width=320 height=64
"#.to_owned();
    if worker {
        source = source.replace(
            "  state showing",
            "  state rows = range(200)\n  state showing",
        );
        source.push_str(
            r#"      list virtualized=true width="100%" height=128 testId="rows":
        for i in rows key=`row-${i}`:
          row width="100%" height=32 testId=`row-${i}`:
            text `Message ${i}`
"#,
        );
    }
    fs::write(app.path().join("app.contract"), source).unwrap();
    fs::write(
        app.path().join("talk.html"),
        r#"<script>
let count = 0;
parent.postMessage("begun", "*");
addEventListener("message", ({ data, source }) => {
  if (source !== window) parent.postMessage(`${++count} ${data}`, "*");
});
</script>"#,
    )
    .unwrap();
    fs::write(app.path().join("message.html"), r#"<style>
body { margin: 0 } p { margin: 0; height: 312px }
@media (max-width: 440px) {
  body { height: 80px; border: 6px solid }
  p { height: 100px }
}
@media (min-width: 441px) and (max-width: 500px) { p { height: 486px } }
@media (min-width: 501px) and (max-width: 550px) {
  p { position: absolute; top: 50px; height: 140px }
}
@media (min-width: 551px) and (max-width: 625px) { p { float: left; height: 150px } }
@media (min-width: 626px) and (max-width: 675px) { p { margin: 23px 0 37px; height: 100px } }
@media (min-width: 676px) and (max-width: 725px) {
  html { padding: 7px 0 31px; border: 3px solid }
  p { height: 100.25px }
}
@media (min-width: 726px) and (max-width: 775px) { html { height: 100% } }
</style><p><a href="about:blank#jump">Local message</a></p><script>document.body.innerHTML = 'Script ran'</script>"#).unwrap();
    let _home = exercise_window(
        app.path(),
        &out,
        "Reader",
        &include_str!("../ReaderWindow.swift").replace("expectWorker", &worker.to_string()),
        false,
    );
}

#[test]
#[ignore = "builds two AppKit readers, turns their chapters and opens Find"]
fn a_reader_returns_to_the_place_in_each_chapter() {
    let source = r#"component App
  state chapter = "one"
  state one = 640
  state two = 0
  derive place = chapter == "one" ? one : two
  derive page = chapter == "one" ? "data:text/html,<h1>One</h1><p style='height:4000px'>The harbour</p>" : "data:text/html,<h1>Two</h1><p style='height:4000px'>The sea</p>"
  action moved(left: number, top: number)
    if chapter == "one"
      one = top
    else
      two = top
  action turn
    chapter = chapter == "one" ? "two" : "one"
  action search
    openFind("page")
  action jump
    two = two + 1
  view
    column width="100%"
      button "Turn" press=turn testId="turn"
      button "Find" press=search testId="search"
      button "Jump" press=jump aria-keyshortcuts="Meta+G"
      text `${one} ${two}` testId="places"
      iframe id="page" src=page sandbox="" width="100%" height=300 scrollTop=place scroll=moved testId="chapter"
"#;
    let rows = r#"      list virtualized=true width="100%" height=100
        for i in range(200) key=`${i}`
          row height=32
            text `Chapter ${i}`
"#;
    for worker in [false, true] {
        let app = tempfile::tempdir().unwrap();
        fs::write(
            app.path().join("app.json"),
            r#"{"app":{"name":"Chapters","id":"org.example.chapters"}}"#,
        )
        .unwrap();
        let source = [source, if worker { rows } else { "" }].concat();
        fs::write(app.path().join("app.contract"), source).unwrap();
        exercise_window(
            app.path(),
            &workspace_root().join(format!("target/macos-chapters-{worker}")),
            "Chapters",
            &include_str!("ChapterWindow.swift").replace("expectWorker", &worker.to_string()),
            false,
        );
    }
}

#[test]
#[ignore = "checks WebKit's fixed content and CSS viewports inside a mounted AppKit reader"]
fn webkit_viewport_tracks_the_readers_own_safe_area() {
    let app = tempfile::tempdir().unwrap();
    fs::write(
        app.path().join("app.json"),
        r#"{"app":{"name":"ReaderEdges","id":"org.example.readeredges"}}"#,
    )
    .unwrap();
    fs::write(app.path().join("app.contract"), r#"component App:
  state bar = 0
  action turn:
    bar = bar == 80 ? 34 : (bar == 34 ? 0 : 80)
  view:
    column width="100%" height="100%":
      button "Bar" press=turn testId="bar"
      iframe "/message.html" sandbox="" width="100%" height=130 position="absolute" bottom=10 testId="message" scroll-padding-bottom=bar
"#).unwrap();
    fs::write(
        app.path().join("message.html"),
        r#"<style>
body { margin: 0 }
footer { position: fixed; inset: auto 0 0; height: 10px }
</style>
<footer></footer><div style="height:100lvh"></div><div style="height:100svh"></div>"#,
    )
    .unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join("target/macos-reader-edges"),
        "ReaderEdges",
        include_str!("Edges.swift"),
        false,
    );
}

#[test]
#[ignore = "builds two AppKit readers whose Swift provider supplies the pictures"]
fn a_provider_answers_for_the_book_that_the_reader_shows() {
    let source = r#"use illustration from "local/library"
component App
  state book = "a"
  action next
    book = "b"
  view
    column width="100%"
      button "Next" press=next testId="next"
      iframe "data:text/html,<img src='images/map.gif'>" sandbox="" fetch=illustration(book) width="100%" height=300 testId="chapter"
"#;
    let rows = r#"      list virtualized=true width="100%" height=100
        for i in range(200) key=`${i}`
          row height=32
            text `Chapter ${i}`
"#;
    for worker in [false, true] {
        let app = tempfile::tempdir().unwrap();
        let package = app.path().join("modules/library");
        fs::create_dir_all(package.join("macos")).unwrap();
        fs::write(
            app.path().join("app.json"),
            r#"{"app":{"name":"Pictures","id":"org.example.pictures"},"packages":["local/library"]}"#,
        )
        .unwrap();
        let source = [source, if worker { rows } else { "" }].concat();
        fs::write(app.path().join("app.contract"), source).unwrap();
        fs::write(
            package.join("module.contract"),
            "type Illustration = { type: string, body: bytes }\nmodule:\n  async illustration(volume: string, entry: string) -> Illustration\n",
        )
        .unwrap();
        let file = package.join("macos/Library.swift");
        let provider = include_str!("Library.swift");
        let out = workspace_root().join(format!("target/macos-pictures-{worker}"));
        if !worker {
            for bad in [
                provider.replace("nonisolated ", ""),
                provider.replace("func illustration(", "func other("),
            ] {
                fs::write(&file, bad).unwrap();
                let error = super::build_app(app.path(), &super::release_in(out.clone()))
                    .unwrap_err()
                    .to_string();
                assert!(
                    error.contains("Library.swift:")
                        && error.contains("nonisolated func illustration"),
                    "{error}"
                );
            }
        }
        fs::write(file, provider).unwrap();
        exercise_window(
            app.path(),
            &out,
            "Pictures",
            &include_str!("PicturesWindow.swift").replace("expectWorker", &worker.to_string()),
            false,
        );
    }
}
