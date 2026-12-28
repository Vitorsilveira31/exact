//! `details` and `summary`: the markup, and the listener where a page has a script. The browser
//! tests in `native-controls-browser.test.mjs` read the pages that these tests publish.

use super::publish;
use exact_static_web::{build, build_embed, Build};
use std::fs;

const DISCLOSURE: &str = r##"component App:
  state expanded = false
  state draft = ""
  state turns = 0
  action changed(e: ToggleEvent):
    turns = turns + 1
    expanded = e.newState == "open"
  action flip:
    expanded = !expanded
  action refuse:
    turns = turns + 10
  view:
    column width=300:
      details open=expanded toggle=changed id="note":
        summary id="label":
          text (draft == "" ? "Add note" : draft) line-clamp=1
        textarea bind=draft aria-label="Note"
        text "Deep" id="deep"
      details open=false toggle=refuse id="shut":
        summary "Shut"
        text "Never" id="never"
      button "Flip" press=flip id="flip"
      link "Deep" href="#deep" id="to-deep"
      link "Never" href="#never" id="to-never"
      text `${turns}` id="turns"
"##;

const SMALL_DISCLOSURE: &str = r##"component App:
  state expanded = false
  state agree = false
  action changed:
    expanded = !expanded
  view:
    details open=expanded toggle=changed:
      summary id="label":
        text "More"
        label id="agree":
          text "Agree"
          input type="checkbox" bind=agree
      text "Body"
"##;

const GROUPED_DISCLOSURE: &str = r##"component App:
  state expanded = false
  action changed:
    expanded = !expanded
  view:
    list listStyle="inset-grouped":
      section:
        row id="row":
          text "Name"
        details open=expanded toggle=changed id="note":
          summary "Add note" id="cell"
          textarea aria-label="Note" height=60
        row:
          text "After"
"##;

#[test]
fn only_a_page_with_a_script_holds_the_disclosure_listener() {
    let listener = "dataset.exactOpen";
    assert!(publish("disclosure-small", SMALL_DISCLOSURE, false).contains(listener));
    let temp = tempfile::tempdir().unwrap();
    let site = |out: &str| Build {
        app: temp.path().into(),
        out: temp.path().join(out),
        development: false,
        fragment: None,
    };
    let read = |file: &str| fs::read_to_string(temp.path().join(file)).unwrap();
    let app = include_str!("../../../apps/hello/app.json");
    fs::write(temp.path().join("app.json"), app).unwrap();
    fs::write(temp.path().join("app.contract"), SMALL_DISCLOSURE).unwrap();
    let embed = build_embed(&site("embed"), &Default::default());
    assert_eq!(embed.exit_code, 0, "{:?}", embed.findings);
    let installed = read("embed/index.js");
    let installed = installed.split_once(listener).unwrap().1;
    assert!(installed.contains("(r,routeEmbedAc.signal)"));

    // Eight request routes make the documents share their region files.
    let extra: String = (0..8)
        .map(|n| format!("  extra{n} \"/extra{n}/:id\" render=request\n"))
        .collect();
    let guide = "Guide ".repeat(210);
    let source = format!(
        r#"routes nav:
  home "/" render=build
  notes "/notes" render=build
{extra}  notfound render=build

component App:
  state expanded = false
  action changed(e: ToggleEvent):
    expanded = e.newState == "open"
  view:
    column navigationKey=`${{top(nav).id}}`:
      if top(nav).name == "home":
        column:
          text "{guide}"
          link "Notes" href="/notes"
      if top(nav).name == "notes":
        details open=expanded toggle=changed:
          summary "More"
          text "Body"
"#
    );
    fs::write(temp.path().join("app.contract"), source).unwrap();
    let shared = build(&site("shared"));
    assert_eq!(shared.exit_code, 0, "{:?}", shared.findings);
    assert!(temp.path().join("shared/regions").is_dir());
    let home = read("shared/index.html");
    assert!(!home.contains(listener), "{home}");
    assert!(read("shared/notes/index.html").contains(listener));
}

#[test]
fn a_disclosure_publishes_html_that_state_opens_and_closes() {
    let tags = |html: &str, name: &str| -> Vec<String> {
        let body = html.split_once("<body").unwrap().1;
        let document = body
            .rsplit_once("<script")
            .map_or(body, |(markup, _)| markup);
        let start = format!("<{name}");
        let found = document.split(&start).skip(1);
        found.map(|s| s[..s.find('>').unwrap()].into()).collect()
    };
    for (development, name) in [(false, "disclosure"), (true, "disclosure-dev")] {
        for expanded in [false, true] {
            let source = DISCLOSURE.replace("expanded = false", &format!("expanded = {expanded}"));
            let name = format!("{name}{}", if expanded { "-open" } else { "" });
            let html = publish(&name, &source, development);
            let open: Vec<bool> = tags(&html, "details")
                .iter()
                .map(|tag| tag.contains(" open"))
                .collect();
            assert_eq!(open, [expanded, false], "{name}");
            let summaries = tags(&html, "summary");
            let state = format!(" data-exact-open=\"{expanded}\"");
            assert!(summaries[0].contains(&state), "{summaries:?}");
            // The browser gives the role and tells whether the disclosure is open.
            assert!(!summaries[0].contains("aria-expanded") && !summaries[0].contains("role="));
        }
    }
    let own =
        "component App:\n  view:\n    details:\n      summary \"Why?\"\n      text \"Because\"\n";
    let html = publish("disclosure-own", own, false);
    assert_eq!(
        (tags(&html, "details").len(), tags(&html, "summary").len()),
        (1, 1)
    );
    assert!(
        !html.contains("<script"),
        "the browser keeps the state: {html}"
    );
    publish("disclosure-grouped", GROUPED_DISCLOSURE, false);
    // A large page starts its script with the first press. The split of a routed one has its own
    // list of what a press can start from.
    let (state, view) = DISCLOSURE
        .split_once("  view:\n    column width=300:\n")
        .unwrap();
    let rows: String = (0..150)
        .map(|i| format!("      text `Row {i} of ${{turns}}`\n"))
        .collect();
    let indent = |rows: &str| -> String { rows.lines().map(|l| format!("    {l}\n")).collect() };
    let large = format!("{DISCLOSURE}{rows}");
    let routed = format!(
        r#"routes nav:
  home "/" render=build
  other "/other" render=build

{state}  action follow(url: string):
    nav = go(nav, url)
  view:
    column width=300 navigationKey=`${{top(nav).id}}` navigate=follow:
      link "Other" href="/other"
      if top(nav).name == "home":
        column:
{}      if top(nav).name == "other":
        column:
{}"#,
        indent(view),
        indent(&rows)
    );
    for (name, source, door) in [
        ("disclosure-large", large, "function _boot("),
        ("disclosure-routed", routed, "importmap"),
    ] {
        let html = publish(name, &source, false);
        assert!(html.contains(door), "{name} starts with the first press");
        assert!(html.contains(",summary[data-exact-open]"), "{name}");
    }
}
