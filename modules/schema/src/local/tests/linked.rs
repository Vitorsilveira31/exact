use super::*;
use std::os::unix::fs::symlink;

/// `apps/scan` in a workspace that also has the module `shared/meter`.
fn workspace(root: &str) -> (App, PathBuf) {
    let app = App::new();
    app.file("work/package.json", root);
    app.file("work/apps/scan/app.json", r#"{"packages":["local/meter"]}"#);
    for place in ["work/shared/meter", "outside/meter"] {
        app.file(
            &format!("{place}/module.contract"),
            "module:\n  read level() -> number\n",
        );
        app.file(
            &format!("{place}/web/index.mjs"),
            "export const level = () => 1",
        );
    }
    fs::create_dir(app.0.join("work/apps/scan/modules")).unwrap();
    let scan = app.0.join("work/apps/scan").canonicalize().unwrap();
    (app, scan)
}

fn link(scan: &Path, target: &str) {
    let link = scan.join("modules/meter");
    if link.is_symlink() {
        fs::remove_file(&link).unwrap();
    }
    symlink(target, link).unwrap();
}

#[test]
fn a_module_can_be_a_link_into_the_apps_npm_workspace() {
    for root in [
        r#"{"workspaces":["apps/*"]}"#,
        r#"{"workspaces":{"packages":["./apps/scan/"]}}"#,
    ] {
        let (_files, scan) = workspace(root);
        link(&scan, "../../../shared/meter");
        let schema = load(&scan, "local/meter", Target::Web).unwrap();
        assert_eq!(
            schema.slices[0].adapter_sources(Target::Web).unwrap(),
            ["web/index.mjs"]
        );
        // The hosts and the watchers know the files by their names in the app.
        let files = inputs(&scan, "local/meter").unwrap();
        for file in ["module.contract", "web/index.mjs"] {
            assert!(
                files.contains(&scan.join("modules/meter").join(file)),
                "{files:?}"
            );
        }
    }
}

#[test]
fn a_linked_module_stays_in_the_workspace() {
    const LINK: &str = "can be a link only to a module in the app's npm workspace";
    let refused = |scan: &Path, why: &str| {
        let error = load(scan, "local/meter", Target::Web).unwrap_err();
        assert!(error.contains(why), "{error}");
    };
    let (files, scan) = workspace(r#"{"workspaces":["apps/*","!apps/other"]}"#);
    files.file("module.contract", "module:\n  read level() -> number\n");
    files.file(
        "work/module.contract",
        "module:\n  read level() -> number\n",
    );
    // Outside, also through a second link, and a folder that holds the app.
    symlink("../../outside/meter", files.0.join("work/shared/away")).unwrap();
    for target in [
        "../../../../outside/meter",
        "../../../shared/away",
        "../../..",
    ] {
        link(&scan, target);
        refused(&scan, LINK);
    }
    // The files of a linked module are no links.
    link(&scan, "../../../shared/meter");
    let entry = files.0.join("work/shared/meter/web/index.mjs");
    fs::remove_file(&entry).unwrap();
    symlink("../../../../outside/meter/web/index.mjs", &entry).unwrap();
    refused(&scan, "expected a regular file or directory");

    // Cargo names a crate by its real place.
    fs::remove_file(&entry).unwrap();
    files.file("work/shared/meter/rust/lib.rs", "");
    let error = load(&scan, "local/meter", Target::Ios).unwrap_err();
    assert!(
        error.contains("provider in rust/ cannot be a link"),
        "{error}"
    );

    // `App` reuses one folder in each thread.
    drop(files);

    // A repository or a workspace of other apps shares nothing with this one.
    for root in [
        "{}",
        r#"{"workspaces":["tools/*"]}"#,
        r#"{"workspaces":["apps/*","!apps/scan"]}"#,
    ] {
        let (files, scan) = workspace(root);
        fs::create_dir(files.0.join("work/.git")).unwrap();
        link(&scan, "../../../shared/meter");
        refused(&scan, LINK);
    }
}
