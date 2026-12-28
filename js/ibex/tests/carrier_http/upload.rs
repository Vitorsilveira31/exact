//! `exactBodyFrom`: the checks before the first request, the bytes each hop sends and the
//! progress an actor reads.
use super::*;
use exact_grants::AppFilePart;
use exact_js_api::ExecutionMode;
use exact_js_ibex::capsec_carriers::ExactHttpCarrier;
use exact_js_ibex::upload::{self, Progress, RequestBody, Upload};
use exact_js_ibex::{CapSecSession, IbexActorRuntime};
use std::os::unix::fs::FileExt;
use std::path::PathBuf;
use std::time::Duration;

pub(super) const ORIGIN: &str = "net.fetch https://api.example.test";
const FILES: &str = "fs.read app:/tmp";
const URL: &str = "https://api.example.test/part";

/// One app file on disk, and a server that answers each hop from a script.
struct Files {
    dir: PathBuf,
    opened: Mutex<Vec<String>>,
    resolved: Mutex<usize>,
    sent: Mutex<Vec<(String, Vec<u8>)>>,
    /// What an actor would read as each hop starts.
    progress: Mutex<Vec<Option<(u64, u64)>>>,
    upload: Mutex<Option<Arc<Progress>>>,
    script: Mutex<Vec<(u16, &'static str)>>,
    takes: Duration,
}

/// 0, 1, 2, … so that every position tells which byte it is.
fn bytes(range: std::ops::Range<usize>) -> Vec<u8> {
    range.map(|i| (i % 251) as u8).collect()
}

impl Files {
    fn new(name: &str) -> Self {
        let dir = std::env::temp_dir().join(format!("exact-upload-{}-{name}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("clip"), bytes(0..1000)).unwrap();
        Self {
            dir,
            opened: Default::default(),
            resolved: Default::default(),
            sent: Default::default(),
            progress: Default::default(),
            upload: Default::default(),
            script: Default::default(),
            takes: Duration::ZERO,
        }
    }

    fn answering(self, script: &[(u16, &'static str)]) -> Self {
        *self.script.lock().unwrap() = script.to_vec();
        self
    }

    fn sent(&self) -> Vec<(String, Vec<u8>)> {
        std::mem::take(&mut self.sent.lock().unwrap())
    }
}

impl Drop for Files {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.dir);
    }
}

impl HttpTransport for Files {
    fn resolve_ips(&self, _: &str) -> Result<Vec<IpAddr>, String> {
        *self.resolved.lock().unwrap() += 1;
        // The app replaces the file between the call and the first byte.
        let next = self.dir.join("next");
        std::fs::write(&next, vec![255; 1000]).unwrap();
        std::fs::rename(next, self.dir.join("clip")).unwrap();
        Ok(vec![IpAddr::V4(Ipv4Addr::new(93, 184, 216, 34))])
    }

    fn file_bodies(&self) -> Result<upload::Read, &'static str> {
        Ok(upload::read)
    }

    fn open_file(&self, path: &str) -> Result<upload::AppFile, String> {
        self.opened.lock().unwrap().push(path.to_owned());
        let file = std::fs::File::open(self.dir.join("clip")).map_err(|e| e.to_string())?;
        upload::whole(file)
    }

    fn send_hop(
        &self,
        req: &HttpRequest,
        _: IpAddr,
        _: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn std::io::Read>>, CarrierError> {
        std::thread::sleep(self.takes);
        if let Some(upload) = &*self.upload.lock().unwrap() {
            self.progress.lock().unwrap().push(upload.read());
        }
        let mut body = req.body.clone();
        if let Some(part) = &req.file {
            assert!(body.is_empty());
            body.resize(part.len as usize, 0);
            part.file.read_exact_at(&mut body, part.start).unwrap();
            part.progress.record(part.len);
        }
        let sent = (format!("{} {}", req.method.as_str(), req.url), body);
        self.sent.lock().unwrap().push(sent);
        let mut script = self.script.lock().unwrap();
        let (status, location) = match script.len() {
            0 => (200, ""),
            _ => script.remove(0),
        };
        Ok(HttpResponse {
            status,
            headers: vec![("location".into(), location.into())],
            body: Box::new(std::io::Cursor::new(b"hello".to_vec())),
        })
    }
}

pub(super) fn session(grants: &[&str], max_request_bytes: Option<u64>) -> CapSecSession {
    use exact_grants::policy::{AppGrantPolicy, CarrierBudgetSpec};
    let mut policy = AppGrantPolicy::empty();
    policy.app = exact_grants::GrantSet::parse(&grants.join("\n")).unwrap();
    policy.limits.insert(
        "net.fetch".into(),
        CarrierBudgetSpec {
            max_request_bytes,
            ..Default::default()
        },
    );
    CapSecSession::new(Arc::new(policy.resolve(&Default::default()).unwrap()))
}

fn send(
    session: CapSecSession,
    files: &Arc<Files>,
    url: &str,
    (start, end): (u64, Option<u64>),
) -> Result<u16, CarrierError> {
    let path = "app:/tmp/clip".into();
    let part = Upload::new(AppFilePart { path, start, end })?;
    *files.upload.lock().unwrap() = Some(part.progress.clone());
    ExactHttpCarrier::new(session, files.clone())
        .fetch("app", url, "PUT", vec![], RequestBody::File(part), 1 << 20)
        .map(|reply| reply.status)
}

#[test]
fn a_part_that_may_not_go_out_makes_no_request() {
    let files = Arc::new(Files::new("refused"));
    let whole = (0, None);
    let denied =
        |grants: &[&str], url| match send(session(grants, None), &files, url, whole).unwrap_err() {
            CarrierError::Denied(denial) => denial.cap,
            other => panic!("{other:?}"),
        };
    // Without the file's grant the host is not even asked for it.
    assert!(denied(&[ORIGIN], URL).starts_with("fs.read"));
    assert!(denied(&[ORIGIN, "fs.read app:/data"], URL).starts_with("fs.read"));
    assert!(files.opened.lock().unwrap().is_empty());
    assert!(denied(&[ORIGIN, FILES], "https://other.example.test/").starts_with("net.fetch"));

    let both = || session(&[ORIGIN, FILES], None);
    for range in [(0, Some(1001)), (1001, None)] {
        let Err(CarrierError::Transport(why)) = send(both(), &files, URL, range) else {
            panic!("a range past the end went out");
        };
        assert!(why.contains("1000 bytes") && why.contains("1001"), "{why}");
    }
    let Err(CarrierError::InvalidInput(why)) = send(both(), &files, URL, (9, Some(8))) else {
        panic!("a range that ends before it starts went out");
    };
    assert!(why.contains("start 9 is after end 8"), "{why}");
    assert_eq!(*files.resolved.lock().unwrap(), 0);
    assert!(files.sent().is_empty());
}

/// The transport replaces the file under its name before every hop. The bytes are still those
/// of the file the call opened, on each hop from the first byte of the part.
#[test]
fn every_hop_sends_the_part_of_the_opened_file() {
    let part = bytes(100..350);
    let hop = |method: &str, path: &str, body: &[u8]| {
        (
            format!("{method} https://api.example.test{path}"),
            body.to_vec(),
        )
    };
    let run = |name, script: &[(u16, &'static str)], range| {
        let files = Arc::new(Files::new(name).answering(script));
        let status = send(session(&[ORIGIN, FILES], None), &files, URL, range).unwrap();
        let started = files.progress.lock().unwrap().clone();
        (status, files.sent(), started)
    };
    let inner = (100, Some(350));
    assert_eq!(
        run("kept", &[(307, "/a"), (308, "/b"), (503, "")], inner),
        (
            503,
            vec![
                hop("PUT", "/part", &part),
                hop("PUT", "/a", &part),
                hop("PUT", "/b", &part)
            ],
            vec![Some((0, 250)); 3]
        )
    );
    // A redirect that changes the method drops the body.
    let (_, sent, started) = run("dropped", &[(303, "/seen")], inner);
    assert_eq!(sent, [hop("PUT", "/part", &part), hop("GET", "/seen", &[])]);
    assert_eq!(started, [Some((0, 250)), None]);
    assert_eq!(
        run("open-end", &[], (990, None)).1,
        [hop("PUT", "/part", &bytes(990..1000))]
    );
    assert_eq!(
        run("empty", &[], (1000, None)).1,
        [hop("PUT", "/part", &[])]
    );
}

#[test]
fn a_part_counts_against_the_request_budget_but_not_the_heap() {
    let files = Arc::new(Files::new("budget"));
    let session = session(&[ORIGIN, FILES], Some(700));
    let part = Upload::new(AppFilePart::whole("app:/tmp/clip")).unwrap();
    let body = RequestBody::File(part);
    let refused = ExactHttpCarrier::new(session.clone(), files.clone())
        .fetch("app", URL, "PUT", vec![], body, 10)
        .unwrap_err();
    assert!(matches!(refused, CarrierError::Denied(_)), "{refused:?}");
    assert_eq!(send(session, &files, URL, (0, Some(700))), Ok(200));
}

const SOURCE: &str = r#"import { fetch } from "exact:http";
const url = "https://api.example.test/part";
let reads = 0;
const once = { path: "app:/tmp/clip", get start() { reads += 1; return 10; }, end: 20 };
const calls = {
    range: () => fetch(url, { method: "PUT", exactBodyFrom: once }).status + "/" + reads,
    path: () => fetch(url, { method: "PUT", exactBodyFrom: "app:/tmp/clip" }).status,
    fraction: () => fetch(url, { method: "PUT", exactBodyFrom: { path: "app:/tmp/clip", start: 1.5 } }),
    negative: () => fetch(url, { method: "PUT", exactBodyFrom: { path: "app:/tmp/clip", end: -1 } }),
    huge: () => fetch(url, { method: "PUT", exactBodyFrom: { path: "app:/tmp/clip", end: 2 ** 53 } }),
    text: () => fetch(url, { method: "PUT", exactBodyFrom: { path: "app:/tmp/clip", start: "7" } }),
    nowhere: () => fetch(url, { method: "PUT", exactBodyFrom: { start: 1 } }),
    outside: () => fetch(url, { method: "PUT", exactBodyFrom: "/etc/hosts" }),
    both: () => fetch(url, { method: "PUT", exactBodyFrom: "app:/tmp/clip", body: "" }),
    get: () => fetch(url, { exactBodyFrom: "app:/tmp/clip" }),
    bytes: () => fetch(url, { method: "PUT", body: "x" }).status,
};
function send(name) {
    try { return "" + calls[name](); } catch (e) { return e.name + ": " + e.message; }
}
export { send };"#;

pub(super) fn module(source: &str, grants: &[&str]) -> Vec<u8> {
    let range = source.rfind("export {").unwrap()..source.len();
    let names = source[range.clone()]
        .trim_start_matches("export { ")
        .trim_end_matches(" };")
        .split(", ")
        .map(|name| (name.to_owned(), name.to_owned()))
        .collect::<Vec<_>>();
    let input = exact_js_ibex_compile::BundleInput::admit(source, range.clone(), &names)
        .unwrap()
        .with_http();
    let lines: Vec<String> = grants.iter().map(|g| g.to_string()).collect();
    exact_js_ibex_compile::compile_bundle("app.bundle.mjs", &input, Some(range))
        .unwrap()
        .with_fetch_grants(&lines)
        .bytes
}

fn app(transport: &Arc<impl HttpTransport + 'static>, config: EngineConfig) -> IbexAppCarrier {
    app_of(module(SOURCE, &[ORIGIN, FILES]), transport, config)
}

/// An app whose action sends `sent` through the export `send`.
pub(super) fn app_of(
    bytecode: Vec<u8>,
    transport: &Arc<impl HttpTransport + 'static>,
    config: EngineConfig,
) -> IbexAppCarrier {
    let mut b = PlanBuilder::new(0, 0);
    let text = b.primitive(TypeKind::String);
    b.source("send", &[text], text);
    let maybe = b.option(text);
    let none = b.constant(&Value::Option(None));
    let slot = b.slot("sent", maybe, none);
    let target = b.mutation("sent", slot, text);
    let (source, name) = (b.str("send"), b.str("range"));
    let mut asm = Asm::new();
    asm.op(exact_plan::Opcode::Str, &[exact_plan::asm::Arg::Str(name)])
        .send(target, source, 1);
    let code = b.code(asm);
    b.action("go", &[], &[], code);
    IbexAppCarrier::from_plan(b.finish().unwrap(), bytecode, config)
        .unwrap()
        .with_http_transport(transport.clone())
        .unwrap()
}

#[test]
fn a_host_without_a_file_sender_says_what_to_do() {
    let transport = Arc::new(Recorded::default());
    let mut app = app(&transport, EngineConfig::default());
    let refused = call(&mut app, "sent", "send", vec![Value::str("path")]);
    assert!(refused.contains("Send bytes in `body`"), "{refused}");
    assert!(transport.requests.lock().unwrap().is_empty());
}

#[test]
fn a_call_reads_its_part_once_and_names_a_wrong_value() {
    let files = Arc::new(Files::new("options"));
    let mut app = app(&files, EngineConfig::default());
    let mut send = |name: &str| call(&mut app, "sent", "send", vec![Value::str(name)]);
    assert_eq!(send("range"), "200/1");
    assert_eq!(files.sent()[0].1, bytes(10..20));
    assert_eq!(send("path"), "200");
    assert_eq!(files.sent()[0].1.len(), 1000);
    for (name, why) in [
        ("fraction", "start must be a whole number of bytes, not 1.5"),
        ("negative", "end must be a whole number of bytes, not -1"),
        ("huge", "not 9007199254740992"),
        ("text", "start must be a whole number of bytes, not 7"),
        ("nowhere", "an app:/ path or { path, start, end }"),
        ("outside", "must be an app:/ path"),
        ("both", "one body"),
        ("get", "GET or HEAD"),
    ] {
        let refused = send(name);
        assert!(
            refused.starts_with("TypeError: ") && refused.contains(why),
            "{name}: {refused}"
        );
    }
    assert!(files.sent().is_empty());
}

/// The call's time limit stops code that never ends. A body on a slow network is not that.
#[test]
fn a_slow_upload_does_not_use_up_the_calls_time() {
    let mut files = Files::new("deadline");
    files.takes = Duration::from_millis(600);
    let files = Arc::new(files);
    let config = EngineConfig {
        runaway_timeout_ms: 300,
        ..Default::default()
    };
    let mut app = app(&files, config);
    let mut send = |name: &str| call(&mut app, "sent", "send", vec![Value::str(name)]);
    assert_eq!(send("path"), "200");
    assert_eq!(send("bytes"), "200");
}

#[test]
fn an_actor_reads_how_much_of_the_part_has_gone_out() {
    let mut plan = PlanBuilder::new(0, 0);
    let text = plan.primitive(TypeKind::String);
    plan.source("send", &[text], text);
    plan.source("progress", &[text], text);
    plan.source("open", &[text], text);
    let source = r#"import { fetch, uploadProgress } from "exact:http";
function open(path) { return send(path, true); }
async function send(path, stream) {
    const exactBodyFrom = { path, start: 100, end: 350 };
    try {
        const response = await fetch("https://api.example.test/part", { method: "PUT", exactBodyFrom }, stream);
        return "" + response.status;
    }
    catch (e) { return e.message; }
}
function progress() {
    const p = uploadProgress();
    return p ? p.loaded + "/" + p.total + Object.isFrozen(p) : "none";
}
export { send, progress, open };"#;
    let files = Arc::new(Files::new("progress"));
    let code = module(source, &[ORIGIN, FILES]);
    let mut app = IbexAppCarrier::from_plan(plan.finish().unwrap(), code, Default::default())
        .unwrap()
        .with_http_transport(files.clone())
        .unwrap();
    let mode = ExecutionMode::StatefulActor;
    let mut actor = IbexActorRuntime::new(Default::default(), 0, mode, []).unwrap();
    actor.enable_http();
    let start = |actor: &mut IbexActorRuntime, source: &str| {
        let args = Value::list(vec![Value::str("app:/tmp/clip")]).to_bytes();
        actor
            .start_local_call(&actor.instance(), &app, source, &args)
            .unwrap();
        actor.take_replies().pop().map(|(_, reply)| match reply {
            Reply::Called(Ok(bytes)) => Value::from_bytes(&bytes)
                .unwrap()
                .as_str()
                .unwrap()
                .to_owned(),
            other => panic!("{other:?}"),
        })
    };
    let none = Some("none".to_owned());
    assert_eq!(start(&mut actor, "progress"), none);
    assert_eq!(start(&mut actor, "send"), None);
    assert_eq!(start(&mut actor, "send"), None);
    // The host has not opened a file yet.
    assert_eq!(start(&mut actor, "progress"), none);
    let first = actor.take_fetch().unwrap().send(files.clone());
    assert_eq!(start(&mut actor, "progress"), Some("250/250true".into()));
    let second = actor.take_fetch().unwrap().send(files.clone());
    assert_eq!(start(&mut actor, "progress"), Some("500/500true".into()));
    actor.complete_fetch(first);
    assert_eq!(actor.take_replies().len(), 1);
    assert_eq!(start(&mut actor, "progress"), Some("250/250true".into()));
    actor.complete_fetch(second);
    assert_eq!(actor.take_replies().len(), 1);
    assert_eq!(start(&mut actor, "progress"), none);
    assert_eq!(files.sent()[0].1, bytes(100..350));
    assert_eq!(start(&mut actor, "open"), None);
    let request = actor.take_fetch().unwrap();
    let (tx, rx) = std::sync::mpsc::channel();
    let worker = std::thread::spawn(move || {
        request.dispatch(files, Arc::default(), |reply| tx.send(reply).unwrap())
    });
    actor.complete_fetch(rx.recv_timeout(Duration::from_secs(10)).unwrap());
    let replies = actor.take_replies();
    assert_eq!(replies.len(), 1);
    assert_eq!(
        replies[0].1,
        Reply::Called(Ok(Value::str("200").to_bytes()))
    );
    assert_eq!(start(&mut actor, "progress"), none);
    actor.retire();
    worker.join().unwrap();
    // Outside the actor the module still loads, and an ordinary read may not send.
    let path = vec![Value::str("app:/tmp/clip")];
    let refused = call(&mut app, "read", "send", path);
    assert_eq!(refused, "capability denied");
}
