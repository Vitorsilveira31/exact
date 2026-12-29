//! Associated domains, which the simulator link and the signer carry and the resident app refuses.
use super::*;

#[test]
fn associated_domains_resident_refusal_names_a_supported_link() {
    let out = tempfile::tempdir().unwrap();
    let dir = out.path();
    let link = "exact build ios --sdk simulator";
    for (field, value, view, command) in [
        (
            "keychainGroups",
            "org.example.signin",
            r#"text "Test""#,
            link,
        ),
        (
            "associatedDomains",
            "applinks:example.org",
            r#"text "Test""#,
            link,
        ),
        (
            "appGroups",
            "group.org.example.shared",
            r#"text "Test""#,
            link,
        ),
        ("mailClient", "mailto", r#"text "Test""#, link),
        (
            "associatedDomains",
            "applinks:example.org",
            r#"video "assets/tour.mp4" aria-label="Tour""#,
            "exact-apple-tool build simulator --app ./app.contract development core",
        ),
    ] {
        let mut manifest = serde_json::json!({"app":{"id":"org.example.test","name":"Test"},
            "host":{"ios":{(field):[value]}}});
        if field == "mailClient" {
            manifest["host"]["ios"] = serde_json::json!({"mailClient":true,"urlSchemes":[value]});
        }
        fs::write(dir.join("app.json"), manifest.to_string()).unwrap();
        fs::write(
            dir.join("app.contract"),
            format!("component Test:\n  view:\n    {view}\n"),
        )
        .unwrap();
        let refusal = resident::Resident::preflight("domains", dir).unwrap_err();
        assert!(refusal.to_string().contains(field), "{refusal}");
        assert!(refusal.to_string().contains(command), "{view}: {refusal}");
    }
}

#[cfg(target_os = "macos")]
#[test]
fn associated_domains_reach_the_simulator_and_device_signers() {
    use exact_apple_stamp::SdkTarget::{Device, Simulator};
    use serde_json::json;

    let out = tempfile::tempdir().unwrap();
    let dir = out.path();
    let manifest = json!({"app":{"id":"org.example.test","name":"Test"},
        "host":{"ios":{"associatedDomains":["applinks:example.org","webcredentials:example.org"]}}});
    fs::write(dir.join("app.json"), manifest.to_string()).unwrap();
    let app = contract::Manifest::read(dir).unwrap();
    let packages = native_views::local::Packages::default();
    let grants = |sdk, dev| packages.ios_entitlements(&app, "org.example.test", sdk, dev, false);
    let simulator = grants(Simulator, true);
    let mut args = Vec::new();
    let sections =
        swift_link::entitle_simulator(&mut args, &out.path().join("Test.app"), true, &simulator)
            .unwrap();
    let inputs = json!({
        "manifest": app.json,
        "link": args,
        "simulator": simulator.plist(false),
        "device": grants(Device, true),
        "release": grants(Device, false).plist(false),
    });
    // Captured, because its test lines would otherwise split those of the tests beside this one.
    let checked = std::process::Command::new("/usr/bin/python3")
        .arg("-IB")
        .arg(root().join("cli/tests/build_ios/development.py"))
        .arg("domains")
        .arg(inputs.to_string())
        .output()
        .unwrap();
    sections.remove().unwrap();
    assert!(
        checked.status.success(),
        "{}",
        String::from_utf8_lossy(&checked.stderr)
    );
}
