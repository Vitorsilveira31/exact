//! `exactBodyTo`: which replies replace the file, and what leaves it as it was.
use super::upload::{app_of, module, session, ORIGIN};
use super::*;
use exact_js_api::ExecutionMode;
use exact_js_ibex::capsec_carriers::ExactHttpCarrier;
use exact_js_ibex::download::{self, Download, StagedFile, Written};
use exact_js_ibex::{CapSecSession, IbexActorRuntime};
use std::io::Read;

const FILES: &str = "fs.write app:/tmp";
const URL: &str = "https://api.example.test/clip";

/// What each hop answers: the status, where it redirects to and the body.
type Answer = (u16, &'static str, fn() -> Box<dyn Read>);

/// The app file `app:/tmp/clip`, which holds `old`, and a server.
struct Files {
    clip: Arc<Mutex<Vec<u8>>>,
    staged: Mutex<usize>,
    asked: Mutex<usize>,
    answers: Mutex<Vec<Answer>>,
}

struct Staged(Vec<u8>, Arc<Mutex<Vec<u8>>>);

impl StagedFile for Staged {
    fn write(&mut self, bytes: &[u8]) -> Result<(), String> {
        self.0.extend_from_slice(bytes);
        Ok(())
    }
    fn publish(self: Box<Self>) -> Result<(), String> {
        *self.1.lock().unwrap() = self.0;
        Ok(())
    }
}

impl Files {
    fn answering(answers: &[Answer]) -> Arc<Self> {
        Arc::new(Self {
            clip: Arc::new(Mutex::new(b"old".to_vec())),
            staged: Default::default(),
            asked: Default::default(),
            answers: Mutex::new(answers.to_vec()),
        })
    }

    fn clip(&self) -> Vec<u8> {
        self.clip.lock().unwrap().clone()
    }

    fn counts(&self) -> (usize, usize) {
        (*self.staged.lock().unwrap(), *self.asked.lock().unwrap())
    }
}

impl HttpTransport for Files {
    fn resolve_ips(&self, _: &str) -> Result<Vec<IpAddr>, String> {
        Ok(vec![IpAddr::V4(Ipv4Addr::new(93, 184, 216, 34))])
    }
    fn file_replies(&self) -> Result<download::Read, &'static str> {
        Ok(download::read)
    }
    fn stage_file(&self, path: &str) -> Result<Box<dyn StagedFile>, String> {
        assert_eq!(path, "app:/tmp/clip");
        *self.staged.lock().unwrap() += 1;
        Ok(Box::new(Staged(Vec::new(), self.clip.clone())))
    }
    fn send_hop(
        &self,
        _: &HttpRequest,
        _: IpAddr,
        _: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn Read>>, CarrierError> {
        *self.asked.lock().unwrap() += 1;
        let (status, location, body) = self.answers.lock().unwrap().remove(0);
        Ok(HttpResponse {
            status,
            headers: vec![("location".into(), location.into())],
            body: body(),
        })
    }
}

fn hello() -> Box<dyn Read> {
    Box::new(&b"hello"[..])
}

/// More than the headroom of [`fetch`].
fn large() -> Box<dyn Read> {
    Box::new(std::io::repeat(7).take(3 << 20))
}

/// A connection that ends early.
fn cut() -> Box<dyn Read> {
    struct Lost;
    impl Read for Lost {
        fn read(&mut self, _: &mut [u8]) -> std::io::Result<usize> {
            Err(std::io::Error::other("connection lost"))
        }
    }
    Box::new((&b"hel"[..]).chain(Lost))
}

type Fetched = Result<(HttpResponse, Option<Written>), CarrierError>;

fn fetch(session: &CapSecSession, files: &Arc<Files>) -> Fetched {
    let to = Some(Download::new("app:/tmp/clip")?);
    ExactHttpCarrier::new(session.clone(), files.clone()).fetch_to(
        "app",
        URL,
        "GET",
        vec![],
        Vec::new().into(),
        1 << 20,
        to,
    )
}

#[test]
fn only_a_whole_2xx_reply_replaces_the_file() {
    let run = |answers: &[Answer]| {
        let files = Files::answering(answers);
        let reply = fetch(&session(&[ORIGIN, FILES], None), &files);
        (reply, files.clip())
    };
    // The redirect has a body too, and it is not the file's.
    let (reply, clip) = run(&[(302, "/moved", hello), (200, "", large)]);
    let (reply, written) = reply.unwrap();
    assert_eq!((reply.status, reply.body.len()), (200, 0));
    let (path, bytes) = ("app:/tmp/clip".to_owned(), 3 << 20);
    assert_eq!(written, Some(Written { path, bytes }));
    assert!(clip == vec![7; 3 << 20], "the body arrived changed");

    for status in [199, 300, 304, 404, 503] {
        let (reply, clip) = run(&[(status, "", hello)]);
        let (reply, written) = reply.unwrap();
        assert_eq!((reply.status, &reply.body[..]), (status, &b"hello"[..]));
        assert_eq!((written, &clip[..]), (None, &b"old"[..]));
    }
    let (reply, clip) = run(&[(200, "", cut)]);
    let lost = CarrierError::Transport("connection lost".into());
    assert_eq!((reply.unwrap_err(), &clip[..]), (lost, &b"old"[..]));
}

#[test]
fn a_file_the_app_may_not_write_makes_no_request() {
    let denied = |grants: &[&str], counts| {
        let files = Files::answering(&[]);
        let Err(CarrierError::Denied(denial)) = fetch(&session(grants, None), &files) else {
            panic!("{grants:?} was enough");
        };
        assert_eq!((files.counts(), files.clip()), (counts, b"old".to_vec()));
        denial.cap
    };
    assert_eq!(denied(&[ORIGIN], (0, 0)), "fs.write");
    assert_eq!(denied(&[ORIGIN, "fs.write app:/data"], (0, 0)), "fs.write");
    assert_eq!(denied(&[ORIGIN, "fs.read app:/tmp"], (0, 0)), "fs.write");
    assert_eq!(denied(&[FILES], (1, 0)), "net.fetch");
}

#[test]
fn the_written_bytes_count_against_both_budgets() {
    use exact_grants::policy::{AppGrantPolicy, CarrierBudgetSpec};
    for (family, most, whole) in [
        ("fs.write", 5, true),
        ("fs.write", 4, false),
        ("net.fetch", 4, false),
    ] {
        let mut policy = AppGrantPolicy::empty();
        policy.app = exact_grants::GrantSet::parse(&[ORIGIN, FILES].join("\n")).unwrap();
        let mut spec = CarrierBudgetSpec::default();
        match family {
            "fs.write" => spec.max_request_bytes = Some(most),
            // The head counts too: the status and `location`.
            _ => spec.max_response_bytes = Some(most + 11),
        }
        policy.limits.insert(family.into(), spec);
        let session = CapSecSession::new(Arc::new(policy.resolve(&Default::default()).unwrap()));
        let files = Files::answering(&[(200, "", hello)]);
        let reply = fetch(&session, &files);
        if whole {
            assert_eq!((reply.is_ok(), files.clip()), (true, b"hello".to_vec()));
        } else {
            let Err(CarrierError::Denied(denial)) = reply else {
                panic!("{family} has no limit")
            };
            assert_eq!((&denial.cap[..], files.clip()), (family, b"old".to_vec()));
        }
    }
}

const SOURCE: &str = r#"import { fetch } from "exact:http";
const url = "https://api.example.test/clip";
const calls = {
    save: { exactBodyTo: "app:/tmp/clip" },
    post: { method: "POST", body: "x", exactBodyTo: "app:/tmp/clip" },
    head: { method: "HEAD", exactBodyTo: "app:/tmp/clip" },
    outside: { exactBodyTo: "/etc/hosts" },
    above: { exactBodyTo: "app:/tmp/../clip" },
    record: { exactBodyTo: { path: "app:/tmp/clip" } },
};
function send(name) {
    try {
        const r = fetch(url, calls[name]);
        const to = r.exactBodyTo;
        const file = to ? [to.path, to.bytes, Object.isFrozen(to)].join(" ") : "exactBodyTo" in r;
        return [r.status, r.body.byteLength, r.setCookies.length, Object.isFrozen(r), file].join(" ");
    } catch (e) { return e.name + ": " + e.message; }
}
export { send };"#;

#[test]
fn a_call_names_its_file_and_learns_its_size() {
    let files = Files::answering(&[(200, "", hello), (404, "", hello), (201, "", hello)]);
    let code = module(SOURCE, &[ORIGIN, FILES]);
    let mut app = app_of(code, &files, EngineConfig::default());
    let mut send = |name: &str| call(&mut app, "sent", "send", vec![Value::str(name)]);
    assert_eq!(send("save"), "200 0 0 true app:/tmp/clip 5 true");
    assert_eq!(send("save"), "404 5 0 true false");
    assert_eq!(send("post"), "201 0 0 true app:/tmp/clip 5 true");
    let before = files.counts();
    for (name, why) in [
        ("head", "exactBodyTo: a HEAD reply has no body to write"),
        ("outside", "exactBodyTo must be an app:/ path"),
        ("above", "exactBodyTo: an app:/ path has no . or .. segment"),
        ("record", "exactBodyTo must be an app:/ path"),
    ] {
        assert_eq!(send(name), format!("TypeError: {why}"));
    }
    assert_eq!(files.counts(), before);
}

#[test]
fn a_host_that_writes_no_file_says_what_to_do() {
    let why =
        "TypeError: exactBodyTo: this host cannot write a reply to an app file. Read `body` here";
    let transport = Arc::new(Recorded::default());
    let code = module(SOURCE, &[ORIGIN, FILES]);
    let mut app = app_of(code, &transport, EngineConfig::default());
    let name = vec![Value::str("save")];
    assert_eq!(call(&mut app, "sent", "send", name), why);
    assert!(transport.requests.lock().unwrap().is_empty());
    let (mut actor, start) = actor_of(app);
    start(&mut actor, "save");
    assert_eq!(said(&mut actor), why);
    assert!(actor.take_fetch().is_none());
}

/// An actor whose source `send` awaits the call that its argument names.
fn actor_of(app: IbexAppCarrier) -> (IbexActorRuntime, impl Fn(&mut IbexActorRuntime, &str)) {
    let mode = ExecutionMode::StatefulActor;
    let mut actor = IbexActorRuntime::new(Default::default(), 0, mode, []).unwrap();
    actor.enable_http();
    let start = move |actor: &mut IbexActorRuntime, name: &str| {
        let args = Value::list(vec![Value::str(name)]).to_bytes();
        (actor.start_local_call(&actor.instance(), &app, "send", &args)).unwrap();
    };
    (actor, start)
}

fn said(actor: &mut IbexActorRuntime) -> String {
    let (_, Reply::Called(Ok(said))) = actor.take_replies().remove(0) else {
        panic!("the actor did not answer")
    };
    Value::from_bytes(&said).unwrap().as_str().unwrap().into()
}

#[test]
fn an_actor_saves_a_reply_while_it_answers_others() {
    let files = Files::answering(&[(200, "", large), (404, "", hello), (200, "", cut)]);
    let source = SOURCE
        .replace("function send", "async function send")
        .replace("= fetch(", "= await fetch(");
    let code = module(&source, &[ORIGIN, FILES]);
    let (mut actor, start) = actor_of(app_of(code, &files, EngineConfig::default()));
    let mut save = || {
        start(&mut actor, "save");
        let sent = actor.take_fetch().unwrap().send(files.clone());
        assert!(actor.take_replies().is_empty());
        actor.complete_fetch(sent);
        said(&mut actor)
    };
    assert_eq!(save(), "200 0 0 true app:/tmp/clip 3145728 true");
    assert_eq!(save(), "404 5 0 true false");
    assert_eq!(save(), "TypeError: connection lost");
    assert!(files.clip() == vec![7; 3 << 20]);
}
