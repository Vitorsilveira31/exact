//! Apps that a guide shows in full. The guide holds the only copy of their code.
use super::*;

mod files;

/// Write the files of `heading`, and add a launch part that uses the app as a person would.
fn app(guide: &str, heading: &str, check: &str) -> tempfile::TempDir {
    let app = tempfile::tempdir().unwrap();
    files::write(&workspace_root().join(guide), heading, app.path());
    let launch = app.path().join("modules/check/apple/launch");
    fs::create_dir_all(&launch).unwrap();
    fs::write(launch.join("Check.swift"), check).unwrap();
    edit(app.path(), |manifest| {
        manifest["launch"] = serde_json::json!(["check"]);
    });
    app
}

fn edit(app: &Path, change: impl FnOnce(&mut serde_json::Value)) {
    let path = app.join("app.json");
    let mut manifest = serde_json::from_str(&fs::read_to_string(&path).unwrap()).unwrap();
    change(&mut manifest);
    fs::write(path, manifest.to_string()).unwrap();
}

fn run(app: &Path, out: &str, args: &[&str], folder: Option<&Path>) {
    let status = status(app, out, args, folder);
    assert!(status.success(), "{status}");
}

fn status(app: &Path, out: &str, args: &[&str], folder: Option<&Path>) -> std::process::ExitStatus {
    let out = workspace_root().join("target/macos-guides").join(out);
    let executable = build_app(app, &release_in(out)).unwrap().executable;
    let home = tempfile::tempdir().unwrap();
    run_probe_command(
        &executable,
        Command::new(&executable)
            .args(args)
            .envs(folder.map(|path| ("EXPORTS", path)))
            .env("CFFIXED_USER_HOME", home.path().canonicalize().unwrap()),
    )
}

#[test]
#[ignore = "opens folder panels in an AppKit window and writes files"]
fn exported_files_keep_what_a_folder_has() {
    let app = app(
        "docs/site/pages/platforms/macos.md",
        "## Export several files",
        include_str!("Export.swift"),
    );
    let stick = export::Stick::insert();
    run(app.path(), "export", &[], Some(&stick.volume()));
}

#[test]
#[ignore = "opens the Quick Look panel over an AppKit window"]
fn seeded_the_preview_follows_the_list_and_ends_with_its_window() {
    let app = app(
        "docs/site/pages/platforms/macos.md",
        "## Preview a document",
        include_str!("Preview.swift"),
    );
    // The third document of the page has no file.
    let documents = app.path().join("assets/documents");
    fs::create_dir_all(&documents).unwrap();
    for name in ["budget", "minutes"] {
        fs::write(documents.join(name).with_extension("txt"), name).unwrap();
    }
    run(app.path(), "preview", &[], None);

    let provider = app.path().join("modules/preview/macos/Preview.swift");
    let source = fs::read_to_string(&provider).unwrap();
    for (from, to) in [
        (
            "    window.sendEvent(key)\n    return true\n",
            "    return false\n",
        ),
        (
            "NSWindow.willCloseNotification",
            "NSWindow.didResizeNotification",
        ),
    ] {
        assert_eq!(source.matches(from).count(), 1, "{from}");
        fs::write(&provider, source.replace(from, to)).unwrap();
        let status = status(app.path(), "preview", &[], None);
        assert_eq!(status.code(), Some(1), "{from} went unnoticed");
    }
}

#[test]
#[ignore = "opens AppKit windows and a SwiftUI Settings window"]
fn one_settings_scene_serves_every_window() {
    let app = app(
        "modules/AUTHORING.md",
        "### Open a SwiftUI Settings scene on macOS",
        include_str!("Settings.swift"),
    );
    run(app.path(), "settings", &[], None);

    // A document that opens the app starts the session after AppKit finished launching.
    let contract = app.path().join("app.contract");
    let text = fs::read_to_string(&contract).unwrap();
    let (head, view) = text.split_once("  view:\n").unwrap();
    let head = head.replace("component App:\n", "component App:\n  state wide = 200\n");
    let source: String = view.lines().map(|l| format!("    {l}\n")).collect();
    let panes = include_str!("panes.contract").replace("SOURCE\n", &source);
    fs::write(contract, head + &panes).unwrap();
    edit(app.path(), |manifest| {
        manifest["host"]["macos"]["workspace"] = serde_json::json!({
            "panes": ["source", "items", "detail"], "dividers": ["first", "second"],
            "documentField": "body", "documentTitle": "title", "rows": "rows"
        });
    });
    let note = app.path().join("Note.txt");
    fs::write(&note, "A note").unwrap();
    let args = ["-NSOpen", note.to_str().unwrap()];
    run(app.path(), "settings-document", &args, None);
}
