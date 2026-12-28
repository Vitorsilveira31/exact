//! What `build.sh` says before it compiles its own tools, which Cargo does silently.
#![cfg(unix)]

#[test]
fn a_build_says_that_it_compiles_new_tools() {
    let script = concat!(
        include_str!("../build.sh"),
        include_str!("../host-sources.sh")
    );
    let start = script.find("compile_tools() {").unwrap();
    let end = start + script[start..].find("\n}\n").unwrap() + 3;
    let compile_tools = &script[start..end];
    let dir = tempfile::tempdir().unwrap();
    let build = |revision: &str, cargo: &str| {
        let probe = format!(
            "set -eu; exec 3>&1; root=$PWD
git() {{ echo {revision}; }}
cargo() {{ mkdir -p target/host-dev; : > target/host-dev/exact-core-link; \
chmod +x target/host-dev/exact-core-link; {cargo}; }}
{compile_tools}
compile_tools -p tool"
        );
        let out = std::process::Command::new("/bin/sh")
            .args(["-c", &probe])
            .env_remove("CARGO_TARGET_DIR")
            .current_dir(dir.path())
            .output()
            .unwrap();
        let said = String::from_utf8(out.stdout).unwrap();
        (
            said.contains("Compiling the build tools."),
            out.status.success(),
        )
    };
    assert_eq!(build("one", "true"), (true, true));
    assert_eq!(build("one", "true"), (false, true));
    // Cargo can compile the tools again after the checkout moves.
    assert_eq!(build("two", "false"), (true, false));
    assert_eq!(build("two", "true"), (true, true));
    assert_eq!(build("two", "true"), (false, true));
}
