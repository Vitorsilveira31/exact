//! What displayed elements ask of the windows of an activity (LLP 1172.008.001 D4, D5).
use super::*;
use exact_android::{FixedMeasure, Session};

const APP: &str = r#"component App
  state asks = false
  state open = true
  action flip
    asks = !asks
  action fold
    open = !open
  view
    column
      button "Flip" press=flip testId="flip"
      button "Fold" press=fold testId="fold"
      column display=(open ? "flex" : "none")
        if asks
          column screencapture="none" screenbrightness=0.25
"#;

/// `loop/tables/units/android-hybrid-jvm.toml` builds the library that `EXACT_ANDROID_JNI` names.
#[test]
#[ignore = "loads the selected hybrid JNI library into the desktop JVM"]
fn a_private_element_keeps_each_window_out_of_captures_while_it_is_drawn() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let android_jar = tools::android_jar(36, false);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let lib = PathBuf::from(std::env::var_os("EXACT_ANDROID_JNI").expect("set EXACT_ANDROID_JNI"));
    let root = repo_root().join("android/hybrid");
    let stage =
        TempDir(std::env::temp_dir().join(format!("exact-window-requests-{}", std::process::id())));
    fs::create_dir(&stage.0).unwrap();
    let host = root.join("app/src/main/java/exact/android");
    let mut sources = vec![
        host.join("power/WindowRequests.kt"),
        root.join("tests/jvm/url/Native.kt"),
    ];
    collect_files(
        &root.join("tests/jvm/window_requests"),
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
        "kotlinc WindowRequestsTest",
    );

    let bytes = contract::compile(APP).unwrap().encode();
    let plan = stage.0.join("app.plan");
    fs::write(&plan, &bytes).unwrap();
    let app = exact_android::window::AndroidApp::from_bytes(&bytes).unwrap();
    let viewport = exact_engine_api::Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let insets = Default::default();
    let mut session = Session::new_in_app(
        &app,
        1,
        true,
        false,
        "/",
        None,
        viewport,
        insets,
        FixedMeasure,
        || {},
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(session.take_delta().unwrap());
    let nodes = ["flip", "fold"].map(|name| {
        let id = mirror.by_test_id(name).unwrap();
        format!("{name}:{id}:{}", mirror.nodes[&id].generation)
    });
    run_checked(
        jdk.command("java")
            .arg("-cp")
            .arg(std::env::join_paths([&stage.0, &android_jar, &stdlib]).unwrap())
            .arg("exact.android.power.WindowRequestsTest")
            .arg(lib.canonicalize().unwrap())
            .arg(&plan)
            .args(nodes),
        "WindowRequestsTest",
    );
}
