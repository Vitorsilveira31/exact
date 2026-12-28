//! Atoms in the text of a page that is built from a row of data.
use super::*;

#[test]
fn a_static_page_draws_the_atoms_of_its_row_without_a_script() {
    let tmp = tempfile::tempdir().unwrap();
    let (app, out) = (tmp.path().join("app"), tmp.path().join("out"));
    write(
        &app,
        "app.json",
        r#"{"name":"Notes","app":{"id":"dev.exact.notes","name":"Notes"}}"#,
    );
    write(
        &app,
        "notes.json",
        r#"[{"slug":"a","body":"Ask [Ann](ref:1) or [Bo](ref:2)","who":"Ann Lee"}]"#,
    );
    write(
        &app,
        "app.contract",
        r##"theme:
  ocean="#123456"

atom person link="ref:"
type Note = { slug: string, body: string, who: string }
data notes: Note[] from "./notes.json"

routes nav:
  home "/" render=build
  note "/notes/:slug" render=build pages=notes.map(n => n.slug) NotePage
  notfound render=build

component App:
  view:
    column:
      outlet

component NotePage(slug: string):
  derive note = notes.find(n => n.slug == slug)
  view:
    match note:
      some(n):
        text n.body markup="markdown" atoms="person" atomFaces=[AtomFace(source="[Ann](ref:1)", label=n.who, icon="", title="", color="ocean", backgroundColor="var(--fill)", direction="", ariaLabel="")]
      none:
        text "Not found"
"##,
    );
    let env = build(&Build {
        app,
        out: out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(env.exit_code, 0, "{:?}", env.findings);
    let html = fs::read_to_string(out.join("notes/a/index.html")).unwrap();
    assert!(!html.contains("<script"), "{html}");
    for label in [
        r#"<span data-exact-atom="person" style="color:#123456ff;">Ann Lee</span>"#,
        r#"<span data-exact-atom="person">Bo</span>"#,
    ] {
        assert!(html.contains(label), "{label} is not in {html}");
    }
}
