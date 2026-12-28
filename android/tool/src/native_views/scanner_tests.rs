//! The barcode scanner's staging, and its view over pictures that ZXing's writers draw.

use super::{android_plan, ran_with_kotlin, stage_package, tools};
use crate::native_views::{push, stage_android_native_views};
use std::fs;
use std::path::{Path, PathBuf};

const PACKAGE: &str = "package exact.modules.exact_barcode_scanner\n";

fn package() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages/barcode-scanner")
}

#[test]
fn a_scanner_needs_its_grant_and_a_reason_for_the_camera() {
    let app = package().join("tests/ticket");
    let plan = android_plan(&app);
    assert_eq!(
        Vec::from_iter(push::recorded(&plan)),
        ["@exact/barcode-scanner"]
    );
    let config = fs::read_to_string(app.join("app.json")).unwrap();
    for (from, to, expected) in [
        ("\"media.camera\"", "", "Add media.camera to app.json"),
        (
            "\"android.permission.CAMERA\": \"Scan the code on a ticket.\"",
            "",
            "Explain android.permission.CAMERA",
        ),
    ] {
        let dir = tempfile::tempdir().unwrap();
        let copy = dir.path().join("app");
        fs::create_dir(&copy).unwrap();
        assert_eq!(config.matches(from).count(), 1, "{from}");
        fs::write(copy.join("app.json"), config.replace(from, to)).unwrap();
        let error = stage_android_native_views(&plan, &copy, &dir.path().join("out")).unwrap_err();
        assert!(error.contains(expected), "{error}");
    }
}

#[test]
fn an_app_that_only_lists_the_formats_links_no_camera() {
    let app = package().join("tests/formats");
    let plan = android_plan(&app);
    assert!(push::recorded(&plan).is_empty());
    let dir = tempfile::tempdir().unwrap();
    let staged = dir.path().join("formats");
    stage_android_native_views(&plan, &app, &staged).unwrap();
    assert!(staged.join("Formats.kt").is_file());
    for absent in [
        "BarcodeScanner.kt",
        "Codes.kt",
        "nv_entry.kt",
        "ExactModules.json",
    ] {
        assert!(!staged.join(absent).exists(), "{absent}");
    }
    let manifest = fs::read_to_string(staged.join("AndroidManifest.xml")).unwrap();
    assert!(!manifest.to_lowercase().contains("camera"), "{manifest}");
}

/// Each edit removes one rule of the view. The test refuses it with the message.
const SEEDS: &[(&str, &str, &str, &str)] = &[
    (
        "BarcodeScanner.kt",
        ".apply { setProps(props) }",
        "",
        "the scanner did not start with its first properties",
    ),
    (
        "BarcodeScanner.kt",
        "active && view.shown && view.texture != null",
        "active && view.texture != null",
        "the camera ran while nobody could see the view",
    ),
    (
        "BarcodeScanner.kt",
        "if (!view.hasWindowFocus()) {",
        "if (false) {",
        "the scanner asked behind another window",
    ),
    (
        "BarcodeScanner.kt",
        "if (asked) return refuse(",
        "if (asked) return if (true) Unit else refuse(",
        "a refused permission was silent",
    ),
    (
        "BarcodeScanner.kt",
        "if (!active) asked = false",
        "",
        "the next activation did not ask",
    ),
    (
        "BarcodeScanner.kt",
        "postRotate(-rotation.toFloat(), x, y)",
        "",
        "the picture does not stand upright",
    ),
    (
        "BarcodeScanner.kt",
        "middle.first in 0.0..<view.width / pixel && ",
        "",
        "a code outside the view was reported",
    ),
    (
        "BarcodeScanner.kt",
        "camera?.close()",
        "",
        "the camera ran while the view was not active",
    ),
    (
        "BarcodeScanner.kt",
        "if (run === this) work()",
        "work()",
        "a late report of the earlier camera counted",
    ),
    (
        "BarcodeScanner.kt",
        "if (asking) return\n",
        "",
        "a question without an answer counted as refused",
    ),
    (
        "BarcodeScanner.kt",
        "asked = active",
        "",
        "a refused permission was silent",
    ),
    (
        "BarcodeScanner.kt",
        "asked = active",
        "asked = true",
        "an answer after the end counted for the next activation",
    ),
    (
        "BarcodeScanner.kt",
        "if (camera == null) running",
        "running",
        "the answer opened a second camera",
    ),
    (
        "BarcodeScanner.kt",
        "props[\"facing\"] ?: \"environment\"",
        "\"environment\"",
        "the camera did not switch",
    ),
    (
        "BarcodeScanner.kt",
        "if (mirrored) -scale else scale",
        "scale",
        "the front camera is not a mirror",
    ),
    (
        "BarcodeScanner.kt",
        "if (mirrored) listOf(1, 0, 3, 2) else ",
        "",
        "the corners do not run clockwise from the top left",
    ),
    (
        "Codes.kt",
        "listOf(0, 2, 3, 1)",
        "listOf(0, 1, 3, 2)",
        "the corners of pdf417 are wrong",
    ),
    (
        "Codes.kt",
        "known.take(1) + known.drop(1).reversed()",
        "known",
        "the corners of data_matrix are wrong",
    ),
    (
        "Codes.kt",
        "known.takeLast(1) + known.dropLast(1)",
        "known",
        "the corners of aztec are wrong",
    ),
    (
        "Codes.kt",
        "it.drop(2) + it.take(2)",
        "it",
        "the corners of codabar are wrong",
    ),
    (
        "Codes.kt",
        "if (\"itf\" in formats) add(ITFReader())",
        "",
        "itf was not read",
    ),
    (
        "Formats.kt",
        "\"aztec\", ",
        "",
        "the list of formats is wrong",
    ),
    (
        "Codes.kt",
        "reader.decode(picture, hints)",
        "reader.decode(picture, null)",
        "EAN-13 lost a digit",
    ),
    (
        "Codes.kt",
        "add(QRCodeMultiReader())",
        "add(com.google.zxing.qrcode.QRCodeReader())",
        "the whole codes of a sheet were not read",
    ),
    (
        "Sightings.kt",
        "now - it.at > 1000",
        "now - it.at > 250",
        "a code that stayed in the picture was reported again",
    ),
    (
        "Sightings.kt",
        "now - it.at > 1000",
        "now - it.at > 100_000",
        "a code that came back was not reported",
    ),
    (
        "Sightings.kt",
        "before.at < now",
        "before.at <= now",
        "one picture was enough for a linear code",
    ),
];

#[test]
#[ignore = "requires the Android SDK, Gradle, Kotlin and Java 17 or newer"]
fn the_view_reports_the_codes_of_a_picture_once() {
    if ran_with_kotlin("native_views_tests::scanner::the_view_reports_the_codes_of_a_picture_once")
    {
        return;
    }
    let jdk = tools::Jdk::resolve(&["java"]);
    let dir = tempfile::tempdir().unwrap();
    let staged = dir.path().join("ticket");
    stage_package(&package().join("tests/ticket"), &staged);
    let manifest = fs::read_to_string(staged.join("AndroidManifest.xml")).unwrap();
    for element in [
        r#"<uses-permission android:name="android.permission.CAMERA" />"#,
        r#"<uses-feature android:name="android.hardware.camera" android:required="false"/>"#,
        r#"<uses-feature android:name="android.hardware.camera.autofocus" android:required="false"/>"#,
    ] {
        assert!(manifest.contains(element), "{element}\n{manifest}");
    }
    let app = package().join("tests/ticket");
    let record = crate::inspect(&app, &android_plan(&app)).unwrap();
    assert!(record
        .implementations
        .contains_key("@exact/barcode-scanner"));
    assert_eq!(
        fs::read(staged.join("ExactModules.json")).unwrap(),
        serde_json::to_vec_pretty(&record).unwrap()
    );

    // A double takes the place of the camera. Each seed is a copy of the view in a package of its own.
    let doubles = package().join("tests/android");
    let mut runs = vec![(String::from("exact.modules.exact_barcode_scanner"), None)];
    for (index, seed) in SEEDS.iter().enumerate() {
        let (file, from, to, message) = *seed;
        let name = format!("seed{index}");
        let copy = dir.path().join("seeds").join(&name);
        fs::create_dir_all(&copy).unwrap();
        for source in [
            staged.join("BarcodeScanner.kt"),
            staged.join("Codes.kt"),
            staged.join("Formats.kt"),
            staged.join("Sightings.kt"),
            doubles.join("FileCamera.kt"),
            doubles.join("ScannerTest.kt"),
        ] {
            let mut text = fs::read_to_string(&source).unwrap();
            assert!(text.starts_with(PACKAGE), "{}", source.display());
            if source.ends_with(file) {
                assert_eq!(text.matches(from).count(), 1, "{from}");
                text = text.replace(from, to);
            }
            text = text.replacen(PACKAGE, &format!("package {name}\n"), 1);
            fs::write(copy.join(source.file_name().unwrap()), text).unwrap();
        }
        runs.push((name, Some(message)));
    }

    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let mut libraries: Vec<_> = fs::read_dir(&staged)
        .unwrap()
        .map(|entry| entry.unwrap().path())
        .filter(|path| path.extension().is_some_and(|ext| ext == "jar"))
        .collect();
    libraries.extend([stdlib, tools::android_jar(36, true)]);
    let classes = dir.path().join("classes");
    let host = package().join("../../../android/hybrid/app/src/main/java/exact/android");
    let api = host.join("nativeviews/ExactNativeApi.kt");
    let compile = |sources: &[&Path], classes: &Path| {
        let output = kotlinc()
            .args(["-nowarn", "-jvm-target", "17", "-no-stdlib", "-no-reflect"])
            .arg("-cp")
            .arg(std::env::join_paths(&libraries).unwrap())
            .arg("-d")
            .arg(classes)
            .args(sources)
            .arg(&api)
            .output()
            .unwrap();
        assert!(
            output.status.success(),
            "{}",
            tools::diagnostic(&output.stderr)
        );
    };
    let calls = host.join("localcalls/ExactLocalCalls.kt");
    let alias = package().join("../../../android/hybrid/tests/jvm/supabase/Host.kt");
    compile(&[&staged, &calls, &alias], &dir.path().join("package"));
    for real in ["Camera.kt", "calls.kt"] {
        fs::remove_file(staged.join(real)).unwrap();
    }
    compile(&[&staged, &doubles, &dir.path().join("seeds")], &classes);
    libraries.insert(0, classes);
    let classpath = std::env::join_paths(&libraries).unwrap();
    for (name, message) in runs {
        let mut java = jdk.command("java");
        java.arg("-cp")
            .arg(&classpath)
            .arg(format!("{name}.ScannerTestKt"));
        let output = java.output().unwrap();
        let text = tools::diagnostic(&output.stderr);
        match message {
            None => assert_eq!(output.stdout, b"passed\n", "{text}"),
            Some(message) => assert!(text.contains(message), "{name}: {message}\n{text}"),
        }
    }
}
