use super::run;

#[test]
fn seeded_one_grant_declares_background_location_on_ios_and_android() {
    const SERVICE: &str = r#"<service android:name="exact.local.recorder.RecorderService" android:exported="false" android:foregroundServiceType="location"/>"#;
    let xml = |body: &str| {
        format!(
            r#"<manifest xmlns:android="http://schemas.android.com/apk/res/android"><application>{body}</application></manifest>"#
        )
    };
    let check = |target: &str, grants: &str, module: &str, app: &str| {
        let config = format!(
            r#"{{"app":{{"id":"example.recorder","name":"Recorder"}},"packages":["local/recorder"],"grants":[{grants}],
            "apple":{{"permissions":{{"NSLocationWhenInUseUsageDescription":"Record your route while the screen is locked."}}}}}}"#
        );
        let (out, _) = run(
            &format!("exact check {target}"),
            &[
                ("app.json", config.as_bytes()),
                (
                    "app.contract",
                    br#"use start from "local/recorder"
component App:
  mutation started as shape string
  action record:
    send started = start()
  view:
    button "Record" press=record
"#,
                ),
                (
                    "modules/recorder/module.contract",
                    b"module:\n  requires geolocation\n  requires geolocation.background-updates\n  present start() -> string\n",
                ),
                (
                    "modules/recorder/ios/Recorder.swift",
                    b"import ExactAppModules\n",
                ),
                (
                    "modules/recorder/android/Recorder.kt",
                    b"package exact.local.recorder\n",
                ),
                (
                    "modules/recorder/android/AndroidManifest.xml",
                    xml(module).as_bytes(),
                ),
                ("android/AndroidManifest.xml", xml(app).as_bytes()),
            ],
        );
        let messages: Vec<_> = out.findings.iter().map(|f| f.message.as_str()).collect();
        (out.exit_code, messages.join("\n"))
    };
    let both = r#""geolocation","geolocation.background-updates""#;
    for target in ["ios", "android"] {
        let (code, messages) = check(target, both, SERVICE, SERVICE);
        assert_eq!(code, 0, "{target}: {messages}");
        let (code, messages) = check(target, r#""geolocation""#, SERVICE, SERVICE);
        assert_eq!(code, 1, "{target}");
        // Each host words the repair in its own way.
        let grant = "geolocation.background-updates";
        assert!(
            messages.contains("Add ") && messages.contains(grant),
            "{target}: {messages}"
        );
    }
    let other = SERVICE.replace(r#""location""#, r#""dataSync""#);
    for (module, app, expected) in [
        (SERVICE, "", "Approve application/service"),
        ("", "", r#"android:foregroundServiceType="location""#),
        (
            &other,
            &other,
            r#"android:foregroundServiceType="location""#,
        ),
    ] {
        let (code, messages) = check("android", both, module, app);
        assert_eq!(code, 1, "{module}");
        assert!(messages.contains(expected), "{messages}");
        assert_eq!(check("ios", both, module, app).0, 0);
    }
}
