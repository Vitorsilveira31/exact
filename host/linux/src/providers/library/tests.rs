use super::*;
use crate::providers::{CallContext, Services, SessionGrants, Target};
use exact_module_door::CallOrigin;
use exact_module_schema::local::{self, rust::desktop};
use exact_plan::Plan;
use std::{
    env::consts,
    fs,
    sync::mpsc,
    time::{Duration, Instant},
};

#[path = "../../../../../modules/rust-runtime/json.rs"]
mod json;
#[path = "../../../../../modules/rust-runtime/library.rs"]
mod library;
#[allow(dead_code)]
#[path = "../../../../../modules/rust-runtime/module.rs"]
mod module;

const BUILD: u64 = 7;
const LIMIT: Duration = Duration::from_secs(5);

/// An app's provider. It leaves a file in the folder of its first call when it is closed.
#[derive(Default)]
struct Provider(PathBuf);

impl module::Service for Provider {
    fn invoke(
        &mut self,
        context: &module::Context,
        operation: &str,
        fields: &module::Fields,
    ) -> Result<module::Json, String> {
        match operation {
            "echo" => Ok(vec![Some(fields["value"].clone()), None].into()),
            "cancelled" => {
                self.0 = context.data_dir()?.into();
                // The host cancels while the provider runs.
                fs::write(self.0.join("runs"), "").map_err(|e| e.to_string())?;
                Ok(until(|| context.cancelled()).into())
            }
            _ => panic!("the module's own fault"),
        }
    }
}

impl Drop for Provider {
    fn drop(&mut self) {
        let _ = fs::write(self.0.join("closed"), "");
        panic!("a second fault");
    }
}

/// Whether `event` came in time.
fn until(event: impl Fn() -> bool) -> bool {
    let end = Instant::now() + LIMIT;
    while !event() && Instant::now() < end {
        std::thread::yield_now();
    }
    event()
}

fn context(folder: Option<&Path>) -> Context {
    Context {
        call: CallContext {
            session_id: 1,
            generation: 1,
            owner: 1,
            request_id: 1,
            origin: CallOrigin::App,
            user_activation: false,
            foreground: false,
            parent_lease: None,
            presentation_id: None,
        },
        data_dir: folder.map(Arc::from),
        cancelled: Arc::default(),
        output: None,
    }
}

#[test]
fn a_library_answers_until_it_panics_and_is_closed() {
    let folder = tempfile::tempdir().unwrap();
    let interface = library::interface::<Provider>(BUILD);
    let interface: &Interface = Box::leak(Box::new(interface));
    let mut module = unsafe { Module::open(interface, BUILD) }.unwrap();
    let fields = Fields::from([("value".into(), "a \"b\"\n\u{1f600}".into())]);
    let mut call = |context: &Context, name: &str| module.call(context, name, &fields);

    let answer = call(&context(None), "echo").unwrap();
    assert_eq!(answer, serde_json::json!(["a \"b\"\n\u{1f600}", null]));
    let error = call(&context(None), "cancelled").unwrap_err();
    assert!(error.contains("no folder"), "{error}");

    let running = context(Some(folder.path()));
    let cancelled = running.cancelled.clone();
    let runs = folder.path().join("runs");
    std::thread::scope(|scope| {
        scope.spawn(|| {
            assert!(until(|| runs.exists()));
            cancelled.store(true, std::sync::atomic::Ordering::Release);
        });
        assert_eq!(call(&running, "cancelled"), Ok(true.into()));
    });

    assert_eq!(
        call(&context(None), "none").unwrap_err(),
        "provider panicked"
    );
    assert_eq!(
        call(&context(None), "echo").unwrap_err(),
        "provider retired"
    );
    assert!(!folder.path().join("closed").exists());
    drop(module);
    assert!(folder.path().join("closed").exists());
}

#[test]
fn a_library_of_another_build_is_refused() {
    let interface = library::interface::<Provider>(BUILD);
    assert!(unsafe { Module::open(&interface, BUILD + 1) }.is_none());
    let other = Interface {
        version: VERSION + 1,
        ..interface
    };
    assert!(unsafe { Module::open(&other, BUILD) }.is_none());
    assert!(unsafe { Module::open(std::ptr::null(), BUILD) }.is_none());
}

const PROVIDER: &str = "use super::api::{Context, Operations, ReadArgs};

#[derive(Default)]
pub struct Provider(u32);

impl Operations for Provider {
    fn read(&mut self, context: &Context, args: ReadArgs) -> Result<String, String> {
        self.0 += 1;
        let folder = context.data_dir()?.display();
        Ok(format!(\"{} {} {folder}\", catalog::title(&args.name), self.0))
    }
}
";

/// The module of an app with a crate of its own. The lock names no download.
const APP: [(&str, &str); 8] = [
    (
        "app.json",
        r#"{"app":{"id":"org.example.meter","name":"Meter"},"packages":["local/meter-log"]}"#,
    ),
    (
        "app.contract",
        r#"use read from "local/meter-log"
component App:
  mutation answer as shape string then show
  state text = ""
  action start:
    send answer = read(name="shelf")
  action show:
    match answer:
      some(value):
        text = value
      none:
        text = ""
  view:
    column:
      button "Read" press=start testId="start"
      text text testId="text"
"#,
    ),
    (
        "modules/meter-log/module.contract",
        "module:\n  async read(name: string) -> string\n",
    ),
    ("modules/meter-log/rust/lib.rs", PROVIDER),
    (
        "modules/meter-log/rust/Cargo.toml",
        "[package]\nname = \"meter\"\nversion = \"0.1.0\"\nedition = \"2021\"\n\n[dependencies]\ncatalog = { path = \"../../../crates/catalog\" }\n",
    ),
    (
        "modules/meter-log/rust/Cargo.lock",
        "version = 4\n\n[[package]]\nname = \"catalog\"\nversion = \"0.1.0\"\n\n[[package]]\nname = \"meter\"\nversion = \"0.1.0\"\ndependencies = [\n \"catalog\",\n]\n",
    ),
    (
        "crates/catalog/Cargo.toml",
        "[package]\nname = \"catalog\"\nversion = \"0.1.0\"\nedition = \"2021\"\n",
    ),
    (
        "crates/catalog/src/lib.rs",
        "pub fn title(name: &str) -> String {\n    name.to_uppercase()\n}\n",
    ),
];

#[test]
#[ignore = "hourly: builds a module's library with Cargo"]
fn a_rust_provider_answers_from_its_own_library() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    for (name, text) in APP {
        let path = app.join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }
    let (host, extension) = match consts::OS {
        "windows" => (Target::Windows, "dll"),
        _ => (Target::Linux, "so"),
    };
    let schema = local::load(app, "local/meter-log", host).unwrap();
    let library = desktop::Library::select(&schema, host, "digest");
    let library = library.unwrap().unwrap();
    let system = match consts::OS {
        "macos" => "apple-darwin",
        "windows" => "pc-windows-msvc",
        _ => "unknown-linux-gnu",
    };
    let triple = format!("{}-{system}", consts::ARCH);
    let build = || library.build(app, &app.join("target"), &triple, app);
    build().unwrap();

    let path = app.join(library.file());
    assert!(path.ends_with(format!("exact_module_meter_log.{extension}")));
    let refusal = |path: &Path, build| {
        let mut service = Library::new(path.into(), build);
        service.invoke(&context(None), "read", &Fields::new())
    };
    let error = refusal(&path, library.build + 1).unwrap_err();
    assert!(error.contains("another build of the app"), "{error}");
    let error = refusal(&app.join("missing.so"), library.build).unwrap_err();
    assert!(error.contains("missing.so did not load. "), "{error}");

    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    let plan = Plan::decode(&plan.encode()).unwrap();
    let schema = serde_json::to_vec(&schema).unwrap();
    let number = library.build;
    let package = Package::linked(&schema, move || Box::new(Library::new(path, number)));
    let packages = vec![package.unwrap()];
    let grants = SessionGrants::default();
    let calls = Services::start(&plan, packages, grants, Some(app), host);
    let mut host = crate::Host::boot(plan, "/", calls.unwrap(), (), (480, 360)).unwrap();
    let (wake, ready) = mpsc::channel();
    host.wake_with(Box::new(move || {
        let _ = wake.send(());
    }));
    for count in 1..3 {
        host.frame().unwrap();
        host.press(host.find("start").unwrap()).unwrap();
        ready.recv_timeout(LIMIT).unwrap();
        host.settle().unwrap();
        host.frame().unwrap();
        let expected = format!(
            "SHELF {count} {}",
            app.join("modules").join("meter-log").display()
        );
        assert_eq!(host.text("text"), Some(expected));
    }

    // Without this refusal, the first call would find that a function is missing.
    let missing = "unsafe extern \"C\" {\n    fn nowhere();\n}\n\npub fn title(_: &str) -> String {\n    unsafe { nowhere() };\n    String::new()\n}\n";
    fs::write(app.join("crates/catalog/src/lib.rs"), missing).unwrap();
    assert!(build().unwrap_err().contains("did not build"));
}
