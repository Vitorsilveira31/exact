//! What an app opens outside itself: links, the share sheet, browser tabs, and touch feedback.
use super::*;

// Build the host and test with the selections in android-hybrid-jvm.toml.
// Point EXACT_ANDROID_JNI at the resulting host cdylib.
#[cfg(all(exact_android_share, exact_android_haptics))]
#[test]
#[ignore = "loads the selected hybrid JNI library into the desktop JVM"]
fn open_url_and_haptics_across_jni() {
    let jdk = tools::Jdk::resolve(&["java", "javac"]);
    let android_jar = tools::android_jar(36, false);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let lib = PathBuf::from(std::env::var_os("EXACT_ANDROID_JNI").expect("set EXACT_ANDROID_JNI"));
    let root = repo_root().join("android/hybrid");
    let stage = TempDir(std::env::temp_dir().join(format!("exact-url-{}", std::process::id())));
    fs::create_dir(&stage.0).unwrap();
    let mut sources = Vec::new();
    collect_files(&root.join("tests/jvm/url"), "kt", None, &mut sources);
    let host = root.join("app/src/main/java/exact/android");
    let grants = fs::read_to_string(root.join("tests/jvm/url/Grants.kt")).unwrap();
    let share_grants = stage.0.join("Grants.kt");
    let closed = grants.replace("OPENS_URLS = true", "OPENS_URLS = false");
    assert_ne!(closed, grants);
    fs::write(&share_grants, closed).unwrap();
    let suites: [(&str, &[&str]); 4] = [
        ("OpenUrlTest", &["url/OpenUrl.kt", "url/Share.kt"]),
        ("HapticsTest", &["OpenUrlStub.kt"]),
        ("OnlyUrls", &["url/OpenUrl.kt", "ShareStub.kt"]),
        ("OnlyShares", &["url/OpenUrl.kt", "url/Share.kt"]),
    ];
    for (suite, readers) in suites {
        let only_shares = suite == "OnlyShares";
        run_checked(
            kotlinc()
                .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
                .arg(std::env::join_paths([&android_jar, &stdlib]).unwrap())
                .arg(host.join("haptics/Haptics.kt"))
                .arg(host.join("SoundsStub.kt"))
                .arg(host.join("SharePicturesStub.kt"))
                .args(readers.iter().map(|reader| host.join(reader)))
                .args(only_shares.then_some(&share_grants))
                .args(sources.iter().filter(|source| {
                    let name = source.file_stem().unwrap().to_str().unwrap();
                    name == suite || !(name.ends_with("Test") || only_shares && name == "Grants")
                }))
                .arg("-d")
                .arg(stage.0.join(suite)),
            suite,
        );
    }
    for (suite, opens, shares) in [
        ("OpenUrlTest", true, true),
        ("OnlyUrls", true, false),
        ("OnlyShares", false, true),
    ] {
        let class = stage.0.join(suite).join("exact/android/OpenUrlKt.class");
        // Source maps name the inline stub even when no instruction calls it.
        let class = run_checked(
            jdk.command("javap").args(["-p", "-c"]).arg(class),
            "javap OpenUrlKt",
        );
        assert_eq!(class.contains("Method openUrlScheme:"), opens, "{suite}");
        assert_eq!(class.contains("ShareKt.share:"), shares, "{suite}");
        assert!(!class.contains("ShareStubKt."));
    }
    let cues = exact_plan::HAPTIC_KINDS
        .map(|kind| format!(r#"    haptic("{kind}")"#))
        .join("\n");
    let mut ids = Vec::new();
    for (name, update) in [("command", ""), ("update", "    label = \"Done\"\n")] {
        let plan = contract::compile(&format!(
            r##"
routes nav
  home "/" Home
    when signedIn else redirect login
  login "/login" Login
  notfound NotFound

component App
  state signedIn = true
  action signOut
    signedIn = false
    nav = reset(nav, "/login")
  provide
    signOut = signOut
  view
    main width="100%" height="100%"
      outlet

component Home
  state label = "Open"
  action go
    haptic("impact-heavy")
    openURL("app-settings:")
    haptic(label)
{update}    openURL("https://example.com")
{cues}
    share(title="Exact", text="Hello 🚀", html="Hello <b>🚀</b>", url="https://example.com")
    share(url="https://example.com/page")
    share(title="A\u{{0}}B", text="C\u{{0}}D")
    openURL("\u{{0}}Notes\u{{0}}private")
    share(text="Notes", url="FILE:///private")
    share(text="Notes", url="private/notes")
    share(url="")
    share(text="A picture", files=["#open"])
    openURL("EDITOR://item/🚀")
    haptic("impact-heavy")
  inject
    signOut: action
  view
    column
      button press=go id="open" testId="open"
        text label
      button press=signOut testId="sign-out"
        text "Sign Out"

component Login
  view
    text "Please Sign In"

component NotFound
  props
    url: string
  view
    text url
"##
        ))
        .unwrap();
        assert!(!plan.route_guards.is_empty());
        let bytes = plan.encode();
        fs::write(stage.0.join(format!("{name}.plan")), &bytes).unwrap();
        let app = exact_android::window::AndroidApp::from_bytes(&bytes).unwrap();
        let mut session = exact_android::Session::new_in_app(
            &app,
            1,
            true,
            false,
            "/",
            None,
            exact_engine_api::Viewport {
                width: 390.0,
                height: 844.0,
                font: 16.0,
            },
            Default::default(),
            exact_android::FixedMeasure,
            || {},
        )
        .unwrap();
        let mut mirror = wire::Mirror::default();
        mirror.apply(session.take_delta().unwrap());
        for test_id in ["open", "sign-out"] {
            let id = mirror.by_test_id(test_id).unwrap();
            ids.push((id, mirror.nodes[&id].generation));
        }
    }
    assert_eq!(ids[..2], ids[2..]);
    for (suite, arg) in [
        ("OpenUrlTest", exact_plan::HAPTIC_KINDS.join(",")),
        (
            "HapticsTest",
            (exact_plan::HAPTIC_KINDS.len() + 2).to_string(),
        ),
    ] {
        run_checked(
            jdk.command("java")
                .arg("-cp")
                .arg(std::env::join_paths([&stage.0.join(suite), &android_jar, &stdlib]).unwrap())
                .arg(format!("exact.android.{suite}"))
                .arg(lib.canonicalize().unwrap())
                .arg(&stage.0)
                .arg(arg)
                .args(
                    ids[..2]
                        .iter()
                        .flat_map(|(id, generation)| [id.to_string(), generation.to_string()]),
                ),
            suite,
        );
    }
}

#[test]
#[ignore = "runs the browser provider and local stream host against Android doubles"]
fn custom_tab_selection_and_cancellation() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let android = tools::android_jar(36, false);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let root = repo_root();
    let module = root.join("modules/packages/in-app-browser");
    let host = root.join("android/hybrid/app/src/main/java/exact/android");
    let out = TempDir(std::env::temp_dir().join(format!("exact-browser-{}", std::process::id())));
    fs::create_dir(&out.0).unwrap();
    // Let the JVM fixture override just the JNI calls. Keep the provider and owner queues.
    let calls = out.0.join("ExactLocalCalls.kt");
    let source = fs::read_to_string(host.join("localcalls/ExactLocalCalls.kt")).unwrap();
    let source = source
        .replace(
            "internal class LocalCalls(",
            "internal open class LocalCalls(",
        )
        .replace("private external fun ", "protected open external fun ");
    fs::write(&calls, source).unwrap();
    let mut sources = vec![
        module.join("android/Browser.kt"),
        host.join("nativeviews/ExactNativeApi.kt"),
        root.join("android/hybrid/tests/jvm/LocalSamplesTest.kt"),
        root.join("android/hybrid/tests/jvm/TransactionTooLargeException.kt"),
        root.join("android/hybrid/tests/jvm/speech/Looper.kt"),
        calls,
    ];
    collect_files(&module.join("tests/android"), "kt", None, &mut sources);
    run_checked(
        kotlinc()
            .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
            .arg(std::env::join_paths([&android, &stdlib]).unwrap())
            .args(sources)
            .arg("-d")
            .arg(&out.0),
        "kotlinc Browser",
    );
    for test in [
        "exact.modules.exact_in_app_browser.BrowserTestKt",
        "exact.android.app.LocalSamplesTestKt",
    ] {
        run_checked(
            jdk.command("java")
                .arg("-cp")
                .arg(std::env::join_paths([&out.0, &android, &stdlib]).unwrap())
                .arg(test),
            test,
        );
    }
}
