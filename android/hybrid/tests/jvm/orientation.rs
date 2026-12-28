//! Orientation requests from the scene to the window, through the JNI library of a build that
//! links them (LLP 1172.008.001 D3).
use super::*;
use exact_android::{FixedMeasure, Session};

/// `loop/tables/units/android-hybrid-jvm.toml` builds the library that `EXACT_ANDROID_JNI` names.
#[test]
#[ignore = "loads the selected hybrid JNI library into the desktop JVM"]
fn orientation_requests_reach_the_window() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let android_jar = tools::android_jar(36, false);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let lib = PathBuf::from(std::env::var_os("EXACT_ANDROID_JNI").expect("set EXACT_ANDROID_JNI"));
    let root = repo_root().join("android/hybrid");
    let host = root.join("app/src/main/java/exact/android");
    let stage =
        TempDir(std::env::temp_dir().join(format!("exact-orientation-{}", std::process::id())));
    fs::create_dir(&stage.0).unwrap();
    let mut sources = vec![
        host.join("ScreenActivityStub.kt"),
        host.join("WindowRequestsStub.kt"),
        host.join("orientation/OrientationActivity.kt"),
        root.join("tests/jvm/url/Native.kt"),
    ];
    collect_files(
        &root.join("tests/jvm/orientation"),
        "kt",
        None,
        &mut sources,
    );
    run_checked(
        kotlinc()
            .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
            .arg(std::env::join_paths([&android_jar, &stdlib]).unwrap())
            .args(sources)
            .arg("-d")
            .arg(&stage.0),
        "kotlinc OrientationTest",
    );

    let app = root.join("tests/fixtures/orientation-lock/app.contract");
    let bytes = contract::compile_path(&app).unwrap().encode();
    let plan = stage.0.join("app.plan");
    fs::write(&plan, &bytes).unwrap();
    let app = exact_android::window::AndroidApp::from_bytes(&bytes).unwrap();
    let viewport = exact_engine_api::Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let mut nodes = Vec::new();
    let words = exact_plan::orientation::WORDS;
    for (url, buttons) in [("/", &words[..]), ("/film", &["back"][..])] {
        let insets = Default::default();
        let mut session = Session::new_in_app(
            &app,
            1,
            true,
            false,
            url,
            None,
            viewport,
            insets,
            FixedMeasure,
            || {},
        )
        .unwrap();
        let mut mirror = wire::Mirror::default();
        mirror.apply(session.take_delta().unwrap());
        for name in buttons {
            let id = mirror.by_test_id(name).unwrap();
            nodes.push(format!("{name}:{id}:{}", mirror.nodes[&id].generation));
        }
    }
    run_checked(
        jdk.command("java")
            .arg("-cp")
            .arg(std::env::join_paths([&stage.0, &android_jar, &stdlib]).unwrap())
            .arg("exact.android.OrientationTest")
            .arg(lib.canonicalize().unwrap())
            .arg(&plan)
            .args(nodes),
        "java OrientationTest",
    );
}
