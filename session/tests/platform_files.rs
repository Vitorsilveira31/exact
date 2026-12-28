//! Inspection and live style edits read the file a `by platform` import selects for the
//! host that is asked (LLP 1091).
mod support;

use exact_engine_api::{Site, Source};
use exact_op::{Arg, Request};
use exact_session::{authored::Sources, cli, edit::locate_record, Hosts};
use exact_session_host::{
    revision, revision_of, About, Answer, Answered, Applied, Diagnostic, Host, Record, Revisions,
    SiteRead, StagedStyle, StyleAccepted,
};
use serde_json::Value;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use support::Scratch;

const APP: &str = "use Sections from \"./sections.contract\" by platform\ncomponent App\n  view\n    column\n      Sections()\n";
const SHARED: &str =
    "component Sections\n  view\n    column\n      text \"All\" testId=\"picker\" padding=4\n";
const IOS: &str = "component Sections\n  view\n    column\n      text \"Hint\"\n      text \"All\" testId=\"picker\" padding=9\n      text \"More\" testId=\"ios-only\"\n";

/// Answers from the app compiled for `target`, as that target's own host does.
struct Page {
    app: PathBuf,
    target: &'static str,
    about: About,
}

impl Page {
    fn site(&self, id: &str) -> (String, Site) {
        let entry = self.app.join("app.contract");
        let compiled = contract::CompileSession::new()
            .compile_path_ported_for_target(&entry, self.target)
            .unwrap();
        let contract::PortCompiled::Ordinary(plan, map) = compiled else {
            panic!("expected an ordinary plan");
        };
        let bytes = plan.encode();
        let table = map.development_table(&bytes, &self.app).unwrap();
        let table = contract::SourceMap::read_development_table(&table, &bytes).unwrap();
        let wanted = format!("testId=\"{id}\"");
        let (_, at) = table
            .node_locations()
            .find(|(_, at)| {
                let text = std::fs::read_to_string(self.app.join(&at.path)).unwrap();
                let made = &text[at.range[0] as usize..at.range[1] as usize];
                made.starts_with("text") && made.contains(&wanted)
            })
            .unwrap_or_else(|| panic!("{id} is not on the {} page", self.target));
        let site = Site {
            declaration: None,
            source: Source {
                file: 0,
                start: at.range[0],
                end: at.range[1],
            },
            tokens: vec![],
            contract_revision: table.contract_revision().map(str::to_owned),
            instance: None,
            header: None,
            presenter: None,
        };
        (at.path.clone(), site)
    }
}

impl Host for Page {
    fn about(&self) -> &About {
        &self.about
    }

    fn send(&mut self, record: Record) -> Answer {
        let answered = match record {
            Record::Open(url) => Answered::Opened(Ok(url)),
            Record::Url => Answered::Url("/".into()),
            Record::Requests => Answered::Requests(vec![]),
            Record::Revisions => Answered::Revisions,
            Record::Cancelled => Answered::Cancelled(vec![]),
            Record::Close => Answered::Closed,
            Record::Inspect(id) => {
                let (file, site) = self.site(&id);
                Answered::Inspected { file, site }
            }
            Record::PublishedSite(SiteRead::Id(id)) => {
                let (file, site) = self.site(&id);
                let sources = Sources::read(&self.app, Some(self.target)).unwrap();
                Answered::PublishedSite {
                    file,
                    site,
                    source_revision: sources.revision().into(),
                    geometry: None,
                }
            }
            Record::MountedAt {
                source_revision, ..
            } => {
                let sources = Sources::read(&self.app, Some(self.target)).unwrap();
                assert_eq!(source_revision, sources.revision());
                Answered::Mounted(vec![])
            }
            Record::SetToken { .. } => Answered::TokenSet(Applied::Kept),
            other => panic!("the test asks nothing else: {other:?}"),
        };
        Answer {
            at: Revisions::default(),
            result: Ok(answered),
        }
    }
}

impl StagedStyle for Page {
    fn staged_style(
        &mut self,
        record: Record,
        source_digest: &str,
        commit: Box<dyn FnOnce() -> Result<(), String> + '_>,
    ) -> Result<StyleAccepted, (Revisions, Box<Diagnostic>)> {
        let target = Some(self.target);
        let edit = locate_record(&self.app, &record, None, &[], None, target, target)
            .unwrap_or_else(|refusal| panic!("{}", refusal.message()));
        assert_eq!(source_digest, revision_of(&[], edit.before.as_bytes()));
        commit().unwrap();
        Ok(StyleAccepted {
            at: Revisions::default(),
            applied: Applied::Replayed,
            url: "/".into(),
            work: vec![],
        })
    }
}

fn hosts() -> Hosts {
    ["ios", "web"]
        .into_iter()
        .fold(Hosts::default(), |hosts, target| {
            hosts.carrier_with_staged_style(
                target,
                Arc::new(move |app, _| {
                    let about = About {
                        host: target.into(),
                        design: revision(app)?,
                        platform: Some(target.into()),
                        refuses: vec![],
                    };
                    let app = app.to_owned();
                    Ok(Box::new(Page { app, target, about }) as Box<dyn StagedStyle>)
                }),
            )
        })
}

fn exact(app: &Path, words: &[&str]) -> Value {
    let answer = support::exact(app, words).unwrap();
    assert_eq!(answer["verdict"], "pass", "{words:?}: {answer}");
    answer
}

/// The command line names no second page of a host, so a test asks for `web#detail` directly.
fn request(verb: &'static str, host: &'static str, target: Option<&str>, app: &Path) -> Request {
    Request {
        verb,
        host: Some(host),
        target: target.map(str::to_owned),
        more: vec![],
        flags: [("handle", false), ("live", false)].into(),
        args: [("point", None), ("target", None)].into(),
        argv: vec![],
        cwd: app.canonicalize().unwrap(),
    }
}

#[test]
fn a_host_inspects_and_edits_the_file_its_target_selects() {
    let scratch = Scratch::new("platform-files");
    let app = &scratch.0;
    let write = |name: &str, text: &str| std::fs::write(app.join(name), text).unwrap();
    let read = |name: &str| std::fs::read_to_string(app.join(name)).unwrap();
    write("app.contract", APP);
    write("app.forma", "forma sections\n\ntheme\n  ink = #000000\n");
    write("sections.contract", SHARED);
    write("sections.ios.contract", IOS);
    let dir = exact_session::default_dir(app).unwrap();
    let source = app.clone();
    let started =
        exact_session::start_with(&dir, move || exact_session::core_engine(&source), hosts());
    assert!(matches!(started, Ok(exact_session::Started::New(_))));

    let inspected = |host: &str, id: &str| {
        let answer = exact(app, &["inspect", host, id]);
        let place = &answer["result"]["place"];
        let at = format!("{}:{}", place["file"].as_str().unwrap(), place["line"]);
        (at, answer)
    };
    for host in ["ios", "web"] {
        exact(app, &["open", host, "/"]);
    }
    // An element that only the iOS file declares, with the shared line that uses it.
    let (at, answer) = inspected("ios", "ios-only");
    assert_eq!(at, "sections.ios.contract:6");
    assert!(answer.to_string().contains("app.contract"), "{answer}");
    assert_eq!(inspected("ios", "picker").0, "sections.ios.contract:5");
    assert_eq!(inspected("web", "picker").0, "sections.contract:4");
    // The portable preview has no target.
    exact(app, &["open", "/"]);
    let preview = exact(app, &["inspect", "picker"]);
    assert_eq!(preview["result"]["place"]["file"], "sections.contract");

    let pad = |host, value| {
        let words = [
            "set-style",
            host,
            "picker",
            "--property",
            "padding",
            "--value",
            value,
        ];
        exact(app, &words);
    };
    pad("ios", "12");
    let ios = IOS.replace("padding=9", "padding=12");
    assert_eq!(
        (read("sections.contract"), read("sections.ios.contract")),
        (SHARED.into(), ios.clone())
    );
    pad("web", "7");
    let shared = SHARED.replace("padding=4", "padding=7");
    assert_eq!(
        (read("sections.contract"), read("sections.ios.contract")),
        (shared, ios)
    );

    // The web's own file replaces the shared one, whose imports are then not loaded.
    write("sections.web.contract", IOS);
    write(
        "sections.contract",
        &format!("use Gone from \"./gone.contract\"\n{SHARED}"),
    );
    assert_eq!(inspected("web", "picker").0, "sections.web.contract:5");
    let found = exact(app, &["lookup", "web", "sections.web.contract:6"]);
    assert_eq!(
        found["result"]["declaration"]["file"],
        "sections.web.contract"
    );
    // A second page of a host is asked as the first one is.
    cli::open(&request("open", "web#detail", Some("/"), app));
    let place = Some("sections.web.contract:6");
    let found = cli::lookup(&request("lookup", "web#detail", place, app));
    assert_eq!(
        found.result["declaration"]["file"], "sections.web.contract",
        "{:?}",
        found.findings
    );
    let mut point = request("select", "web#detail", None, app);
    point.args.insert("point", Some(Arg::String("1".into())));
    for (outcome, reason) in [
        (cli::select(&point), "two finite CSS pixel coordinates"),
        (
            cli::inspect(&request("inspect", "ios#2", None, app)),
            "give a test id on ios",
        ),
    ] {
        let found = format!("{:?}", outcome.findings);
        assert!(found.contains(reason), "{found}");
    }
    for (host, value) in [("ios", "#112233"), ("web", "#445566")] {
        exact(app, &["set-token", host, "ink", "--value", value]);
        assert!(read("app.forma").contains(value));
    }
    write("sections.contract", SHARED);

    std::fs::remove_file(app.join("sections.ios.contract")).unwrap();
    assert_eq!(inspected("ios", "picker").0, "sections.contract:4");
    exact(app, &["close"]);
}

/// The plan of a session without a host names the web, but reads the shared files.
#[test]
fn a_session_without_a_host_keeps_the_shared_file_through_edits() {
    let scratch = Scratch::new("hostless-edits");
    let app = &scratch.0;
    let write = |name: &str, text: &str| std::fs::write(app.join(name), text).unwrap();
    let page = "type Page = { platform: string }\n";
    let source = APP.replace(
        "  view\n    column\n",
        "  resource page = exactPage() as shape Page\n  view\n    column\n      text page.platform testId=\"page\" padding=4 color=\"ink\"\n      text formatShortcut(\"Mod+K\") testId=\"keys\"\n",
    );
    let (uses, component) = source.split_once('\n').unwrap();
    write("app.contract", &format!("{uses}\n{page}{component}"));
    write("app.forma", "forma sections\n\ntheme\n  ink = #000000\n");
    write(
        "app.json",
        r#"{"app":{"id":"example.edits","name":"Edits"},"web_routes":{"transition":"slide"}}"#,
    );
    write("sections.contract", SHARED);
    write("sections.web.contract", IOS);
    let dir = exact_session::default_dir(app).unwrap();
    let carrying = exact_session::built_carrier();
    let started = exact_session::start_app(&dir, app, Hosts::default(), carrying);
    assert!(matches!(started, Ok(exact_session::Started::New(_))));
    exact(app, &["open", "/"]);
    let shown = || exact(app, &["show"])["result"]["texts"].to_string();
    let opened = shown();
    assert!(opened.contains("Ctrl+K"), "{opened}");
    let token = |value| exact(app, &["set-token", "ink", "--value", value]);
    token("#112233");
    assert_eq!(shown(), opened);
    // A style edit replays the token edit before it.
    let style = ["set-style", "page", "--property", "padding"];
    exact(app, &[&style[..], &["--value", "6"]].concat());
    token("#445566");
    let place = exact(app, &["inspect", "picker"])["result"]["place"]["file"].clone();
    assert_eq!(place, "sections.contract");
    exact(app, &["close"]);
}
