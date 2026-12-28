use super::*;

#[test]
#[ignore = "runs the foreground push decision with window and owner doubles"]
fn quiet_push_confirms_the_same_window_twice() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let root = repo_root().join("android/hybrid");
    let stage = TempDir(std::env::temp_dir().join(format!("exact-quiet-{}", std::process::id())));
    fs::create_dir_all(&stage.0).unwrap();
    let source =
        fs::read_to_string(root.join("app/src/main/java/exact/android/push/QuietPush.kt")).unwrap();
    let bridge = "@JvmStatic private external fun matches(handle: Long, revision: Long, root: Int, path: String): Boolean";
    assert!(source.contains(bridge));
    let host = stage.0.join("QuietPush.kt");
    let source = source.replace(bridge, "private val matches = Bridge::matches");
    let seeds = [
        ("focus", "it.hasWindowFocus()", "true"),
        ("resumed", "!activity.activityResumed || ", ""),
        (
            "document",
            "activity.javaClass == ExactActivity::class.java && ",
            "",
        ),
        ("dirty", " || canvas.isDirty", ""),
        ("revision", "activity.scene.revision == revision", "true"),
        ("root", "canvas.renderRootOverride == root", "true"),
        ("second", "focusedCanvas() === canvas", "true"),
        ("pause", "&& activity.activityResumed &&", "&& true &&"),
        ("redraw", "!canvas.isDirty &&", ""),
        (
            "timeout",
            "done.await(1, TimeUnit.SECONDS) && quiet.get()",
            "!done.await(1, TimeUnit.MILLISECONDS) || quiet.get()",
        ),
    ];
    let mut copies = source.clone();
    let mut main = String::from("fun main() {\n    exercise(QuietPush::shown)\n");
    for (name, from, to) in seeds {
        assert_eq!(source.matches(from).count(), 1, "{name}");
        let body = source
            .split_once("object QuietPush")
            .unwrap()
            .1
            .replace(from, to);
        copies.push_str(&format!("\nobject Seed{name}{body}"));
        main.push_str(&format!("    check(runCatching {{ exercise(Seed{name}::shown) }}.exceptionOrNull() is IllegalStateException) {{ \"{name}\" }}\n"));
    }
    fs::write(&host, format!("{copies}\n{main}}}\n")).unwrap();
    let jar = stage.0.join("quiet.jar");
    run_checked(
        kotlinc()
            .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
            .arg(&stdlib)
            .arg(host)
            .arg(root.join("tests/jvm/quiet"))
            .arg("-d")
            .arg(&jar),
        "kotlinc QuietPush",
    );
    run_checked(
        jdk.command("java")
            .arg("-cp")
            .arg(std::env::join_paths([&jar, &stdlib]).unwrap())
            .arg("exact.android.QuietPushKt"),
        "java QuietPush",
    );
}
