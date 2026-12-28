//! The built `exact` that these tests start, and the answer it prints.
use serde_json::Value;
use std::path::{Path, PathBuf};
use std::process::{Command, Output};

/// The built `exact`. It is built once: on macOS Cargo copies the program out again on each
/// build, also of the same sources, and the system kills a process that starts meanwhile.
pub fn exact() -> &'static Path {
    static BUILT: std::sync::OnceLock<PathBuf> = std::sync::OnceLock::new();
    BUILT.get_or_init(|| {
        if let Some(binary) = std::env::var_os("EXACT_VERIFY_TEST_BINARY") {
            return binary.into();
        }
        if std::env::var_os("EXACT_SESSION_TEST_PREBUILT").is_none() {
            let built = Command::new(env!("CARGO"))
                .args(["build", "--quiet", "-p", "exact-cli", "--bins"])
                .status()
                .expect("cargo runs");
            assert!(built.success(), "`cargo build -p exact-cli --bins` failed");
        }
        let deps = std::env::current_exe().unwrap();
        let dir = deps.parent().unwrap();
        let profile = if dir.ends_with("out")
            && dir.ancestors().nth(3).is_some_and(|p| p.ends_with("build"))
        {
            dir.ancestors().nth(4).unwrap()
        } else {
            dir.parent().unwrap()
        };
        profile.join("exact")
    })
}

/// The envelope a command printed. Without one, the exit status and stderr say why.
pub fn envelope(out: &Output) -> Value {
    serde_json::from_slice(&out.stdout).unwrap_or_else(|e| {
        panic!("no envelope: {e}\n{}\n{}", out.status, String::from_utf8_lossy(&out.stderr))
    })
}
