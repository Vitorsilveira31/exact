use super::stage_package;

#[test]
fn a_reminder_asks_for_its_permission_beside_a_position() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path().join("app");
    std::fs::create_dir(&app).unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.both","name":"Both"},"packages":["@exact/location","@exact/notifications"],
"grants":["geolocation","notifications.deliver"],"permissions":{"android.permission.ACCESS_COARSE_LOCATION":"Shows what is near you.",
"android.permission.POST_NOTIFICATIONS":"Tells you about an alarm."},
"host":{"android":{"notificationChannels":[{"id":"quiet","name":"Fire \"A\" $1","importance":"min"},{"id":"other","name":"Other"}]}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        r#"use getCurrentPosition, GeolocationResult from "@exact/location"
use scheduleLocal from "@exact/notifications"
component App:
  mutation place as shape GeolocationResult
  action locate:
    send place = getCurrentPosition()
  action remind:
    scheduleLocal(id="a", title="Look", requestPermission=true)
  view:
    column:
      button "Find me" press=locate
      button "Remind" press=remind
"#,
    )
    .unwrap();
    let both = dir.path().join("both");
    stage_package(&app, &both);
    let read = |name: &str| std::fs::read_to_string(both.join(name)).unwrap();
    let manifest = read("AndroidManifest.xml");
    assert!(manifest.contains("android.permission.POST_NOTIFICATIONS"));
    // The provider posts at once and needs no alarm.
    assert!(!manifest.contains("<receiver"), "{manifest}");
    let calls = read("calls.kt");
    assert!(calls.contains("reminders.close()"));
    for channel in [
        r#"ReminderChannel("quiet", "Fire \"A\" \$1", 1)"#,
        r#"ReminderChannel("other", "Other", 3)"#,
    ] {
        assert!(calls.contains(channel), "{calls}");
    }
    for prompt in [
        r#""local/@exact/location/getCurrentPosition" -> setOf("android.permission.ACCESS_COARSE_LOCATION")"#,
        r#""local/@exact/notifications/scheduleLocal" -> setOf("android.permission.POST_NOTIFICATIONS")"#,
    ] {
        assert!(calls.contains(prompt), "{calls}");
    }
}

#[test]
fn a_meter_and_network_changes_share_one_module_runtime() {
    let dir = tempfile::tempdir().unwrap();
    let app = &dir.path().join("app");
    std::fs::create_dir(app).unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.both","name":"Both"},"packages":["@exact/device","@exact/media"],
"grants":["media.microphone"],"permissions":{"android.permission.RECORD_AUDIO":"Shows the level.",
"android.permission.ACCESS_NETWORK_STATE":"Shows the network."}}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        r#"use audioLevel from "@exact/media"
use networkChanges, NetworkState from "@exact/device"
component App:
  resource level = audioLevel() as shape number
  resource link = networkChanges() as shape NetworkState
  view:
    text `${level} ${link.connection}`
"#,
    )
    .unwrap();
    let out = dir.path().join("out");
    stage_package(app, &out);
    let manifest = std::fs::read_to_string(out.join("AndroidManifest.xml")).unwrap();
    for permission in ["ACCESS_NETWORK_STATE", "RECORD_AUDIO"] {
        assert!(manifest.contains(permission), "{manifest}");
    }
    let copies = std::fs::read_dir(&out)
        .unwrap()
        .filter_map(|file| std::fs::read_to_string(file.unwrap().path()).ok())
        .filter(|text| text.contains("enum class CallOrigin"))
        .count();
    assert_eq!(copies, 1);
    let calls = std::fs::read_to_string(out.join("calls.kt")).unwrap();
    assert!(calls.contains("override fun close() { device.close(); recorder.close() }"));
}
