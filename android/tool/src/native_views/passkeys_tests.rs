//! What each passkey operation adds to an app.

use super::{android_plan, ran_with_kotlin, stage_package};

#[test]
fn passkeys_link_only_the_requested_operations() {
    let apps = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../modules/packages/passkeys/tests");
    let dir = tempfile::tempdir().unwrap();
    for name in ["signing", "probe", "support"] {
        let out = dir.path().join(name);
        stage_package(&apps.join(name), &out);
        assert_eq!(out.join("Capabilities.kt").exists(), name == "probe");
        assert_eq!(out.join("Support.kt").exists(), name == "support");
        assert_eq!(out.join("Passkeys.kt").exists(), name == "signing");
        assert!(!out.join("Details.kt").exists());
        assert!(!out.join("Immediate.kt").exists());
        assert_eq!(out.join("Standard.kt").exists(), name == "signing");
        assert!(!out.join("ExactModules.json").exists());
    }
    for name in ["account", "details"] {
        let app = apps.join(name);
        let plan = android_plan(&app);
        assert!(crate::native_views::push::recorded(&plan).contains("@exact/passkeys"));
        assert!(crate::native_views::push::record(&app, &plan)
            .unwrap()
            .is_some());
    }
}

#[test]
fn passkeys_false_does_not_link_immediate_sign_in() {
    let app = tempfile::tempdir().unwrap();
    let account = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../modules/packages/passkeys/tests/account");
    std::fs::copy(account.join("app.json"), app.path().join("app.json")).unwrap();
    let text = std::fs::read_to_string(account.join("app.contract")).unwrap();
    for (value, linked) in [
        ("false", false),
        ("none", false),
        ("true", true),
        ("known.options != \"\"", true),
    ] {
        let source = text.replace("Credentials=true", &format!("Credentials={value}"));
        std::fs::write(app.path().join("app.contract"), source).unwrap();
        let plan = android_plan(app.path());
        assert_eq!(
            crate::native_views::push::recorded(&plan).contains("@exact/passkeys"),
            linked,
            "{value}"
        );
    }
}

#[test]
fn passkeys_release_pins_the_selected_sign_in_adapter_even_with_updates() {
    let app = tempfile::tempdir().unwrap();
    let details = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../modules/packages/passkeys/tests/details");
    std::fs::copy(details.join("app.json"), app.path().join("app.json")).unwrap();
    let source = std::fs::read_to_string(details.join("app.contract")).unwrap()
        .replace("use ", "use get, PasskeyResult, ")
        .replace("  view:", "  mutation login as shape PasskeyResult\n  action enter:\n    send login = get(options=\"{}\")\n  view:")
        .replace("    column:", "    column:\n      button \"Sign in\" press=enter");
    let release = |text: &str| {
        std::fs::write(app.path().join("app.contract"), text).unwrap();
        crate::native_views::inspect(app.path(), &android_plan(app.path())).unwrap()
    };
    let ordinary = release(&source);
    let immediate = release(&source.replace(
        "options=\"{}\"",
        "options=\"{}\", preferImmediatelyAvailableCredentials=true",
    ));
    assert_ne!(ordinary.implementations, immediate.implementations);
    assert!(ordinary.check(&immediate).is_err());
}

#[test]
#[ignore = "requires the Android SDK, Gradle, Kotlin and Java 17 or newer"]
fn passkeys_and_push_link_together() {
    if ran_with_kotlin("native_views_tests::passkeys::passkeys_and_push_link_together") {
        return;
    }
    let packages = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages");
    let alarm = packages.join("notifications/tests/alarm");
    let app = tempfile::tempdir().unwrap();
    let manifest = std::fs::read_to_string(alarm.join("app.json"))
        .unwrap()
        .replace("\"packages\": [", "\"packages\": [\"@exact/passkeys\", ")
        .replace("\"grants\": [", "\"grants\": [\"passkeys\", ");
    std::fs::write(app.path().join("app.json"), manifest).unwrap();
    std::fs::copy(
        alarm.join("google-services.json"),
        app.path().join("google-services.json"),
    )
    .unwrap();
    let out = tempfile::tempdir().unwrap();
    for name in ["details", "account"] {
        let text =
            std::fs::read_to_string(packages.join(format!("passkeys/tests/{name}/app.contract")))
                .unwrap();
        let source = format!("use subscribePush, PushSubscription from \"@exact/notifications\"\n{text}")
            .replace("  view:", "  mutation registered as shape PushSubscription\n  action join:\n    send registered = subscribePush()\n  view:")
            .replace("    column:", "    column:\n      button \"Join\" press=join");
        std::fs::write(app.path().join("app.contract"), source).unwrap();
        stage_package(app.path(), &out.path().join(name));
    }
}
