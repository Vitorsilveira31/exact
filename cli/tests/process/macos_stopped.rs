//! A Mac build that is stopped leaves no second app beside the product.
use std::{
    fs,
    os::unix::process::CommandExt,
    path::Path,
    process::{Command, Stdio},
    time::{Duration, Instant},
};

fn stages(dir: &Path) -> usize {
    let entries = fs::read_dir(dir).into_iter().flatten().flatten();
    entries
        .filter(|e| e.file_name().to_string_lossy().starts_with(".mac-build-"))
        .count()
}

#[test]
fn a_stopped_mac_build_leaves_its_stage_out_of_sight() {
    let app = tempfile::Builder::new().prefix("Hello").tempdir().unwrap();
    fs::write(
        app.path().join("app.contract"),
        "component Hello\n  view\n    text \"Hello\"\n",
    )
    .unwrap();
    let mut build = Command::new(env!("CARGO_BIN_EXE_exact"))
        .current_dir(app.path())
        .env_remove("EXACT_TOOLCHAIN_ROOT")
        .args(["build", "macos"])
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .process_group(0)
        .spawn()
        .unwrap();
    let out = app.path().join(".exact/build/macos");
    let limit = Instant::now() + Duration::from_secs(60);
    // The stage stays while the native code compiles.
    while stages(&out) + stages(&out.join("work")) == 0 {
        assert!(build.try_wait().unwrap().is_none(), "the build ended first");
        assert!(Instant::now() < limit, "no stage was made");
        std::thread::sleep(Duration::from_millis(20));
    }
    let group = format!("-{}", build.id());
    let killed = Command::new("/bin/kill")
        .args(["-9", "--", &group])
        .status();
    assert!(killed.unwrap().success());
    build.wait().unwrap();
    assert_eq!((stages(&out), stages(&out.join("work"))), (0, 1));
}
