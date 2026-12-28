//! `exactFrames()` from the window's frame reports to the app, through the JNI library of a build
//! that links the counter (LLP 1079.000).
use super::*;

/// `loop/tables/units/android-hybrid-jvm.toml` builds the library that `EXACT_ANDROID_JNI` names.
#[test]
#[ignore = "loads the selected hybrid JNI library into the desktop JVM"]
fn late_updates_reach_the_app_when_its_window_leaves_or_returns() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let android_jar = tools::android_jar(36, false);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let lib = PathBuf::from(std::env::var_os("EXACT_ANDROID_JNI").expect("set EXACT_ANDROID_JNI"));
    let root = repo_root().join("android/hybrid");
    let stage =
        TempDir(std::env::temp_dir().join(format!("exact-frame-counts-{}", std::process::id())));
    fs::create_dir(&stage.0).unwrap();
    let mut sources = vec![
        root.join("app/src/main/java/exact/android/timing/FrameCounts.kt"),
        root.join("tests/jvm/url/Native.kt"),
    ];
    collect_files(&root.join("tests/jvm/timing"), "kt", None, &mut sources);
    run_checked(
        kotlinc()
            .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
            .arg(std::env::join_paths([&android_jar, &stdlib]).unwrap())
            .args(sources)
            .arg("-d")
            .arg(&stage.0),
        "kotlinc FrameCountsTest",
    );
    let reads = "type Frames = { updates: number, late: number }\ncomponent App:\n  resource frames = exactFrames() as shape Frames\n  view:\n    text `${frames.late} of ${frames.updates}`\n";
    let plain = "component App:\n  view:\n    text \"Hello\"\n";
    let plans = [("reads", reads), ("plain", plain)].map(|(name, source)| {
        let plan = stage.0.join(name);
        fs::write(&plan, contract::compile(source).unwrap().encode()).unwrap();
        plan
    });
    run_checked(
        jdk.command("java")
            .arg("-cp")
            .arg(std::env::join_paths([&stage.0, &android_jar, &stdlib]).unwrap())
            .arg("exact.android.FrameCountsTest")
            .arg(lib.canonicalize().unwrap())
            .args(plans),
        "java FrameCountsTest",
    );
}
