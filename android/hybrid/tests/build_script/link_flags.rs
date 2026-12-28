//! The flags that the build script gives the native library for the calls of an app.

#[test]
fn only_a_fixed_build_without_a_latest_value_stream_omits_the_sharing_of_its_calls() {
    let script = super::BUILD;
    let from = script.find(
        "if [ \"$has_native_views$has_local_calls$has_event_streams\" != 000 ]; then\n    cargo_",
    );
    let block = &script[from.unwrap()..];
    let block = &block[..block.find("\nfi\n").unwrap() + 4];
    let probe = format!("set -eu\ncargo_feature_flags= rustflags=\n{block}echo \"$rustflags\"\n");
    for (shares, profile, omits) in [
        ("0", "release", true),
        ("1", "release", false),
        ("0", "web", true),
        ("1", "web", false),
        ("0", "host-dev", false),
    ] {
        let output = std::process::Command::new("/bin/sh")
            .args(["-c", &probe])
            .envs([("has_native_views", "1"), ("has_local_calls", "1")])
            .env("has_event_streams", "0")
            .env("lossless_changes", if shares == "1" { "0" } else { "1" })
            .envs([("profile", profile), ("shared_streams", shares)])
            .output()
            .unwrap();
        assert!(output.status.success(), "{output:?}");
        let flags = String::from_utf8(output.stdout).unwrap();
        assert_eq!(
            flags.contains("exact_no_lossless_changes"),
            shares == "1" && profile != "host-dev"
        );
        assert_eq!(
            flags.contains("exact_no_shared_streams"),
            omits,
            "{shares} {profile}"
        );
    }
}

/// Requests of `app.ts` use the queue of module calls, and the bridge only when a module does.
#[test]
fn an_app_that_sends_requests_has_no_bridge_for_module_calls() {
    let script = super::BUILD;
    let block = &script[script
        .find("if [ \"$has_local_calls$has_app_http\" != 00 ]")
        .unwrap()..];
    let block = &block[..block.find("if [ \"$profile\" = host-dev ]").unwrap()];
    let probe = format!("set -eu\nrustflags=\n{block}echo $rustflags\n");
    for (calls, http, upload, download, secrets, flags) in [
        ("0", "0", "0", "0", "0", ""),
        ("0", "0", "0", "0", "1", "--cfg exact_app_secrets"),
        ("1", "0", "0", "0", "0", "--cfg exact_local_calls"),
        (
            "0",
            "1",
            "0",
            "0",
            "0",
            "--cfg exact_app_http --cfg exact_no_module_calls --cfg exact_local_calls",
        ),
        (
            "1",
            "1",
            "0",
            "0",
            "0",
            "--cfg exact_app_http --cfg exact_local_calls",
        ),
        (
            "1",
            "1",
            "1",
            "0",
            "0",
            "--cfg exact_app_upload --cfg exact_app_http --cfg exact_local_calls",
        ),
        (
            "1",
            "1",
            "0",
            "1",
            "0",
            "--cfg exact_app_download --cfg exact_app_http --cfg exact_local_calls",
        ),
    ] {
        let output = std::process::Command::new("/bin/sh")
            .args(["-c", &probe])
            .envs([
                ("has_local_calls", calls),
                ("has_app_http", http),
                ("has_app_upload", upload),
                ("has_app_download", download),
                ("has_app_secrets", secrets),
            ])
            .output()
            .unwrap();
        assert!(output.status.success(), "{output:?}");
        assert_eq!(String::from_utf8(output.stdout).unwrap().trim(), flags);
    }
}
