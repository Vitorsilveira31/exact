//! Requests `app.ts` makes in an opened session, which `exact answer` answers.
use super::script_http_tests::{APP, HTTP, SCRIPT};
use super::*;
use exact_op::{Arg, Outcome, Request};
use serde_json::Value as Json;

/// An app opened as `exact open /` does. Each method is one command.
struct Opened {
    app: Dir,
    session: PathBuf,
}

impl Drop for Opened {
    fn drop(&mut self) {
        let _ = crate::close(&self.session);
    }
}

impl Opened {
    fn new() -> Self {
        Self::of(APP)
    }

    fn of(app: &str) -> Self {
        let grants = "net.fetch https://api.example.test";
        Self::with(
            HTTP,
            &[
                ("app.contract", app),
                ("app.ts", SCRIPT),
                ("grants.txt", grants),
                ("reply", "ok"),
            ],
        )
    }

    fn with(build: crate::cli::AppBuilder, files: &[(&str, &str)]) -> Self {
        let app = Dir::fresh().unwrap();
        for (name, text) in files {
            let path = app.0.join(name);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, text).unwrap();
        }
        let session = crate::default_dir(&app.0).unwrap();
        let carriers = crate::AppCarriers::with_builder(crate::built_carrier(), build);
        crate::start_app_verifying(&session, &app.0, Default::default(), carriers, None).unwrap();
        let opened = Self { app, session };
        opened.command(crate::cli::open, "/", &[]);
        opened
    }

    fn command(
        &self,
        verb: fn(&Request) -> Outcome,
        target: &str,
        args: &[(&'static str, Arg)],
    ) -> Json {
        let mut request = request(&self.app.0, target);
        request.flags = [("live", false), ("handle", false)].into();
        let declared: [&'static str; 5] = ["body", "status", "failed", "target", "action"];
        request.args = declared.map(|name| (name, None)).into();
        (request.args).extend(args.iter().map(|(k, v)| (*k, Some(v.clone()))));
        let outcome = verb(&request);
        assert!(
            outcome.findings.is_empty(),
            "{target}: {:?}",
            outcome.findings
        );
        outcome.result
    }

    /// The requests that a press releases.
    fn press(&self, id: &str) -> Vec<String> {
        released(&self.command(crate::cli::press, id, &[]))
    }

    /// The requests that a reply releases.
    fn answer(&self, ticket: u64, args: &[(&'static str, Arg)]) -> Vec<String> {
        released(&self.command(crate::cli::answer, &ticket.to_string(), args))
    }

    fn reply(&self, ticket: u64) -> Vec<String> {
        self.answer(ticket, &[("body", Arg::Path(self.app.0.join("reply")))])
    }

    /// The outstanding requests, and how each call stands.
    fn requests(&self) -> (Vec<String>, Vec<String>) {
        let listed = self.command(crate::cli::requests, "", &[]);
        let calls = listed["calls"].as_array().unwrap().iter();
        let calls = calls.map(|call| call["settled"].as_str().unwrap().to_owned());
        (lines(&listed["outstanding"]), calls.collect())
    }

    fn checkpoint(&self) -> String {
        let listed = self.command(crate::cli::requests, "", &[]);
        listed["checkpoint"].as_str().unwrap().to_owned()
    }
}

fn released(result: &Json) -> Vec<String> {
    lines(&result["released"])
}

fn lines(requests: &Json) -> Vec<String> {
    let requests = requests.as_array().unwrap().iter();
    let line = |r: &Json| {
        let word = |name: &str| {
            r[name]
                .as_str()
                .unwrap()
                .replace("https://api.example.test", "")
        };
        format!(
            "{} {} {} {}",
            r["ticket"],
            word("method"),
            word("url"),
            word("body")
        )
    };
    requests.map(|r| line(r).trim_end().to_owned()).collect()
}

const OUTSTANDING: &str = "outstanding";

/// Open `app` with a source whose URL the Contract declares.
fn with_stock(app: &str) -> Opened {
    let source = "source stock() -> string:\n  url \"https://api.example.test/stock\"\n\n";
    Opened::of(&format!("{source}{app}"))
}

#[test]
fn an_opened_session_answers_the_requests_of_a_script() {
    let app = Opened::new();
    assert_eq!(app.press("post"), [r#"1 POST /item {"title":"Tea"}"#]);
    let status = Arg::Integer(503);
    let body = Arg::Path(app.app.0.join("reply"));
    assert!(app
        .answer(1, &[("body", body), ("status", status)])
        .is_empty());
    let (open, calls) = app.requests();
    assert!(
        open.is_empty() && calls[0].contains("status 503"),
        "{calls:?}"
    );

    let started = std::time::Instant::now();
    assert_eq!(app.press("two"), ["2 GET /item/1"]);
    let held = started.elapsed() >= crate::serve::HOLD;
    assert!(!held, "a press does not wait for the reply");
    assert_eq!(
        app.press("panel"),
        [""; 0],
        "the request was reported before"
    );
    assert_eq!(app.reply(2), ["2 GET /item/2"]);
    let (open, calls) = app.requests();
    assert_eq!(
        (&open[..], &calls[1..]),
        (
            &["2 GET /item/2".to_owned()][..],
            &[OUTSTANDING.to_owned()][..]
        )
    );
    assert!(app.reply(2).is_empty());
    assert_eq!(app.requests().1[1], "answered");

    assert_eq!(app.press("wrapped"), ["3 GET /item/1"]);
    assert!(app
        .answer(3, &[("failed", Arg::String("lost".into()))])
        .is_empty());
    assert!(
        app.requests().1[2].contains("offline"),
        "the function catches the lost connection"
    );

    assert!(app.press("outside").is_empty());
    let (open, calls) = app.requests();
    assert!(
        open.is_empty() && calls[3].contains("capability denied"),
        "{calls:?}"
    );
}

#[test]
fn a_call_waits_for_the_opened_request_before_it() {
    let app = Opened::new();
    app.press("panel");
    assert_eq!(app.press("text"), ["1 GET /item"]);
    assert!(app.press("save").is_empty());
    assert_eq!(
        app.requests(),
        (vec!["1 GET /item".into()], vec![OUTSTANDING.into(); 2])
    );
    assert_eq!(app.reply(1), ["2 GET /item"]);
    // A newer send cancels the older one, whose function has not started yet.
    assert!(app.press("text").is_empty());
    assert!(app.press("two").is_empty());
    assert_eq!(app.reply(2), ["4 GET /item/1"]);
    // It also ends a function that waits for its reply.
    assert_eq!(app.press("text"), ["5 GET /item"]);
    let (open, calls) = app.requests();
    assert_eq!(open, ["5 GET /item"]);
    let (answered, cancelled) = ("answered", "cancelled");
    assert_eq!(
        calls,
        [answered, answered, cancelled, cancelled, OUTSTANDING]
    );
}

#[test]
fn a_reply_reaches_only_the_request_of_its_ticket() {
    let main = "component App:\n";
    let stocked = "  resource stocked = stock() as shape string else empty()\n";
    let app = with_stock(&APP.replacen(main, &format!("{main}{stocked}"), 1));
    assert_eq!(app.press("text"), ["2 GET /item"]);
    assert_eq!(app.requests().0, ["1 GET /stock", "2 GET /item"]);
    assert!(app.reply(1).is_empty());
    assert_eq!(app.requests().0, ["2 GET /item"]);
    assert!(app.reply(2).is_empty());
    assert_eq!(app.requests(), (vec![], vec!["answered".into()]));
}

#[test]
fn a_reopened_session_starts_the_functions_that_waited_again() {
    let panel = "component Panel(done: action):\n";
    let stocked = "  resource stocked = stock() as shape string else empty()\n";
    let app = with_stock(&APP.replacen(panel, &format!("{panel}{stocked}"), 1));
    let reopen = |to: &str| {
        app.command(crate::cli::reopen, to, &[]);
        app.requests().0
    };
    let first = ["1 GET /item/1"];
    let start = app.checkpoint();
    assert_eq!(app.press("two"), first);
    let waiting = app.checkpoint();
    assert_eq!(app.reply(1), ["1 GET /item/2"]);
    assert_eq!(reopen(&waiting), first, "while it waits for a later reply");
    app.press("text");
    assert_eq!(reopen(&waiting), first, "after a newer send cancelled it");
    app.reply(1);
    app.reply(1);
    let answered = app.checkpoint();
    assert_eq!(reopen(&waiting), first, "after its answer");
    app.reply(1);
    app.reply(1);
    assert_eq!(reopen(&answered), [""; 0]);
    assert_eq!(app.requests(), (vec![], vec!["answered".into()]));

    app.press("text");
    assert_eq!(reopen(&start), [""; 0]);
    assert_eq!(app.requests(), (vec![], vec![]));
    // This request takes the ticket of the call that the checkpoint does not have.
    app.press("panel");
    assert_eq!(app.requests().0, ["1 GET /stock"]);
    assert!(app.reply(1).is_empty());
    assert_eq!(app.requests(), (vec![], vec![]));
}

#[test]
fn a_module_call_of_a_script_fails_with_what_the_session_lacks() {
    let manifest =
        r#"{"app":{"id":"dev.exact.read","name":"Read"},"packages":["local/item-code"]}"#;
    let app = "component App:\n  resource code = load() as shape string\n  view:\n    text code\n";
    // After its import, what the TypeScript build makes of an awaited call.
    let call = r#"import { normalize } from "local/item-code";
    export function load() {
      __exact_turn_host("local/item-code#normalize", "{}");
      throw new Error(__exact_turn_host("poll", ""));
    }"#;
    let build = crate::cli::AppBuilder {
        typescript: |input| {
            let source = std::fs::read_to_string(input.app.join("app.ts")).unwrap();
            let (_, body) = source.split_once('\n').unwrap();
            let module = exact_js_ibex_compile::compile_module("app.ts", body);
            module.map(|m| m.bytes).map_err(|e| e.to_string())
        },
        rust: |_, _| Ok(None),
        web: |_| false,
    };
    let app = Opened::with(
        build,
        &[
            (
                "modules/item-code/module.contract",
                "module:\n  async normalize() -> string\n",
            ),
            ("app.json", manifest),
            ("app.contract", app),
            ("app.ts", call),
        ],
    );
    let (_, calls) = app.requests();
    assert!(
        calls[0].contains("no host whose `local/item-code` can answer `normalize`"),
        "{calls:?}"
    );
}

#[test]
fn an_opened_app_builds_its_answers_once() {
    let app = "component App:\n  resource code = load() as shape string\n  view:\n    text code\n";
    let build = crate::cli::AppBuilder {
        typescript: |_| Err("no app.ts".into()),
        rust: |app, _| {
            let built = app.join("built");
            let before = std::fs::read_to_string(&built).unwrap_or_default();
            std::fs::write(built, before + "x").unwrap();
            let answer = exact_plan::Value::str("Tea").to_bytes();
            let args = exact_plan::Value::list(vec![]).to_bytes();
            Ok(Some([(("load".into(), args), answer)].into()))
        },
        web: |_| false,
    };
    let app = Opened::with(build, &[("app.contract", app)]);
    assert_eq!(app.requests(), (vec![], vec!["answered".into()]));
    let built = std::fs::read_to_string(app.app.0.join("built")).unwrap();
    assert_eq!(built, "x");
}

#[test]
fn a_session_that_does_not_start_says_why_in_full() {
    let started = |out: &str| crate::cli::started(out.as_bytes());
    assert_eq!(started("ready\n"), Ok(()));
    let why = "refused: app.ts:\napp.ts(1,2) no name\napp.ts(3,4) no type";
    assert_eq!(started(&format!("{why}\n")), Err(why.into()));
}
