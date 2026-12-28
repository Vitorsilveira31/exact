use super::*;

#[test]
#[ignore = "requires the Android SDK and aapt2"]
fn only_picture_shares_link_the_private_png_provider() {
    if crate::link_fixture::ran_apart(
        "native_views_tests::manifest_tests::only_picture_shares_link_the_private_png_provider",
        "dev.exact.cards",
    ) {
        return;
    }
    for (arguments, pictures) in [
        (r#"text="Hi""#, false),
        (r#"text="Hi", html="<b>Hi</b>""#, false),
        (r##"files=["#card"]"##, true),
        (r#"files=cards, text="Hi", html="<b>Hi</b>""#, true),
    ] {
        let source = format!(
            r##"component App:
  state cards = ["#card"]
  action send:
    share({arguments})
  view:
    button("Share", id="card", press=send)
"##
        );
        let (dir, plan, _) = compile_app(
            r#"{"app":{"id":"dev.exact.cards","name":"Cards"}}"#,
            &source,
        );
        let out = dir.path().join("staged");
        stage_android_native_views(&plan, &dir.path().join("app"), &out).unwrap();
        let manifest = std::fs::read_to_string(out.join("AndroidManifest.xml")).unwrap();
        assert_eq!(manifest.contains("SharedPngs"), pictures, "{arguments}");
        for file in ["SharedPngs.kt", "ExactModules.json", "component-digest"] {
            assert_eq!(out.join(file).is_file(), pictures, "{arguments}: {file}");
        }
        if pictures {
            assert!(manifest.contains(r#"android:authorities="dev.exact.cards.exact-share""#));
            assert!(manifest.contains(r#"android:exported="false""#));
            assert!(manifest.contains(r#"android:grantUriPermissions="true""#));
            assert!(!manifest.contains("EXTERNAL_STORAGE"));
        }
    }
}

#[test]
fn seeded_window_extensions_are_optional_and_only_staged_for_fold_consumers() {
    let split = r#"routes nav:
  inbox "/" split Inbox width=240 minWidth=600:
    item "/item" Item
component App:
  view:
    main:
      outlet
component Inbox:
  view:
    text "Inbox"
component Item:
  view:
    text "Item"
"#;
    let style = r#"type V = { safeAreaLeft: number }
component App:
  resource v = exactViewport() as shape V
  derive size = `calc(env(viewport-segment-width 0 0) - ${v.safeAreaLeft}px)`
  view:
    column width=size:
      text "Item"
"#;
    let check = |source: &str, needs_fold: bool| {
        let (dir, plan, _) = compile_app(
            r#"{"name":"Fold","app":{"id":"dev.exact.fold","name":"Fold"}}"#,
            source,
        );
        let out = dir.path().join("staged");
        stage_android_native_views(&plan, &dir.path().join("app"), &out).unwrap();
        if !needs_fold {
            assert!(!out.exists());
            return;
        }
        let manifest = std::fs::read_to_string(out.join("AndroidManifest.xml"))
            .expect("fold consumers need Window Extensions on the app class path");
        let (_, app) = manifest.split_once("<application").unwrap();
        let (children, _) = app.split_once("</application>").unwrap();
        assert!(children.contains(
            r#"<uses-library android:name="androidx.window.extensions" android:required="false" />"#
        ));
    };
    check(split, true);
    check(style, true);
    check(
        r#"component App:
  state size = "env(viewport-segment-height 0 0)"
  view:
    column height=size:
      text "Item"
"#,
        true,
    );
    for (field, needs_fold) in [
        ("devicePosture: string", true),
        ("horizontalViewportSegments: number", true),
        ("verticalViewportSegments: number", true),
        ("segments: Segment[]", true),
        ("width: number", false),
    ] {
        let source = format!(
            r#"type Segment = {{ x: number, y: number, width: number, height: number }}
type V = {{ {field} }}
component App:
  resource v = exactViewport() as shape V
  view:
    text "viewport-segment-width"
"#
        );
        check(&source, needs_fold);
    }
}

#[test]
fn orientation_is_staged_on_the_launch_activity_without_any_module() {
    use std::fs;
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path().join("app");
    fs::create_dir(&app).unwrap();
    let plan = contract::compile("component App:\n  view:\n    text \"Hello\"\n").unwrap();
    for (word, android) in [
        ("any", "fullUser"),
        ("portrait", "sensorPortrait"),
        ("landscape", "sensorLandscape"),
        ("portrait-primary", "portrait"),
        ("portrait-secondary", "reversePortrait"),
        ("landscape-primary", "landscape"),
        ("landscape-secondary", "reverseLandscape"),
        ("natural", "nosensor"),
    ] {
        fs::write(
            app.join("app.json"),
            serde_json::json!({"orientation":word}).to_string(),
        )
        .unwrap();
        let out = tmp.path().join(word);
        assert_eq!(stage_android_native_views(&plan, &app, &out).unwrap(), 0);
        assert_eq!(out.join("natural-orientation").exists(), word == "natural");
        let xml = fs::read_to_string(out.join("AndroidManifest.xml"))
            .expect("an orientation needs a manifest");
        let (_, activity) = xml
            .split_once("android:name=\"exact.android.ExactActivity\"")
            .unwrap();
        let (attrs, _) = activity.split_once('>').unwrap();
        assert!(!xml.contains("android:launchMode"), "{attrs}");
        assert!(
            attrs.contains(&format!("android:screenOrientation=\"{android}\"")),
            "{word}: {attrs}"
        );
    }
    fs::write(app.join("app.json"), "{}").unwrap();
    let absent = tmp.path().join("absent");
    stage_android_native_views(&plan, &app, &absent).unwrap();
    assert!(!absent.exists());
}

#[test]
fn only_an_app_that_floats_a_video_declares_the_small_window() {
    use std::fs;
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path().join("app");
    fs::create_dir(&app).unwrap();
    let staged = |name: &str, manifest: &str, option: &str| {
        fs::write(app.join("app.json"), manifest).unwrap();
        let source = format!(
            "component App:\n  action float:\n    requestPictureInPicture(\"film\")\n  view:\n    column:\n      video \"film.mp4\" id=\"film\"\n      button \"Float\" {option}\n"
        );
        let source = if option.is_empty() {
            "component App:\n  view:\n    video \"film.mp4\" controls=true\n"
        } else {
            &source
        };
        let out = tmp.path().join(name);
        stage_android_native_views(&contract::compile(source).unwrap(), &app, &out).unwrap();
        fs::read_to_string(out.join("AndroidManifest.xml")).ok()
    };
    assert_eq!(staged("plain", "{}", ""), None);
    for (name, manifest) in [
        ("alone", "{}"),
        ("turned", r#"{"orientation":"landscape"}"#),
    ] {
        let xml = staged(name, manifest, "press=float").unwrap();
        let (_, activity) = xml
            .split_once("android:name=\"exact.android.ExactActivity\"")
            .unwrap();
        let (attrs, _) = activity.split_once('>').unwrap();
        assert!(
            attrs.contains("android:supportsPictureInPicture=\"true\""),
            "{attrs}"
        );
        assert_eq!(
            attrs.contains("sensorLandscape"),
            name == "turned",
            "{attrs}"
        );
        // Android starts an activity again for a change that it does not name.
        for change in [
            "screenSize",
            "smallestScreenSize",
            "screenLayout",
            "orientation",
        ] {
            assert!(attrs.contains(change), "{change}: {attrs}");
        }
    }
}

#[test]
fn packaged_orientation_belongs_to_the_launcher() {
    let activity = |name: &str, attr: &str| {
        format!(
        "          E: activity (line=2)\n            A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"{name}\" (Raw: \"{name}\")\n{attr}"
    )
    };
    let attr = "            A: http://schemas.android.com/apk/res/android:screenOrientation(0x0101001e)=8\n";
    let launcher = "exact.android.ExactActivity";
    let app = tempfile::tempdir().unwrap();
    let check = |tree: &str, word: Option<&str>| {
        let manifest = word.map_or_else(
            || serde_json::json!({}),
            |word| serde_json::json!({"orientation": word}),
        );
        std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
        crate::activity::verify_orientation(tree, launcher, Some(app.path()))
    };
    let other = activity("org.example.Camera", attr);
    assert!(check(
        &format!("{other}{}", activity(launcher, attr)),
        Some("landscape-secondary")
    )
    .is_ok());
    let absent = format!("{other}{}", activity(launcher, ""));
    assert!(check(&absent, Some("landscape-secondary")).is_err());
    assert!(check(&absent, None).is_ok());
    assert!(check(&activity(launcher, attr), Some("landscape-primary")).is_err());
    assert!(check(&activity(launcher, attr), None).is_err());
}

#[test]
fn open_url_stages_only_outbound_grants_and_refuses_unwired_products() {
    use std::fs;
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path().join("app");
    fs::create_dir(&app).unwrap();
    let out = tmp.path().join("out");
    let compile = |args: &str| {
        contract::compile(&format!(
            "routes nav:\n  home \"/\":\n    item \"/item\"\n\ncomponent App:\n  derive link = searchParam(top(nav), \"url\")\n  action go:\n    openURL({args})\n  view:\n    button id=\"status\" press=go:\n      text link\n"
        )).unwrap()
    };
    let plan = compile("\"app-settings:\"");
    let stage = |plan: &exact_plan::Plan| stage_android_native_views(plan, &app, &out);
    let reply = compile("\"https://example.com\", \"status\"");
    assert!(stage(&reply).unwrap_err().contains("command.openURL.reply"));
    let manifest = app.join("app.json");
    fs::write(&manifest, r#"{"worlds":{"world":"game"}}"#).unwrap();
    assert!(stage(&plan).unwrap_err().contains("command.openURL"));
    for schemes in [
        r#""sms""#,
        r#"["sms",1]"#,
        r#"["sms","1chat"]"#,
        r#"["sms","é"]"#,
        r#"["sms","bad:"]"#,
    ] {
        let json = format!(r#"{{"open_url":{{"schemes":{schemes}}}}}"#);
        fs::write(&manifest, json).unwrap();
        let error = stage(&plan).unwrap_err();
        assert!(error.contains("open_url.schemes"), "{schemes}: {error}");
        assert!(!out.exists());
    }
    fs::write(&manifest, r#"{"open_url":{"schemes":["editor","sms"]}}"#).unwrap();
    let hello = contract::compile_path(
        &std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/hello/app.contract"),
    )
    .unwrap();
    stage(&hello).unwrap();
    assert!(!out.exists());
    let only_shares = contract::compile(
        "component App:\n  action go:\n    share(text=\"Hi\")\n  view:\n    button \"Go\" press=go\n",
    )
    .unwrap();
    stage(&only_shares).unwrap();
    let grants = fs::read_to_string(out.join("url/OpenUrlGrants.kt")).unwrap();
    // R8 drops the URL checks from an app that only shares.
    assert!(grants.contains("const val OPENS_URLS = false") && !grants.contains("sms"));
    fs::remove_dir_all(&out).unwrap();
    fs::write(
        &manifest,
        r#"{
        "open_url":{"schemes":["Editor","sms","Tool+v2.alpha-beta"]},
        "protocol_handlers":[
            {"protocol":"own+app","url":"/item?url=%s"},
            {"protocol":"archive","url":"/item?url=%s","distribution_only":true}
        ]
    }"#,
    )
    .unwrap();
    stage(&plan).unwrap();
    let grants = fs::read_to_string(out.join("url/OpenUrlGrants.kt")).unwrap();
    assert!(grants.contains("const val OPENS_URLS = true"));
    assert!(grants.contains("\"editor\"") && grants.contains("\"sms\""));
    assert!(grants.contains("\"tool+v2.alpha-beta\""));
    let xml = fs::read_to_string(out.join("AndroidManifest.xml")).unwrap();
    assert!(grants.contains("\"own+app\"") && !grants.contains("archive"));
    assert!(xml.contains("android:scheme=\"own+app\""));
    assert!(!xml.contains("editor") && !xml.contains("<queries>"));
}

#[test]
fn a_canvas_capture_stages_the_granted_folders_or_says_what_to_change() {
    use std::fs;
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path().join("app");
    fs::create_dir(&app).unwrap();
    let out = tmp.path().join("out");
    let compile = |canvas: &str, path: &str| {
        contract::compile(&format!(
            "component App:\n  state folder = \"data\"\n  action save:\n    captureScreenshot(\"ink\", {path})\n  action saved(e: FrameCapture):\n    folder = e.path\n  view:\n    column:\n      {canvas}\n      button \"Save\" press=save\n"
        ))
        .unwrap()
    };
    let grant = |lines: &str| {
        let json =
            format!(r#"{{"app":{{"id":"com.example.ink","name":"Ink"}},"grants":[{lines}]}}"#);
        fs::write(app.join("app.json"), json).unwrap();
    };
    let ink = r#"canvas id="ink" capture=saved width=100 height=50"#;
    let tmp_file = r#""app:/tmp/a.png""#;
    let computed = "`app:/${folder}/a.png`";

    let folders =
        r#""fs.write app:/tmp","fs.read app:/data","fs.write app:/cache/ink","fs.write /data""#;
    grant(folders);
    let choice = r#"folder == "tmp" ? "app:/tmp/a.png" : "app:/data/a.png""#;
    for path in [tmp_file, computed, choice] {
        stage_android_native_views(&compile(ink, path), &app, &out).unwrap();
        let staged = fs::read_to_string(out.join("capture/CaptureGrants.kt")).unwrap();
        assert!(
            staged.contains(r#"listOf("app:/cache/ink", "app:/tmp")"#),
            "{staged}"
        );
        fs::remove_dir_all(&out).unwrap();
    }

    grant(r#""fs.write app:/""#);
    stage_android_native_views(&compile(ink, tmp_file), &app, &out).unwrap();
    let staged = fs::read_to_string(out.join("capture/CaptureGrants.kt")).unwrap();
    assert!(staged.contains(r#"listOf("app:")"#), "{staged}");
    fs::remove_dir_all(&out).unwrap();

    let drawn = r#"canvas surface=board("x") id="ink" capture=saved width=100 height=50"#;
    let bare = drawn.replace(" capture=saved", "");
    let mixed =
        "iframe \"https://example.com/\" id=\"ink\"\n      canvas id=\"other\" width=10 height=10";
    let clips = [
        "",
        ", clip=DOMRect(x=0, y=0, width=10, height=10)",
        r#", clip=DOMRect(x=0, y=0, width=frame("ink").width, height=10)"#,
    ];
    let page = r#"iframe "https://example.com/" id="ink" capture=saved"#;
    for (grants, canvas, path, says) in [
        ("", ink, tmp_file, r#"Add "fs.write app:/tmp""#),
        (r#""fs.write /data""#, ink, computed, "fs.write app:/tmp"),
        (
            r#""fs.write app:/unknown""#,
            ink,
            computed,
            "fs.write app:/tmp",
        ),
        (
            r#""fs.read app:/tmp""#,
            ink,
            computed,
            r#"Add "fs.write app:/tmp""#,
        ),
        (
            folders,
            ink,
            r#""app:/data/a.png""#,
            r#"Add "fs.write app:/data""#,
        ),
        (folders, drawn, tmp_file, "Remove `surface`"),
        (folders, page, tmp_file, "not of an `iframe`"),
        (folders, mixed, computed, "not of an `iframe`"),
        (folders, bare.as_str(), computed, "Remove `surface`"),
    ] {
        grant(grants);
        for clip in clips {
            let args = format!("{path}{clip}");
            let error =
                stage_android_native_views(&compile(canvas, &args), &app, &out).unwrap_err();
            assert!(error.contains(says), "{canvas} {args}: {error}");
            assert!(!out.exists());
        }
    }

    grant(folders);
    let spaced = compile(ink, r#""app:/data/My Pictures/a.png""#);
    let error = stage_android_native_views(&spaced, &app, &out).unwrap_err();
    let repair = r#""fs.write \"app:/data/My Pictures\"""#;
    assert!(error.contains(&format!("Add {repair} to")), "{error}");
    grant(repair);
    stage_android_native_views(&spaced, &app, &out).unwrap();
    let staged = fs::read_to_string(out.join("capture/CaptureGrants.kt")).unwrap();
    assert!(
        staged.contains(r#"listOf("app:/data/My Pictures")"#),
        "{staged}"
    );
}
