use super::*;

#[test]
fn seeded_an_export_gives_the_path_of_a_source_and_how_to_make_it() {
    let read = |text: &str| {
        let export = export(text, "app_data").ok()?;
        Some((export.source, export.stateful, export.drawing))
    };
    let made = |ty: &str, value: &str| read(&format!("exact_logic_abi::export!({ty}, {value});"));
    let feeds = "app_data::feeds::Feeds";
    let unit = Some(("feeds::Feeds".to_owned(), false, false));
    let state = Some(("feeds::Feeds".to_owned(), true, false));
    assert_eq!(made(feeds, feeds), unit);
    assert_eq!(made(feeds, "app_data::feeds::Feeds::default()"), state);
    assert_eq!(made(feeds, "Default::default()"), state);
    for other in [
        "app_data::Feeds",
        "app_data::Feeds::default()",
        "app_data::feeds::Feeds::new()",
        "app_data::feeds::Feeds::default(1)",
        "{ app_data::feeds::Feeds::default() }",
    ] {
        assert_eq!(made(feeds, other), None, "{other}");
    }
    assert_eq!(made("app_data", "app_data"), None);
    assert_eq!(made("other::Feeds", "other::Feeds"), None);
    let both = |drawn: &str| {
        read(&format!(
            "exact_logic_abi::export!({feeds}, Default::default()); exact_logic_abi::export_draw!({drawn});"
        ))
    };
    assert_eq!(both(feeds), Some(("feeds::Feeds".into(), true, true)));
    assert_eq!(both("app_data::Other"), None);
}

const WORKSPACE: &str = "[workspace]\nmembers = [\"app/data\"]\n[workspace.dependencies]\nexact-data-seam = { path = \"sdk/data/seam\" }\ncurve = \"1\"\n";

/// An app in a workspace, whose SDK is absent.
fn app(dir: &Path) {
    let file = |path: &str, text: &str| file(dir, path, text);
    file("Cargo.toml", WORKSPACE);
    file(
        "app/logic/Cargo.toml",
        "[package]\nname = \"app-logic\"\n[lib]\ncrate-type = [\"cdylib\"]\n[dependencies]\napp-data = { path = \"../data\" }\nexact-logic-abi = { path = \"../../sdk/logic/abi\" }\n",
    );
    file(
        "app/logic/src/lib.rs",
        "exact_logic_abi::export!(app_data::Feeds, app_data::Feeds);",
    );
    file("app/data/src/lib.rs", "");
    file(
        "app/app.contract",
        "component App:\n  resource total = twice(1) as shape number\n  view:\n    text total.toString()\n",
    );
    file(
        "app/app.json",
        r#"{"app":{"id":"org.example.live","name":"Live"},"rust":{"module":{"package":"app-logic"}}}"#,
    );
    file("app/data/Cargo.toml", PLAIN);
}

const PLAIN: &str = "[package]\nname = \"app-data\"\n[dependencies]\nexact-data-seam = { path = \"../../sdk/data/seam\" }\n";

fn file(dir: &Path, path: &str, text: &str) {
    let path = dir.join(path);
    fs::create_dir_all(path.parent().unwrap()).unwrap();
    fs::write(path, text).unwrap();
}

#[test]
fn seeded_only_a_data_crate_with_inputs_of_its_own_brings_a_lock() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path().join("app");
    app(dir.path());
    let file = |path: &str, text: &str| file(dir.path(), path, text);
    let read = || {
        let input = selection(&root, "app-logic")?;
        Ok::<_, String>((input.supply, lock(&input)?))
    };
    // The lock that `cargo test` leaves decides nothing here.
    file("Cargo.lock", "version = 4\n");
    assert_eq!(read().unwrap(), (Supply::Sdk, None));
    let sha256 = exact_delivery::encode_hex(Sha256::digest("version = 4\n").into());
    let own = (Supply::SdkAndApp, Some(sha256));

    let shared = "exact-data-seam.workspace = true\n";
    let inherited = PLAIN.replace(
        "exact-data-seam = { path = \"../../sdk/data/seam\" }\n",
        shared,
    );
    for text in [
        inherited.clone(),
        format!("{inherited}curve.workspace = true\n"),
        format!("{PLAIN}[dev-dependencies]\ncurve = \"1\"\n"),
        PLAIN.replace("[dependencies]", "edition.workspace = true\n[dependencies]"),
        format!("{PLAIN}[lints]\nworkspace = true\n"),
        format!("{PLAIN}[patch.crates-io]\ncurve = {{ path = \"curve\" }}\n"),
    ] {
        file("app/data/Cargo.toml", &text);
        assert_eq!(read().unwrap(), own, "{text}");
    }
    file("app/data/Cargo.toml", PLAIN);
    for extra in ["app/data/build.rs", ".cargo/config.toml"] {
        file(extra, "");
        assert_eq!(read().unwrap(), own, "{extra}");
        fs::remove_file(dir.path().join(extra)).unwrap();
    }
    let patch = "[patch.crates-io]\ncurve = { path = \"curve\" }\n";
    file("Cargo.toml", &format!("{WORKSPACE}{patch}"));
    assert_eq!(read().unwrap(), own, "{patch}");
    file("Cargo.toml", WORKSPACE);
    let named = "[package.metadata.exact]\ndata-source = \"Feeds\"\n";
    file("app/data/Cargo.toml", &format!("{PLAIN}{named}"));
    assert_eq!(read().unwrap(), (Supply::Sdk, None));

    // The build of a drawing writes the manifest of a plain data crate.
    let export = fs::read_to_string(root.join("logic/src/lib.rs")).unwrap();
    for (drawing, edition, supply) in [
        (false, "2024", Supply::Sdk),
        (true, "2021", Supply::Sdk),
        (true, "2024", Supply::SdkAndApp),
    ] {
        let draws = "exact_logic_abi::export_draw!(app_data::Feeds);";
        let draws = if drawing { draws } else { "" };
        file("app/logic/src/lib.rs", &format!("{export}{draws}"));
        let edition = format!("edition = \"{edition}\"\n[dependencies]");
        file(
            "app/data/Cargo.toml",
            &PLAIN.replace("[dependencies]", &edition),
        );
        assert_eq!(read().unwrap().0, supply, "{drawing} {edition}");
    }

    for (text, reason) in [
        (PLAIN.replace("../../sdk/", "../../other/"), "one Rust SDK"),
        (PLAIN.replace("exact-data-seam", "seam"), "exact-data-seam"),
        (
            format!("{PLAIN}[package.metadata.exact]\ndata-source = \"Other\"\n"),
            "data-source",
        ),
    ] {
        file("app/data/Cargo.toml", &text);
        let refused = read().unwrap_err();
        assert!(refused.contains(reason), "{refused}");
    }
}

#[test]
fn seeded_a_worker_names_the_lock_it_was_built_from() {
    let dir = tempfile::tempdir().unwrap();
    let receipt = |place: &str| {
        let root = dir.path().join(place);
        app(&root);
        file(&root, "app/data/build.rs", "");
        file(&root, "Cargo.lock", "version = 4\n");
        let root = root.join("app");
        let (app, _, _) = super::super::compile(&root, false, None).unwrap();
        (root, app)
    };
    let ((root, app), (_, copy)) = (receipt("one"), receipt("two/deeper"));
    let lock = |app| api::live::receipt(app).unwrap().app_lock.clone();
    assert!(lock(&app).is_some());
    assert_eq!(lock(&app), lock(&copy));

    check_lock(&root, &app).unwrap();
    file(&root, "../Cargo.lock", "version = 4\n# newer\n");
    let refused = check_lock(&root, &app).unwrap_err();
    assert!(refused.contains("Cargo.lock changed"), "{refused}");
    // A lock beside the crate comes before the one of a workspace that does not have it.
    file(&root, "../Cargo.toml", "[workspace]\nmembers = []\n");
    file(&root, "../Cargo.lock", "");
    file(&root, "data/Cargo.lock", "version = 4\n");
    let manifest = format!("{PLAIN}[workspace]\n");
    file(&root, "data/Cargo.toml", &manifest);
    check_lock(&root, &app).unwrap();
}
