use super::{
    activity_types, android_plan, compile_generated_calls, run_staged, stage_package, tools,
};
use std::path::{Path, PathBuf};

fn tests() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages/media/tests")
}

const FEATURE: &str =
    r#"<uses-feature android:name="android.hardware.camera" android:required="false"/>"#;

/// Writes an app that records video and, on its own, sound.
fn records_both(dir: &Path) -> PathBuf {
    let both = dir.join("both");
    std::fs::create_dir(&both).unwrap();
    std::fs::copy(tests().join("clip/app.json"), both.join("app.json")).unwrap();
    let source = std::fs::read_to_string(tests().join("clip/app.contract")).unwrap();
    let source = source
        .replace(
            "use start",
            "use startAudioRecording, stopAudioRecording, start",
        )
        .replace(
            "  action finish:",
            "  action note:\n    startAudioRecording()\n  action noted:\n    send clip = stopAudioRecording()\n  action finish:",
        )
        .replace(
            "press=begin",
            "press=begin\n      button \"Note\" press=note\n      button \"Noted\" press=noted",
        );
    std::fs::write(both.join("app.contract"), source).unwrap();
    both
}

#[test]
fn only_an_app_that_records_video_links_the_camera() {
    let dir = tempfile::tempdir().unwrap();
    let stage = |app: &Path, name: &str| {
        let out = dir.path().join(name);
        stage_package(app, &out);
        move |file: &str| std::fs::read_to_string(out.join(file)).unwrap_or_default()
    };
    let read = stage(&tests().join("clip"), "clip");
    let manifest = read("AndroidManifest.xml");
    for part in [
        "android.permission.CAMERA",
        "android.permission.RECORD_AUDIO",
        FEATURE,
    ] {
        assert!(manifest.contains(part), "{part}\n{manifest}");
    }
    let calls = read("calls.kt");
    for part in [
        r#"startVideoRecording" -> setOf("android.permission.RECORD_AUDIO", "android.permission.CAMERA")"#,
        r#""local/@exact/media" -> camera.invokeExact("#,
        "camera.close()",
    ] {
        assert!(calls.contains(part), "{part}\n{calls}");
    }
    assert!(read("MovieTake.kt").contains("camera2"));
    assert!(read("RecordingProvider.kt").is_empty());

    let read = stage(&tests().join("meter"), "meter");
    let calls = read("calls.kt");
    assert!(read("VideoProvider.kt").is_empty() && read("MovieTake.kt").is_empty());
    assert!(
        !calls.contains("CAMERA") && !calls.contains("camera"),
        "{calls}"
    );
    assert!(!read("AndroidManifest.xml").contains("camera"));

    // One app records both. Each call goes to its own recorder, and a type is declared once.
    let both = records_both(dir.path());
    let read = stage(&both, "both-out");
    let calls = read("calls.kt");
    for part in [
        r#"if (operation.endsWith("VideoRecording")) camera.invokeExact("#,
        "else recorder.invokeExact(",
        r#"if (operation == "startAudioRecording") camera.busy"#,
        r#"startAudioRecording" -> setOf("android.permission.RECORD_AUDIO")"#,
    ] {
        assert!(calls.contains(part), "{part}\n{calls}");
    }

    // Both permissions need their reason.
    let plan = android_plan(&tests().join("clip"));
    let config = std::fs::read_to_string(both.join("app.json")).unwrap();
    for reason in [
        "Records your exercise.",
        "Records the sound of your exercise.",
    ] {
        std::fs::write(both.join("app.json"), config.replace(reason, " ")).unwrap();
        let error = crate::native_views::check_manifests(&plan, &both, 29).unwrap_err();
        assert!(error.contains("Explain android.permission."), "{error}");
    }
}

#[test]
#[ignore = "requires the Android SDK, Kotlin and Java 17 or newer"]
fn a_movie_through_generated_calls() {
    let dir = tempfile::tempdir().unwrap();
    let staged = dir.path().join("clip");
    let app = records_both(dir.path());
    let source = app.join("app.contract");
    let preview = std::fs::read_to_string(&source)
        .unwrap()
        .replace("use start", "use Viewfinder as camera-view, takeStillPhoto, start")
        .replace("  action begin:", "  mutation shot as shape string\n  action capture:\n    send shot = takeStillPhoto()\n  action begin:")
        .replace("press=begin", "press=begin\n      button \"Photo\" press=capture")
        .replace("column:", "column:\n      camera-view width=320 height=240");
    std::fs::write(source, preview).unwrap();
    stage_package(&app, &staged);
    // The doubles of the test take the place of these classes of the SDK.
    let jdk = tools::Jdk::resolve(&["java"]);
    let output = compile_generated_calls(&jdk, &staged, &[activity_types(dir.path())])
        .output()
        .unwrap();
    assert!(
        output.status.success(),
        "{}",
        tools::diagnostic(&output.stderr)
    );
    std::fs::remove_dir_all(dir.path().join("classes")).unwrap();
    let doubles = [
        tests().join("android-video"),
        tests().join("android-still/Views.kt"),
        tests().join("android-still/Graphics.kt"),
        tests().join("android-still/Widgets.kt"),
        tests().join("android-still/Factory.kt"),
        tests().join("android-still/Reader.kt"),
        tests().join("../../barcode-scanner/tests/android/Json.kt"),
        dir.path().join("Host.kt"),
    ];
    run_staged(&staged, "exact.modules.exact_media.VideoTestKt", &doubles);
}

#[test]
fn still_camera_links_only_the_view_and_shutter() {
    let dir = tempfile::tempdir().unwrap();
    let staged = dir.path().join("still");
    stage_package(&tests().join("still"), &staged);
    let read = |name| std::fs::read_to_string(staged.join(name)).unwrap();
    let manifest = read("AndroidManifest.xml");
    assert!(manifest.contains("android.permission.CAMERA") && manifest.contains(FEATURE));
    assert!(!manifest.contains("RECORD_AUDIO"));
    assert!(read("nv_entry.kt").contains("exact-viewfinder"));
    assert!(read("calls.kt").contains("local/@exact/media"));
    let preview = read("Viewfinder.kt");
    assert!(!preview.contains("borrowCamera") && !preview.contains("recording"));
    assert!(!staged.join("MoviePreview.kt").exists());
    assert!(!staged.join("StillPhoto.kt").exists());
    assert!(!staged.join("VideoProvider.kt").exists());
    assert!(!staged.join("RecordingProvider.kt").exists());
}

#[test]
#[ignore = "requires the Android SDK, Kotlin and Java 17 or newer"]
fn still_camera_lifecycle() {
    let dir = tempfile::tempdir().unwrap();
    let staged = stage_still(dir.path());
    let mut doubles = vec![
        activity_types(dir.path()),
        tests().join("android-still"),
        tests().join("../../barcode-scanner/tests/android/Json.kt"),
    ];
    for file in ["App", "Camera2", "Content", "Params", "Util", "View", "Os"] {
        doubles.push(tests().join(format!("android-video/{file}.kt")));
    }
    run_staged(
        &staged,
        "exact.modules.exact_media.photo.StillTestKt",
        &doubles,
    );
}

#[test]
fn still_output_is_optional_and_needs_only_the_camera() {
    let dir = tempfile::tempdir().unwrap();
    let staged = stage_still(dir.path());
    let manifest = std::fs::read_to_string(staged.join("AndroidManifest.xml")).unwrap();
    assert!(manifest.contains("android.permission.CAMERA"));
    assert!(!manifest.contains("RECORD_AUDIO"));
    assert!(staged.join("StillPhoto.kt").exists());
}

fn stage_still(dir: &Path) -> PathBuf {
    let app = dir.join("app");
    std::fs::create_dir(&app).unwrap();
    let fixture = tests().join("still");
    std::fs::copy(fixture.join("app.json"), app.join("app.json")).unwrap();
    let source = std::fs::read_to_string(fixture.join("app.contract")).unwrap();
    std::fs::write(
        app.join("app.contract"),
        source.replace("takePhoto", "takeStillPhoto"),
    )
    .unwrap();
    let staged = dir.join("out");
    stage_package(&app, &staged);
    staged
}
