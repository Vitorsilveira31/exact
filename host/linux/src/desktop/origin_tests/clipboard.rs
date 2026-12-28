//! The window of a collection copies and learns what the clipboard holds (LLP 1231.000 D29).
use super::*;
use crate::providers::{tests::clipboard_provider, Notice, Package, Presentation, Services};
use exact_module_schema::local::clipboard::{CHANGES, READ_TEXT, WRITE_HTML, WRITE_URL};
use exact_plan::Plan;
use serde_json::json;
use sha2::{Digest, Sha256};

/// `modules/packages/clipboard/tests/notes`, as its linked program runs it.
pub(in crate::desktop) struct Notes {
    pub input: Sender<Action>,
    pages: Pages,
    last: Option<Frame>,
    handle: Option<std::thread::JoinHandle<Result<(), String>>>,
    _root: tempfile::TempDir,
}

impl Notes {
    pub fn open(connect: impl FnOnce(&Plan, &mut Services)) -> Self {
        let app = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../../modules/packages/clipboard/tests/notes");
        Self::open_in(&app, None, connect)
    }

    /// Opens the app in the folder `app`, with the bytecode of its app.ts.
    fn open_in(
        app: &std::path::Path,
        module: Option<Vec<u8>>,
        connect: impl FnOnce(&Plan, &mut Services),
    ) -> Self {
        let source = app.join("app.contract");
        let contract::PortCompiled::Collection(compiled) =
            contract::compile_path_ported_for_target(&source, "linux").unwrap()
        else {
            panic!("expected a collection")
        };
        let plan = compiled.plan.plan();
        let linked = api::providers::Linked {
            collection: Some(compiled.envelope),
            module,
            ..Default::default()
        };
        let described = linked.describe(app, plan, false).unwrap();
        let bytes = api::encode(&described, plan).unwrap();
        let digest = Sha256::digest(&bytes).into();
        let (opened, plan) = api::providers::decode(&bytes, digest).unwrap();
        let Some(api::Payload::Providers(data)) = &opened.payload else {
            panic!("expected linked modules")
        };
        let envelope = data.envelope().unwrap().unwrap();
        let (schema, grants) = clipboard_provider(app, &plan);
        let package = Package::clipboard_reader(&schema).unwrap();
        let target = exact_module_schema::Target::Linux;
        let mut calls = Services::start(&plan, vec![package], grants, None, target).unwrap();
        #[cfg(feature = "script")]
        if let Some(module) = &data.module {
            calls.run_script(&plan, module.clone()).unwrap();
        }
        connect(&plan, &mut calls);
        let root = tempfile::tempdir().unwrap();
        let linked: script::Connect =
            Box::new(move |_, input| Ok(script::CollectionCalls::linked(calls, input)));
        let entry = LaunchUrl::default();
        let (input, pages, handle) = start(root.path(), opened, envelope, entry, Some(linked));
        Self {
            input,
            pages,
            last: None,
            handle: Some(handle),
            _root: root,
        }
    }

    /// Whether a frame that has arrived shows `text`.
    pub fn shows(&mut self, text: &str) -> bool {
        while let Ok(frame) = self.pages.try_recv() {
            let frame = frame.unwrap();
            self.input
                .send(Action::Presented(frame.receipt.id))
                .unwrap();
            self.last = Some(frame);
        }
        self.last
            .as_ref()
            .is_some_and(|f| target(f, text).is_some())
    }

    pub fn target(&self, text: &str) -> Target {
        target(self.last.as_ref().unwrap(), text).unwrap()
    }

    fn wait(&mut self, text: &str) -> Target {
        while !self
            .last
            .as_ref()
            .is_some_and(|f| target(f, text).is_some())
        {
            let frame = page(&mut self.pages);
            self.input
                .send(Action::Presented(frame.receipt.id))
                .unwrap();
            self.last = Some(frame);
        }
        self.target(text)
    }

    fn press(&mut self, button: &str) {
        let button = self.wait(button);
        self.input.send(Action::Press(button)).unwrap();
    }
}

impl Drop for Notes {
    fn drop(&mut self) {
        let _ = self.input.send(Action::End);
        let ended = self.handle.take().unwrap().join();
        if !std::thread::panicking() {
            ended.unwrap().unwrap();
        }
    }
}

/// What the window sends to the clipboard.
struct Sent(mpsc::Receiver<Notice>);

impl Sent {
    fn connect(calls: &mut Services) -> Self {
        let (tell, notices) = mpsc::channel();
        calls.connect(Box::new(move |notice| tell.send(notice).is_ok()));
        calls.foreground.set(true);
        Self(notices)
    }

    fn text(&self) -> String {
        let Notice::Write(_, text) = self.0.recv_timeout(LIMIT).unwrap() else {
            panic!("expected a text")
        };
        text
    }

    fn call(&self, operation: &str) -> Presentation {
        let Notice::Read(request) = self.0.recv_timeout(LIMIT).unwrap() else {
            panic!("expected {operation}")
        };
        assert_eq!(request.operation, operation);
        request
    }
}

#[test]
fn a_collection_copies_in_the_order_of_its_press_and_follows_the_kinds() {
    let mut sent = None;
    let mut notes = Notes::open(|_, calls| sent = Some(Sent::connect(calls)));
    let sent = sent.unwrap();
    let mut follows = sent.call(CHANGES);
    let page = follows.sender().unwrap();
    let kinds = |text, url, html| json!({"text": text, "url": url, "html": html, "image": false});
    let _ = page.send(kinds(false, false, false));
    notes.wait("nothing");

    // The engine hands over a `writeText` apart from the other calls.
    notes.press("Copy a message");
    assert_eq!(sent.text(), "replaced by the HTML");
    sent.call(WRITE_HTML)
        .finish(Ok(json!("<b>Tea</b> at four")));
    let _ = page.send(kinds(true, false, true));
    notes.wait("<b>Tea</b> at four");
    notes.wait("text html");

    notes.press("Copy a link");
    sent.call(WRITE_URL).finish(Ok(json!(null)));
    let _ = page.send(kinds(true, true, true));
    notes.wait("text url html");
}

#[test]
fn only_a_press_reads_the_clipboard_or_writes_a_text_in_a_collection() {
    let mut sent = None;
    let mut notes = Notes::open(|_, calls| sent = Some(Sent::connect(calls)));
    refuses_the_timer_and_reads_for_a_press(&mut notes, &sent.unwrap());
}

fn refuses_the_timer_and_reads_for_a_press(notes: &mut Notes, sent: &Sent) {
    let _follows = sent.call(CHANGES);
    // The timer that this press starts writes a text and reads.
    notes.press("Paste later");
    notes.wait("Refused");
    assert!(sent.0.try_recv().is_err());

    notes.press("Paste");
    let held = json!({"text": "Tea at noon"});
    sent.call(READ_TEXT).finish(Ok(held));
    notes.wait("Tea at noon");
}

/// What the build makes of an app.ts whose `share` calls `writeHtml`.
#[cfg(feature = "script")]
const BUNDLE: &str = r#"
const pending = new Map();
export function share(title) {
    const args = JSON.stringify({ html: `<b>${title}</b>`, text: title });
    return new Promise((resolve, reject) => {
        pending.set(__exact_turn_host("{scope}/clipboard#writeHtml", args), [resolve, reject]);
    });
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

#[cfg(feature = "script")]
#[test]
fn app_ts_copies_beside_the_calls_of_its_collection() {
    let fixture = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../modules/packages/clipboard/tests/notes");
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    std::fs::copy(fixture.join("app.json"), app.join("app.json")).unwrap();
    let source = std::fs::read_to_string(fixture.join("app.contract")).unwrap();
    let call = r#"writeHtml(html="<b>Tea</b> at four", text="*Tea* at four")"#;
    assert!(source.contains(call));
    let source = source.replace(call, r#"share("Tea")"#);
    std::fs::write(app.join("app.contract"), source.replace("writeHtml, ", "")).unwrap();
    let script = r#"import { writeHtml } from "{scope}/clipboard";
export const share = (title: string): Promise<string> => writeHtml({ html: `<b>${title}</b>`, text: title });
"#;
    std::fs::write(app.join("app.ts"), script.replace("{scope}", "@exact")).unwrap();
    let bundle = BUNDLE.replace("{scope}", "@exact");
    let module = exact_js_ibex_compile::compile_module("app.ts", &bundle).unwrap();
    let mut sent = None;
    let connect = |_: &Plan, calls: &mut Services| sent = Some(Sent::connect(calls));
    let mut notes = Notes::open_in(app, Some(module.bytes), connect);
    let sent = sent.unwrap();
    refuses_the_timer_and_reads_for_a_press(&mut notes, &sent);

    notes.press("Copy a message");
    assert_eq!(sent.text(), "replaced by the HTML");
    let request = sent.call(WRITE_HTML);
    assert_eq!(request.arguments["html"], "<b>Tea</b>");
    request.finish(Ok(json!("<b>Tea</b> from app.ts")));
    notes.wait("<b>Tea</b> from app.ts");
}
