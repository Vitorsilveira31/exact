//! The collection of an Android app: `contract build --target android` publishes its declaration
//! beside a plan like any other app's, and refuses what the Android host cannot keep.

use super::diagnostics::{diagnostics, App};
use exact_plan::collection::{Admission, CollectionPlan};

const NOTES: &str = include_str!("../../../corpus/origin-collection.contract");
const MANIFEST: &str = r#"{"app":{"id":"com.example.notes","name":"Notes"}}"#;
const HELLO: &str = "component App\n  view\n    text \"Hello\"\n";

/// The refusal of a build for `target`, or nothing.
fn build(app: &App, target: &str) -> Option<String> {
    let args = ["app.contract", "--json", "-o", "app.plan", "--target"];
    let result = app.run(&[&args[..], &[target]].concat());
    let code = i32::from(!result.status.success());
    let found = diagnostics(&result, code);
    (code == 1).then(|| found[0].to_string())
}

#[test]
fn an_android_build_publishes_the_declaration_beside_the_plan() {
    let app = App::new("android-collection");
    app.write("app.contract", NOTES);
    app.write("app.json", MANIFEST);
    assert_eq!(build(&app, "android"), None);
    let envelope = std::fs::read(app.0.join("app.collection")).unwrap();
    let kept = CollectionPlan::decode(&envelope, Admission::Open).unwrap();
    assert_eq!(kept.declaration().name, "notes");
    let plan = std::fs::read(app.0.join("app.plan")).unwrap();
    assert_eq!(kept.plan().encode(), plan);

    let why = build(&app, "ios").unwrap();
    assert!(why.contains("lower-collection-port"), "{why}");

    app.write("app.contract", HELLO);
    assert_eq!(build(&app, "android"), None);
    let path = app.0.join("app.collection");
    assert!(!path.exists());

    // A valid envelope alone does not belong to the installed plan.
    std::fs::write(&path, &envelope).unwrap();
    assert_eq!(build(&app, "android"), None);
    assert_eq!(std::fs::read(path).unwrap(), envelope);
}

#[test]
fn an_android_build_preserves_an_unrelated_collection_file() {
    let app = App::new("android-collection-sibling");
    let sibling = app.write("app.collection", "my records");
    app.write("app.json", MANIFEST);
    app.write("app.contract", HELLO);
    assert_eq!(build(&app, "android"), None);
    assert_eq!(std::fs::read(&sibling).unwrap(), b"my records");

    app.write("app.contract", NOTES);
    let why = build(&app, "android").expect("the declaration would overwrite the file");
    assert!(why.contains("app.collection"), "{why}");
    assert_eq!(std::fs::read(&sibling).unwrap(), b"my records");
}

#[cfg(unix)]
#[test]
fn an_android_build_with_typescript_retires_the_previous_declaration() {
    let app = App::new("android-collection-ts");
    app.write("app.json", MANIFEST);
    app.write("app.ts", "export {}");
    let envelope = app.0.join("app.collection");
    let tools = super::build_refusals::install_driver(&app);
    for source in [NOTES, HELLO] {
        app.write("app.contract", source);
        let built = std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
            .args([
                "build",
                "app.contract",
                "--json",
                "-o",
                "app.plan",
                "--target",
                "android",
            ])
            .env("EXACT_TS_TOOLS_DIR", &tools)
            .current_dir(&app.0)
            .output()
            .unwrap();
        assert!(diagnostics(&built, 0).is_empty());
        assert!(app.0.join("app.ibc").is_file());
        assert_eq!(envelope.exists(), source == NOTES);
    }
}

#[test]
fn an_android_build_refuses_a_collection_that_the_host_cannot_keep() {
    const ACCOUNT: &str = include_str!("../../../tests/fixtures/account/app.contract");
    const SIGN_IN: &str = include_str!("../../../tests/fixtures/account/app.json");
    let unpartitioned = ACCOUNT
        .replace("  partition account keep-sealed\n", "")
        .replace(
            "  header \"Authorization\" \"Bearer {secret:auth.access_token}\"\n",
            "",
        );
    for (source, manifest, why) in [
        (NOTES, None, "Set `app.id` in app.json"),
        (
            ACCOUNT,
            Some(SIGN_IN),
            "Remove `partition account keep-sealed`",
        ),
        (unpartitioned.as_str(), Some(SIGN_IN), "exactAccount"),
    ] {
        let app = App::new("android-collection-refused");
        app.write("app.contract", source);
        if let Some(manifest) = manifest {
            app.write("app.json", manifest);
        }
        let refused = build(&app, "android").expect(why);
        assert!(refused.contains(why), "{why}: {refused}");
        assert!(refused.contains(r#""col":1"#), "{refused}");
        assert!(!app.0.join("app.plan").exists() && !app.0.join("app.collection").exists());
    }
}

#[test]
fn an_android_collection_shares_the_plan_with_requests_and_module_calls() {
    let asks = NOTES.replacen(
        "component Notes:\n",
        "source asked() -> Note:\n  url \"https://example.com/note\"\ncomponent Notes:\n  resource first = asked() as shape Note\n",
        1,
    );
    let copies = format!(
        "use writeText from \"@exact/clipboard\"\n{}",
        asks.replace(
            "  action add:\n",
            "  action add:\n    writeText(text=draft)\n"
        )
    );
    let clipboard = r#"{"app":{"id":"com.example.notes","name":"Notes"},"packages":["@exact/clipboard"],"grants":["clipboard.write"]}"#;
    let app = App::new("android-collection-module");
    app.write("app.contract", &copies);
    app.write("app.json", clipboard);
    app.write("delivery.json", "{}");
    assert_eq!(build(&app, "android"), None);
    let bytes = std::fs::read(app.0.join("app.collection")).unwrap();
    let kept = CollectionPlan::decode(&bytes, Admission::Open).unwrap();
    assert_eq!(kept.plan().fetches.len(), 1);
    assert_eq!(kept.plan().modules.len(), 1);
    assert_eq!(
        kept.plan().encode(),
        std::fs::read(app.0.join("app.plan")).unwrap()
    );
}

#[test]
fn an_android_collection_can_use_a_module_view_or_root_event() {
    let view = App::new("android-collection-view");
    view.write(
        "app.json",
        r#"{"app":{"id":"com.example.notes","name":"Notes"},"packages":["local/meter"]}"#,
    );
    view.write(
        "modules/meter/module.contract",
        "module:\n  view meter-view:\n    prop label: string\n",
    );
    view.write(
        "modules/meter/android/Meter.kt",
        "package exact.local.meter\n",
    );
    let event = App::new("android-collection-event");
    event.write(
        "app.json",
        r#"{"app":{"id":"com.example.notes","name":"Notes"},"packages":{"instrument":{}}}"#,
    );
    event.write(
        "node_modules/instrument/package.json",
        r#"{"name":"instrument","version":"1.0.0","exports":"./exact.json"}"#,
    );
    event.write("node_modules/instrument/exact.json", r#"{"kind":"interface","name":"instrument","names":[{"event":"shutter","on":"root","raised":"emit","hold":1}]}"#);
    for (app, import, node) in [
        (
            view,
            "meter-view from \"local/meter\"",
            "column:\n      meter-view label=\"Meter\" height=60",
        ),
        (event, "shutter from \"instrument\"", "column shutter=add:"),
    ] {
        let source = format!("use {import}\n{}", NOTES.replace("column:", node));
        app.write("app.contract", &source);
        assert_eq!(build(&app, "android"), None, "{import}");
    }
}
