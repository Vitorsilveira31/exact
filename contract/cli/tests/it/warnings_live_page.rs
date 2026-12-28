//! `lower-live-page`: a live read that the native hosts ask for once (LLP 1016.004 D1).

const APP: &str = r#"source oneNote(id: string) -> string:
  url "https://notes.example/notes/{id}"
  live
routes nav:
  home "/" Home
  note "/notes/:id" Note
component App:
  resource first = oneNote("1")
  view:
    column:
      text first
      for id in ["a", "b"] key=id:
        Row(id=id)
      outlet
component Home:
  view:
    text "Home"
component Row(id: string):
  resource line = oneNote(id)
  view:
    text line
component Note(id: string):
  resource title = oneNote(id)
  view:
    text title
"#;

fn warned(source: &str, host: &str) -> Vec<String> {
    let path = std::path::Path::new("app.contract");
    let report =
        contract::CompileSession::new().check_path_source_for_target(path, source, Some(host));
    assert!(report.ok, "{:?}", report.diagnostics);
    let found = report.diagnostics.into_iter().map(|d| d.error);
    let found = found.filter(|e| e.id == "lower-live-page");
    found
        .map(|e| e.message.split(' ').next().unwrap().to_owned())
        .collect()
}

#[test]
fn a_live_read_of_a_page_or_a_row_is_named_for_a_native_host() {
    for host in ["ios", "macos", "android"] {
        let mut names = warned(APP, host);
        names.sort();
        assert_eq!(names, ["`line`", "`title`"], "{host}");
    }
    assert!(warned(APP, "web").is_empty());
    assert!(warned(&APP.replace("  live\n", ""), "ios").is_empty());
}
