//! `exact test web` over a stand-in for the browser helper: no browser starts.
use super::*;
use exact_session::cli::web_test::Browser;
use serde_json::{json, Value};

/// Records each launch and reply, opens any URL with two requests, shows "new" and exits
/// without an answer on a press.
const HELPER: &str = r#"
import {appendFileSync} from 'node:fs';
import {join} from 'node:path';
import {createInterface} from 'node:readline';
const at={applied:1,presented:1};
const emit=value=>process.stdout.write(JSON.stringify(value)+'\n');
const keep=(file,value)=>appendFileSync(join(process.argv[2],'../..',file),JSON.stringify(value)+'\n');
const request=(ticket,name)=>({live:true,work:{target:name,method:'GET',url:'https://api.example.com/'+name,
  body:[],headers:[],forced:false,capability:{session:0,generation:0,owner:0,ticket,kind:'OneShot'}}});
let requests=[];
const server=Bun.serve({port:0,hostname:'127.0.0.1',fetch:()=>new Response()});
emit({port:server.port,authored:true});
for await(const line of createInterface({input:process.stdin})){
  const record=JSON.parse(line);
  if(record.launch){
    const {launch}=record,refused=launch.locale==='xx';
    keep('launches',launch);
    emit(refused?{error:'Error: the browser refused locale "xx"',setting:'Locale'}:{configured:true});
  }
  else if(record==='close'){server.stop(true);emit({at,result:{Ok:'closed'}});process.stdin.destroy();break;}
  else if(record.press)process.exit(1);
  else if(record.next_request)emit({request:requests.shift()??null});
  else if(record.answer_request){keep('replies',record.answer_request);emit({answered:true});}
  else if(record.open){
    requests=[request(1,'meals'),request(2,'news')];
    emit({at,result:{Ok:{opened:{Ok:record.open}}}});
  }
  else emit({at,result:{Ok:{texts:['new']}}});
}
"#;

const APP: &str = r#"component App:
  state draft = "new" persist
  state panel = "open" persist
  view:
    column:
      text draft testId="draft"
      text panel testId="panel"
"#;

struct Ran {
    rows: Vec<Value>,
    findings: Vec<exact_diag::Diagnostic>,
    launches: Vec<Value>,
    replies: Vec<Value>,
    publications: usize,
}

fn run(app: &str, manifest: Value, suite: &str) -> Ran {
    run_files(app, manifest, &[("app.test.contract", suite)])
}

fn run_files(app: &str, manifest: Value, suites: &[(&str, &str)]) -> Ran {
    let targets: Vec<_> = suites.iter().map(|(name, _)| *name).collect();
    run_targets(app, manifest, suites, &targets)
}

/// Runs `targets` in an app that also has `files`.
fn run_targets(app: &str, manifest: Value, files: &[(&str, &str)], targets: &[&str]) -> Ran {
    run_with(HELPER, app, manifest, files, targets)
}

fn run_with(
    script: &str,
    app: &str,
    manifest: Value,
    files: &[(&str, &str)],
    targets: &[&str],
) -> Ran {
    let scratch = tempfile::tempdir().unwrap();
    let root = scratch.path().join("app");
    std::fs::create_dir(&root).unwrap();
    let helper = scratch.path().join("helper.mjs");
    for (path, text) in [
        (helper.clone(), script),
        (
            helper.with_file_name("requests.mjs"),
            include_str!("../../requests.mjs"),
        ),
        (
            helper.with_file_name("work.mjs"),
            include_str!("../../work.mjs"),
        ),
        (root.join("app.contract"), app),
        (root.join("app.json"), &manifest.to_string()),
    ] {
        std::fs::write(path, text).unwrap();
    }
    for (name, text) in files {
        let path = root.join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    }
    let mut targets = targets.iter().map(|name| name.to_string());
    let publications = std::cell::Cell::new(0);
    let publish = |app: &Path, _: &Path| -> Result<Box<dyn Browser>, Unpublished> {
        let work = scratch.path().join("work");
        std::fs::create_dir(&work).map_err(|e| format!("a second publication: {e}"))?;
        publications.set(publications.get() + 1);
        let cancel = Some(Arc::default());
        let web = Web::start_with(app, &work, "web", &helper, cancel)?;
        Ok(Box::new(web))
    };
    let request = exact_op::Request {
        verb: "test",
        host: Some("web"),
        target: targets.next(),
        more: targets.collect(),
        flags: Default::default(),
        args: [("target", None)].into(),
        argv: Vec::new(),
        cwd: root,
    };
    let out = exact_session::cli::web_test(&request, &publish);
    let kept = |file| {
        let read = std::fs::read_to_string(scratch.path().join(file)).unwrap_or_default();
        read.lines()
            .map(|line| serde_json::from_str(line).unwrap())
            .collect()
    };
    Ran {
        rows: out.result["tests"].as_array().expect("test rows").clone(),
        findings: out.findings,
        launches: kept("launches"),
        replies: kept("replies"),
        publications: publications.get(),
    }
}

fn manifest() -> Value {
    json!({"name":"Test","app":{"id":"example.test","name":"Test"},
        "web_settings":{"version":1,"slots":{"panel":{"scope":"window"}}}})
}

fn unknown(row: &Value) -> &str {
    row["unknown"].as_str().unwrap_or_else(|| panic!("{row}"))
}

#[test]
fn the_files_of_one_app_share_a_publication() {
    let shows = |text| format!("test \"shows {text}\":\n  expect text \"draft\" == \"{text}\"\n");
    let ran = run_files(
        APP,
        manifest(),
        &[
            ("a.test.contract", &shows("new")),
            (
                "broken.test.contract",
                "test \"broken\":\n  expect text ==\n",
            ),
            ("b.test.contract", &shows("old")),
        ],
    );
    assert_eq!(
        (ran.publications, ran.launches.len()),
        (1, 2),
        "{:?}",
        ran.rows
    );
    let files: Vec<_> = ran.rows.iter().map(|row| &row["file"]).collect();
    assert_eq!(files, ["a.test.contract", "b.test.contract"]);
    assert_eq!(ran.rows[0]["failures"], json!([]));
    assert_eq!(ran.rows[1]["failures"].as_array().unwrap().len(), 1);
    // The stand-in may have to be stopped, which is a finding of the last case.
    let own = |f: &&exact_diag::Diagnostic| f.id != "verify.incomplete";
    let places = (ran.findings.iter().filter(own)).map(|f| f.range.as_ref().unwrap());
    let places: Vec<_> = places.map(|r| (r.file.as_str(), r.line)).collect();
    assert_eq!(
        places,
        [("broken.test.contract", 2), ("b.test.contract", 2)],
        "{:?}",
        ran.findings
    );
}

#[test]
fn a_file_publishes_once_and_a_lost_browser_costs_one_case() {
    let ran = run(
        APP,
        manifest(),
        r#"test "first":
  expect text "draft" == "new"
test "lost":
  tap "draft"
test "third":
  expect text "draft" == "new"
test "language":
  size 300x300
  locale "xx"
test "last":
  expect text "draft" == "old"
"#,
    );
    assert_eq!(ran.publications, 1);
    assert_eq!(ran.launches.len(), 5, "{:?}", ran.rows);
    let [first, lost, third, language, last] = &ran.rows[..] else {
        panic!("{:?}", ran.rows)
    };
    for row in [first, third] {
        assert!(
            row["unknown"].is_null() && row["failures"] == json!([]),
            "{row}"
        );
        assert!(row["checkpoint"].is_string(), "{row}");
    }
    assert!(
        unknown(lost).contains("app.test.contract:4:3: Browser press draft"),
        "{lost}"
    );
    let refusal = unknown(language);
    assert!(
        refusal.contains(":9:3: ") && refusal.ends_with(r#"refused locale "xx""#),
        "{refusal}"
    );
    assert_eq!(last["failures"].as_array().unwrap().len(), 1, "{last}");
}

#[test]
fn checks_go_on_after_a_mismatch_until_the_page_is_lost() {
    let ran = run(
        APP,
        manifest(),
        r#"test "drafts":
  expect text "draft" == "old"
  expect text "panel" == "shut"
  expect text "draft" == "new"
  tap "draft"
  expect text "draft" == "never read"
"#,
    );
    let [row] = &ran.rows[..] else {
        panic!("{:?}", ran.rows)
    };
    assert_eq!(
        row["failures"],
        json!([
            r#"expected text "draft" to be "old", got Some("new")"#,
            r#"expected text "panel" to be "shut", got Some("new")"#,
        ])
    );
    assert!(
        unknown(row).contains(":5:3: Browser press draft"),
        "a lost page ends the test: {row}"
    );
}

#[test]
fn a_checkpoint_names_the_viewport_and_the_reloads() {
    let steps = ["", "  resize 844x390\n", "  resize 390x844\n", "  reload\n"];
    let suite: String = (steps.iter().enumerate())
        .map(|(n, step)| format!("test \"{n}\":\n{step}  expect text \"draft\" == \"new\"\n"))
        .collect();
    let ran = run(
        APP,
        manifest(),
        &(suite.clone() + &suite.replace("test \"", "test \"again ")),
    );
    let points: Vec<_> = (ran.rows.iter())
        .map(|row| {
            row["checkpoint"]
                .as_str()
                .unwrap_or_else(|| panic!("{row}"))
        })
        .collect();
    let (first, again) = points.split_at(steps.len());
    assert_eq!(first, again);
    let distinct: std::collections::BTreeSet<_> = first.iter().collect();
    assert_eq!(distinct.len(), steps.len(), "{first:?}");
}

/// The page removes or replaces the node after the check has found it.
#[test]
fn a_name_belongs_to_a_node_that_the_page_still_shows() {
    let real = include_str!("../../helper.mjs").replace(
        "'../../tools/browser/launch.mjs'",
        &json!(contract::root::checkout().join("tools/browser/launch.mjs")).to_string(),
    );
    let lookup = "    const {result:{objectId}}=await call('Runtime.evaluate',{expression:`${surface}.node(${id})`});\n";
    assert_eq!(real.matches(lookup).count(), 1);
    let app = r#"component App:
  view:
    column:
      button "Save" testId="save"
"#;
    let manifest = json!({"name":"Name","app":{"id":"example.name","name":"Name"}});
    let suite = "test \"name\":\n  expect name \"save\" == \"Save\"\n";
    let remove = "document.querySelector('[data-testid=save]')?.remove()";
    let replace = "if(!self.moved){self.moved=true;const old=document.querySelector('[data-testid=save]');old.replaceWith(old.cloneNode(true));}";
    let failures = &|change: &str, before: bool| {
        let change = format!("    await evaluate({});\n", json!(change));
        let changed = match before {
            true => change + lookup,
            false => lookup.to_owned() + &change,
        };
        let script = real.replacen(lookup, &changed, 1);
        let files = [("app.test.contract", suite)];
        let ran = run_with(
            &script,
            app,
            manifest.clone(),
            &files,
            &["app.test.contract"],
        );
        let [row] = &ran.rows[..] else {
            panic!("{:?}", ran.rows)
        };
        assert!(row["unknown"].is_null(), "{row}");
        row["failures"].clone()
    };
    std::thread::scope(|scope| {
        for before in [true, false] {
            scope.spawn(move || {
                let gone = failures(remove, before);
                assert!(
                    gone[0]
                        .as_str()
                        .is_some_and(|why| why.contains("no node has test ID")),
                    "{gone}"
                );
            });
            scope.spawn(move || assert_eq!(failures(replace, before), json!([])));
        }
    });
}

/// The place and the words of each error, as the author's files have them.
fn errors(findings: &[exact_diag::Diagnostic]) -> Vec<(&str, usize, &str)> {
    let errors = findings.iter().filter(|f| f.id != "verify.incomplete");
    errors
        .map(|f| {
            let at = f.range.as_ref().unwrap_or_else(|| panic!("{f:?}"));
            (at.file.as_str(), at.line, f.message.as_str())
        })
        .collect()
}

const UNPUBLISHABLE: &str = r#"type Seen = { count: number }
component App:
  resource installed = exactActivities() as shape Seen
  view:
    column:
      text `${installed.count}` testId="draft"
      canvas surface=paint(1) width=40 height=40
"#;

const UNPROVIDED: &str = "`installed` reads `exactActivities`, which the web does not provide";
const UNDRAWN: &str =
    r#"surface "paint" has no drawer. Name its Rust type under "surfaces" in app.json."#;

#[test]
fn a_refused_web_build_reports_each_error_once_at_its_line() {
    let suite = "test \"one\":\n  expect text \"draft\" == \"new\"\n";
    let suites = [("a.test.contract", suite), ("b.test.contract", suite)];
    let manifest = json!({"name":"Test","app":{"id":"example.test","name":"Test"}});
    let ran = run_files(UNPUBLISHABLE, manifest.clone(), &suites);
    let refused = [
        ("app.contract", 3, UNPROVIDED),
        ("app.contract", 7, UNDRAWN),
    ];
    assert_eq!(errors(&ran.findings), refused);
    assert_eq!(ran.rows.len(), 2);
    for row in &ran.rows {
        assert!(
            unknown(row).ends_with("the web build refused the app, so no page opened"),
            "{row}"
        );
    }

    // `exact open web` has one message for all of it.
    let app = tempfile::tempdir().unwrap();
    std::fs::write(app.path().join("app.contract"), UNPUBLISHABLE).unwrap();
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let scratch = tempfile::tempdir().unwrap();
    let helper = installed_helper().unwrap();
    let Err(why) = Web::start(app.path(), scratch.path(), "web", &helper) else {
        panic!("the web build accepted the app")
    };
    for (_, line, message) in refused {
        let line = format!("/app.contract:{line}:");
        let mut lines = why.lines();
        assert!(
            lines.any(|l| l.contains(&line) && l.ends_with(message)),
            "{why}"
        );
    }
    assert!(!why.contains("Diagnostic {"), "{why}");
}

/// A component is built from a copy, whose import paths have another length.
#[test]
fn a_refused_component_is_reported_in_its_own_file() {
    let card = r#"use Plain from "../parts/plain.contract"
component Card:
  view:
    column:
      Plain()
      canvas surface=paint(1) width=40 height=40
test "card":
  expect text "draft" == "new"
"#;
    let plain = "component Plain:\n  view:\n    canvas surface=wash(1) width=40 height=40\n";
    let files = [
        ("cards/card.contract", card),
        ("parts/plain.contract", plain),
    ];
    let ran = run_targets(APP, manifest(), &files, &["cards/card.contract"]);
    let own = |name: &str| {
        let mut found = ran.findings.iter().filter_map(|f| f.range.as_ref());
        found.find(|at| at.file == name).cloned()
    };
    for (name, text) in files {
        let at = own(name).unwrap_or_else(|| panic!("{name}: {:?}", ran.findings));
        assert!(text[at.start..at.end].starts_with("canvas"), "{at:?}");
    }
}

/// The build of a component file checks each web file against the file it replaces, whose own
/// imports it does not load (LLP 1091).
#[test]
fn a_component_file_runs_on_the_files_the_web_selects() {
    let body = "  view:\n    column:\n";
    let card = format!(
        "use Panel from \"./panel.contract\" by platform\nuse Plain from \"./plain.contract\" by platform\ncomponent Card:\n{body}      text \"new\" testId=\"draft\"\n      Panel()\n      Plain()\ntest \"card\":\n  expect text \"draft\" == \"new\"\n"
    );
    let shared =
        format!("use Gone from \"./gone.contract\"\ncomponent Panel:\n{body}      Gone()\n");
    let web = format!(
        "use Inner from \"./inner.contract\" by platform\ncomponent Panel:\n{body}      Inner()\n"
    );
    let plain = format!("component Plain:\n{body}      text \"plain\"\n");
    let inner = format!("component Inner:\n{body}      text \"inner\"\n");
    let files = [
        ("card.contract", card.as_str()),
        ("plain.contract", &plain),
        ("panel.contract", &shared),
        ("panel.web.contract", &web),
        ("inner.contract", &inner),
        ("inner.web.contract", &inner),
    ];
    let ran = run_targets(APP, manifest(), &files, &["card.contract"]);
    let [row] = &ran.rows[..] else {
        panic!("{:?}", ran.rows)
    };
    assert!(
        row["unknown"].is_null() && row["failures"] == json!([]),
        "{row}"
    );
}

#[test]
fn each_request_gets_the_reply_of_its_own_case() {
    let ran = run(
        APP,
        manifest(),
        r#"test "both":
  answer fetch "https://api.example.com/meals" with 201 {"id":1}
  fail fetch "https://api.example.com/news" as timeout times 1
  expect fetch "https://api.example.com/" times == 2
test "one":
  answer fetch "https://api.example.com/meals" with 200 {}
  expect request GET "https://api.example.com/meals"
test "none":
  expect no requests
test "held":
  before data
  answer fetch "https://api.example.com/" with 200 {}
  fail fetch "https://api.example.com/news" times 1
  expect fetch "https://api.example.com/news" times == 1
test "lost":
  fail fetch "https://api.example.com/news" times 1
  expect fetch "https://api.example.com/news" times == 1
test "undeclared":
  expect no requests
  fail call "pay" as unavailable times 1
"#,
    );
    let replies: Vec<_> = (ran.replies.iter())
        .map(|r| (&r["ticket"], &r["reply"]))
        .collect();
    // The case that starts with `before data` has no step that delivers its replies.
    let [(one, meals), (two, news), (three, _), (four, lost)] = &replies[..] else {
        panic!("{replies:?}")
    };
    assert_eq!([*one, *two, *three, *four], [1, 2, 1, 2]);
    assert_eq!(meals["Response"]["status"], 201, "{meals}");
    assert_eq!(news["Failed"]["kind"], "Timeout", "{news}");
    assert_eq!(lost["Failed"]["kind"], "Network", "{lost}");
    let failures: Vec<_> = (ran.rows.iter())
        .map(|row| row["failures"].as_array().unwrap().len())
        .collect();
    assert_eq!(failures, [0, 2, 1, 0, 0, 1], "{:?}", ran.rows);
    let undeclared = ran.rows[5]["failures"][0].as_str().unwrap();
    assert!(undeclared.starts_with(r#"fail call names undeclared app source "pay""#));
    let missing = ran.rows[1]["failures"][0].as_str().unwrap();
    assert!(missing.contains("No reply for GET https://api.example.com/news"));
}

#[test]
fn each_case_hands_its_own_launch_settings_to_the_browser() {
    // The JSON text has two quotes around the value.
    let (panel, draft) = ("p".repeat(16_382), "d".repeat(65_534));
    let suite = format!(
        r#"test "all":
  size 390x844
  prefer prefers-color-scheme dark
  prefer prefers-reduced-motion reduce
  prefer pointer coarse
  epoch "2026-03-08T06:59:59Z"
  time-zone "America/New_York"
  locale "fr-FR"
  stored draft "saved"
  stored panel "closed"
  before data
test "none":
  expect text "draft" == "new"
test "a pen":
  prefer pointer pen
test "limits":
  stored draft "{draft}"
  stored panel "{panel}"
test "long setting":
  stored panel "{panel}p"
test "long state":
  stored draft "{draft}d"
"#
    );
    let ran = run(APP, manifest(), &suite);
    let draft_key = "exact:persist:v1:example.test:draft";
    let panel_key = "exact:settings:example.test:1:panel";
    assert_eq!(ran.launches.len(), 3, "{:?}", ran.rows);
    assert_eq!(
        ran.launches[0],
        json!({
            "size": {"width":390,"height":844},
            "media": [
                {"name":"prefers-color-scheme","value":"dark"},
                {"name":"prefers-reduced-motion","value":"reduce"},
            ],
            "touch": true,
            "epoch": 1_772_953_199_000_i64, "zone": "America/New_York", "locale": "fr-FR",
            "stored": [[draft_key, false, "\"saved\""], [panel_key, true, "\"closed\""]],
            "calls": true,
        })
    );
    assert_eq!(ran.launches[1], json!({"media":[],"stored":[]}));
    assert_eq!(
        ran.launches[2]["stored"][0][2].as_str().unwrap().len(),
        65_536
    );
    assert_eq!(
        ran.launches[2]["stored"][1][2].as_str().unwrap().len(),
        16_384
    );
    for (row, reason) in [
        (2, "unsupported test preference `prefer pointer pen`"),
        (4, "16,384 bytes"),
        (5, "65,536 UTF-16 code units"),
    ] {
        let why = ran.rows[row]["failures"][0].as_str().unwrap();
        assert!(why.contains(reason), "{why}");
    }
}

#[test]
fn a_stored_line_on_an_account_setting_is_refused_before_the_browser_starts() {
    let app = r#"type Account = { state: string }
component App:
  resource account = exactAccount() as shape Account
  state draft = "new" persist
  view:
    column:
      text draft testId="draft"
      text account.state
"#;
    let mut manifest = manifest();
    manifest.as_object_mut().unwrap().remove("web_settings");
    let auth: Value =
        serde_json::from_str(include_str!("../../../../web/tests/auth-cookie/app.json")).unwrap();
    manifest["auth"] = auth["auth"].clone();
    let suite =
        "test \"stored\":\n  stored draft \"saved\"\n  expect text \"draft\" == \"saved\"\n";
    let ran = run(app, manifest, suite);
    let why = unknown(&ran.rows[0]);
    assert!(
        why.contains(":2:3: `stored draft`") && why.contains("signed-in account"),
        "{why}"
    );
    assert_eq!(ran.launches, [] as [Value; 0]);
}

/// The real helper serves a test publication without a browser until its first launch.
#[test]
fn a_missing_file_answers_404() {
    use std::io::Read;
    let app = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| std::fs::write(app.path().join(name), text).unwrap();
    write(
        "app.contract",
        "component App:\n  view:\n    text t(\"hi\")\n",
    );
    write(
        "app.json",
        r#"{"name":"Test","app":{"id":"example.test","name":"Test"}}"#,
    );
    std::fs::create_dir(app.path().join("strings")).unwrap();
    write("strings/en.json", r#"{"hi":"Hello"}"#);
    write("strings/fr.json", r#"{"hi":"Bonjour"}"#);
    let scratch = tempfile::tempdir().unwrap();
    let helper = installed_helper().unwrap();
    let cancel = Some(Arc::default());
    let mut web = Web::start_with(app.path(), scratch.path(), "web", &helper, cancel).unwrap();
    let resources: Value =
        serde_json::from_slice(&std::fs::read(web.dir.join("resources.json")).unwrap()).unwrap();
    assert!(resources["browser"].is_null(), "{resources}");
    let status = |path: &str| {
        let port = resources["port"].as_u64().unwrap() as u16;
        let mut stream = std::net::TcpStream::connect(("127.0.0.1", port)).unwrap();
        write!(stream, "GET {path} HTTP/1.0\r\n\r\n").unwrap();
        let mut reply = String::new();
        stream.read_to_string(&mut reply).unwrap();
        reply.split(' ').nth(1).unwrap().to_owned()
    };
    let paths = [
        "/exact-texts/fr.json",
        "/exact-texts/de.json",
        "/drawers/none.wasm",
    ];
    assert_eq!(paths.map(status), ["200", "404", "404"]);
    let closed = web.send(Record::Close).result;
    assert!(matches!(closed, Ok(Answered::Closed)), "{closed:?}");
}
