use super::super::{tests::LIMIT, *};
use super::{Mail, Mailbox};
use exact_module_schema::local;
use std::fs;

const MODULE: &str = "type Reading = { name: string, count: number }\n\
    module:\n  async read(name: string) -> Reading\n";
const APP: &str = r#"component App:
  mutation shown as shape string
  action go:
    send shown = label("meter")
  view:
    column:
      button "Read" press=go testId="go"
      text match shown { case some(t) => t, case none => "nothing" } testId="shown"
"#;
/// Only app.ts names the module.
const IMPORT: &str = r#"import { read } from "local/meter";
export async function label(word: string): Promise<string> { return (await read({ name: word })).name; }
"#;
/// What the build makes of such an app.ts, with a call that no declaration allows.
const BUNDLE: &str = r#"
const pending = new Map();
function invoke(op, name) {
    return new Promise((resolve, reject) => {
        pending.set(__exact_turn_host(op, JSON.stringify({ name })), [resolve, reject]);
    });
}
export async function label(word) {
    if (word === "plain") return "no module";
    if (word === "erase") await invoke("local/meter#erase", word);
    try {
        const first = await invoke("local/meter#read", word);
        if (word === "twice") await invoke("local/meter#read", "again");
        return typeof first === "string" ? first : first.name + " " + (first.count + 1);
    } catch (e) { return "caught " + e.message; }
}
export function __exactLocalPump() {
    const text = __exact_turn_host("poll", "");
    if (!text) return false;
    const [, id, kind, body] = /^(\d+):(.)(.*)$/.exec(text);
    const [resolve, reject] = pending.get(id);
    kind === "+" ? resolve(JSON.parse(body)) : reject(new Error(body));
    return true;
}
"#;

/// Says what it runs. "held" waits for the test.
struct Meter(mpsc::Sender<String>, mpsc::Receiver<()>);

impl Service for Meter {
    fn invoke(&mut self, ctx: &Context, _: &str, args: &Fields) -> Result<Json, String> {
        let name = args["name"].as_str().unwrap();
        self.0.send(name.into()).unwrap();
        match name {
            "held" => {
                self.1.recv_timeout(LIMIT).unwrap();
                self.0.send(format!("ended {}", ctx.cancelled())).unwrap();
            }
            "broken" => return Err("no reading".into()),
            "wrong" => return Ok(true.into()),
            _ => {}
        }
        Ok(serde_json::json!({ "name": name, "count": 2 }))
    }
}

struct Driver {
    plan: Plan,
    services: Services,
    entered: mpsc::Receiver<String>,
    release: mpsc::Sender<()>,
    mail: Arc<Mailbox>,
    ready: mpsc::Receiver<()>,
}

impl Driver {
    fn new() -> Self {
        Self::with(MODULE, |_| {})
    }

    fn with(module: &str, change: impl FnOnce(&mut ModuleSchema)) -> Self {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        fs::create_dir_all(root.join("modules/meter/linux")).unwrap();
        for (file, text) in [
            ("modules/meter/linux/lib.rs", "// boundary double"),
            ("modules/meter/module.contract", module),
            (
                "app.json",
                r#"{"app":{"id":"test.meter","name":"Meter"},"packages":["local/meter"]}"#,
            ),
            ("app.contract", APP),
            ("app.ts", IMPORT),
        ] {
            fs::write(root.join(file), text).unwrap();
        }
        let plan = contract::compile_path(&root.join("app.contract")).unwrap();
        let mut schema = local::load(root, "local/meter", Target::Linux).unwrap();
        change(&mut schema);
        let (entered, events) = mpsc::channel();
        let (release, held) = mpsc::channel();
        let package = Package {
            schema,
            open: Box::new(move || Box::new(Meter(entered, held))),
        };
        let grants = SessionGrants::default();
        let mut services =
            Services::start(&plan, vec![package], grants, None, Target::Linux).unwrap();
        let module = exact_js_ibex_compile::compile_module("app.ts", BUNDLE).unwrap();
        services.run_script(&plan, module.bytes).unwrap();
        let mail = Arc::new(Mailbox::default());
        let (notify, ready) = mpsc::channel();
        mail.wake_with(Box::new(move || {
            let _ = notify.send(());
        }));
        Self {
            plan,
            services,
            entered: events,
            release,
            mail,
            ready,
        }
    }

    fn call(&mut self, key: u64, word: &str, activated: bool) {
        let mut answer = Answer::to(key, self.mail.clone());
        answer.activated = activated;
        self.services.call("label", &[Value::str(word)], answer);
    }

    fn reply(&self) -> (u64, Result<String, String>) {
        self.ready.recv_timeout(LIMIT).unwrap();
        let [Mail::Called(key, reply)]: [Mail; 1] =
            self.mail.take(true).try_into().ok().expect("one reply")
        else {
            panic!("expected a reply of app.ts")
        };
        let text = |bytes: Vec<u8>| {
            let value = Value::from_bytes(&bytes).unwrap();
            value.as_str().expect("a string").to_owned()
        };
        (key, reply.map(text).map_err(|e| e.message))
    }

    fn asked(&mut self, word: &str) -> Result<String, String> {
        self.call(1, word, false);
        self.reply().1
    }
}

#[test]
fn seeded_app_ts_gets_a_typed_result_an_error_and_no_undeclared_operation() {
    let mut d = Driver::new();
    assert_eq!(d.asked("echo").unwrap(), "echo 3");
    assert_eq!(d.asked("broken").unwrap(), "caught no reading");
    let wrong = d.asked("wrong").unwrap();
    assert!(wrong.contains("module reply refused"), "{wrong}");
    let undeclared = d.asked("erase").unwrap_err();
    assert!(undeclared.contains("undeclared operation"), "{undeclared}");
    let entered: Vec<_> = d.entered.try_iter().collect();
    assert_eq!(entered, ["echo", "broken", "wrong"]);
}

#[test]
fn seeded_the_screen_shows_what_app_ts_read_from_a_module() {
    let d = Driver::new();
    let mut host = crate::Host::boot(d.plan, "/", d.services, (), (480, 360)).unwrap();
    let (wake, ready) = mpsc::channel();
    host.wake_with(Box::new(move || {
        let _ = wake.send(());
    }));
    host.frame().unwrap();
    host.press(host.find("go").unwrap()).unwrap();
    ready.recv_timeout(LIMIT).unwrap();
    host.settle().unwrap();
    host.frame().unwrap();
    assert_eq!(host.text("shown").as_deref(), Some("meter 3"));
}

#[test]
fn seeded_a_waiting_call_holds_no_other_and_ends_with_its_cancellation() {
    let mut d = Driver::new();
    d.call(1, "held", false);
    assert_eq!(d.entered.recv_timeout(LIMIT).unwrap(), "held");
    d.call(2, "plain", false);
    assert_eq!(d.reply(), (2, Ok("no module".into())));
    d.services.cancel(1);
    // Answered after the cancellation, so the package hears of it before it goes on.
    d.call(3, "plain", false);
    assert_eq!(d.reply(), (3, Ok("no module".into())));
    d.release.send(()).unwrap();
    assert_eq!(d.entered.recv_timeout(LIMIT).unwrap(), "ended true");
    assert_eq!(d.asked("echo").unwrap(), "echo 3");
    let shared = d.services.gate.shared.clone();
    assert_eq!(shared.lock().unwrap().door.pending_call_count(), 0);

    d.call(4, "held", false);
    assert_eq!(d.entered.recv_timeout(LIMIT).unwrap(), "echo");
    assert_eq!(d.entered.recv_timeout(LIMIT).unwrap(), "held");
    drop(d.services);
    d.release.send(()).unwrap();
    assert_eq!(d.entered.recv_timeout(LIMIT).unwrap(), "ended true");
    assert!(d.mail.take(true).is_empty());
}

#[test]
fn seeded_app_ts_passes_the_checks_that_contract_does() {
    let module = "module:\n  async read(name: string) -> string\n";
    let presents = |schema: &mut ModuleSchema| {
        let op = &mut schema.operations[0];
        op.affinity = ExecutionAffinity::Main;
        op.requires_foreground = true;
        op.requires_user_activation = true;
    };
    let mut denied = Driver::with(&module.replace("string\n", "bool\n"), |schema| {
        presents(schema);
        let name = "clipboard.write".into();
        let grant = exact_module_schema::GrantSpec::Capability { name };
        schema.slices[0].grants.push(grant);
    });
    let refused = denied.asked("a").unwrap();
    assert!(refused.contains("GrantDenied"), "{refused}");

    let mut d = Driver::with(module, presents);
    let (tx, rx) = mpsc::channel();
    let connect = move |notice| tx.send(notice).is_ok();
    d.services.connect(Box::new(connect));
    let refused = d.asked("a").unwrap();
    assert!(refused.contains("UserActivationRequired"), "{refused}");
    d.call(1, "a", true);
    assert!(d.reply().1.unwrap().contains("ForegroundRequired"));
    d.services.foreground.set(true);
    // The press is spent once the function has waited.
    d.call(1, "twice", true);
    let Notice::Open(editor) = rx.recv_timeout(LIMIT).unwrap() else {
        panic!("expected an editor")
    };
    assert_eq!(editor.arguments["name"], "twice");
    editor.finish(Ok("edited".into()));
    assert!(d.reply().1.unwrap().contains("UserActivationRequired"));
    assert!(rx.try_recv().is_err());

    // The window dismisses its editor when nothing can send it a notice any more.
    d.call(1, "a", true);
    let Notice::Open(editor) = rx.recv_timeout(LIMIT).unwrap() else {
        panic!("expected an editor")
    };
    drop(d.services);
    let ended = rx.recv_timeout(LIMIT).err();
    assert_eq!(ended, Some(mpsc::RecvTimeoutError::Disconnected));
    assert!(!editor.live());
}
