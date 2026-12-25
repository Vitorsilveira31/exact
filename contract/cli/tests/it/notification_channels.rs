//! The channels of `host.android.notificationChannels` and the reminders that name one.
use contract::Manifest;
use std::fs;
use std::path::{Path, PathBuf};

fn folder(name: &str) -> PathBuf {
    let name = format!("contract-channels-{name}-{}", std::process::id());
    let dir = std::env::temp_dir().join(name);
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(dir.join("assets")).unwrap();
    dir
}

fn write(dir: &Path, channels: &str, call: &str) {
    let app_json = format!(
        r#"{{"app":{{"id":"test.channels","name":"Channels"}},"packages":["@exact/notifications"],
"grants":["notifications.deliver"],"host":{{"android":{{"notificationChannels":{channels}}}}}}}"#
    );
    fs::write(dir.join("app.json"), app_json).unwrap();
    let source = format!(
        r#"use scheduleLocal as remind from "@exact/notifications"
component App:
  state kind = "alarms"
  action post:
    if kind == "alarms":
      remind(id="a", title="Police"{call})
  view:
    button "Post" press=post
"#
    );
    fs::write(dir.join("app.contract"), source).unwrap();
}

#[test]
fn a_literal_channel_is_one_that_the_app_declares() {
    let channels = r#"[{"id":"alarms","name":"Alarms"}]"#;
    let dir = folder("literal");
    let compile = |channels: &str, call: &str| {
        write(&dir, channels, call);
        contract::compile_path(&dir.join("app.contract"))
    };
    for call in [
        "",
        r#", channelId="alarms""#,
        r#", channelId="default""#,
        ", channelId=kind",
    ] {
        compile(channels, call).unwrap_or_else(|e| panic!("{call}: {e:?}"));
    }
    for (channels, call) in [
        (channels, r#", channelId="alarm""#),
        (channels, ", channelId=`alarm`"),
        ("[]", r#", channelId="alarms""#),
    ] {
        let error = compile(channels, call).unwrap_err();
        assert!(
            error.message.contains("host.android.notificationChannels"),
            "{error:?}"
        );
        // The error points at the id.
        assert_eq!((error.span.line, error.span.col), (6, 48), "{error:?}");
    }
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn an_android_build_reads_each_channel_and_its_sound() {
    let dir = folder("read");
    fs::write(dir.join("assets/ring.ogg"), "OggS").unwrap();
    let read = |channels: &str| {
        write(&dir, channels, "");
        let manifest = Manifest::read(&dir)?;
        // Other hosts do not package the sounds.
        manifest.check_files(&dir, "ios").unwrap();
        manifest.check_files(&dir, "android")?;
        let channels = manifest.notification_channels(&dir)?;
        let rows = channels.into_iter().map(|c| {
            format!(
                "{}/{}/{}/{:?}",
                c.id,
                c.name,
                c.importance,
                c.sound.map(|s| s.0)
            )
        });
        Ok::<_, String>(rows.collect::<Vec<_>>())
    };
    let rows = r#"[{"id":"a","name":"A","importance":"min"},{"id":"b","name":"B","importance":"low"},{"id":"c","name":"C"},
{"id":"d","name":"D","importance":"default"},{"id":"e","name":"E","importance":"high","sound":"assets/ring.ogg"}]"#;
    let expected = [
        "a/A/1/None",
        "b/B/2/None",
        "c/C/3/None",
        "d/D/3/None",
        r#"e/E/4/Some("ogg")"#,
    ];
    assert_eq!(read(rows).unwrap(), expected);
    for (channels, reason) in [
        (
            r#"[{"id":"a","name":"A"},{"id":"a","name":"B"}]"#,
            "declares \"a\" twice",
        ),
        (
            r#"[{"id":"a","name":"A","sound":"assets/none.wav"}]"#,
            "cannot be read",
        ),
        (
            r#"[{"id":"a","name":"A","sound":"assets/../../ring.wav"}]"#,
            "cannot be read",
        ),
        (
            r#"[{"id":"a","name":"A","sound":"assets/ring.flac"}]"#,
            "Name a .wav, .ogg or .mp3 file",
        ),
        (
            r#"[{"id":"a","name":"A","importance":"urgent"}]"#,
            "importance",
        ),
        (r#"[{"id":"a"}]"#, "name"),
        (r#"[{"id":" ","name":"A"}]"#, "id"),
        (r#"[{"id":"a","name":"A","volume":3}]"#, "volume"),
    ] {
        let error = read(channels).unwrap_err();
        assert!(error.contains(reason), "{reason}: {error}");
    }
    fs::remove_dir_all(dir).unwrap();
}
