//! What a signature needs, and which bundles leave with one.
use super::*;

#[test]
fn seeded_device_requires_external_signing_before_publication() {
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    make_app(app.path());
    make_host_pack(pack.path(), SdkTarget::Device);
    for args in [&["--sdk", "device"][..], &[], &["--profile", "app-drop"]] {
        let output = signed_stamp(app.path(), pack.path(), out.path())
            .args(args)
            .output()
            .unwrap();
        let envelope: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        let finding = &envelope["findings"][0];
        assert_eq!(output.status.code(), Some(3), "{envelope}");
        assert_eq!(finding["id"], "build.signing-unavailable");
        let why = finding["message"].as_str().unwrap();
        if cfg!(windows) {
            assert!(
                why.contains("macOS with Xcode") && !why.contains("--unsigned"),
                "{why}"
            );
        } else {
            assert!(
                why.contains("--unsigned") && why.contains("externally"),
                "{why}"
            );
        }
        assert!(fs::read_dir(out.path()).unwrap().next().is_none());
    }
}

pub(super) fn signed_stamp(app: &Path, pack: &Path, out: &Path) -> Command {
    let mut command = Command::new(exact_bin());
    command
        .current_dir(app)
        .env("PATH", "")
        .env_remove("EXACT_TOOLCHAIN_ROOT")
        .env_remove("EXACT_TOOLCHAIN_ORIGIN")
        .env_remove("EXACT_APPLE_TOOLS")
        .env_remove("EXACT_IOS_SIGNER")
        .args(["build", "ios", "--json", "--host-pack"])
        .arg(pack)
        .arg("--out")
        .arg(out);
    command
}

#[cfg(target_os = "linux")]
#[test]
fn a_linux_host_refuses_a_missing_signer_or_an_unsigned_result() {
    use std::os::unix::fs::PermissionsExt;

    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    make_app_with_domains(app.path(), &[]);
    make_host_pack(pack.path(), SdkTarget::Simulator);

    let mut command = signed_stamp(app.path(), pack.path(), out.path());
    command.args(["--sdk", "simulator"]);
    let refused = |command: &mut Command, reason: &str| {
        let output = command.output().unwrap();
        let envelope: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        assert_eq!(output.status.code(), Some(3), "{envelope}");
        assert_eq!(envelope["findings"][0]["id"], "build.signing-unavailable");
        let message = envelope["findings"][0]["message"].as_str().unwrap();
        assert!(message.contains(reason), "{message}");
        assert!(fs::read_dir(out.path()).unwrap().next().is_none());
    };
    refused(&mut command, "EXACT_IOS_SIGNER");

    let signer = app.path().join("rcodesign");
    fs::write(&signer, "#!/bin/sh\nexit 0\n").unwrap();
    fs::set_permissions(&signer, fs::Permissions::from_mode(0o755)).unwrap();
    refused(command.env("EXACT_IOS_SIGNER", &signer), "CodeResources");
    fs::write(
        &signer,
        "#!/bin/sh\necho progress\necho 'fixture refused' >&2\nexit 7\n",
    )
    .unwrap();
    refused(&mut command, "fixture refused");
}

#[cfg(target_os = "linux")]
fn rcodesign_on_path() -> Option<std::path::PathBuf> {
    std::env::var_os("EXACT_RCODESIGN_TEST")
        .map(std::path::PathBuf::from)
        .or_else(|| {
            std::env::split_paths(&std::env::var_os("PATH")?)
                .map(|dir| dir.join("rcodesign"))
                .find(|candidate| candidate.is_file())
        })
}

#[cfg(target_os = "linux")]
fn signature_info(rcodesign: &Path, executable: &Path) -> String {
    let info = Command::new(rcodesign)
        .arg("print-signature-info")
        .arg(executable)
        .output()
        .unwrap();
    assert!(info.status.success(), "{info:?}");
    String::from_utf8(info.stdout).unwrap()
}

#[cfg(any(target_os = "macos", target_os = "linux"))]
#[test]
fn a_stamped_simulator_bundle_is_signed_without_device_entitlements() {
    #[cfg(target_os = "linux")]
    let Some(rcodesign) = rcodesign_on_path() else {
        eprintln!("skipping signature inspection, set EXACT_RCODESIGN_TEST or install rcodesign");
        return;
    };
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    make_app_with_domains(app.path(), &[]);
    make_host_pack(pack.path(), SdkTarget::Simulator);
    let mut command = signed_stamp(app.path(), pack.path(), out.path());
    command.args(["--sdk", "simulator"]);
    #[cfg(target_os = "linux")]
    command.env("EXACT_IOS_SIGNER", &rcodesign);
    let signed = command.output().unwrap();
    assert!(signed.status.success(), "{signed:?}");
    let envelope: serde_json::Value = serde_json::from_slice(&signed.stdout).unwrap();
    assert_eq!(envelope["verdict"], "pass");
    assert_eq!(envelope["result"]["signed"], true);
    let bundle = Path::new(envelope["result"]["bundle"].as_str().unwrap());
    assert!(bundle.join("_CodeSignature/CodeResources").is_file());
    let events = build_events(&signed.stderr);
    assert!(events
        .iter()
        .any(|e| e["step"] == "signing" && e["phase"] == "done"));

    #[cfg(target_os = "macos")]
    {
        let verify = Command::new("/usr/bin/codesign")
            .args(["--verify", "--deep", "--strict"])
            .arg(bundle)
            .output()
            .unwrap();
        assert!(verify.status.success(), "{verify:?}");
        let info = Command::new("/usr/bin/codesign")
            .args(["-d", "--entitlements", "-", "--xml"])
            .arg(bundle)
            .output()
            .unwrap();
        assert!(info.status.success(), "{info:?}");
        let xml = String::from_utf8(info.stdout).unwrap();
        assert!(!xml.contains("get-task-allow"), "{xml}");
    }

    #[cfg(target_os = "linux")]
    {
        let template = &HostPackManifest::default_for(SdkTarget::Simulator).hosts[0];
        let carrier = pack
            .path()
            .join(&template.bundle_dir)
            .join(&template.executable_name);
        let unsigned = signature_info(&rcodesign, &carrier);
        assert!(!unsigned.contains("slot: CodeDirectory"), "{unsigned}");
        // Ad hoc signatures have no CMS payload. Inspect the signed executable directly.
        let printed = signature_info(&rcodesign, &bundle.join(&template.executable_name));
        assert!(printed.contains("slot: CodeDirectory"), "{printed}");
        assert!(!printed.contains("get-task-allow"), "{printed}");
    }
}

#[test]
fn associated_domains_cannot_be_signed_with_only_a_simulator_template() {
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    let out = TempDir::new().unwrap();
    make_app(app.path());
    make_host_pack(pack.path(), SdkTarget::Simulator);
    let result = signed_stamp(app.path(), pack.path(), out.path())
        .args(["--sdk", "simulator"])
        .output()
        .unwrap();
    let env: serde_json::Value = serde_json::from_slice(&result.stdout).unwrap();
    let reason = if cfg!(target_os = "macos") {
        "install a toolchain"
    } else {
        "macOS with Xcode"
    };
    assert!(
        env["findings"][0]["message"]
            .as_str()
            .unwrap()
            .contains(reason),
        "{env}"
    );
    assert!(!build_events(&result.stderr)
        .iter()
        .any(|e| e["step"] == "signing"));
    assert!(fs::read_dir(out.path()).unwrap().next().is_none());
}

#[test]
fn seeded_device_signing_is_explicit_and_private() {
    let app = TempDir::new().unwrap();
    make_app(app.path());
    for key in ["sign-identity", "provisioning-profile", "device"] {
        let quoted = format!("--{key} private-value");
        let args = ["build".into(), "ios".into(), quoted, "--json".into()];
        let env = exact_cli::run(&args, app.path());
        assert_eq!(env.exit_code, 2);
        assert!(!serde_json::to_string(&env)
            .unwrap()
            .contains("private-value"));
    }
    let pair = "--sign-identity=private-name --provisioning-profile private-path";
    for flags in [
        "--unsigned",
        "--release",
        "--plan",
        "--sdk simulator",
        "--profile app-drop",
        "--store-input archive",
        "--expect digest",
        "--sign-identity private-duplicate",
        "--unknown",
    ] {
        let output = Command::new(exact_bin())
            .current_dir(app.path())
            .env_remove("EXACT_TOOLCHAIN_ROOT")
            .args(["build", "ios", "--json", "--device", "private-phone"])
            .args(pair.split_whitespace())
            .args(flags.split_whitespace())
            .output()
            .unwrap();
        for stream in [&output.stdout, &output.stderr] {
            assert!(
                !String::from_utf8_lossy(stream).contains("private-"),
                "{flags}"
            );
        }
        assert_eq!(output.status.code(), Some(2), "{flags}");
    }
    for args in [
        "ios --sign-identity private-name",
        "ios --provisioning-profile private-path",
        "ios --device private-phone",
        "ios --sign-identity - --provisioning-profile private-path",
        "ios --sign-identity= --provisioning-profile private-path",
        "linux --provisioning-profile private-path",
        "android --device private-phone",
        "macos --release --provisioning-profile private-path",
    ] {
        let args = format!("build {args} --json");
        let args: Vec<_> = args.split_whitespace().map(String::from).collect();
        let env = exact_cli::run(&args, app.path());
        assert_eq!(env.exit_code, 2);
        assert!(!serde_json::to_string(&env).unwrap().contains("private-"));
    }
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_development_profile_and_keychain() {
    let app = TempDir::new().unwrap();
    let pack = TempDir::new().unwrap();
    make_app(app.path());
    make_host_pack(pack.path(), SdkTarget::Device);
    assert!(Command::new("/usr/bin/python3")
        .args(["-IB", "tests/build_ios/development.py"])
        .arg(exact_bin())
        .arg(app.path())
        .arg(pack.path())
        .env_remove("EXACT_TOOLCHAIN_ROOT")
        .status()
        .unwrap()
        .success());
}

#[test]
fn seeded_signing_inventory_refuses_signed_and_simulator_code() {
    use exact_toolchain::payload::unsigned_ios_file;
    let tmp = TempDir::new().unwrap();
    let file = tmp.path().join("binary");
    for (sdk, signature, allowed) in [
        (SdkTarget::Device, false, true),
        (SdkTarget::Simulator, false, false),
        (SdkTarget::Device, true, false),
    ] {
        fs::write(&file, host_executable(sdk, signature)).unwrap();
        assert_eq!(unsigned_ios_file(&file, true), allowed);
        assert!(!unsigned_ios_file(&file, false));
    }
}
