//! Session caches, byte identity and concurrent overlay isolation (LLP 1243.003 D1–D4).

use contract::CompileSession;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};

struct TempDir(PathBuf);
impl TempDir {
    fn new(label: &str) -> Self {
        static SEQ: AtomicU64 = AtomicU64::new(0);
        let id = SEQ.fetch_add(1, Ordering::Relaxed);
        let dir = std::env::temp_dir().join(format!(
            "exact3-inc-session-{label}-{}-{id}",
            std::process::id()
        ));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(&dir).unwrap();
        Self(dir)
    }
    fn path(&self) -> &Path {
        &self.0
    }
}
impl Drop for TempDir {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

fn write_multi_screen_app(dir: &Path, screens: usize) {
    let mut uses = String::new();
    let mut routes = String::from("routes nav\n");
    let view = String::from("component App\n  view\n    column\n      outlet\n");
    for i in 0..screens {
        let screen_file = format!("screen_{i}.contract");
        let comp = format!("Screen{i}");
        let route_name = format!("s{i}");
        let pattern = if i == 0 {
            "/".to_string()
        } else {
            format!("/s{i}")
        };
        uses.push_str(&format!("use {comp} from \"./{screen_file}\"\n"));
        routes.push_str(&format!("  {route_name} \"{pattern}\" {comp}\n"));
        let screen_src = format!(
            "component {comp}\n  state count = {i}\n  action inc\n    count = count + 1\n  view\n    column\n      text \"Screen {i}: ${{count}}\"\n      button \"+\" press=inc\n"
        );
        fs::write(dir.join(&screen_file), screen_src).unwrap();
    }
    let app_src = format!("{uses}\n{routes}\n{view}");
    fs::write(dir.join("app.contract"), app_src).unwrap();
}

/// W10 (`1243.003/warm-dev-and-preflight`): editing 1 file of a 128-screen app inside a warm
/// `CompileSession` parses **exactly 1** file (`file_misses == 1`, `file_hits == 128`) and
/// produces a `.plan` byte-for-byte identical to a fresh cold build.
#[test]
fn warm_session_parses_exactly_one_file_on_128_screen_edit_and_is_byte_identical() {
    let tmp = TempDir::new("w10-128");
    write_multi_screen_app(tmp.path(), 128);
    let entry = tmp.path().join("app.contract");

    let mut session = CompileSession::new();
    let cold_plan = session.compile_path(&entry).expect("cold compile");
    let cold_stats = session.cache_stats();
    assert_eq!(
        cold_stats.file_misses, 129,
        "cold compile parses 128 screens + app.contract"
    );
    assert_eq!(cold_stats.file_hits, 0);

    // Edit exactly 1 screen file (screen_42.contract) and rebuild in the same session.
    let edited_path = tmp.path().join("screen_42.contract");
    fs::write(
        &edited_path,
        "component Screen42\n  state count = 420\n  action inc\n    count = count + 2\n  view\n    column\n      text \"Edited Screen 42: ${count}\"\n      button \"+2\" press=inc\n",
    )
    .unwrap();

    session.reset_cache_stats();
    let warm_plan = session.compile_path(&entry).expect("warm compile");
    let warm_stats = session.cache_stats();
    assert_eq!(
        warm_stats.file_misses, 1,
        "1-file edit on 128-screen app must parse exactly 1 file (got {warm_stats:?})"
    );
    assert_eq!(
        warm_stats.file_hits, 128,
        "the 128 unchanged files must hit the Layer 1 cache (got {warm_stats:?})"
    );

    // Byte-for-byte identical to a completely fresh cold compile!
    let fresh_plan = CompileSession::new()
        .compile_path(&entry)
        .expect("fresh compile");
    assert_eq!(
        warm_plan.encode(),
        fresh_plan.encode(),
        "warm CompileSession plan must be byte-for-byte identical to a fresh build"
    );
    assert_ne!(
        warm_plan.encode(),
        cold_plan.encode(),
        "edit must actually change the compiled plan"
    );
}

/// W1 (`1243.003/incremental-byte-identity`): content-addressed invalidation holds across
/// inline `theme` edits, imported `fn`-body edits, `data` edits (even with unchanged file size),
/// cross-file `fn` name-collision edits, and failure-to-repair edits.
#[test]
fn warm_session_invalidates_honestly_across_theme_fn_collision_data_and_error_recovery() {
    let tmp = TempDir::new("w10-128");
    let entry = tmp.path().join("app.contract");
    let helper = tmp.path().join("helper.contract");
    let data_file = tmp.path().join("items.json");

    fs::write(&data_file, r#"["alpha","beta"]"#).unwrap();
    fs::write(&helper, "fn tag(s: string) -> string = `[${s}]`\n").unwrap();
    fs::write(
        &entry,
        "use tag from \"./helper.contract\"\ndata items: string[] from \"./items.json\"\ntheme\n  ink = #112233\ncomponent App\n  view\n    column\n      for it in items key=it\n        text tag(it) color=\"ink\"\n",
    )
    .unwrap();

    let mut session = CompileSession::new();
    let p0 = session.compile_path(&entry).expect("initial compile");
    let fresh0 = CompileSession::new().compile_path(&entry).unwrap();
    assert_eq!(p0.encode(), fresh0.encode());

    // 1. Imported fn-body edit.
    fs::write(&helper, "fn tag(s: string) -> string = `<${s}>`\n").unwrap();
    let p1 = session.compile_path(&entry).expect("after fn body edit");
    let fresh1 = CompileSession::new().compile_path(&entry).unwrap();
    assert_eq!(p1.encode(), fresh1.encode());
    assert_ne!(p1.encode(), p0.encode());

    // 2. Inline theme edit.
    fs::write(
        &entry,
        "use tag from \"./helper.contract\"\ndata items: string[] from \"./items.json\"\ntheme\n  ink = #445566\ncomponent App\n  view\n    column\n      for it in items key=it\n        text tag(it) color=\"ink\"\n",
    )
    .unwrap();
    let p2 = session
        .compile_path(&entry)
        .expect("after inline theme edit");
    let fresh2 = CompileSession::new().compile_path(&entry).unwrap();
    assert_eq!(p2.encode(), fresh2.encode());
    assert_ne!(p2.encode(), p1.encode());

    // 3. Static data file edit (same length, different bytes — catches mtime/size-only bugs).
    fs::write(&data_file, r#"["gamma","beta"]"#).unwrap();
    let p3 = session.compile_path(&entry).expect("after data edit");
    let fresh3 = CompileSession::new().compile_path(&entry).unwrap();
    assert_eq!(p3.encode(), fresh3.encode());
    assert_ne!(p3.encode(), p2.encode());

    // 4. Failure-to-repair edit: syntax error does not poison cache for subsequent repair.
    fs::write(&helper, "fn tag(s: string): string = `[\n").unwrap();
    assert!(
        session.compile_path(&entry).is_err(),
        "broken syntax must fail"
    );
    fs::write(&helper, "fn tag(s: string) -> string = `(${s})`\n").unwrap();
    let p4 = session.compile_path(&entry).expect("after repair");
    let fresh4 = CompileSession::new().compile_path(&entry).unwrap();
    assert_eq!(p4.encode(), fresh4.encode());
    assert_ne!(p4.encode(), p3.encode());

    // 5. Cross-file fn name-collision edit (both helper and entry declare a local helper).
    fs::write(
        &helper,
        "fn localHelper() -> string = \"from-helper\"\nfn tag(s: string) -> string = `${localHelper()}:${s}`\n",
    )
    .unwrap();
    fs::write(
        &entry,
        "use tag from \"./helper.contract\"\ndata items: string[] from \"./items.json\"\nfn localHelper() -> string = \"from-app\"\ncomponent App:\n  view:\n    column:\n      text localHelper()\n      for it in items key=it:\n        text tag(it)\n",
    )
    .unwrap();
    let p5 = session
        .compile_path(&entry)
        .expect("after cross-file fn collision");
    let fresh5 = CompileSession::new().compile_path(&entry).unwrap();
    assert_eq!(p5.encode(), fresh5.encode());
}

/// W1 (`1243.003/zero-compiler-thread-locals`): two concurrent `CompileSession` instances
/// with conflicting overlays on the same path produce independent, race-free results.
#[test]
fn concurrent_sessions_with_conflicting_overlays_stay_strictly_isolated() {
    let tmp = TempDir::new("w10-128");
    let entry = tmp.path().join("app.contract");
    fs::write(&entry, "component App\n  view\n    text \"disk\"\n").unwrap();

    let expected_a = contract::compile("component App\n  view\n    text \"overlay-A\"\n")
        .unwrap()
        .encode();
    let expected_b = contract::compile("component App\n  view\n    text \"overlay-B\"\n")
        .unwrap()
        .encode();
    assert_ne!(expected_a, expected_b);

    let entry_a = entry.clone();
    let entry_b = entry.clone();
    let t1 = std::thread::spawn(move || {
        let mut s = CompileSession::new();
        s.set_contract_overlay(&entry_a, "component App\n  view\n    text \"overlay-A\"\n");
        for _ in 0..16 {
            let p = s.compile_path(&entry_a).unwrap();
            assert_eq!(p.encode(), expected_a);
        }
    });
    let t2 = std::thread::spawn(move || {
        let mut s = CompileSession::new();
        s.set_contract_overlay(&entry_b, "component App\n  view\n    text \"overlay-B\"\n");
        for _ in 0..16 {
            let p = s.compile_path(&entry_b).unwrap();
            assert_eq!(p.encode(), expected_b);
        }
    });
    t1.join().unwrap();
    t2.join().unwrap();
}

/// W1 (`1243.003/zero-compiler-thread-locals`, `P12`): asserts that non-test production source
/// under `contract/{syntax,types,analyze,lower,cli}/src` contains **zero** `thread_local!`
/// statics (test-only `#[cfg(test)]` meters and `*tests.rs` files excluded).
#[test]
fn zero_non_test_compiler_thread_locals() {
    let manifest_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let contract_root = manifest_dir
        .parent()
        .expect("contract/cli has contract/ parent");
    let crates = ["syntax", "types", "analyze", "lower", "cli"];
    let mut violations = Vec::new();
    for krate in crates {
        let src = contract_root.join(krate).join("src");
        collect_non_test_thread_locals(&src, &mut violations);
    }
    assert!(
        violations.is_empty(),
        "P12 violation: found non-test `thread_local!` under contract/: {violations:#?}"
    );
}

fn collect_non_test_thread_locals(dir: &Path, violations: &mut Vec<String>) {
    let Ok(entries) = fs::read_dir(dir) else {
        return;
    };
    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_dir() {
            collect_non_test_thread_locals(&path, violations);
            continue;
        }
        if path.extension().and_then(|e| e.to_str()) != Some("rs") {
            continue;
        }
        let fname = path
            .file_name()
            .and_then(|n| n.to_str())
            .unwrap_or_default();
        if fname == "tests.rs" || fname.ends_with("_tests.rs") {
            continue;
        }
        let Ok(text) = fs::read_to_string(&path) else {
            continue;
        };
        let lines: Vec<&str> = text.lines().collect();
        let mut cfg_test_pending = false;
        let mut cfg_test_depth: Option<i32> = None;
        let mut brace_depth: i32 = 0;
        for (idx, line) in lines.iter().enumerate() {
            let trimmed = line.trim();
            if trimmed.starts_with("//") {
                continue;
            }
            if trimmed.starts_with("#[cfg(test)]") {
                cfg_test_pending = true;
            }
            let opens = line.matches('{').count() as i32;
            let closes = line.matches('}').count() as i32;
            if cfg_test_pending && opens > 0 && cfg_test_depth.is_none() {
                cfg_test_depth = Some(brace_depth);
                cfg_test_pending = false;
            }
            let in_test = cfg_test_depth.is_some() || cfg_test_pending;
            if !in_test && trimmed.contains("thread_local!") {
                violations.push(format!("{}:{}: {}", path.display(), idx + 1, trimmed));
            }
            brace_depth += opens - closes;
            if let Some(depth) = cfg_test_depth {
                if brace_depth <= depth {
                    cfg_test_depth = None;
                }
            }
            if cfg_test_pending && trimmed.ends_with(';') {
                cfg_test_pending = false;
            }
        }
    }
}

#[test]
fn imported_diagnostic_fixes_follow_the_checked_buffer_revision() {
    let tmp = TempDir::new("diagnostic-buffer");
    let entry = tmp.path().join("app.contract");
    let helper = tmp.path().join("helper.contract");
    let app = "use Child from \"./helper.contract\"\nuse Mark from \"./mark.contract\"\ncomponent App\n  view\n    Child()\n";
    let saved = "component Child\n  view\n    text \"saved\"\n";
    fs::write(&entry, app).unwrap();
    let mark = tmp.path().join("mark.contract");
    let mark_source = "component Mark\n  view\n    text \"mark\"\n";
    let policy = contract::WorkspacePolicy::new(tmp.path(), 16_384, 262_144).unwrap();
    let mut session = CompileSession::with_workspace_policy(policy);
    for (id, unsaved) in [
        (
            "syntax-method-form",
            "component Child\n\n  derive label = trim(\"edited\")\n  view\n    text label\n",
        ),
        (
            "contract-use-missing",
            "component Child\n\n  view\n    Mark()\n",
        ),
    ] {
        fs::write(&helper, unsaved).unwrap();
        fs::write(&mark, mark_source).unwrap();
        let reference = session.check_path_source(&entry, app);
        assert!(
            reference
                .diagnostics
                .iter()
                .any(|d| d.error.id == id && !d.fixes.is_empty()),
            "{reference:?}"
        );
        fs::write(&helper, saved).unwrap();
        let overlays = [(helper.clone(), unsaved.to_string())];
        let actual = session.check_path_source_with_overlays(&entry, app, &overlays);
        assert_eq!(actual.files, reference.files);
        assert_eq!(actual.to_json_value(), reference.to_json_value());
        assert!(session.check_path_source(&entry, app).ok);
        fs::remove_file(&helper).unwrap();
        fs::remove_file(&mark).unwrap();
        let never_saved = session.check_path_source_with_overlays(
            &entry,
            app,
            &[overlays[0].clone(), (mark.clone(), mark_source.to_string())],
        );
        assert_eq!(never_saved.files, reference.files);
        assert_eq!(never_saved.to_json_value(), reference.to_json_value());
    }
}

#[test]
fn loading_and_closing_an_unsaved_import_updates_the_session_graph() {
    let tmp = TempDir::new("unsaved-import");
    let entry = tmp.path().join("app.contract");
    let helper = tmp.path().join("helper.contract");
    let original = "component App\n  view\n    text \"original\"\n";
    let edited = "use label from \"./helper.contract\"\ncomponent App\n  view\n    text label()\n";
    let label = "fn label() -> string = \"extracted\"\n";
    fs::write(&entry, original).unwrap();
    let policy = contract::WorkspacePolicy::new(tmp.path(), 16_384, 262_144).unwrap();
    let mut session = CompileSession::with_workspace_policy(policy);
    let original_plan = session.compile_path(&entry).unwrap().encode();
    fs::create_dir(tmp.path().join("editor")).unwrap();
    let buffer = tmp.path().join("editor/../helper.contract");
    session.set_contract_overlays([(entry.clone(), edited), (buffer, label)]);
    let (plan, map) = session.compile_path_mapped(&entry).unwrap();
    let bytes = plan.encode();
    assert_ne!(bytes, original_plan);
    assert!(!helper.exists());

    fs::write(&entry, edited).unwrap();
    fs::write(&helper, label).unwrap();
    let (disk_plan, disk_map) = CompileSession::new().compile_path_mapped(&entry).unwrap();
    assert_eq!(disk_plan.encode(), bytes);
    assert_eq!(disk_map.json(&bytes), map.json(&bytes));
    fs::remove_file(&helper).unwrap();
    session.set_contract_overlays([(entry.clone(), edited)]);
    let Err(error) = session.compile_path(&entry) else {
        panic!("import survived closing the only buffer holding it");
    };
    assert_eq!(error.id, "contract-use-unreadable", "{error}");
}

#[cfg(unix)]
#[test]
fn unsaved_imports_refuse_dangling_links_and_paths_outside_the_app() {
    use std::os::unix::fs::symlink;

    let tmp = TempDir::new("unsaved-import-scope");
    let app = tmp.path().join("app");
    let outside = tmp.path().join("outside");
    fs::create_dir(&app).unwrap();
    fs::create_dir(&outside).unwrap();
    let entry = app.join("app.contract");
    fs::write(&entry, "component App\n  view\n    text \"original\"\n").unwrap();
    symlink(
        outside.join("dangling.contract"),
        app.join("dangling.contract"),
    )
    .unwrap();
    symlink(&outside, app.join("outside")).unwrap();
    let policy = contract::WorkspacePolicy::new(tmp.path(), 16_384, 262_144).unwrap();
    let mut session = CompileSession::with_workspace_policy(policy);
    let label = "fn label() -> string = \"outside\"\n";
    for (specifier, id) in [
        ("./dangling.contract", "contract-use-unreadable"),
        ("./outside/helper.contract", "contract-use-path"),
        ("../outside/helper.contract", "contract-use-path"),
    ] {
        let edited =
            format!("use label from \"{specifier}\"\ncomponent App\n  view\n    text label()\n");
        session.set_contract_overlays([
            (entry.clone(), edited.as_str()),
            (app.join(specifier), label),
        ]);
        let Err(error) = session.compile_path(&entry) else {
            panic!("an overlay admitted {specifier}");
        };
        assert_eq!(error.id, id, "{error}");
    }
}

#[test]
fn an_oversized_load_preserves_retained_parses_until_they_are_read() {
    const CACHE_SIZE: u64 = 1_024;
    let tmp = TempDir::new("over-cache-capacity");
    write_multi_screen_app(tmp.path(), CACHE_SIZE as usize + 1);
    let entry = tmp.path().join("app.contract");
    let last_screen = tmp.path().join(format!("screen_{CACHE_SIZE}.contract"));
    let mut session = CompileSession::new();
    let original = session.compile_path(&entry).unwrap().encode();
    session.set_contract_overlay(
        &last_screen,
        format!("component Screen{CACHE_SIZE}\n  view\n    text \"Edited\"\n"),
    );
    session.reset_cache_stats();
    let (plan, map) = session.compile_path_mapped(&entry).unwrap();
    let edited = plan.encode();
    let stats = session.cache_stats();
    assert_eq!(stats.file_hits, CACHE_SIZE - 1, "{stats:?}");
    assert_eq!(stats.file_misses, 3, "{stats:?}");
    assert_ne!(original, edited);
    session.reset_cache_stats();
    assert_eq!(session.compile_path(&entry).unwrap().encode(), edited);
    let stats = session.cache_stats();
    assert_eq!(stats.file_hits, CACHE_SIZE, "{stats:?}");
    assert_eq!(stats.file_misses, 2, "{stats:?}");
    session.clear_cache();
    let (fresh, fresh_map) = session.compile_path_mapped(&entry).unwrap();
    assert_eq!(fresh.encode(), edited);
    assert_eq!(map.json(&edited), fresh_map.json(&edited));

    session.set_contract_overlay(
        &last_screen,
        format!("component Screen{CACHE_SIZE}:\n  view:\n    when true:\n      text \"Broken\"\n"),
    );
    let diagnostics = |session: &mut CompileSession| match session.compile_path_all(&entry, false) {
        Ok(_) => panic!("malformed overlay compiled"),
        Err(errors) => errors
            .iter()
            .map(|error| error.to_json())
            .collect::<Vec<_>>(),
    };
    let warm_diagnostics = diagnostics(&mut session);
    session.clear_cache();
    assert_eq!(diagnostics(&mut session), warm_diagnostics);
}

#[test]
fn api_base_setting_changes_the_request_and_grant_on_a_cache_hit() {
    let tmp = TempDir::new("api-base");
    let entry = tmp.path().join("app.contract");
    let manifest = tmp.path().join("app.json");
    let local = tmp.path().join(".env.local");
    let source = r#"app App uses [http("https://stage.example"), http("https://api.example")]
api demo:
  url "{env:TEST_API_BASE}"
  source ping() -> string:
    get "/ping"
component App:
  resource pong = demo.ping()
  view:
    text(pong)
"#;
    let raw = contract::compile(source).unwrap_err();
    assert_eq!(raw.span.line, 3);
    assert!(raw.message.contains("TEST_API_BASE"));
    let declare = |env: &str| {
        fs::write(
            &manifest,
            format!(r#"{{"app":{{"id":"org.example.api","name":"API"}},"env":[{env}]}}"#),
        )
        .unwrap();
    };
    fs::write(&entry, source).unwrap();
    declare(r#""TEST_API_BASE""#);
    let mut session = CompileSession::new();
    for (file, origin) in [
        (".env", "https://stage.example"),
        (".env.local", "https://api.example"),
    ] {
        let base = format!("{origin}/v1/");
        fs::write(tmp.path().join(file), format!("TEST_API_BASE='{base}'")).unwrap();
        let (compiled, paths) = session.observe_source_paths(|s| s.compile_path(&entry));
        let plan = compiled.unwrap();
        for file in [".env", ".env.local"] {
            assert!(paths.contains(&tmp.path().canonicalize().unwrap().join(file)));
        }
        assert_eq!(plan.fetches.len(), 1);
        assert_eq!(plan.str(plan.fetches[0].url), format!("{origin}/v1/ping"));
        assert_eq!(plan.str(plan.fetches[0].origin), origin);
        let literal =
            contract::compile_path_source(&entry, &source.replace("{env:TEST_API_BASE}", &base))
                .unwrap();
        assert_eq!(plan.encode(), literal.encode());
    }
    assert_eq!(session.cache_stats().file_hits, 1);
    fs::write(&local, "TEST_API_BASE=https://other.example").unwrap();
    assert_eq!(
        session.compile_path(&entry).unwrap_err().id,
        "analyze-undeclared-capability"
    );

    let mut refused = || {
        let error = session.compile_path(&entry).unwrap_err();
        assert_eq!((error.span.line, error.span.col), (3, 3), "{error}");
        assert!(error.message.contains("TEST_API_BASE"), "{error}");
    };
    declare("");
    refused();
    let misnamed = r#"{"app":{"id":"org.example.my_api","name":"API"},"env":["TEST_API_BASE"]}"#;
    fs::write(&manifest, misnamed).unwrap();
    let error = contract::compile_path(&entry).unwrap_err();
    assert!(error.message.contains("app.json/app/id"), "{error}");
    assert!(!error.message.contains("TEST_API_BASE"), "{error}");
    declare(r#"{"name":"TEST_API_BASE","launch":true}"#);
    refused();
    declare(r#""TEST_API_BASE""#);
    for bad in [
        "",
        "/v1",
        "ftp://api.example",
        "https://api.example:bad",
        "https://user@api.example",
        "https://api.example/%xx",
        "https://api.example/{id}",
        "https://api.example?q",
        "https://api.example/#fragment",
    ] {
        fs::write(&local, format!("TEST_API_BASE={bad}")).unwrap();
        refused();
    }
    fs::remove_file(local).unwrap();
    fs::remove_file(tmp.path().join(".env")).unwrap();
    refused();
}

const TICK: &[u8] = include_bytes!("../../../semantics/corpus/actions/assets/tick.wav");

#[test]
fn warm_session_lowers_again_when_an_asset_it_read_changes() {
    let tmp = TempDir::new("assets");
    let entry = tmp.path().join("app.contract");
    let sound = tmp.path().join("assets/tap.wav");
    fs::create_dir_all(sound.parent().unwrap()).unwrap();
    fs::write(&sound, TICK).unwrap();
    let source = "sound \"assets/tap.wav\"\ncomponent App\n  action tap\n    playSound(\"assets/tap.wav\")\n  view\n    button \"Tap\" press=tap\n";
    fs::write(&entry, source).unwrap();
    let mut session = CompileSession::new();
    let first = session.compile_path(&entry).unwrap().encode();

    fs::write(&entry, format!("{source}// a comment\n")).unwrap();
    let commented = session.compile_path(&entry).unwrap().encode();
    assert_eq!(commented, first, "a comment edit keeps the plan");
    assert_eq!(session.cache_stats().plan_hits, 1);

    let mut changed = TICK.to_vec();
    *changed.last_mut().unwrap() ^= 1;
    fs::write(&sound, changed).unwrap();
    let warm = session.compile_path(&entry).unwrap().encode();
    let fresh = CompileSession::new().compile_path(&entry).unwrap().encode();
    assert_eq!(session.cache_stats().plan_hits, 1);
    assert_ne!(warm, first, "the edited sound changes the plan");
    assert_eq!(
        warm, fresh,
        "a warm build after an asset edit is a fresh build"
    );
}

#[cfg(unix)]
#[test]
fn warm_session_rechecks_asset_links_even_when_bytes_match() {
    use std::os::unix::fs::symlink;
    let tmp = TempDir::new("links");
    let app = tmp.path().join("app");
    fs::create_dir_all(app.join("assets")).unwrap();
    let entry = app.join("app.contract");
    for (name, declaration, bytes, error) in [
        (
            "face.ttf",
            "font \"Body\" =",
            &b"static"[..],
            "lower-font-unreadable",
        ),
        ("tap.wav", "sound", TICK, "lower-sound-unreadable"),
    ] {
        fs::write(
            &entry,
            format!("{declaration} \"assets/{name}\"\ncomponent App\n  view\n    text \"App\"\n"),
        )
        .unwrap();
        let link = app.join("assets").join(name);
        fs::write(app.join(name), bytes).unwrap();
        fs::write(tmp.path().join(name), bytes).unwrap();
        symlink(app.join(name), &link).unwrap();
        let mut session = CompileSession::new();
        session.compile_path(&entry).unwrap();
        fs::remove_file(&link).unwrap();
        symlink(tmp.path().join(name), &link).unwrap();
        assert_eq!(contract::compile_path(&entry).unwrap_err().id, error);
        assert_eq!(session.compile_path(&entry).unwrap_err().id, error);
    }
}

#[test]
fn web_plan_hits_keep_current_sources_and_observe_capture_mode() {
    let tmp = TempDir::new("publication");
    let path = tmp.path().join("app.contract");
    let source = "component App\n  view\n    image \"assets/picture.svg\" alt=\"\"\n";
    fs::create_dir(tmp.path().join("assets")).unwrap();
    fs::write(
        tmp.path().join("assets/picture.svg"),
        "<svg><script/></svg>",
    )
    .unwrap();
    let mut session = CompileSession::new();
    let build = |session: &mut CompileSession| {
        let (plan, map) = session
            .compile_path_mapped_with_omissions(&path, true)
            .unwrap();
        let bytes = plan.encode();
        let json = map.json(&bytes);
        (bytes, json)
    };
    fs::write(&path, source).unwrap();
    let first = build(&mut session);
    fs::write(&path, format!("{source}// edit\n")).unwrap();
    let edited = build(&mut session);
    assert_eq!(edited.0, first.0);
    assert_ne!(edited.1, first.1);
    assert_eq!(edited, build(&mut CompileSession::new()));
    assert_eq!(session.cache_stats().plan_hits, 1);
    let mut warnings = Vec::new();
    session
        .compile_path_mapped_with_omissions_and_warnings(&path, true, &mut warnings)
        .unwrap();
    assert!(warnings.iter().any(|w| w.id == "lower-image-svg"));
    session.compile_path(&path).unwrap();
    assert_eq!(session.cache_stats().plan_hits, 1);
    assert_eq!(build(&mut session), edited);
    fs::write(&path, format!("// edit\n{source}")).unwrap();
    let moved = build(&mut session);
    assert_ne!(moved.1, first.1);
    assert_eq!(moved, build(&mut CompileSession::new()));
    session.clear_cache();
    assert_eq!(build(&mut session), moved);
    assert_eq!(session.cache_stats().plan_hits, 1);
}

const SHARED: &str = "component Sections\n  props\n    prompt: string\n    pick: action(string)\n  slot\n  view\n    column\n      button prompt press=pick(prompt)\n      children\n";
const IOS: &str = "use item-entry from \"local/item-entry\"\ncomponent Sections\n  props\n    prompt: string\n    pick: action(string)\n  slot\n  view\n    column\n      item-entry(prompt=prompt, entered=pick, width=\"100%\", height=44)\n      children\n";

/// A shop screen over `sections.contract`, with an iOS-only `local/item-entry`.
fn shop(label: &str) -> TempDir {
    let tmp = TempDir::new(label);
    let write = |name: &str, text: &str| {
        let path = tmp.path().join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    };
    write(
        "app.json",
        r#"{"app":{"id":"org.example.shop","name":"Shop"},"packages":["local/item-entry"]}"#,
    );
    write("app.contract", "use Sections from \"./sections.contract\" by platform\ncomponent App\n  state code = \"\"\n  action enter(value: string)\n    code = value\n  view\n    column\n      text code\n      Sections(prompt=\"Enter code\", pick=enter)\n        text \"Aisle\"\n");
    write("sections.contract", SHARED);
    write("sections.ios.contract", IOS);
    let module =
        "module:\n  view item-entry:\n    prop prompt: string\n    event entered(value: string)\n";
    write("modules/item-entry/module.contract", module);
    write("modules/item-entry/ios/ItemEntry.swift", "// provider\n");
    tmp
}

/// Whether the target's plan links the provider, or its refusals.
fn links_entry(
    session: &mut CompileSession,
    dir: &Path,
    target: Option<&str>,
) -> Result<bool, Vec<contract::CompileError>> {
    let app = dir.join("app.contract");
    let app = session.check_target(&app, target, &mut Default::default())?;
    let contract::PortCompiled::Ordinary(plan, _) = app else {
        panic!("expected an ordinary plan");
    };
    Ok(plan
        .package_extensions()
        .iter()
        .any(|(_, package)| package.contains("item-entry")))
}

#[test]
fn a_platform_import_links_only_the_selected_file() {
    let tmp = shop("platform-select");
    for target in contract::MODULE_TARGETS {
        let linked = links_entry(&mut CompileSession::new(), tmp.path(), Some(target));
        assert_eq!(linked.unwrap(), *target == "ios", "{target}");
    }
    let neutral = links_entry(&mut CompileSession::new(), tmp.path(), None);
    assert!(!neutral.unwrap(), "a neutral check reads the named file");

    // The replaced file's own imports are not loaded, even a missing one.
    let shared = tmp.path().join("sections.contract");
    fs::write(
        &shared,
        format!("use Gone from \"./gone.contract\"\n{SHARED}"),
    )
    .unwrap();
    assert!(links_entry(&mut CompileSession::new(), tmp.path(), Some("ios")).unwrap());
    let error = links_entry(&mut CompileSession::new(), tmp.path(), Some("web")).unwrap_err();
    assert_eq!(error[0].id, "contract-use-unreadable", "{error:?}");
    // A session made for a target also checks that target's files.
    let app = tmp.path().join("app.contract");
    let text = fs::read_to_string(&app).unwrap();
    for (target, ok) in [("ios", true), ("web", false)] {
        let report = CompileSession::for_target(Some(target)).check_path_source(&app, &text);
        assert_eq!(report.ok, ok, "{target}: {:?}", report.diagnostics);
    }

    fs::remove_file(&shared).unwrap();
    let error = links_entry(&mut CompileSession::new(), tmp.path(), Some("ios")).unwrap_err();
    assert_eq!(error[0].id, "contract-use-unreadable", "{error:?}");
}

#[test]
fn a_platform_import_answers_to_the_file_it_replaces() {
    let tmp = shop("platform-interface");
    let root = tmp.path().canonicalize().unwrap();
    let ios = root.join("sections.ios.contract");
    // What the iOS file drops or adds, the column of the shared caller, and the refusal.
    for (from, to, col, want) in [
        ("    pick: action(string)\n", "", 37, "has no prop `pick`"),
        (
            "action(string)",
            "action",
            37,
            "declares `pick` as `action`",
        ),
        (
            "prompt: string",
            "prompt: number",
            16,
            "declares `prompt` as `number`",
        ),
        ("  slot\n", "", 7, "takes no such slot"),
        ("  slot\n", "    more: string\n  slot\n", 7, "needs `more`"),
        (
            "component Sections",
            "component Other",
            7,
            "no component `Sections`",
        ),
    ] {
        fs::write(&ios, IOS.replace(from, to)).unwrap();
        let errors = links_entry(&mut CompileSession::new(), &root, Some("ios")).unwrap_err();
        let error = &errors[0];
        assert_eq!(error.id, "contract-use-interface", "{want}: {errors:?}");
        assert!(error.message.contains(want), "{want}: {error}");
        assert_eq!(error.file.as_deref(), Some(&*root.join("app.contract")));
        assert_eq!((error.span.line, error.span.col), (9, col), "{want}");
        assert_eq!(error.related[0].file.as_ref(), Some(&ios), "{want}");
        // `exact check` shows the declaration from the text the report carries.
        let entry = root.join("app.contract");
        let app = fs::read_to_string(&entry).unwrap();
        let report = CompileSession::new().check_path_source_for_target(&entry, &app, Some("ios"));
        let shown = report.files.get(ios.to_str().unwrap());
        assert_eq!(shown, Some(&fs::read_to_string(&ios).unwrap()), "{want}");
        links_entry(&mut CompileSession::new(), &root, Some("web")).unwrap();
    }
    // An extra prop with a default leaves every shared use as it was.
    fs::write(
        &ios,
        IOS.replace("  slot\n", "    more: string = \"\"\n  slot\n"),
    )
    .unwrap();
    assert!(links_entry(&mut CompileSession::new(), &root, Some("ios")).unwrap());
    // A prop the shared file lets a use omit stays optional.
    let optional = SHARED.replace("action(string)", "action(string) = noop");
    fs::write(root.join("sections.contract"), optional).unwrap();
    let errors = links_entry(&mut CompileSession::new(), &root, Some("ios")).unwrap_err();
    assert!(errors[0].message.contains("no default"), "{errors:?}");
}

const LOOK: &str = r#"enum Tone = "soft" | "strong"
type Shade = { name: string, alpha: number where 0..1 = 1 }
enum Gap = Fixed(size: number) | Free
data steps: number[] = [4, 8]
fn accent(strong: bool, size: number where 1..9) -> string where !isEmpty:
  strong ? "red" : "blue"
style Surface:
  background-color="white"
style Chip(tone: string, on: bool):
  color=(on ? tone : "gray")
keyframes Pulse:
  from opacity=1
  to opacity=0.5
"#;
const LOOK_APP: &str = r#"use { Surface, Chip, accent, Tone, Shade, Gap, steps, Pulse } from "./look.contract" by platform
component App:
  state tone: Tone = "soft"
  state shade = Shade(name="a")
  state gap = Gap.Fixed(2)
  view:
    column class=Surface gap=(match gap { case Fixed(size) => size, case Free => 0 }):
      text accent(tone == "strong", 4) style=[Chip(shade.name, true)]
      for step in steps key=step:
        text `${step}` animation="Pulse 1s"
"#;

#[test]
fn a_platform_import_chooses_styles_functions_and_types() {
    let tmp = TempDir::new("platform-look");
    let root = tmp.path().canonicalize().unwrap();
    let write = |name: &str, text: &str| fs::write(root.join(name), text).unwrap();
    let plan = |target: &str| {
        let app = root.join("app.contract");
        match CompileSession::new().compile_path_ported_for_target(&app, target) {
            Ok(contract::PortCompiled::Ordinary(plan, _)) => Ok(plan.encode()),
            Ok(_) => panic!("expected an ordinary plan"),
            Err(errors) => Err(errors),
        }
    };
    write("app.contract", LOOK_APP);
    write("look.contract", LOOK);
    let shared = plan("ios").unwrap();
    // The rows of a style and the body of a function are the platform's own.
    let ios = LOOK
        .replace("\"white\"", "\"black\"")
        .replace("\"gray\"", "\"silver\"")
        .replace("\"red\"", "\"pink\"")
        .replace("[4, 8]", "[6]")
        .replace("opacity=0.5", "opacity=0.25");
    write("look.contract", &ios);
    let native = plan("ios").unwrap();
    write("look.contract", LOOK);
    write("look.ios.contract", &ios);
    assert_ne!(shared, native);
    assert_eq!(plan("ios").unwrap(), native);
    assert_eq!(plan("macos").unwrap(), shared);

    // What the iOS file changes, the column in the `use` line, and the refusal.
    for (from, to, col, want) in [
        (
            "style Surface:",
            "style Surfaces:",
            7,
            "declares no style `Surface`",
        ),
        (
            "style Surface:",
            "style Surface(on: bool):",
            7,
            "declares `style Surface(on: bool)`",
        ),
        (
            "tone: string, on",
            "tone: number, on",
            16,
            "declares `style Chip(tone: number, on: bool)`",
        ),
        (
            "strong: bool",
            "strong: number",
            22,
            "declares `fn accent(strong: number, size: number where 1..9) -> string where !isEmpty`",
        ),
        (
            "where 1..9",
            "where 1..5",
            22,
            "size: number where 1..5) -> string where !isEmpty`",
        ),
        (
            " where !isEmpty",
            "",
            22,
            "size: number where 1..9) -> string`",
        ),
        (
            "| \"strong\"",
            "| \"loud\"",
            30,
            "declares `enum Tone = \"soft\" | \"loud\"`",
        ),
        ("enum Tone", "enum Tones", 30, "declares no enum `Tone`"),
        ("data steps", "data stairs", 48, "declares no data `steps`"),
        (
            "alpha: number",
            "beta: number",
            36,
            "declares `type Shade = { name: string, beta: number where 0..1 = … }`",
        ),
        (
            "0..1 = 1",
            "0..1",
            36,
            "declares `type Shade = { name: string, alpha: number where 0..1 }`",
        ),
        (
            "| Free",
            "| Open",
            43,
            "declares `enum Gap = Fixed(size: number) | Open`",
        ),
        (
            "steps: number[]",
            "steps: string[]",
            48,
            "declares `data steps: string[]`",
        ),
        (
            "keyframes Pulse",
            "keyframes Beat",
            55,
            "declares no keyframes `Pulse`",
        ),
    ] {
        assert!(ios.contains(from), "{from}");
        write("look.ios.contract", &ios.replace(from, to));
        let error = &plan("ios").unwrap_err()[0];
        assert_eq!(error.id, "contract-use-interface", "{want}: {error}");
        assert!(error.message.contains(want), "{want}: {error}");
        assert_eq!((error.span.line, error.span.col), (1, col), "{want}");
        assert_eq!(plan("macos").unwrap(), shared, "{want}");
    }
}

#[cfg(unix)]
#[test]
fn only_an_absent_platform_file_falls_back() {
    use std::os::unix::fs::symlink;
    let tmp = shop("platform-invalid");
    let app = tmp.path().join("app");
    fs::create_dir(&app).unwrap();
    for name in ["app.contract", "app.json", "sections.contract", "modules"] {
        fs::rename(tmp.path().join(name), app.join(name)).unwrap();
    }
    let ios = app.join("sections.ios.contract");
    let check = |want: &str| {
        let errors = links_entry(&mut CompileSession::new(), &app, Some("ios")).unwrap_err();
        assert_eq!(errors[0].id, want, "{errors:?}");
        links_entry(&mut CompileSession::new(), &app, Some("web")).unwrap();
    };
    assert!(!links_entry(&mut CompileSession::new(), &app, Some("ios")).unwrap());
    symlink(tmp.path().join("sections.ios.contract"), &ios).unwrap();
    check("contract-use-path");
    fs::remove_file(&ios).unwrap();
    // A buffer that would lie outside the app is refused like a saved file.
    symlink(tmp.path(), app.join("out")).unwrap();
    symlink(
        app.join("sections.contract"),
        tmp.path().join("lib.contract"),
    )
    .unwrap();
    let entry = fs::read_to_string(app.join("app.contract")).unwrap();
    let linked = entry.replace("./sections.contract", "./out/lib.contract");
    let mut session = CompileSession::new();
    session.set_contract_overlay(&app.join("app.contract"), linked);
    assert!(!links_entry(&mut session, &app, Some("ios")).unwrap());
    session.set_contract_overlay(&tmp.path().join("lib.ios.contract"), IOS);
    let errors = links_entry(&mut session, &app, Some("ios")).unwrap_err();
    assert_eq!(errors[0].id, "contract-use-path", "{errors:?}");
    symlink(app.join("gone.contract"), &ios).unwrap();
    check("contract-use-unreadable");
    fs::remove_file(&ios).unwrap();
    fs::create_dir(&ios).unwrap();
    check("contract-use-unreadable");
    fs::remove_dir(&ios).unwrap();
    fs::write(&ios, "component Sections\n  view\n    text (\n").unwrap();
    let errors = links_entry(&mut CompileSession::new(), &app, Some("ios")).unwrap_err();
    assert_eq!(
        errors[0].file.as_deref(),
        Some(&*ios.canonicalize().unwrap())
    );
}

#[test]
fn a_platform_import_names_declarations_of_a_relative_file() {
    let tmp = shop("platform-names");
    let entry = tmp.path().join("app.contract");
    let app = "component App\n  view\n    text \"A\"\n";
    for (line, want) in [
        (
            "use Card from \"@acme/ui\" by platform",
            "contract-use-path",
        ),
        (
            "use Card from \"exact:motion\" by platform",
            "contract-use-path",
        ),
        (
            "use Card from \"./card.ts\" by platform",
            "contract-no-imports",
        ),
        (
            "use Card from \"./sections.contract\" by host",
            "syntax-expected",
        ),
        (
            "use title from \"./sections.contract\" by platform",
            "contract-use-unknown",
        ),
    ] {
        fs::write(&entry, format!("{line}\n{app}")).unwrap();
        assert_eq!(
            contract::compile_path(&entry).unwrap_err().id,
            want,
            "{line}"
        );
    }
}

#[test]
fn a_missing_name_gets_its_own_line_beside_a_platform_import() {
    let tmp = shop("platform-uses");
    let entry = tmp.path().join("app.contract");
    let shared = format!("{SHARED}style title\n  color=\"red\"\n");
    fs::write(tmp.path().join("sections.contract"), shared).unwrap();
    let app = fs::read_to_string(&entry).unwrap();
    fs::write(&entry, app.replace("text code", "text code class=title")).unwrap();
    let (written, left) = contract::fix_uses(&entry).unwrap();
    assert_eq!((written.len(), left.len()), (1, 0));
    let fixed = fs::read_to_string(&entry).unwrap();
    for line in [
        "Sections from \"./sections.contract\" by platform",
        "title from \"./sections.contract\"",
    ] {
        assert!(fixed.lines().any(|l| l == format!("use {line}")), "{fixed}");
    }
    assert!(links_entry(&mut CompileSession::new(), tmp.path(), Some("ios")).unwrap());
}

/// Check every target in one session, as an editor and a development host do.
/// Each answer matches a fresh session's, and the paths read are returned.
fn check_together(session: &mut CompileSession, dir: &Path, want: [bool; 3]) -> Vec<PathBuf> {
    let (_, paths) = session.observe_source_paths(|session| {
        for (target, want) in ["ios", "macos", "web"].into_iter().zip(want) {
            let linked = links_entry(session, dir, Some(target));
            assert_eq!(linked.unwrap(), want, "{target}");
        }
    });
    paths
}

#[test]
fn a_warm_session_follows_a_platform_file_as_it_comes_and_goes() {
    let tmp = shop("platform-watch");
    let root = tmp.path().canonicalize().unwrap();
    let ios = root.join("sections.ios.contract");
    let macos = root.join("sections.macos.contract");
    let mut session = CompileSession::new();
    let paths = check_together(&mut session, &root, [true, false, false]);
    for read in ["sections.contract", "sections.ios.contract"] {
        assert!(paths.contains(&root.join(read)), "{read}: {paths:?}");
    }
    // Absent siblings are watched, so creating one builds again.
    for absent in ["sections.macos.contract", "sections.web.contract"] {
        assert!(paths.contains(&root.join(absent)), "{absent}: {paths:?}");
    }

    fs::remove_file(&ios).unwrap();
    let paths = check_together(&mut session, &root, [false; 3]);
    assert!(paths.contains(&ios), "{paths:?}");
    fs::write(&macos, SHARED.replace("prompt press", "\"Scan\" press")).unwrap();
    check_together(&mut session, &root, [false; 3]);
    let label = |session: &mut CompileSession, target: &str| {
        let app = root.join("app.contract");
        let app = session.compile_path_ported_for_target(&app, target);
        let contract::PortCompiled::Ordinary(plan, _) = app.unwrap() else {
            panic!("expected an ordinary plan");
        };
        plan.strings.iter().any(|s| s == "Scan")
    };
    assert!(label(&mut session, "macos") && !label(&mut session, "ios"));
    // The provider has no macOS implementation, which only macOS needs now.
    fs::write(&macos, IOS).unwrap();
    let errors = links_entry(&mut session, &root, Some("macos")).unwrap_err();
    assert_eq!(
        errors[0].id, "contract-module-target-unsupported",
        "{errors:?}"
    );
    assert!(!links_entry(&mut session, &root, Some("web")).unwrap());
    fs::remove_file(&macos).unwrap();
    fs::write(&ios, IOS).unwrap();
    check_together(&mut session, &root, [true, false, false]);

    // The replaced file is still the interface: changing it refuses the unchanged sibling.
    let shared = root.join("sections.contract");
    fs::write(
        &shared,
        SHARED.replace("  slot\n", "    more: string = \"\"\n  slot\n"),
    )
    .unwrap();
    let errors = links_entry(&mut session, &root, Some("ios")).unwrap_err();
    assert!(errors[0].message.contains("no prop `more`"), "{errors:?}");
    links_entry(&mut session, &root, Some("web")).unwrap();
}

#[test]
fn a_platform_file_in_an_editor_buffer_is_selected() {
    let tmp = shop("platform-buffer");
    let root = tmp.path().canonicalize().unwrap();
    let ios = root.join("sections.ios.contract");
    fs::remove_file(&ios).unwrap();
    let mut session = CompileSession::new();
    check_together(&mut session, &root, [false; 3]);
    session.set_contract_overlay(&ios, IOS);
    check_together(&mut session, &root, [true, false, false]);
    session.set_contract_overlay(&ios, IOS.replace("    pick: action(string)\n", ""));
    let errors = links_entry(&mut session, &root, Some("ios")).unwrap_err();
    assert_eq!(errors[0].id, "contract-use-interface", "{errors:?}");
    session.clear_contract_overlays();
    // An unsaved interface is the one the saved sibling answers to.
    fs::write(&ios, IOS).unwrap();
    let shared = root.join("sections.contract");
    session.set_contract_overlay(&shared, SHARED.replace("prompt: string", "prompt: number"));
    let errors = links_entry(&mut session, &root, Some("ios")).unwrap_err();
    assert!(
        errors[0].message.contains("declares `prompt` as `string`"),
        "{errors:?}"
    );
    session.clear_contract_overlays();
    check_together(&mut session, &root, [true, false, false]);
}

#[cfg(unix)]
#[test]
fn a_retargeted_platform_link_is_followed_and_watched() {
    use std::os::unix::fs::symlink;
    let tmp = shop("platform-link");
    let root = tmp.path().canonicalize().unwrap();
    let ios = root.join("sections.ios.contract");
    let shared = root.join("sections.contract");
    fs::create_dir(root.join("kept")).unwrap();
    for (name, text) in [("native", IOS), ("plain", SHARED), ("base", SHARED)] {
        fs::write(root.join(format!("kept/{name}.contract")), text).unwrap();
    }
    let relink = |to: &str, link: &Path| {
        let _ = fs::remove_file(link);
        symlink(root.join(to), link).unwrap();
    };
    let mut session = CompileSession::new();
    relink("kept/base.contract", &shared);
    for (to, native) in [("native", true), ("plain", false), ("native", true)] {
        let to = format!("kept/{to}.contract");
        relink(&to, &ios);
        // Alone, as another target reads the shared file as its own source.
        let (linked, paths) =
            session.observe_source_paths(|session| links_entry(session, &root, Some("ios")));
        assert_eq!(linked.unwrap(), native);
        check_together(&mut session, &root, [native, false, false]);
        for read in [
            &ios,
            &shared,
            &root.join(&to),
            &root.join("kept/base.contract"),
        ] {
            assert!(paths.contains(read), "{}: {paths:?}", read.display());
        }
    }
}

#[test]
fn a_platform_import_answers_to_the_named_slots() {
    let tmp = shop("platform-slots");
    let root = tmp.path().canonicalize().unwrap();
    let app = "use Sections from \"./sections.contract\" by platform\ncomponent App\n  view\n    Sections()\n";
    fs::write(root.join("app.contract"), app).unwrap();
    let sections = |slot: &str| {
        let drawn = slot.trim_end_matches('?');
        format!("component Sections(@{slot}: view)\n  view\n    column\n      @{drawn}\n")
    };
    // `slot header` and `@header?: view` declare the same slot.
    let shared = "component Sections\n  slot header\n  view\n    column\n      @header\n";
    fs::write(root.join("sections.contract"), shared).unwrap();
    for (slot, want) in [
        ("header?", None),
        ("footer?", Some("has no slot `@header`")),
        ("header", Some("needs `@header`")),
    ] {
        fs::write(root.join("sections.ios.contract"), sections(slot)).unwrap();
        links_entry(&mut CompileSession::new(), &root, Some("web")).unwrap();
        let checked = links_entry(&mut CompileSession::new(), &root, Some("ios"));
        let Some(want) = want else {
            checked.unwrap();
            continue;
        };
        let errors = checked.unwrap_err();
        assert_eq!(errors.len(), 1, "{errors:?}");
        assert_eq!(errors[0].id, "contract-use-interface", "{errors:?}");
        assert!(errors[0].message.contains(want), "{errors:?}");
    }
}

#[test]
fn a_platform_import_accepts_every_value_that_the_named_file_does() {
    let tmp = shop("platform-bounds");
    let root = tmp.path().canonicalize().unwrap();
    let app = "use Meter from \"./meter.contract\" by platform\ncomponent App\n  view\n    Meter(name=\"Tea\", level=8)\n";
    fs::write(root.join("app.contract"), app).unwrap();
    let write = |file: &str, (name, level): (&str, &str)| {
        let meter = format!("component Meter(name: string{name}, level: number{level})\n  view\n    text `${{name}} ${{level}}`\n");
        fs::write(root.join(file), meter).unwrap();
    };
    let filled = " where !isEmpty";
    let ten = " where 0..10";
    for (shared, ios, refused) in [
        ((filled, ten), (filled, " where 0..10.0"), None),
        ((filled, ten), ("", " where 0..20"), None),
        ((filled, ten), ("", ""), None),
        (
            ("", ten),
            ("", " where 0..5"),
            Some((23, "`level` as `number where 0..5`")),
        ),
        (
            ("", ten),
            ("", " where 1..10"),
            Some((23, "`level` as `number where 1..10`")),
        ),
        (
            ("", ""),
            ("", ten),
            Some((23, "`level` as `number where 0..10`")),
        ),
        (
            ("", ""),
            (filled, ""),
            Some((11, "`name` as `string where !isEmpty`")),
        ),
    ] {
        write("meter.contract", shared);
        write("meter.ios.contract", ios);
        links_entry(&mut CompileSession::new(), &root, Some("web")).unwrap();
        let checked = links_entry(&mut CompileSession::new(), &root, Some("ios"));
        let Some((col, want)) = refused else {
            checked.unwrap();
            continue;
        };
        let errors = checked.unwrap_err();
        assert_eq!(errors[0].id, "contract-use-interface", "{errors:?}");
        assert!(errors[0].message.contains(want), "{errors:?}");
        assert_eq!(
            (errors[0].span.line, errors[0].span.col),
            (4, col),
            "{want}"
        );
    }
}

#[test]
fn a_related_file_is_shown_within_the_workspace_read_limit() {
    let tmp = shop("platform-related-limit");
    let root = tmp.path().canonicalize().unwrap();
    let ios = root.join("sections.ios.contract");
    let text = format!(
        "{}// {}\n",
        IOS.replace("    pick: action(string)\n", ""),
        "x".repeat(10_000)
    );
    fs::write(&ios, &text).unwrap();
    let entry = root.join("app.contract");
    let app = fs::read_to_string(&entry).unwrap();
    // Loading reads the iOS file once, and showing it reads it again.
    for (limit, shown) in [(16_384, None), (65_536, Some(text.len()))] {
        let policy = contract::WorkspacePolicy::new(&root, 16_384, limit).unwrap();
        let mut session = CompileSession::with_workspace_policy(policy);
        let report = session.check_path_source_for_target(&entry, &app, Some("ios"));
        assert_eq!(report.diagnostics[0].error.id, "contract-use-interface");
        let held = report.files.get(ios.to_str().unwrap());
        assert_eq!(held.map(String::len), shown, "{limit}");
    }
}

#[test]
fn an_editor_fix_keeps_a_platform_import() {
    let tmp = shop("platform-fix");
    let root = tmp.path().canonicalize().unwrap();
    let shared = format!("{SHARED}fn label() -> string = \"Aisles\"\n");
    fs::write(root.join("sections.contract"), shared).unwrap();
    let entry = root.join("app.contract");
    let app = fs::read_to_string(&entry).unwrap();
    let app = app.replace("text code", "text label");
    let report = CompileSession::new().check_path_source_for_target(&entry, &app, Some("ios"));
    let fixes = report.diagnostics.iter().flat_map(|d| &d.fixes);
    let edits: Vec<_> = fixes
        .flat_map(|f| &f.files)
        .flat_map(|f| &f.replacements)
        .collect();
    let [edit] = &edits[..] else {
        panic!("expected one edit: {report:?}");
    };
    assert_eq!(edit.text, "use label from \"./sections.contract\"\n");
    assert_eq!(edit.start, edit.end);
}

#[test]
fn quiet_push_checks_follow_the_selected_host() {
    let dir = TempDir::new("quiet-push");
    fs::write(
        dir.path().join("app.json"),
        r#"{
            "app": {"id": "org.example.inbox", "name": "Inbox"},
            "packages": ["@exact/notifications"],
            "grants": ["notifications.push"],
            "quiet_push_when_shown": true
        }"#,
    )
    .unwrap();
    let path = dir.path().join("app.contract");
    let source = r#"use PushSubscription, subscribePush from "@exact/notifications"
routes nav:
  home "/"
component App:
  mutation phone as shape PushSubscription
  action enable:
    send phone = subscribePush()
  view:
    button "Enable" press=enable
"#;
    let mut session = CompileSession::new();
    let mut check = |host| session.check_path_source_for_target(&path, source, host);
    for host in [Some("ios"), Some("android"), None] {
        let report = check(host);
        assert!(report.ok, "{host:?}: {:?}", report.diagnostics);
    }
    let web = check(Some("web"));
    let reason = "Only iOS and Android support quiet_push_when_shown";
    assert!(
        !web.ok
            && web
                .diagnostics
                .iter()
                .any(|d| d.error.message.contains(reason))
    );
}

#[test]
fn seeded_push_buttons_need_a_push_a_kept_login_and_ios() {
    let dir = TempDir::new("push-buttons");
    let fixture = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../modules/packages/notifications/tests/push-answer");
    let read = |file: &str| fs::read_to_string(fixture.join(file)).unwrap();
    let (page, script, manifest) = (read("app.contract"), read("app.ts"), read("app.json"));
    let path = dir.path().join("app.contract");
    let mut check = |page: &str, script: &str, manifest: &str, host| {
        fs::write(dir.path().join("app.ts"), script).unwrap();
        fs::write(dir.path().join("app.json"), manifest).unwrap();
        // A session keeps what it read, and each case changes the files.
        CompileSession::new().check_path_source_for_target(&path, page, host)
    };
    let report = check(&page, &script, &manifest, Some("ios"));
    assert!(
        report.ok && report.diagnostics.is_empty(),
        "{:?}",
        report.diagnostics
    );
    // Only the Apple and Android hosts load `exact:secrets`, so the web case keeps no login.
    let open = manifest.replace("Bearer {secret:session}", "Bearer open");
    for host in ["android", "macos", "web"] {
        let report = check(
            &page.replace("    send login = signIn()\n", "    send login = other()\n"),
            "export function other(): boolean { return true }\n",
            &open,
            Some(host),
        );
        let warned = report.diagnostics.iter().find(|d| {
            d.error.is_warning()
                && d.error
                    .message
                    .contains(&format!("On {host} a notification"))
        });
        assert!(warned.is_some(), "{host}: {:?}", report.diagnostics);
    }
    let silent = page.replace("send phone = subscribePush()", "send login = signIn()");
    let title = r#""id": "refuse""#;
    for (page, script, manifest, reason) in [
        (
            &silent,
            &script,
            &manifest,
            "needs routes and a call of subscribePush()",
        ),
        (
            &page,
            &script.replace("keep session", "keep session user-presence"),
            &manifest,
            "Add `secret.keep session`",
        ),
        (
            &page,
            &script,
            &manifest.replace(title, r#""id": "accept""#),
            "declares the button \"accept\" twice",
        ),
        (
            &page,
            &script,
            &manifest.replace("http://127.0.0.1:8787", "http://example.com"),
            "url",
        ),
        (
            &page,
            &script,
            &manifest.replace("/answers", "/{answer}"),
            "url",
        ),
        (
            &page,
            &script,
            &manifest.replace("Bearer {secret", "Bearer\\n{secret"),
            "value",
        ),
    ] {
        let report = check(page, script, manifest, Some("ios"));
        let found = report
            .diagnostics
            .iter()
            .any(|d| d.error.message.contains(reason));
        assert!(!report.ok && found, "{reason}: {:?}", report.diagnostics);
    }
}
