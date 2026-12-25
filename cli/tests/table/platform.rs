//! An `if` on `exactPage().platform` in a build for one host (LLP 1258.003 D4).

use super::android::run_app;
use super::{finding, finding_sites, run};
use std::collections::BTreeMap;
use std::ffi::{OsStr, OsString};

const HOSTS: [&str; 4] = ["android", "ios", "macos", "web"];

/// The page's declaration and an app with `body` in its column.
fn app(declarations: &str, body: &str) -> String {
    let body: String = body.lines().map(|line| format!("      {line}\n")).collect();
    format!(
        "type Page = {{ platform: string }}

component App:
  resource page = exactPage() as shape Page
{declarations}  view:
    column:
{body}"
    )
}

/// A look that only the web draws, beside a control that Android cannot draw.
const GUARDED: &str = r#"if page.platform == "web":
  button "Web" appearance="none" class=Hot press=load
if page.platform == "ios":
  scroll height=120 refresh=load refreshing=busy:
    text "Pull"
text `${loads}`"#;

const GUARDED_NAMES: &str = "  state loads = 0
  state busy = false
  action load:
    loads = loads + 1
";

const HOT: &str = "
style Hot:
  color=\"#008800\"
  :hover:
    color=\"#00aa00\"
  :focus-visible:
    color=\"#00cc00\"
";

#[test]
fn a_host_admits_its_own_arms_and_no_others() {
    let guarded = app(GUARDED_NAMES, GUARDED) + HOT;
    let pull = "host.android.pull-to-refresh";
    for command in [
        "exact check android",
        "exact build android --profile app-drop --plan",
        "exact check ios",
        "exact check macos",
        "exact check web",
    ] {
        let out = run_app(command, &guarded);
        assert_eq!(out.exit_code, 0, "{command}: {:?}", out.findings);
    }
    // The same attributes where Android shows them are refused where they are written.
    let reachable = guarded.replace("== \"ios\"", "!= \"ios\"");
    for command in [
        "exact check android",
        "exact build android --profile app-drop --plan",
    ] {
        let out = run_app(command, &reachable);
        assert_eq!(out.exit_code, 1, "{command}");
        assert_eq!(finding_sites(&out, pull)[0], ("app.contract", 14));
    }
    // A condition that can change keeps both arms, and so does the check without a host.
    let changing = guarded.replace("== \"ios\"", "== \"ios\" || busy");
    let out = run_app("exact check android", &changing);
    assert!(finding(&out, pull).is_some(), "{:?}", out.findings);
}

#[test]
fn a_fault_in_the_arm_of_another_host_is_refused_as_without_a_host() {
    let scroll = "scroll:\n    text \"Body\"";
    for (fault, id) in [
        ("text (", "syntax-"),
        ("text missing", "type-unknown-name"),
        ("text \"x\" class=Missing", "lower-unknown-class"),
        ("text \"x\" flex=page.platform", "lower-attr-type"),
        ("column \"bad\"", "lower-positional"),
        ("text \"one\" \"two\"", "lower-positional"),
        (scroll, "lower-scroll-unbounded"),
    ] {
        for arm in ["ios", "web"] {
            let source = app(
                "",
                &format!("if page.platform == \"{arm}\":\n  {fault}\nelse:\n  text \"Other\""),
            );
            let refused = |command: &str| {
                let out = run_app(command, &source);
                assert_eq!(out.exit_code, 1, "{command}: {source}");
                let found = out.findings.iter().map(|f| {
                    let at = f.range.as_ref().map(|r| (r.start, r.end));
                    (f.message.clone(), at)
                });
                found.collect::<Vec<_>>()
            };
            let whole = refused("exact check");
            assert!(whole[0].0.contains(&format!("[{id}")), "{whole:?}");
            for host in HOSTS {
                assert_eq!(refused(&format!("exact check {host}")), whole, "{source}");
            }
        }
    }
    let svg = "svg width=20 height=20:\n    line x1=1 y1=1 x2=10 y2=10 stroke=\"black\"";
    for arm in ["ios", "web"] {
        let source = app("", &format!("if page.platform == \"{arm}\":\n  {svg}"));
        for host in HOSTS {
            let out = run_app(&format!("exact check {host}"), &source);
            assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        }
    }
}

#[test]
fn an_attribute_takes_the_value_for_its_host() {
    let moving = app(
        "  state shown = false\n  derive tip = page.platform == \"ios\" ? some(\"Tip\") : none\n  action toggle:\n    shown = !shown\n",
        r#"button "Show" press=toggle
column opacity=(shown ? 1 : 0.5) transition=(page.platform == "ios" ? "opacity 400ms ease-out" : "none"):
  text (match tip { case some(tip) => tip, case none => "Row" })"#,
    );
    let motion = "style-binding.computed";
    for host in HOSTS {
        let out = run_app(&format!("exact check {host}"), &moving);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
    // A transition that Android would have to take is refused, and so is a value no host reads.
    let both = moving.replace("== \"ios\"", "== \"ios\" || shown");
    let out = run_app("exact check android", &both);
    assert!(finding(&out, motion).is_some(), "{:?}", out.findings);
    let faulty = moving.replace("400ms", "400mm");
    let places = HOSTS.map(|host| {
        let out = run_app(&format!("exact check {host}"), &faulty);
        assert_eq!(out.exit_code, 1, "{host}");
        let range = out.findings[0].range.as_ref().unwrap();
        (out.findings[0].message.clone(), range.start)
    });
    assert!(places.iter().all(|place| *place == places[0]), "{places:?}");
}

#[test]
fn a_value_that_needs_the_other_one_for_its_type_leaves_the_rest_decided() {
    let source = app(
        "  state shown = true
  state busy = false
  derive tip = shown ? (page.platform == \"ios\" ? some(\"Tip\") : none) : none
  action load:
    busy = false
",
        "if page.platform == \"ios\":
  scroll height=120 refresh=load refreshing=busy:
    text \"Pull\"
column gap=(page.platform == \"ios\" ? 8 : none) class=(page.platform == \"web\" ? Glass : none):
  text (tip ?? \"Row\")
column style=[Big, (page.platform == \"web\" ? Glass : none)]:
  text \"Bar\"",
    )
        + "\nstyle Big:\n  font-size=20\n\nstyle Glass:\n  backdrop-filter=\"blur(8px)\"\n";
    for host in HOSTS {
        let out = run_app(&format!("exact check {host}"), &source);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
    // Android cannot draw the style where it can appear there.
    for (decided, open) in [
        ("class=(page.platform == \"web\"", "class=(shown"),
        ("[Big, (page.platform == \"web\"", "[Big, (shown"),
    ] {
        let out = run_app("exact check android", &source.replace(decided, open));
        assert_eq!(out.exit_code, 1, "{open}");
    }
}

#[test]
fn a_check_gives_the_warnings_that_only_its_host_has() {
    // UIKit draws a plain text field as nothing until it has focus or text. Every host warns about
    // the column and the steps of `cells`, once, however the path of the app is written.
    let entry = app(
        "  state name = \"\"
  state n = 2
  derive cells = range(n).map(i => range(n).map(j => i + j).length)
",
        "column width=\"100%\" padding=8:\n  Entry()\n  text `${cells.length}`\nif page.platform != \"ios\":\n  input bind=name aria-label=\"Phone\"",
    );
    let entry = format!("use Entry from \"./parts/Entry.contract\"\n{entry}");
    let field = "component Entry:
  state code = \"\"
  view:
    input bind=code aria-label=\"Code\"
";
    let manifest = br#"{"app":{"id":"org.exact.test","name":"Test"}}"#;
    let files: super::Files = &[
        ("app.contract", entry.as_bytes()),
        ("parts/Entry.contract", field.as_bytes()),
        ("app.json", manifest),
    ];
    for host in HOSTS {
        let (out, _) = run(&format!("exact check {host} parts/../app.contract"), files);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        let lines = out.findings.iter().map(|f| f.range.as_ref().unwrap().line);
        let expected: &[_] = if host == "ios" { &[11, 8, 4] } else { &[11, 8] };
        assert!(
            lines.eq(expected.iter().copied()),
            "{host}: {:?}",
            out.findings
        );
    }
}

#[test]
fn a_shared_component_takes_the_platform_that_the_root_provides() {
    let rows = "
component Rows(press: action):
  inject:
    pulls: bool
  view:
    if pulls:
      scroll height=120 refresh=press refreshing=false:
        text \"Pull\"
    else:
      button \"Load\" press=press
";
    let provided = |value: &str| {
        let body = "Rows(press=load)\ntext `${loads}`";
        let names = format!("{GUARDED_NAMES}  provide:\n    pulls = {value}\n");
        app(&names, body) + rows
    };
    for host in HOSTS {
        let source = provided("page.platform == \"ios\"");
        let out = run_app(&format!("exact check {host}"), &source);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
    let out = run_app("exact check android", &provided("loads > 0"));
    assert!(finding(&out, "host.android.pull-to-refresh").is_some());
}

#[test]
fn an_arm_that_is_left_out_still_settles_types() {
    let source = app(
        "  state query = none
  state notes = []
  state recent: string[3] = []
  state busy = false
  action search(value):
    query = some(value)
  action add(note):
    notes = [note]
  action keep(rows):
    recent = rows
  action load:
    busy = false
",
        "if page.platform == \"web\":
  input aria-label=\"Search\" change=search
  button \"Add\" press=add(\"a\")
  button \"Keep\" press=keep(recent)
if page.platform == \"ios\":
  scroll height=120 refresh=load refreshing=busy:
    text \"Pull\"",
    );
    // A routed root has the router before its own states.
    let routed = format!("routes nav:\n  home \"/\"\n\n{source}");
    for source in [source, routed] {
        for host in HOSTS {
            let out = run_app(&format!("exact check {host}"), &source);
            assert_eq!(out.exit_code, 0, "{host}: {:?}\n{source}", out.findings);
        }
    }
}

#[test]
fn a_local_id_can_belong_to_an_arm_that_is_left_out() {
    let field = app(
        &format!("  derive fieldID = localId(\"field\")\n{GUARDED_NAMES}"),
        &format!("{GUARDED}\nif page.platform == \"web\":\n  input id=fieldID aria-label=\"Name\""),
    ) + HOT;
    for host in HOSTS {
        let out = run_app(&format!("exact check {host}"), &field);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}

#[test]
fn a_name_for_an_element_of_an_arm_that_is_left_out_keeps_both_arms() {
    let source = "routes nav:
  home \"/\"

type Page = { platform: string }

component App:
  resource page = exactPage() as shape Page
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=top(nav).id.toString() navigate=follow:
      for screen in stack(nav) key=screen.id:
        column navigationKey=screen.id.toString() navigationScroll=\"body\" height=\"100%\":
          header:
            h1 \"Home\"
          if page.platform == \"ios\":
            scroll id=\"body\" flex=1 min-height=0:
              text \"Rows\"
          else:
            text \"Rows\"
";
    for host in HOSTS {
        let out = run_app(&format!("exact check {host}"), source);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}

#[test]
fn the_declared_platforms_include_the_target_even_if_no_read_is_left() {
    let source = app("", "if page.platform == \"web\":\n  text \"Web\"")
        .replace("platform: string", "platform: enum<\"web\", \"ios\">");
    for (host, code) in [("web", 0), ("ios", 0), ("android", 1)] {
        let out = run_app(&format!("exact check {host}"), &source);
        assert_eq!(out.exit_code, code, "{host}: {:?}", out.findings);
    }
}

/// The files of the site that `source` publishes, or what the publisher prints as it refuses.
fn publish(source: &str) -> Result<BTreeMap<OsString, Vec<u8>>, String> {
    let dir = tempfile::tempdir().unwrap();
    let site = dir.path().join("site");
    let manifest = r#"{"app":{"id":"org.exact.test","name":"Test"}}"#;
    std::fs::write(dir.path().join("app.json"), manifest).unwrap();
    std::fs::write(dir.path().join("app.contract"), source).unwrap();
    let built = std::process::Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["--static-web", "build"])
        .arg(dir.path())
        .arg("--out")
        .arg(&site)
        .output()
        .unwrap();
    if !built.status.success() {
        let printed = [built.stdout, built.stderr].concat();
        return Err(String::from_utf8(printed).unwrap());
    }
    let files = std::fs::read_dir(&site).unwrap().map(|entry| {
        let path = entry.unwrap().path();
        let bytes = std::fs::read(&path).unwrap();
        (path.file_name().unwrap().to_owned(), bytes)
    });
    Ok(files.collect())
}

#[test]
fn a_page_leaves_out_an_alert_button_that_only_other_hosts_take() {
    let alert = |condition: &str| {
        app(
            "  state busy = false\n  action toggle:\n    busy = !busy\n",
            &format!(
                r#"button "Busy" aria-pressed=busy press=toggle
dialog id="d" role="alertdialog" aria-label="Test":
  text "Message"
  if {condition}:
    button "OK" commandfor="d" command="close" -exact-return-presses="default"
  else:
    button "OK" commandfor="d" command="close""#
            ),
        )
    };
    let page = |source: &str| publish(source).unwrap_or_else(|why| panic!("{source}\n{why}"));
    let direct = page(&alert("page.platform != \"web\""));
    let compound = [
        "page.platform == \"ios\" || page.platform == \"macos\"",
        "page.platform == \"ios\" && busy",
        "!(page.platform == \"web\" || busy)",
    ];
    for condition in compound {
        let source = alert(condition);
        let out = run_app("exact check web", &source);
        assert_eq!(out.exit_code, 0, "{condition}: {:?}", out.findings);
        assert!(page(&source) == direct, "{condition}");
    }
    // With `busy` first, the page has to hold both buttons.
    let both = alert("busy && page.platform == \"ios\"");
    let both = page(&both.replace(" -exact-return-presses=\"default\"", ""));
    let bytes = |site: &BTreeMap<_, Vec<u8>>| site.values().map(Vec::len).sum::<usize>();
    let (one, both) = (bytes(&direct), bytes(&both));
    assert!(one < both, "{one} {both}");

    // The button is refused where the page can show it.
    let refusal = "`web` does not support `-exact-return-presses=\"default\"`. Remove it or use an explicit confirmation control.";
    for condition in [
        "page.platform == \"web\"",
        "busy && page.platform == \"ios\"",
    ] {
        let source = alert(condition);
        let out = run_app("exact check web", &source);
        assert_eq!(out.exit_code, 1, "{condition}");
        assert!(
            out.findings[0].message.contains(refusal),
            "{:?}",
            out.findings
        );
        let printed = publish(&source).unwrap_err();
        assert!(printed.contains(refusal), "{printed}");
    }
}

#[test]
fn a_published_page_is_the_page_written_for_the_web() {
    let frame = "
component Frame:
  slot
  resource page = exactPage() as shape Page
  view:
    column gap=(page.platform == \"web\" ? 12 : 4):
      if page.platform == \"web\":
        column testId=\"wide\":
          children
      else:
        row testId=\"narrow\":
          children

component Counter:
  state count = 0
  action add:
    count = count + 1
  view:
    button `Count ${count}` press=add

component Title:
  inject:
    web: bool
  view:
    if web:
      h1 \"Tools\"
    else:
      text \"Tools for phones\"
";
    let live = "
if page.onLine:
  text \"Online\"
Title()
Frame():
  Counter()";
    let provides = "  provide:\n    web = page.platform == \"web\"\n";
    let names = GUARDED_NAMES.to_owned() + provides;
    let guarded = app(&names, &(GUARDED.to_owned() + live)) + HOT + frame;
    let guarded = guarded.replace("{ platform: string }", "{ platform: string, onLine: bool }");
    let web = guarded
        .replace(
            "      if page.platform == \"web\":\n        button",
            "      button",
        )
        .replace("      if page.platform == \"ios\":\n", "")
        .replace(
            "        scroll height=120 refresh=load refreshing=busy:\n          text \"Pull\"\n",
            "",
        )
        .replace(
            "      if page.platform == \"web\":\n        column testId=\"wide\":\n          children\n      else:\n        row testId=\"narrow\":\n          children\n",
            "      column testId=\"wide\":\n        children\n",
        )
        .replace("(page.platform == \"web\" ? 12 : 4)", "12")
        .replace(provides, "")
        .replace("  inject:\n    web: bool\n", "")
        .replace(
            "    if web:\n      h1 \"Tools\"\n    else:\n      text \"Tools for phones\"\n",
            "    h1 \"Tools\"\n",
        );
    assert!(
        !web.contains("page.platform") && !web.contains("inject"),
        "{web}"
    );
    let (guarded, web) = (publish(&guarded).unwrap(), publish(&web).unwrap());
    let html = String::from_utf8_lossy(&guarded[OsStr::new("index.html")]);
    assert!(html.contains("wide") && !html.contains("narrow"), "{html}");
    assert!(guarded == web, "{html}");
}
