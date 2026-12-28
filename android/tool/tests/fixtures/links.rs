//! Tests that link an app as build.sh does. The tool reads the package and the SDK's files from the
//! environment, which all tests of one process share, so each of these runs in its own.
use std::process::Command;

const LINKS: &str = "EXACT_ANDROID_LINK_TEST";

/// Whether this process is a [`link_process`].
pub(crate) fn links() -> bool {
    std::env::var_os(LINKS).is_some()
}

/// `test` alone in a process with what build.sh gives the tool for an app named `package`.
pub(crate) fn link_process(test: &str, package: &str) -> Command {
    let (sdk, _) = crate::hybrid_sdk(false).unwrap();
    let mut process = Command::new(std::env::current_exe().unwrap());
    process
        .args(["--ignored", "--nocapture", "--exact", test])
        .env(LINKS, "1")
        .env("EXACT_ANDROID_JAR", sdk.jar)
        .env("EXACT_AAPT2", sdk.aapt2)
        .env("EXACT_ANDROID_PACKAGE", package);
    process
}

pub(crate) fn passed(process: &mut Command) -> bool {
    let output = process.output().unwrap();
    let said = String::from_utf8_lossy(&output.stdout);
    println!("{said}{}", String::from_utf8_lossy(&output.stderr));
    // A name that selects no test also ends with success.
    output.status.success() && said.contains("1 passed")
}

/// Runs `test` in its [`link_process`]. Answers false there, where the test goes on.
pub(crate) fn ran_apart(test: &str, package: &str) -> bool {
    let apart = !links();
    assert!(!apart || passed(&mut link_process(test, package)), "{test}");
    apart
}
