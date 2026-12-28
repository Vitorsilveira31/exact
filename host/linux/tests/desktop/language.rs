//! Every kind of window opens in the first of the person's languages that the app has.
use super::super::*;
use origin::tests::{channels, target, wait_for};

/// Tables in English, the base, and in German.
pub(in crate::desktop) const TABLES: &[(&str, &str)] = &[
    ("strings/en.json", r#"{"greeting":"Hello, {name}"}"#),
    ("strings/de.json", r#"{"greeting":"Hallo, {name}"}"#),
];

/// Run `check` for a person who prefers Japanese and then German. A process has one environment,
/// so the test at `path` runs again in a process of its own.
pub(in crate::desktop) fn abroad(path: &str, check: impl FnOnce()) {
    if std::env::var_os("EXACT_TEST_ABROAD").is_some() {
        return check();
    }
    let output = std::process::Command::new(std::env::current_exe().unwrap())
        .args([&format!("desktop::{path}"), "--exact", "--nocapture"])
        .env("EXACT_TEST_ABROAD", "")
        .env_remove("LC_ALL")
        .env_remove("LC_MESSAGES")
        .env("LANG", "ja_JP.UTF-8")
        .env("LANGUAGE", "ja_JP:de_AT")
        .output()
        .unwrap();
    let said = String::from_utf8_lossy(&output.stdout);
    let failure = String::from_utf8_lossy(&output.stderr);
    assert!(output.status.success(), "{said}{failure}");
    assert!(said.contains("1 passed"), "{path} names no test: {said}");
}

/// Write an app and its tables, and compile it.
#[cfg(feature = "script")]
fn translated(root: &std::path::Path, files: &[(&str, &str)]) -> exact_plan::Plan {
    for (name, text) in files.iter().chain(TABLES) {
        let path = root.join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    }
    contract::compile_path(&root.join("app.contract")).unwrap()
}

/// Open a window on `plan` and wait for the greeting in German.
#[cfg(feature = "script")]
fn greets<C: crate::Calls + 'static>(
    plan: exact_plan::Plan,
    catalogue: vector::Catalogue,
    open: impl FnOnce(&exact_plan::Plan) -> Result<C, String> + Send + 'static,
) {
    let work = worker::work::<false, _, ()>(plan, false, catalogue, |plan| {
        Ok((Default::default(), open(plan)?, ()))
    });
    let (channels, mut pages) = channels(LaunchUrl::default(), false);
    let input = channels.input.clone();
    let font = text::Font {
        row: 20.,
        edges: 0.,
        slider: 0.,
        round: true,
        theme: None,
    };
    let window = std::thread::spawn(move || work(font, channels));
    input.send(Action::Size(540, 480)).unwrap();
    let shown = wait_for(&input, &mut pages, |f| !f.controls.is_empty());
    assert!(target(&shown, "Hallo, Exact").is_some());
    input.send(Action::End).unwrap();
    window.join().unwrap().unwrap();
}

#[cfg(feature = "script")]
fn module(source: &str) -> Vec<u8> {
    let module = exact_js_ibex_compile::compile_module("app.ts", source);
    module.unwrap().bytes
}

#[test]
#[cfg(feature = "script")]
fn an_app_with_app_ts_opens_in_the_second_language() {
    let name = "language::tests::an_app_with_app_ts_opens_in_the_second_language";
    abroad(name, || {
        let root = tempfile::tempdir().unwrap();
        let page = r#"component App:
  resource size = twice(2) as shape number
  view:
    column:
      button t("greeting", name="Exact")
      text `${size}`
"#;
        let plan = translated(root.path(), &[("app.contract", page)]);
        let module = module("export const twice = (n) => 2 * n;");
        greets(
            plan,
            Default::default(),
            script::opener::<()>(Ok(root.path().into()), module),
        );
    });
}

#[test]
#[cfg(feature = "documents")]
fn a_document_library_opens_in_the_second_language() {
    let name = "language::tests::a_document_library_opens_in_the_second_language";
    abroad(name, || {
        let root = tempfile::tempdir().unwrap();
        let app = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/fieldbook");
        let files = [
            "app.json",
            "app.ts",
            "store.rs",
            "writing.ts",
            "app.contract",
        ];
        let mut files = files.map(|name| (name, std::fs::read_to_string(app.join(name)).unwrap()));
        let page = &mut files[4].1;
        let (before, view) = page.split_once("  view:\n").unwrap();
        let (outer, rest) = view.split_once(":\n").unwrap();
        let indent = " ".repeat(outer.len() - outer.trim_start().len() + 2);
        let greeting = r#"button t("greeting", name="Exact")"#;
        *page = format!("{before}  view:\n{outer}:\n{indent}{greeting}\n{rest}");
        let files = files.each_ref().map(|(name, text)| (*name, text.as_str()));
        let plan = translated(root.path(), &files);
        let binding = api::documents::read(root.path(), &plan).unwrap().unwrap();
        let module = module(files[3].1);
        let packaged = api::script::describe(root.path(), &plan, false, module.clone()).unwrap();
        let vectors = vector::decode(&packaged).unwrap();
        let library = root.path().join("library");
        greets(plan, vectors, |plan| {
            documents::opened(library, plan, module, binding)
        });
    });
}

#[test]
#[cfg(all(feature = "script", feature = "providers"))]
fn an_app_with_a_native_module_opens_in_the_second_language() {
    use crate::providers::{Context, Fields, Package, Service, Services, SessionGrants};
    use exact_module_schema::{local, Target};
    struct Meter;
    impl Service for Meter {
        fn invoke(
            &mut self,
            _: &Context,
            _: &str,
            _: &Fields,
        ) -> Result<serde_json::Value, String> {
            Err("unread".into())
        }
    }
    let name = "language::tests::an_app_with_a_native_module_opens_in_the_second_language";
    abroad(name, || {
        let root = tempfile::tempdir().unwrap();
        let app = r#"{"app":{"id":"test.meter","name":"Meter"},"packages":["local/meter"]}"#;
        let interface = "module:\n  async read() -> number\n";
        let page = r#"use read from "local/meter"
component App:
  mutation height as shape number
  action measure:
    send height = read()
  view:
    button t("greeting", name="Exact") press=measure
"#;
        let files = [
            ("app.json", app),
            ("app.contract", page),
            ("modules/meter/module.contract", interface),
            ("modules/meter/linux/lib.rs", "// boundary double"),
        ];
        let plan = translated(root.path(), &files);
        let schema = local::load(root.path(), "local/meter", Target::Linux).unwrap();
        let schema = serde_json::to_vec(&schema).unwrap();
        let package = Package::linked(&schema, || Box::new(Meter)).unwrap();
        let grants = SessionGrants::default();
        let calls = Services::start(&plan, vec![package], grants, None, Target::Linux);
        let calls = calls.unwrap();
        greets(plan, Default::default(), |_| Ok(calls));
    });
}
