//! What the build of a Rust provider may read, and what its library names.
use super::*;
use crate::local::rust::{
    build::{recorded, variables, Provider},
    inputs,
};
use std::collections::BTreeMap;

fn provider(app: &Path, others: &[&str]) -> Provider {
    let dir = app.join("modules/notes/rust");
    fs::create_dir_all(&dir).unwrap();
    fs::write(dir.join("lib.rs"), "").unwrap();
    let mut inputs = inputs(dir.parent().unwrap()).unwrap();
    inputs.extend(others.iter().map(PathBuf::from));
    Provider::new(dir, inputs).unwrap()
}

#[test]
fn cargo_gets_only_the_variables_that_it_needs() {
    let kept = |windows| {
        let names = [
            "Cargo_Home",
            "http_proxy",
            "LIB",
            "MY_TOKEN",
            "Path",
            "PATH",
            "RUSTUP_TOOLCHAIN",
            "rustup_toolchain",
            "UserProfile",
        ];
        let all = names.map(|name| (name.into(), "".into()));
        variables(all.into_iter(), windows)
            .into_keys()
            .collect::<Vec<_>>()
    };
    assert_eq!(kept(false), ["PATH", "http_proxy"]);
    assert_eq!(
        kept(true),
        ["CARGO_HOME", "HTTP_PROXY", "LIB", "PATH", "USERPROFILE"]
    );
}

#[test]
fn the_app_names_no_folder_of_the_developer() {
    let app = App::new();
    // The developer's own folder can be the one that holds the app and its crates.
    let home = app.0.canonicalize().unwrap();
    let home = home.parent().unwrap().display().to_string();
    let flags = provider(&app.0, &[&format!("{home}/words/Cargo.toml")]).shorter_paths(
        "/target".as_ref(),
        "/rust",
        &[("HOME".into(), home.clone().into())].into(),
    );
    let source = format!("--remap-path-prefix={home}=");
    let rules = flags.unwrap();
    let mut rules = rules
        .split('\u{1f}')
        .filter(|rule| rule.starts_with(&source));
    assert_eq!(rules.next_back(), Some(&*source));

    let provider = provider(&app.0, &["/crates/words/Cargo.toml"]);
    let variables = [("HOME", "/developer"), ("CARGO_HOME", "/cache")];
    let flags = provider.shorter_paths(
        "/developer/target".as_ref(),
        "/toolchains/stable",
        &variables
            .map(|(name, value)| (name.into(), value.into()))
            .into(),
    );
    let expected = [
        "/=",
        "/cache=cargo",
        "/developer=~",
        "/developer/target=target",
        "/toolchains/stable=rust",
    ]
    .map(|folder| format!("--remap-path-prefix={folder}"));
    assert_eq!(flags.unwrap(), expected.join("\u{1f}"));
}

#[test]
fn the_lock_covers_a_crate_that_cargo_downloads() {
    let app = App::new();
    let provider = provider(&app.0, &[]);
    let record = app.0.join("notes.d");
    fs::write(&record, "").unwrap();
    let variables = [("CARGO_HOME".into(), "/cache".into())].into();
    let check = |source: &str| {
        let row = serde_json::json!({
            "reason": "compiler-artifact",
            "target": { "src_path": source },
        });
        provider.check_inputs(&record, &row.to_string(), "/stage".as_ref(), &variables)
    };
    check("/cache/registry/src/index/words/lib.rs").unwrap();
    check("/cache/git/checkouts/words/lib.rs").unwrap();
    assert!(check("/cache/words/lib.rs").is_err());
}

#[test]
fn a_build_reads_nothing_else_through_its_own_folder() {
    let root = App::new();
    let app = root.0.canonicalize().unwrap();
    let provider = provider(&app, &[]);
    let out = app.join("target/out");
    fs::create_dir_all(out.join("links/.exact")).unwrap();
    root.file("target/out/words.rs", "");
    root.file("target/out/folder/words.rs", "");
    for (link, to) in [
        ("target/out/notes", "../../modules/notes/rust"),
        ("target/out/later.rs", "../../absent.rs"),
        // The first of these leads out of the build's folder, and the other one back.
        ("target/out/links/.exact/choice.rs", "../../../../choice.rs"),
        ("choice.rs", "target/out/words.rs"),
    ] {
        std::os::unix::fs::symlink(to, app.join(link)).unwrap();
    }
    let check = |path: &Path| {
        let record = app.join("notes.d");
        fs::write(&record, format!("notes.a: {}\n", path.display())).unwrap();
        provider.check_inputs(&record, "", &app.join("stage"), &BTreeMap::new())
    };
    for path in ["words.rs", "absent.rs", "folder", "../out/words.rs"] {
        check(&out.join(path)).unwrap();
    }
    let source = "modules/notes/rust/lib.rs";
    check(&app.join(source)).unwrap();
    let above = app.parent().unwrap();
    let back = above.join("..").join(above.file_name().unwrap());
    for path in [
        // Cargo leaves nothing of a path to its own base folder.
        PathBuf::new(),
        out.join("notes/lib.rs"),
        out.join("later.rs"),
        out.join("links/.exact/choice.rs"),
        out.join("links"),
        out.join("../..").join(source),
        out.join("absent/../../..").join(source),
        out.join("../../modules/../target/out/words.rs"),
        out.join("notes/../../../target/out/words.rs"),
        app.join("modules/../target/out/words.rs"),
        back.join(app.file_name().unwrap()).join(source),
    ] {
        assert!(check(&path).is_err(), "{}", path.display());
    }
}

#[test]
fn a_build_record_names_each_file_it_read() {
    let record = "/out/lib.a: /app/my\\ module/lib.rs /app/data.json\n\n/app/data.json:\n";
    let files: Vec<_> = recorded(record).collect();
    assert_eq!(
        files,
        ["/app/my module/lib.rs", "/app/data.json"].map(PathBuf::from)
    );
}
