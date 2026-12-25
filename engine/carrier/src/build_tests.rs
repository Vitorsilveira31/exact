use super::*;
use std::fs;

fn temp_fixture(label: &str) -> PathBuf {
    let dir = std::env::temp_dir().join(format!(
        "exact-carrier-cache-{}-{label}",
        std::process::id()
    ));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(&dir).unwrap();
    dir
}

struct Fixture {
    root: PathBuf,
    tree: PathBuf,
    data: PathBuf,
    shared: PathBuf,
    leaf: PathBuf,
    dev_dep: PathBuf,
    cargo_home: PathBuf,
}

impl Fixture {
    fn new(label: &str) -> Self {
        let root = temp_fixture(label);
        let tree = root.join("tree");
        let carrier = tree.join("engine/carrier");
        let patched = tree.join("vendor/patched");
        let app = root.join("app");
        let data = app.join("data");
        let shared = app.join("shared");
        let leaf = app.join("leaf");
        let dev_dep = app.join("dev-only");
        let cargo_home = root.join("cargo-home");
        for dir in [
            &carrier,
            &patched,
            &data,
            &shared,
            &leaf,
            &dev_dep,
            &cargo_home,
        ] {
            fs::create_dir_all(dir.join("src")).unwrap();
        }
        fs::write(
            tree.join("Cargo.toml"),
            "[workspace]\n[patch.crates-io]\npatched = { path = \"vendor/patched\" }\n",
        )
        .unwrap();
        fs::write(tree.join("Cargo.lock"), "version = 4\n").unwrap();
        fs::write(
            tree.join("rust-toolchain.toml"),
            "[toolchain]\nchannel = \"1.85.0\"\n",
        )
        .unwrap();
        fs::write(
            carrier.join("Cargo.toml"),
            "[package]\nname = \"exact-engine-carrier\"\nversion = \"0.1.0\"\n",
        )
        .unwrap();
        fs::write(carrier.join("src/lib.rs"), "pub fn serve() {}\n").unwrap();
        fs::write(
            patched.join("Cargo.toml"),
            "[package]\nname = \"patched\"\nversion = \"0.1.0\"\n",
        )
        .unwrap();
        fs::write(patched.join("src/lib.rs"), "pub fn patched() {}\n").unwrap();
        fs::write(
            leaf.join("Cargo.toml"),
            "[package]\nname = \"leaf\"\nversion = \"0.1.0\"\n",
        )
        .unwrap();
        fs::write(leaf.join("src/lib.rs"), "pub fn leaf() -> u32 { 1 }\n").unwrap();
        fs::write(
            shared.join("Cargo.toml"),
            "[package]\nname = \"shared\"\nversion = \"0.1.0\"\n\n[dependencies.leaf]\npath = \"../leaf\"\n",
        )
        .unwrap();
        fs::write(shared.join("src/lib.rs"), "pub fn shared() -> u32 { 1 }\n").unwrap();
        fs::write(
            dev_dep.join("Cargo.toml"),
            "[package]\nname = \"dev-only\"\nversion = \"0.1.0\"\n",
        )
        .unwrap();
        fs::write(dev_dep.join("src/lib.rs"), "pub fn dev() {}\n").unwrap();
        fs::write(
            data.join("Cargo.toml"),
            concat!(
                "[package]\nname = \"app-data\"\nversion = \"0.1.0\"\n\n",
                "[dependencies]\nshared = { path = \"../shared\" }\n\n",
                "[dev-dependencies]\ndev-only = { path = \"../dev-only\" }\n"
            ),
        )
        .unwrap();
        fs::write(
            data.join("src/lib.rs"),
            "pub struct AppData;\nimpl DataSource for AppData {}\n",
        )
        .unwrap();
        Self {
            root,
            tree,
            data,
            shared,
            leaf,
            dev_dep,
            cargo_home,
        }
    }

    fn digest(&self, extra_env: &[(&str, &str)]) -> Result<String, String> {
        let mut env = BTreeMap::new();
        env.insert(
            OsString::from("CARGO_HOME"),
            self.cargo_home.as_os_str().to_owned(),
        );
        for (k, v) in extra_env {
            env.insert(OsString::from(k), OsString::from(v));
        }
        let inputs = Inputs::read(&self.data, "app-data", &self.tree, &env, false)?;
        carrier_digest(
            &inputs,
            "AppData",
            false,
            &self.tree,
            &env,
            Some((1234, None)),
        )
    }
}

impl Drop for Fixture {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.root);
    }
}

#[test]
fn cache_key_preserves_length_framing_across_blocks() {
    let mut hash = CacheKey::default();
    for bytes in [
        b"exact-carrier-v2".as_slice(),
        &[],
        &[1; 55],
        &[2; 64],
        &[3; 65],
    ] {
        hash.frame(bytes);
    }
    assert_eq!(
        hash.finish(),
        "ec87c5daa99a5d5cf2d728072ca971bc34b6cf395cfca15badf49854a9c57a2c"
    );
}

#[test]
fn carrier_inputs_use_cargos_paths_with_literal_and_escaped_names() {
    let tree = Path::new(r"checkout with a backslash\win");
    let manifest = "[patch.crates-io]\ncrate_a = {path='vendor/a'}\n";
    let data = tree.join("app with spaces").join("data");
    let app = Path::new("wallet");
    let own = "[patch.crates-io]\ncrate_a = {path='other'}\ncrate_b = {path='b'}\n";
    let patched = [(manifest.to_owned(), tree), (own.to_owned(), app)];
    let carrier = carrier_manifest(&data, "my-data", tree, &patched).unwrap();
    let parsed = carrier.parse::<toml::Table>().unwrap();
    let deps = &parsed["dependencies"];
    assert_eq!(Path::new(deps["app-data"]["path"].as_str().unwrap()), data);
    assert_eq!(
        Path::new(deps["exact-engine-carrier"]["path"].as_str().unwrap()),
        tree.join("engine/carrier")
    );
    let patch = |name: &str| {
        let path = &parsed["patch"]["crates-io"][name]["path"];
        PathBuf::from(path.as_str().unwrap())
    };
    assert_eq!(patch("crate_a"), tree.join("vendor/a"));
    assert_eq!(patch("crate_b"), app.join("b"));
}

#[test]
fn an_empty_cargo_home_does_not_use_the_data_directory_as_cargo_home() {
    let f = Fixture::new("cargo-home");
    let empty = [("CARGO_HOME", "")];
    let explicit = [("CARGO_HOME", ".")];
    let default_before = f.digest(&empty).unwrap();
    let local_before = f.digest(&explicit).unwrap();
    let covered = |env: &[(&str, &str)]| {
        let env = env
            .iter()
            .map(|(name, value)| (name.into(), value.into()))
            .collect();
        let inputs = Inputs::read(&f.data, "app-data", &f.tree, &env, false).unwrap();
        inputs
            .files
            .contains(&f.data.canonicalize().unwrap().join("config.toml"))
    };
    fs::write(f.data.join("config.toml"), "[build]\njobs = 2\n").unwrap();
    assert!(!covered(&empty));
    assert!(covered(&explicit));
    assert_ne!(f.digest(&empty).unwrap(), default_before);
    assert_ne!(f.digest(&explicit).unwrap(), local_before);
}

#[test]
fn carrier_digest_tracks_env_configs_external_deps_and_workspace_files() {
    let f = Fixture::new("inputs");
    let baseline = f.digest(&[]).unwrap();

    // Ambient Cargo/rustc environment flags change the digest.
    for (k, v) in [
        ("RUSTFLAGS", "--cfg custom"),
        ("CARGO_ENCODED_RUSTFLAGS", "--cfg\x1fcustom"),
        ("CARGO_BUILD_RUSTFLAGS", "--cfg custom"),
        ("CARGO_PROFILE_DEV_OPT_LEVEL", "3"),
        ("RUSTC", "/tmp/custom-rustc"),
        ("RUSTC_WRAPPER", "/tmp/wrapper"),
    ] {
        assert_ne!(
            f.digest(&[(k, v)]).unwrap(),
            baseline,
            "{k} must change the carrier digest"
        );
    }

    // Removed env vars do not change the digest.
    assert_eq!(
        f.digest(&[("CARGO_TARGET_DIR", "/tmp/t")]).unwrap(),
        baseline
    );
    assert_eq!(f.digest(&[("CARGO_BUILD_JOBS", "4")]).unwrap(), baseline);

    // Editing a dev-dependency does not change the digest.
    fs::write(f.dev_dep.join("src/lib.rs"), "pub fn dev_changed() {}\n").unwrap();
    assert_eq!(f.digest(&[]).unwrap(), baseline);

    // Editing a direct external path dependency changes the digest.
    fs::write(
        f.shared.join("src/lib.rs"),
        "pub fn shared() -> u32 { 2 }\n",
    )
    .unwrap();
    let after_shared = f.digest(&[]).unwrap();
    assert_ne!(after_shared, baseline);

    // Editing a transitive path dependency changes the digest.
    fs::write(f.leaf.join("src/lib.rs"), "pub fn leaf() -> u32 { 2 }\n").unwrap();
    let after_leaf = f.digest(&[]).unwrap();
    assert_ne!(after_leaf, after_shared);

    // Editing workspace Cargo.lock and rust-toolchain.toml changes the digest.
    fs::write(f.tree.join("Cargo.lock"), "version = 4\n# updated\n").unwrap();
    let after_lock = f.digest(&[]).unwrap();
    assert_ne!(after_lock, after_leaf);

    fs::write(
        f.tree.join("rust-toolchain.toml"),
        "[toolchain]\nchannel = \"1.86.0\"\n",
    )
    .unwrap();
    let after_toolchain = f.digest(&[]).unwrap();
    assert_ne!(after_toolchain, after_lock);

    // Cargo config files in $CARGO_HOME, data/.cargo, and cwd/.cargo change the digest.
    fs::write(
        f.cargo_home.join("config.toml"),
        "[profile.dev]\nopt-level = 2\n",
    )
    .unwrap();
    let after_home_cfg = f.digest(&[]).unwrap();
    assert_ne!(after_home_cfg, after_toolchain);

    fs::create_dir_all(f.data.join(".cargo")).unwrap();
    fs::write(
        f.data.join(".cargo/config.toml"),
        "[build]\nrustflags = []\n",
    )
    .unwrap();
    let after_data_cfg = f.digest(&[]).unwrap();
    assert_ne!(after_data_cfg, after_home_cfg);

    fs::write(f.data.join("rust-toolchain"), "1.86.0").unwrap();
    let after_own_toolchain = f.digest(&[]).unwrap();
    assert_ne!(after_own_toolchain, after_data_cfg);
}

#[test]
fn carrier_digest_tracks_the_workspace_and_lock_of_the_app() {
    let f = Fixture::new("workspace");
    let app = f.data.parent().unwrap();
    let workspace = |paths: &str| {
        let text = format!("[workspace]\nmembers = [\"data\"]\n[workspace.dependencies]\n{paths}");
        fs::write(app.join("Cargo.toml"), text).unwrap();
    };
    workspace("shared = { path = \"shared\" }\n");
    fs::write(
        f.data.join("Cargo.toml"),
        "[package]\nname = \"app-data\"\nversion = \"0.1.0\"\n[dependencies]\nshared.workspace = true\n",
    )
    .unwrap();
    let mut last = f.digest(&[]).unwrap();
    let mut changed = |what: &str| {
        let next = f.digest(&[]).unwrap();
        assert_ne!(next, last, "{what}");
        last = next;
    };
    fs::write(f.leaf.join("src/lib.rs"), "pub fn leaf() -> u32 { 3 }\n").unwrap();
    changed("a crate that the workspace shares");
    fs::write(app.join("Cargo.lock"), "version = 4\n").unwrap();
    changed("the lock of the workspace");
    workspace("shared = { path = \"leaf\", package = \"leaf\" }\n");
    changed("the manifest of the workspace");
}

#[test]
fn a_lock_refusal_names_the_crate_and_the_command() {
    let f = Fixture::new("refusal");
    let read = || Inputs::read(&f.data, "app-data", &f.tree, &BTreeMap::new(), false).unwrap();
    let manifest = f.data.canonicalize().unwrap().join("Cargo.toml");
    let manifest = manifest.display();
    let row = |name: &str, version: &str| {
        format!(
            "[[package]]\nname = \"{name}\"\nversion = \"{version}\"\nsource = \"registry+x\"\n"
        )
    };
    let refusal = |added: &str, cached: bool| {
        let tries = std::cell::RefCell::new(Vec::new());
        let why = read()
            .complete_lock(&f.root, |offline| {
                tries.borrow_mut().push(offline);
                if offline && !cached {
                    return Err("not in the cache".into());
                }
                fs::write(f.root.join("Cargo.lock"), added).unwrap();
                Ok(())
            })
            .unwrap_err();
        (why, tries.into_inner())
    };
    let (why, tries) = refusal(&row("curve", "0.4.1"), true);
    let command = format!("cargo generate-lockfile --manifest-path {manifest}");
    assert!(
        why.contains("curve 0.4.1") && why.ends_with(&command),
        "{why}"
    );
    assert_eq!(tries, [true]);

    fs::write(f.data.join("Cargo.lock"), row("json", "1.0.2")).unwrap();
    let added = row("curve", "0.4.1") + &row("point", "0.1.0");
    let (why, tries) = refusal(&added, true);
    let command = format!("cargo update --workspace --manifest-path {manifest}");
    assert!(
        why.contains("curve 0.4.1 and 1 more") && why.ends_with(&command),
        "{why}"
    );
    // The network cannot add to a lock that Cargo completed without it.
    assert_eq!(tries, [true]);
    assert_eq!(refusal(&added, false), (why, vec![true, false]));
    let (why, _) = refusal(&row("json", "1.0.9"), true);
    assert!(why.ends_with("json@1.0.2 --precise 1.0.9"), "{why}");
}

#[test]
fn a_kept_carrier_needs_a_whole_record_of_the_same_files() {
    let f = Fixture::new("record");
    let (flag, dir) = (f.root.join("flag"), f.root.join("kept"));
    let builds = std::cell::Cell::new(0);
    let start = || {
        let compile = |_: &Path, _: &Path| {
            builds.set(builds.get() + 1);
            let product = f.root.join("product");
            fs::write(&product, "carrier").unwrap();
            Ok((product, BTreeSet::from([flag.clone()])))
        };
        build_cached(&f.root, &dir, compile).unwrap();
        builds.get()
    };
    assert_eq!([start(), start()], [1, 1]);
    fs::write(&flag, "").unwrap();
    assert_eq!([start(), start()], [2, 2], "an empty file is there");
    // What a session sees while another one writes the record, or after that one was stopped.
    let record = fs::read(dir.join(OTHERS)).unwrap();
    fs::write(dir.join(OTHERS), &record[..record.len() / 2]).unwrap();
    assert_eq!([start(), start()], [3, 3], "half a record");
}

#[test]
fn carrier_digest_uses_framed_hashing_and_fails_closed_on_missing_dep() {
    let f1 = Fixture::new("frame-a");
    let f2 = Fixture::new("frame-b");
    fs::write(f1.data.join("ab"), b"c").unwrap();
    fs::write(f2.data.join("a"), b"bc").unwrap();
    assert_ne!(f1.digest(&[]).unwrap(), f2.digest(&[]).unwrap());

    // Missing path dependency fails closed instead of silently hashing empty.
    fs::remove_dir_all(&f1.shared).unwrap();
    assert!(f1.digest(&[]).is_err());

    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        let unreadable = f2.data.join("src/secret.rs");
        fs::write(&unreadable, b"pub const X: u8 = 1;").unwrap();
        fs::set_permissions(&unreadable, fs::Permissions::from_mode(0o000)).unwrap();
        let res = f2.digest(&[]);
        let still_readable = fs::read(&unreadable).is_ok();
        fs::set_permissions(&unreadable, fs::Permissions::from_mode(0o644)).unwrap();
        if !still_readable {
            assert!(res.is_err(), "unreadable source file must fail closed");
        }
    }
}

#[cfg(unix)]
#[test]
fn a_private_drawing_worker_pins_the_selected_data_directory() {
    use std::os::unix::fs::symlink;
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    let target = temp.path().join("build");
    fs::create_dir(&app).unwrap();
    let select = |name: &str| {
        let directory = temp.path().join(name);
        fs::create_dir_all(directory.join("src")).unwrap();
        fs::write(
            directory.join("Cargo.toml"),
            format!("[package]\nname='{name}'"),
        )
        .unwrap();
        fs::write(
            directory.join("src/lib.rs"),
            format!("impl DataSource for {name} {{}}"),
        )
        .unwrap();
        symlink(&directory, app.join("data")).unwrap();
        let (data, package, source) = drawing_module(&app).unwrap();
        assert_eq!(data, directory.canonicalize().unwrap());
        assert_eq!((package.as_str(), source.as_str()), (name, name));
        private_drawing_cache(&app, &data, &target).unwrap()
    };
    let first = select("First");
    assert_eq!(
        first,
        private_drawing_cache(&app, &app.join("data").canonicalize().unwrap(), &target).unwrap()
    );
    fs::remove_file(app.join("data")).unwrap();
    let second = select("Second");
    assert_ne!(first, second);
    assert!(first.starts_with(&target) && second.starts_with(&target));
}
