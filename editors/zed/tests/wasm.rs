//! Zed builds the extension for `wasm32-wasip2`.

use std::io::Write;
use std::path::Path;
use std::process::Command;

const TARGET: &str = "wasm32-wasip2";

#[test]
fn the_extension_compiles_as_zed_compiles_it() {
    let library = Command::new(std::env::var_os("RUSTC").unwrap_or_else(|| "rustc".into()))
        .args(["--print", "target-libdir", "--target", TARGET])
        .output()
        .unwrap();
    let library = String::from_utf8(library.stdout).unwrap();
    assert!(!library.is_empty());
    if !Path::new(library.trim()).exists() {
        // The test runner hides what a passing test prints, but not a direct write.
        let notice = format!("not run: rustup target add {TARGET}\n");
        std::io::stderr().write_all(notice.as_bytes()).unwrap();
        return;
    }
    let built = Command::new(env!("CARGO"))
        .args(["build", "--locked", "--target", TARGET, "--target-dir"])
        .arg(Path::new(env!("CARGO_TARGET_TMPDIR")).join("wasm"))
        .current_dir(env!("CARGO_MANIFEST_DIR"))
        .output()
        .unwrap();
    let errors = String::from_utf8_lossy(&built.stderr);
    assert!(built.status.success(), "{errors}");
}
