use std::fs;

const LIB: &str = "modules/meter/windows/lib.rs";
const MODULE: &str = "modules/meter/module.contract";
const READ: &str = "module:\n  async read() -> string\n";

/// Compile an app of one module, and take the identity of its program.
fn compiled(manifest: &str, files: &[(&str, &str)]) -> Result<Option<String>, String> {
    let app = tempfile::tempdir().unwrap();
    let manifest = format!(r#"{{"packages":["local/meter"],"app":{{"name":"Meter",{manifest}}}"#);
    for (name, text) in [("app.json", &*manifest)].iter().chain(files) {
        let path = app.path().join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }
    super::super::compile(app.path(), true).map(|package| package.app.providers)
}

fn page(label: &str, show: bool) -> String {
    format!(
        r#"use read from "local/meter"
component App:
  view:
    Panel(show={show})
component Panel(show: bool):
  mutation reading as shape string
  action start:
    send reading = read()
  view:
    column:
      if show:
        button "{label}" press=start
"#
    )
}

#[test]
fn seeded_the_identity_follows_the_app_and_its_providers() {
    let identity = |id: &str, label: &str, provider: &str| {
        let files = [
            ("app.contract", &*page(label, true)),
            (MODULE, READ),
            (LIB, provider),
        ];
        let identity = compiled(&format!(r#""id":"{id}"}}"#), &files).unwrap();
        identity.expect("a program of its own")
    };
    let first = identity("org.exact.one", "Read", "// one");
    assert_eq!(identity("org.exact.one", "Again", "// one"), first);
    assert_ne!(identity("org.exact.two", "Read", "// one"), first);
    assert_ne!(identity("org.exact.one", "Read", "// two"), first);
}

#[test]
fn seeded_a_module_is_checked_where_the_page_never_shows_it() {
    let id = r#""id":"org.exact.one"}"#;
    let hidden = [("app.contract", &*page("Read", false)), (MODULE, READ)];
    let error = compiled(id, &hidden).unwrap_err();
    assert!(error.contains(LIB), "{error}");

    let linked = format!(r#"{id},"link":["local/meter"]"#);
    let files = [
        (
            "app.contract",
            "component App:\n  view:\n    text \"Hello\"\n",
        ),
        (
            MODULE,
            "module:\n  view meter-dial:\n    prop paused: boolean = true\n",
        ),
        (LIB, ""),
    ];
    let error = compiled(&linked, &files).unwrap_err();
    assert!(error.contains("cannot show the native views"), "{error}");
}

#[test]
fn seeded_a_shared_rust_provider_brings_its_crates() {
    const SHARED: &str = "modules/meter/rust/lib.rs";
    let id = r#""id":"org.exact.one"}"#;
    let action = page("Read", true);
    let compiled = |page: &str, declaration, others: &[(&str, &str)]| {
        let mut files = vec![
            ("app.contract", page),
            (MODULE, declaration),
            (SHARED, "compile_error!()"),
            (
                "modules/meter/rust/Cargo.toml",
                "[package]\nname = \"meter\"\n",
            ),
        ];
        files.extend(others);
        compiled(id, &files)
    };
    let lock = |text| ("modules/meter/rust/Cargo.lock", text);
    let error = compiled(&action, READ, &[]).unwrap_err();
    assert!(error.contains("Cargo.toml needs a lock"), "{error}");

    let first = compiled(&action, READ, &[lock("version = 4\n")]).unwrap();
    assert!(first.is_some());
    let other = compiled(&action, READ, &[lock("version = 3\n")]).unwrap();
    assert_ne!(first, other);
    // A provider for Windows alone comes first, and reads no lock.
    assert_ne!(first, compiled(&action, READ, &[(LIB, "")]).unwrap());

    let resource = r#"use read from "local/meter"
component App:
  resource value = read() as shape string
  view:
    text "Read"
"#;
    let stream = "module:\n  stream read: string latest-value\n";
    let streamed = compiled(resource, stream, &[lock("version = 4\n")]).unwrap();
    assert!(streamed.is_some_and(|digest| Some(digest) != first));
    let present = READ.replace("async", "present");
    let error = compiled(&action, &present, &[lock("version = 4\n")]).unwrap_err();
    assert!(error.contains("Windows runs"), "{error}");
}

#[test]
fn windows_modules_leave_cargo_room_for_import_libraries() {
    use super::module_builds;
    let temp = tempfile::tempdir().unwrap();
    let local = temp.path();
    let builds = |root: &std::path::Path| module_builds(root, Some(local)).unwrap();
    let short = std::path::Path::new("app");
    assert_eq!(builds(short).0, short.join("target/exact-windows/modules"));
    let app = local.join("a".repeat(112));
    let (first, lease) = builds(&app);
    assert!(lease.is_some());
    assert!(first.starts_with(local.join("exact/windows")));
    drop(lease);
    assert_ne!(first, builds(&local.join("b".repeat(112))).0);
    assert_eq!(builds(&app).0, first);
    for unusable in [None, Some(short), Some(app.as_path())] {
        let (folder, lease) = module_builds(&app, unusable).unwrap();
        assert!(lease.is_none());
        assert_eq!(folder, app.join("target/exact-windows/modules"));
    }
}

#[test]
fn a_copy_without_an_image_node_packages_the_picture_and_its_provider() {
    let root = contract::root::checkout().join("modules/packages/clipboard/tests/image");
    let package = super::super::compile(&root, false).unwrap();
    let (_, _, art) = exact_windows_api::decode(&package.bytes, package.runner).unwrap();
    let path = "assets/badge.png";
    assert_eq!(art.pictures[path], fs::read(root.join(path)).unwrap());
    let (stage, _) = package.modules.unwrap();
    let schema: exact_module_schema::ModuleSchema =
        serde_json::from_slice(&stage.files[super::IMAGE]).unwrap();
    assert_eq!(schema.operations.len(), 1);
    assert_eq!(schema.operations[0].name, "writeImage");
}

#[test]
fn only_copy_sources_use_the_clipboard_limits() {
    let fixture = contract::root::checkout().join("modules/packages/clipboard/tests/image");
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path();
    fs::copy(fixture.join("app.json"), root.join("app.json")).unwrap();
    fs::create_dir(root.join("assets")).unwrap();
    let file = root.join("assets/badge.png");
    fs::copy(fixture.join("assets/badge.png"), &file).unwrap();
    let page = fs::read_to_string(fixture.join("app.contract"))
        .unwrap()
        .replace("component App:", "component App:\n  state first = true")
        .replace(
            r#""assets/badge.png""#,
            r#"(first ? "./assets/badge.png" : "assets/other.png")"#,
        );
    fs::copy(&file, root.join("assets/other.png")).unwrap();
    let compile = |text: &str| {
        fs::write(
            root.join("app.contract"),
            format!("{page}      text \"{text}\"\n"),
        )
        .unwrap();
        super::super::compile(root, false)
    };
    let unrelated = compile("assets/example.png").err();
    let mut bytes = Vec::new();
    png::Encoder::new(&mut bytes, 2500, 2000)
        .write_header()
        .unwrap()
        .write_image_data(&vec![0; 5_000_000])
        .unwrap();
    fs::write(&file, &bytes).unwrap();
    fs::write(root.join("assets/unused.png"), &bytes).unwrap();
    let large = compile("assets/unused.png");
    assert!(
        unrelated.is_none() && large.is_ok(),
        "{unrelated:?} {:?}",
        large.as_ref().err()
    );
    let package = large.unwrap();
    let (_, _, art) = exact_windows_api::decode(&package.bytes, package.runner).unwrap();
    assert_eq!(art.pictures.len(), 2);
    assert_eq!(art.pictures["assets/badge.png"], bytes);
    fs::File::create(file)
        .unwrap()
        .set_len((64 << 20) + 1)
        .unwrap();
    assert!(compile("example").err().unwrap().contains("64 MiB"));
}

#[test]
#[ignore = "builds two generated Windows programs with Cargo"]
fn generated_clipboard_programs_compile_with_and_without_a_surface() {
    let source = contract::root::checkout();
    let root = source.join("modules/packages/clipboard/tests/image");
    let package = super::super::compile(&root, false).unwrap();
    let (stage, _) = package.modules.unwrap();
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    for file in ["Cargo.lock", "rust-toolchain.toml"] {
        fs::copy(source.join(file), dir.join(file)).unwrap();
    }
    for surface in [None, Some([1; 32])] {
        let (files, manifest) =
            super::program(&stage, &source, package.runner, "picture", &[], surface).unwrap();
        assert!(manifest.contains("clipboard-image"));
        assert_eq!(manifest.contains("surfaces"), surface.is_some());
        fs::write(dir.join("Cargo.toml"), manifest).unwrap();
        for (path, bytes) in files.files {
            let file = dir.join(path);
            fs::create_dir_all(file.parent().unwrap()).unwrap();
            fs::write(file, bytes).unwrap();
        }
        assert!(std::process::Command::new(env!("CARGO"))
            .args(["check", "--offline", "--manifest-path"])
            .arg(dir.join("Cargo.toml"))
            .status()
            .unwrap()
            .success());
    }
}
