//! Setup names what an Android build misses, and the build refuses for the same reason.
use super::*;

#[test]
fn android_setup_and_build_use_the_selected_sdk_platform() {
    let scratch = tempfile::tempdir().unwrap();
    let sdk = scratch.path().join("Android SDK");
    std::fs::create_dir(&sdk).unwrap();
    let command = |args: &[&str]| {
        let mut command = Command::new(env!("CARGO_BIN_EXE_exact"));
        command
            .current_dir(scratch.path())
            .env_remove("EXACT_TOOLCHAIN_ROOT")
            .env("ANDROID_HOME", &sdk)
            .env("KOTLIN_HOME", scratch.path().join("kotlinc"))
            .args(args);
        android::configure(&mut command, scratch.path());
        command
    };
    let run = |args: &[&str]| {
        let output = command(args).arg("--json").output().unwrap();
        (
            output.status.code().unwrap(),
            serde_json::from_slice::<serde_json::Value>(&output.stdout).unwrap(),
        )
    };
    let (status, setup) = run(&["setup", "--check"]);
    assert_eq!(status, 0);
    assert_eq!(setup["result"]["targets"]["android"]["ready"], false);
    let terminal = || {
        let output = command(&["setup", "--check"]).output().unwrap();
        assert!(output.status.success());
        String::from_utf8(output.stdout).unwrap()
    };
    let missing = terminal();
    for (name, status) in setup["result"]["targets"].as_object().unwrap() {
        let detail = if let Some(remedy) = status["remedy"].as_str() {
            format!("{name} unavailable — {remedy}")
        } else {
            format!("{name} ready ({})", status["mode"].as_str().unwrap())
        };
        assert!(
            missing.lines().any(|line| line.trim() == detail),
            "{detail} missing from {missing}"
        );
    }
    let (status, build) = run(&["build", "android", "--release"]);
    assert_eq!(status, 3);
    assert_eq!(build["findings"][0]["actual"], "setup.missing-android-sdk");
    assert_eq!(
        build["findings"][0]["fixes"][0]["action"]["argv"],
        serde_json::json!(["exact", "setup", "--check", "--json"])
    );

    std::fs::write(
        scratch.path().join("app.contract"),
        "component App:\n  view:\n    text \"Hi\"\n",
    )
    .unwrap();
    std::fs::write(
        scratch.path().join("app.json"),
        r#"{"name":"Test","app":{"id":"com.exact.test","name":"Test"}}"#,
    )
    .unwrap();
    let (status, build) = run(&["build", "android", "--release"]);
    assert_eq!(status, 3);
    assert_eq!(build["findings"][0]["id"], "build.host-unavailable");
    let platform = sdk.join("platforms/android-36");
    std::fs::create_dir_all(&platform).unwrap();
    std::fs::write(platform.join("android.jar"), []).unwrap();
    let tools = android::install(scratch.path(), &sdk);
    let installed = |bin: &str| {
        let output = command(&["setup", "--check", "--json"])
            .env("EXACT_TOOLCHAIN_ROOT", scratch.path())
            .env("PATH", scratch.path().join(bin))
            .output()
            .unwrap();
        assert!(output.status.success());
        let mut setup: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        setup["result"]["targets"]["android"].take()
    };
    let empty_path = installed("empty");
    android_builder_prerequisites(scratch.path(), &tools, &run);
    assert_eq!(empty_path["ready"], false);
    let remedy = empty_path["remedy"].as_str().unwrap();
    if cfg!(windows) {
        assert!(remedy.contains("android-builder"), "{remedy}");
        assert_eq!(installed("bin"), empty_path);
        android_host_pack::check_source_build(scratch.path(), &sdk, &run);
        let (status, plan) = run(&["build", "android", "--host-pack", "missing", "--plan"]);
        assert_eq!(status, 0, "{plan}");
        assert_eq!(plan["result"]["state"], "blocked");
        assert!(plan["result"]["blockers"][0]
            .as_str()
            .unwrap()
            .contains("unsigned.apk"));
        assert!(!scratch.path().join("jdk/invoked").exists());
        return;
    }
    assert!(remedy.contains("install zip"), "{remedy}");
    assert_eq!(installed("bin")["ready"], true);
    assert_eq!(
        run(&["setup", "--check"]).1["result"]["targets"]["android"]["ready"],
        true
    );
    assert!(terminal()
        .lines()
        .any(|line| line.trim() == "android ready (local-android-sdk)"));
    let absent = scratch.path().join("absent.jar");
    let output = command(&["setup", "--check", "--json"])
        .env("KOTLIN_STDLIB", &absent)
        .output()
        .unwrap();
    let setup: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
    let android = &setup["result"]["targets"]["android"];
    let named = format!("KOTLIN_STDLIB names no file: {}", absent.display());
    assert_eq!(android["ready"], false, "{android}");
    assert!(
        android["remedy"].as_str().unwrap().contains(&named),
        "{android}"
    );
    let prepared = || {
        let (status, build) = run(&["build", "android", "--plan"]);
        assert_eq!(status, 0);
        assert_eq!(build["result"]["build_mode"], "local-android-sdk");
        assert_eq!(build["result"]["state"], "prepared");
        build
    };
    prepared();
    #[cfg(unix)]
    plans_without_cargo(&mut command(&["build", "android"]), scratch.path());
    std::fs::rename(platform, sdk.join("platforms/android-37")).unwrap();
    assert_eq!(prepared()["findings"], serde_json::json!([]));
    // A newer NDK serves in place of the one that setup names. An older one does not.
    let ndk = sdk.join("ndk");
    let (newer, older) = (ndk.join("28.2.13676358"), ndk.join("26.3.11579264"));
    std::fs::rename(ndk.join("27.1.12297006"), &older).unwrap();
    let setup = run(&["setup", "--check"]).1;
    let remedy = &setup["result"]["targets"]["android"]["remedy"];
    assert!(remedy.to_string().contains("ndk;27.1.12297006"), "{setup}");
    std::fs::rename(older, newer).unwrap();
    assert_eq!(prepared()["findings"], serde_json::json!([]));
    #[cfg(unix)]
    assert!(direct_build_warnings(scratch.path()).is_empty());

    // Without app.ts, the build above needed no TypeScript tools.
    let entry = scratch.path().join("app.ts");
    std::fs::write(&entry, "export const greet = () => \"Hi\";\n").unwrap();
    let cache = scratch.path().join(".cache/exact/ts-tools");
    let install = format!(
        "This build compiles app.ts with exact-ts-build, which is not installed. Run this from the clone: cargo install --locked --path js/ts-build --root \"{}\"",
        cache.display()
    );
    assert_android_blocked(&run, &install);
    android::executable(&cache.join("bin/exact-ts-build"));
    let tools = cache.join("esbuild-0.28.2-tsc-7.0.2");
    let missing = |tool: &str| {
        let plan = run(&["build", "android", "--plan"]).1;
        let blockers = plan["result"]["blockers"].to_string();
        assert!(blockers.contains(&format!("missing {tool}")), "{plan}");
    };
    missing("bin/esbuild");
    android::executable(&tools.join("bin/esbuild"));
    missing("lib/tsc");
    android::executable(&tools.join("lib/tsc"));
    prepared();
    std::fs::remove_file(entry).unwrap();
    #[cfg(target_os = "macos")]
    surfaces_need_spirv_val(scratch.path(), &command);

    android_updates::left_out(scratch.path(), &command, &prepared);
}

/// Setup in the folder of an app with `surfaces` names the tool that checks their shaders.
#[cfg(target_os = "macos")]
fn surfaces_need_spirv_val(app: &std::path::Path, command: &dyn Fn(&[&str]) -> Command) {
    use std::os::unix::fs::PermissionsExt;
    let tool = app.join("spirv-val");
    let android = || {
        let mut setup = command(&["setup", "--check", "--json"]);
        let output = setup.env("EXACT_SPIRV_VAL", &tool).output().unwrap();
        let mut setup: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        setup["result"]["targets"]["android"].take()
    };
    assert_eq!(android()["ready"], true);
    let config = app.join("app.json");
    let plain = std::fs::read_to_string(&config).unwrap();
    let surfaces = plain.replacen('{', r#"{"surfaces":{"meter":"meter::Meter"},"#, 1);
    std::fs::write(&config, surfaces).unwrap();
    let missing = android();
    let remedy = missing["remedy"].as_str().unwrap();
    assert!(remedy.contains("brew install spirv-tools"), "{remedy}");
    std::fs::write(&tool, "#!/bin/sh\necho 'SPIRV-Tools v2025.1 v2025.1.rc1'\n").unwrap();
    std::fs::set_permissions(&tool, std::fs::Permissions::from_mode(0o755)).unwrap();
    assert_eq!(android()["ready"], true);
    std::fs::write(&config, plain).unwrap();
}

#[cfg(unix)]
pub(super) fn direct_build_warnings(app: &std::path::Path) -> Vec<String> {
    // Use a file as the output directory to stop before any compiler runs.
    let direct = Command::new("sh")
        .arg("../android/hybrid/build.sh")
        .arg(app)
        .args(["--pkg", "com.exact.test", "--name", "Test"])
        .arg("--out")
        .arg(app.join("app.contract/probe.apk"))
        .output()
        .unwrap();
    assert!(!direct.status.success());
    String::from_utf8(direct.stderr)
        .unwrap()
        .lines()
        .filter_map(|line| line.strip_prefix("warning: "))
        .map(str::to_owned)
        .collect()
}

/// The builder runs the compiler and its own programs from `exact`, so it learns the API level of
/// the app without Cargo, which fails here.
#[cfg(unix)]
fn plans_without_cargo(build: &mut Command, root: &std::path::Path) {
    let path = std::env::join_paths([root.join("bin"), "/usr/bin".into(), "/bin".into()]);
    let output = build.env("PATH", path.unwrap()).output().unwrap();
    assert!(!output.status.success());
    let steps = String::from_utf8(output.stderr).unwrap();
    assert!(
        steps.contains("The Android NDK lacks aarch64-linux-android29-clang."),
        "{steps}"
    );
    std::fs::remove_dir_all(root.join(".exact")).unwrap();
}

/// Lays out what the Android builder resolves, as executables that fail if run.
/// With one piece missing at a time, setup names it with its fix, and a build
/// refuses before it compiles anything.
fn android_builder_prerequisites(
    root: &std::path::Path,
    tools: &[(std::path::PathBuf, &str)],
    run: &dyn Fn(&[&str]) -> (i32, serde_json::Value),
) {
    #[cfg(unix)]
    use std::os::unix::fs::PermissionsExt;
    let pin: toml::Value = toml::from_str(include_str!("../../../rust-toolchain.toml")).unwrap();
    let channel = pin["toolchain"]["channel"].as_str().unwrap();
    let arch = std::env::consts::ARCH;
    let host = if cfg!(windows) {
        "pc-windows-msvc"
    } else if cfg!(target_os = "macos") {
        "apple-darwin"
    } else {
        "unknown-linux-gnu"
    };
    let toolchain = root.join(format!("rustup/toolchains/{channel}-{arch}-{host}"));
    for name in ["cargo", "rustc"] {
        android::executable(&toolchain.join("bin").join(name));
    }
    let remedy = || {
        let (status, setup) = run(&["setup", "--check"]);
        assert_eq!(status, 0);
        let android = &setup["result"]["targets"]["android"];
        assert_eq!(android["ready"], false, "{android}");
        android["remedy"].as_str().unwrap().to_owned()
    };
    let cargo = remedy();
    assert!(cargo.contains("install cargo"), "{cargo}");
    android::executable(&root.join("bin/cargo"));
    let target = format!("rustup target add --toolchain {channel} aarch64-linux-android");
    let missing = remedy();
    assert!(missing.contains(&target), "{missing}");
    assert_android_blocked(run, &missing);
    assert!(!root.join(".exact").exists());
    let android_std = toolchain.join("lib/rustlib/aarch64-linux-android/lib/libstd-x.rlib");
    std::fs::create_dir_all(android_std.parent().unwrap()).unwrap();
    std::fs::write(android_std, "").unwrap();
    for (path, fix) in tools {
        #[cfg(windows)]
        std::fs::rename(path, path.with_extension("off")).unwrap();
        #[cfg(unix)]
        std::fs::set_permissions(path, std::fs::Permissions::from_mode(0o644)).unwrap();
        let remedy = remedy();
        assert!(remedy.contains(*fix), "{remedy}");
        #[cfg(windows)]
        std::fs::rename(path.with_extension("off"), path).unwrap();
        #[cfg(unix)]
        std::fs::set_permissions(path, std::fs::Permissions::from_mode(0o755)).unwrap();
    }
    #[cfg(unix)]
    for (file, fix) in [
        ("kotlin/bin/kotlinc", "put kotlinc on PATH"),
        (
            "kotlin/lib/kotlin-stdlib.jar",
            "set KOTLINC and KOTLIN_STDLIB",
        ),
        ("bin/python3", "install python3"),
    ] {
        let path = root.join(file);
        std::fs::rename(&path, path.with_extension("off")).unwrap();
        let missing = remedy();
        assert!(missing.contains(fix), "{missing}");
        assert_android_blocked(run, &missing);
        std::fs::rename(path.with_extension("off"), path).unwrap();
    }
}

pub(super) fn assert_android_blocked(
    run: &dyn Fn(&[&str]) -> (i32, serde_json::Value),
    missing: &str,
) {
    let (status, plan) = run(&["build", "android", "--plan"]);
    assert_eq!(status, 0);
    assert_eq!(plan["result"]["state"], "blocked");
    assert_eq!(plan["result"]["build_mode"], serde_json::Value::Null);
    assert_eq!(plan["result"]["blockers"], serde_json::json!([missing]));
    let (status, build) = run(&["build", "android", "--profile", "app-drop"]);
    assert_eq!(status, 3);
    let finding = &build["findings"][0];
    assert_eq!(finding["id"], "build.host-unavailable");
    assert_eq!(finding["actual"], "setup.missing-android-prerequisite");
    assert_eq!(finding["message"], missing);
}

/// A partial installation has the tools that check `app.ts`, without the program that the build runs.
#[cfg(unix)]
#[test]
fn check_android_names_a_missing_typescript_driver_and_its_repair() {
    let scratch = tempfile::tempdir().unwrap();
    let root = scratch.path();
    let cache = root.join(".cache/exact/ts-tools");
    for tool in ["bin/esbuild", "lib/tsc"] {
        android::executable(&cache.join("esbuild-0.28.2-tsc-7.0.2").join(tool));
    }
    // No source calls the module. The build compiles it all the same.
    std::fs::write(
        root.join("app.contract"),
        "component App:\n  view:\n    text \"Hi\"\n",
    )
    .unwrap();
    let warnings = |tools: Option<&std::path::Path>| {
        let mut command = Command::new(env!("CARGO_BIN_EXE_exact"));
        android::configure(&mut command, root);
        if let Some(tools) = tools {
            command.env("EXACT_TS_TOOLS_DIR", tools);
        }
        let output = command
            .current_dir(root)
            .args(["check", "android", "app.contract", "--json"])
            .output()
            .unwrap();
        assert!(output.status.success(), "{output:?}");
        let checked: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        let findings = checked["findings"].as_array().unwrap().clone();
        findings
            .into_iter()
            .filter(|finding| finding["actual"] == "contract-ts-tools-missing")
            .map(|finding| finding["message"].as_str().unwrap().to_owned())
            .collect::<Vec<_>>()
    };
    assert_eq!(warnings(None), [""; 0]);
    std::fs::write(root.join("app.ts"), "export const greet = () => \"Hi\";\n").unwrap();
    let repair = format!(
        "exact-ts-build, which is not installed. Run this from the clone: cargo install --locked --path js/ts-build --root \"{}\"",
        cache.display()
    );
    let missing = warnings(None);
    assert!(
        missing.len() == 1 && missing[0].ends_with(&repair),
        "{missing:?}"
    );
    let other = root.join("tools");
    android::executable(&other.join("bin/exact-ts-build"));
    assert_eq!(warnings(Some(&other)), [""; 0]);
    // The repair installs the driver here.
    android::executable(&cache.join("bin/exact-ts-build"));
    assert_eq!(warnings(None), [""; 0]);
}
