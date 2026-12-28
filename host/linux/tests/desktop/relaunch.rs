//! A second start of an installed app with a status item. The running copy holds the app's store
//! or is asking for its folder.
use exact_linux_api::{describe, encode, script, App, Provider};
use exact_plan::Plan;
use gtk4::gio::{self, prelude::*};
use gtk4::glib::variant::ToVariant;
use std::process::{Child, Command, Stdio};
use std::time::{Duration, Instant};

const LIMIT: Duration = Duration::from_secs(20);

const TRIPS: &str = r#"type Trip = { id: number, title: string }
source trips() -> Trip[]:
  url "https://trips.example.test/trips"
source trip(id: string) -> Trip:
  url "https://trips.example.test/trips/{id}"
source save(id: string, title: string) -> Trip:
  method PATCH
  url "https://trips.example.test/trips/{id}"
  body json
component Trips:
  resource rows = trips() as shape Trip[] else empty()
  resource first = trip("7") as shape Trip
  mutation saved as shape Trip refreshes rows, first
  action rename:
    send saved = save("7", "Harbor")
  view:
    column:
      button "Trips" -exact-menu="status" press=rename
      for row in rows key=row.id:
        text row.title
      text first.title
"#;

fn until(what: &str, mut done: impl FnMut() -> bool) {
    let start = Instant::now();
    while !done() {
        assert!(start.elapsed() < LIMIT, "no {what}");
        std::thread::sleep(Duration::from_millis(20));
    }
}

/// Ends the first copy also when the test fails.
struct Running(Child);

impl Drop for Running {
    fn drop(&mut self) {
        let _ = self.0.kill();
        let _ = self.0.wait();
    }
}

fn named(bus: &gio::DBusConnection) -> bool {
    let name = "org.freedesktop.DBus";
    let (args, quiet) = (().to_variant(), gio::DBusCallFlags::NONE);
    let none = gio::Cancellable::NONE;
    let path = "/org/freedesktop/DBus";
    let reply = bus.call_sync(
        Some(name),
        path,
        name,
        "ListNames",
        Some(&args),
        None,
        quiet,
        5000,
        none,
    );
    let (names,): (Vec<String>,) = reply.unwrap().get().unwrap();
    names
        .iter()
        .any(|name| name.starts_with("org.exact3.Window."))
}

/// Start the app, and again as soon as the first copy has its name.
fn start_twice(presenter: &str, app: &App, plan: &Plan) {
    let bus = gio::bus_get_sync(gio::BusType::Session, gio::Cancellable::NONE).unwrap();
    until("free name", || !named(&bus));
    let dir = tempfile::tempdir().unwrap();
    let program = dir.path().join("app");
    std::fs::copy(presenter, &program).unwrap();
    std::fs::write(dir.path().join("app.exact"), encode(app, plan).unwrap()).unwrap();
    let start = |args: &[&str]| {
        let mut start = Command::new(&program);
        start
            .args(args)
            .env("XDG_DATA_HOME", dir.path().join("data"));
        Running(start.stderr(Stdio::piped()).spawn().unwrap())
    };
    let mut first = start(&[]);
    until("first copy", || named(&bus));
    for (args, shows) in [(&[][..], true), (&["--url", "/"], false)] {
        let mut second = start(args);
        until("end of the second start", || {
            second.0.try_wait().unwrap().is_some()
        });
        let status = second.0.wait().unwrap();
        let said = std::io::read_to_string(second.0.stderr.take().unwrap()).unwrap();
        assert_eq!(status.success(), shows, "{}: {said}", app.id);
        assert_eq!(said.contains("--url"), !shows, "{}: {said}", app.id);
    }
    assert!(
        first.0.try_wait().unwrap().is_none(),
        "the first copy ended"
    );
}

fn trips(manifest: &str) -> (App, Plan) {
    let root = tempfile::tempdir().unwrap();
    let seed = r#"[{"id":7,"title":"Coast"}]"#;
    std::fs::write(root.path().join("trips.json"), seed).unwrap();
    std::fs::write(root.path().join("app.json"), manifest).unwrap();
    let source = root.path().join("app.contract");
    std::fs::write(&source, TRIPS).unwrap();
    let plan = contract::compile_path(&source).unwrap();
    (describe(root.path(), &plan, false).unwrap(), plan)
}

#[test]
#[ignore = "requires a GTK display and a session bus"]
fn a_second_start_asks_the_running_copy_before_it_opens_a_store() {
    let (app, plan) = trips(
        r#"{"app":{"id":"org.example.trips","name":"Trips"},"host":{"linux":{"local":{
        "version":1,"url":"https://trips.example.test/trips","seed":"trips.json"}}}}"#,
    );
    assert_eq!(app.provider(&plan), Provider::LocalCommands);
    start_twice(
        env!("CARGO_BIN_EXE_exact-linux-local-commands"),
        &app,
        &plan,
    );

    let (app, plan) = trips(r#"{"app":{"id":"org.example.sends","name":"Trips"}}"#);
    assert_eq!(app.provider(&plan), Provider::SendsCommands);
    start_twice(
        env!("CARGO_BIN_EXE_exact-linux-sends-commands"),
        &app,
        &plan,
    );
}

#[test]
#[ignore = "requires a GTK display and a session bus"]
fn a_second_start_asks_the_running_copy_before_it_asks_for_a_folder() {
    let (root, fieldbook) = super::app("fieldbook");
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let page = "      testId=\"fieldbook-root\"\n    ):\n";
    let item = format!("{page}      button \"Fieldbook\" -exact-menu=\"status\"\n");
    let with_item = source.replacen(page, &item, 1);
    assert_ne!(with_item, source);
    let mut plan = contract::compile(&with_item).unwrap();
    plan.app_id = fieldbook.app_id;
    let module = include_str!("../../../../apps/fieldbook/writing.ts");
    let module = exact_js_ibex_compile::compile_module("app.ts", module).unwrap();
    let app = script::describe(&root, &plan, false, module.bytes).unwrap();
    assert_eq!(app.provider(&plan), Provider::Documents);
    start_twice(env!("CARGO_BIN_EXE_exact-linux-documents"), &app, &plan);
}
