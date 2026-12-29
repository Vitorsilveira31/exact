use super::*;

fn app(manifest: Value, files: &[&str]) -> (tempfile::TempDir, contract::Manifest) {
    let app = tempfile::tempdir().unwrap();
    for name in files {
        let path = app.path().join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, "").unwrap();
    }
    let manifest = contract::Manifest {
        json: manifest,
        ..Default::default()
    };
    (app, manifest)
}

fn own() -> Value {
    json!({"host": {"ios": {"widgetBundle": "ios/Widgets"}}})
}

#[test]
fn the_folder_holds_the_extension() {
    let (app, mut manifest) = app(
        own(),
        &[
            "ios/Widgets/Views/Streak.swift",
            "ios/Widgets/Bundle.swift",
            "ios/Widgets/Info.plist",
            "ios/Widgets/Widgets.entitlements",
            "ios/Widgets/.DS_Store",
            "ios/Widgets/Assets.xcassets/Contents.json",
            "ios/Widgets/de.lproj/Localizable.strings",
            "ios/Widgets/Data/words.json",
            "ios/Widgets/Data/Defaults.plist",
            "ios/Other.swift",
        ],
    );
    let folder = app.path().join("ios/Widgets");
    let paths = |names: &[&str]| names.iter().map(|name| folder.join(name)).collect();
    let expected = Files {
        swift: paths(&["Bundle.swift", "Views/Streak.swift"]),
        catalogs: paths(&["Assets.xcassets"]),
        copied: paths(&["Data/Defaults.plist", "Data/words.json", "de.lproj"]),
    };
    for bundle in [
        json!("ios/Widgets"),
        json!({"folder":"ios/Widgets","product":"ShelfKit"}),
    ] {
        manifest.json["host"]["ios"]["widgetBundle"] = bundle;
        assert_eq!(
            files(app.path(), &manifest).unwrap().as_ref(),
            Some(&expected)
        );
    }
    let none = contract::Manifest::default();
    assert_eq!(files(app.path(), &none).unwrap(), None);
}

#[test]
fn a_bundle_that_cannot_be_built_is_refused_with_its_edit() {
    let swift = "ios/Widgets/Bundle.swift";
    let with = |key: &str| {
        let mut manifest = own();
        manifest[key] = json!([{"kind": "card"}]);
        manifest
    };
    let outside = json!({"host": {"ios": {"widgetBundle": "../Widgets"}}});
    for (manifest, files, said) in [
        (own(), &[][..], "holds no Swift file"),
        (own(), &["ios/Widgets/words.json"], "holds no Swift file"),
        (own(), &[swift, "ios/Widgets/a.metal"], "does not compile"),
        (own(), &[swift, "ios/Widgets/Assets.car"], "Rename this one"),
        (
            own(),
            &[swift, "ios/Widgets/_CodeSignature/x.json"],
            "Rename this one",
        ),
        (
            own(),
            &[swift, "ios/Widgets/notes.METAL"],
            "does not compile",
        ),
        (
            own(),
            &[swift, "ios/Widgets/en.lproj/Labels.xcstrings"],
            "does not compile",
        ),
        (
            own(),
            &[swift, "ios/Widgets/exactwidgets"],
            "Rename this one",
        ),
        (
            own(),
            &[swift, "ios/Widgets/a/i.png", "ios/Widgets/b/i.png"],
            "Rename one",
        ),
        (with("widgets"), &[swift], "Move the widgets into"),
        (
            with("live_activities"),
            &[swift],
            "Move the live_activities into",
        ),
        (with("controls"), &[swift], "Move the controls into"),
        (
            json!({"host": {"ios": {"widgetBundle": "ios/Widgets"}}, "controls": []}),
            &[swift],
            "Move the controls into",
        ),
        (outside, &[swift], "../Widgets"),
    ] {
        let (app, mut manifest) = app(manifest, files);
        let folder = manifest.json["host"]["ios"]["widgetBundle"].clone();
        for bundle in [
            folder.clone(),
            json!({"folder":folder,"product":"ShelfKit"}),
        ] {
            manifest.json["host"]["ios"]["widgetBundle"] = bundle;
            let error = check(app.path(), &manifest).unwrap_err().to_string();
            assert!(error.contains(said), "{error}");
        }
    }
}

#[test]
fn check_and_build_refuse_a_missing_widget_product_before_linking() {
    let (app, manifest) = app(
        json!({"app":{"id":"org.example.shelf","name":"Shelf"},
            "host":{"ios":{"widgetBundle":{"folder":"Widgets","product":"MissingKit"}}}}),
        &["Widgets/Bundle.swift"],
    );
    fs::write(app.path().join("app.json"), manifest.json.to_string()).unwrap();
    fs::write(
        app.path().join("app.contract"),
        "component App:\n  view:\n    text \"Shelf\"\n",
    )
    .unwrap();
    let compiled =
        contract::compile_path_ported_for_target(&app.path().join("app.contract"), "ios").unwrap();
    let contract::PortCompiled::Ordinary(plan, _) = compiled else {
        panic!("expected ordinary plan");
    };
    let errors = crate::admit::admit_ios_plan(&plan, app.path(), false).unwrap_err();
    let [refusal] = errors.as_slice() else {
        panic!("{errors:?}");
    };
    let error = account_origin::tests::admit_origin(
        app.path(),
        &manifest,
        BuildAction::LinkPath {
            core: true,
            out: None,
        },
        Options::development(true),
        false,
    )
    .err()
    .expect("build admitted MissingKit")
    .to_string();
    assert!(error.contains(&refusal.message), "{error}");
    assert!(
        error.contains("host.ios.widgetBundle.product")
            && error.contains("MissingKit")
            && error.contains("ios/SDK/"),
        "{error}"
    );
}

#[cfg(unix)]
#[test]
fn a_link_out_of_the_folder_is_refused() {
    let (app, manifest) = app(own(), &["ios/Widgets/Bundle.swift", "notes.json"]);
    let catalog = app.path().join("ios/Widgets/Assets.xcassets");
    fs::create_dir(&catalog).unwrap();
    let link = catalog.join("notes.json");
    std::os::unix::fs::symlink(app.path().join("notes.json"), link).unwrap();
    let error = check(app.path(), &manifest).unwrap_err().to_string();
    assert!(error.contains("follows no symbolic link"), "{error}");
}

#[test]
fn a_prebuilt_host_cannot_embed_an_apps_widget_bundle() {
    let fixture = crate::root().join("apple/tool/tests/fixtures/widget-bundle");
    let error = resident::admit_manifest(&fixture)
        .err()
        .unwrap()
        .to_string();
    assert!(error.contains("host.ios.widgetBundle"), "{error}");
}

#[test]
#[ignore = "daily: builds an iOS simulator app"]
fn the_folder_is_packaged_as_the_apps_extension() -> Result<()> {
    let source = crate::root().join("apple/tool/tests/fixtures/widget-bundle/app.contract");
    let product = build_path(Options::development(true), "widget-bundle", &source, true)?;
    let extension = product.bundle.join(EXTENSION);
    for name in [NAME, "Assets.car"] {
        assert!(extension.join(name).is_file(), "{name}");
    }
    assert_eq!(
        fs::read_to_string(extension.join("ShelfKit_ShelfKit.bundle/empty.txt"))?,
        "No book yet"
    );
    let group = b"<string>group.org.example.shelf</string>";
    for executable in [product.executable, extension.join(NAME)] {
        let bytes = fs::read(&executable)?;
        assert!(
            bytes.windows(group.len()).any(|w| w == group),
            "{}",
            executable.display()
        );
    }
    let info = extension.join("Info.plist").display().to_string();
    let info = run("plutil", &strings(&["-convert", "json", "-o", "-", &info]))?;
    let info: Value = serde_json::from_str(&info).unwrap();
    assert_eq!(info["CFBundleIdentifier"], "org.example.shelf.widgets");
    let point = &info["NSExtension"]["NSExtensionPointIdentifier"];
    assert_eq!(point, "com.apple.widgetkit-extension");
    Ok(())
}

#[test]
fn mac_widgets_register_the_launch_scheme_and_require_sources() {
    let (dir, _) = app(own(), &[]);
    let plan = contract::compile("component App:\n  view:\n    text \"Shelf\"\n").unwrap();
    let resolve = || native_views::local::macos(&plan, dir.path());
    assert!(resolve().unwrap().url_schemes().is_empty());
    fs::write(dir.path().join("app.json"), r#"{"app":{"name":"Shelf","id":"org.example.shelf"},"host":{"macos":{"widgetBundle":"Widgets"}}}"#).unwrap();
    assert!(resolve().unwrap_err().contains("host.macos.widgetBundle"));
    fs::create_dir(dir.path().join("Widgets")).unwrap();
    fs::write(dir.path().join("Widgets/Shelf.swift"), "").unwrap();
    let packages = resolve().unwrap();
    assert_eq!(packages.url_schemes(), ["exact3"]);
    assert!(packages.opens_window_routes());
    fs::write(
        dir.path().join("app.json"),
        r#"{"app":{"name":"Shelf","id":"org.example.shelf"},"host":{"macos":{"widgetBundle":""}}}"#,
    )
    .unwrap();
    assert!(resolve().unwrap_err().contains("/host/macos/widgetBundle"));
}
