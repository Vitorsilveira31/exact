use super::*;
use crate::native_views::stage_android_native_views;
use std::fs;

const FLAG: &str =
    "        A: http://schemas.android.com/apk/res/android:supportsRtl(0x010103af)=true\n";

/// An app without modules that has a table of strings for each of `languages`.
fn localized(languages: &[&str]) -> (tempfile::TempDir, exact_plan::Plan) {
    let dir = tempfile::tempdir().unwrap();
    let strings = dir.path().join("app/strings");
    fs::create_dir_all(&strings).unwrap();
    for name in languages {
        fs::write(strings.join(format!("{name}.json")), r#"{"hi": "Hi"}"#).unwrap();
    }
    let app = strings.with_file_name("app.contract");
    let base = languages[0];
    fs::write(
        app.with_file_name("app.json"),
        format!(r#"{{"app":{{"id":"dev.exact.rtl","name":"RTL"}},"strings":{{"base":"{base}"}}}}"#),
    )
    .unwrap();
    fs::write(&app, "component App:\n  view:\n    text t(\"hi\")\n").unwrap();
    let plan = contract::compile_path(&app).unwrap();
    (dir, plan)
}

#[test]
fn a_right_to_left_language_turns_native_layouts_without_any_module() {
    for tag in ["en", "ar", "he"] {
        let (dir, plan) = localized(&[tag]);
        let out = dir.path().join("staged");
        stage_android_native_views(&plan, &dir.path().join("app"), &out).unwrap();
        assert_eq!(out.exists(), tag != "en");
        if out.exists() {
            let xml = fs::read_to_string(out.join("AndroidManifest.xml")).unwrap();
            assert_eq!(xml.matches("supportsRtl").count(), 1);
            assert!(xml.contains(r#"android:supportsRtl="true""#));
            assert!(!xml.contains("localeConfig"));
            assert!(!out.join("sounds.zip").exists());
        }
    }
}

#[test]
#[ignore = "requires the Android SDK and aapt2"]
fn settings_offer_the_catalogs_even_when_both_read_left_to_right() {
    for (languages, turns) in [
        (&["en", "ar"][..], true),
        (&["en", "he"], true),
        (&["en", "fr-CA"], false),
    ] {
        let (dir, plan) = localized(languages);
        let out = dir.path().join("staged");
        stage_android_native_views(&plan, &dir.path().join("app"), &out).unwrap();
        let xml = fs::read_to_string(out.join("AndroidManifest.xml")).unwrap();
        assert!(
            xml.contains(r#"android:localeConfig="@xml/exact_locales""#),
            "{xml}"
        );
        assert_eq!(xml.contains("supportsRtl"), turns);
        assert!(out.join("sounds.zip").exists());
    }
}

#[test]
fn an_apk_supports_right_to_left_layouts_exactly_with_the_language() {
    let check = |languages: &[&str], flag: &str, tags: &[&str], edit: fn(&mut MockTools)| {
        let opts = HybridVerifyOptions {
            unstripped_android: Some("android.so".into()),
            ..Default::default()
        };
        let exp = HybridExpectation {
            manifest: None,
            package: "dev.exact.rtl".into(),
            world: None,
            surfaces: false,
            min_sdk: 29,
            allow_cleartext: false,
        };
        let mut tools = MockTools::plain(&exp.package, false);
        for name in ["create", "refresh"] {
            let export = format!("Java_exact_android_WallClockNative_{name}");
            tools.android_exports += &format!("{export} T 00001000 00000010\n");
            tools.android_symbols += &format!("0000000000001000 T {export}\n");
        }
        let element = tools.tree.find("      E: application").unwrap();
        let attributes = element + tools.tree[element..].find('\n').unwrap() + 1;
        tools.tree.insert_str(attributes, flag);
        if !tags.is_empty() {
            tools.tree.insert_str(attributes, "        A: http://schemas.android.com/apk/res/android:localeConfig(0x0101065b)=@0x7f010000\n");
            let mut xml = String::from("  E: locale-config (line=1)\n");
            for tag in tags {
                xml.push_str(&format!("      E: locale (line=1)\n        A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"{tag}\"\n"));
            }
            tools.languages = Some(xml);
        }
        edit(&mut tools);
        let apk = build_zip(
            &[
                (crate::activity::LOCALES, b"config", 0),
                ("AndroidManifest.xml", b"manifest", 0),
                ("resources.arsc", b"res", 0),
                (
                    "classes.dex",
                    &minimal_dex("Lexact/android/WallClockNative;"),
                    0,
                ),
                ("assets/app.plan", &localized(languages).1.encode(), 0),
                ("lib/arm64-v8a/libexact_android.so", &elf(PAGE), 0),
            ],
            true,
        );
        verify_hybrid_with(&apk, &opts, &exp, &tools).map(|_| ())
    };
    let verify =
        |languages: &[&str], flag: &str, tags: &[&str]| check(languages, flag, tags, |_| {});
    let ar = &["en", "ar"];
    let fr = &["en", "fr"];
    verify(ar, FLAG, ar).unwrap();
    verify(fr, "", fr).unwrap();
    let wrong_file = check(ar, FLAG, ar, |tools| {
        tools.tree = tools.tree.replace("@0x7f010000", "@0x7f010001");
    });
    let wrong_element = check(ar, FLAG, ar, |tools| {
        let xml = tools.languages.as_mut().unwrap();
        *xml = xml.replacen("E: locale ", "E: other ", 1);
    });
    assert!(
        wrong_file.is_err() && wrong_element.is_err(),
        "wrong file {wrong_file:?}, wrong element {wrong_element:?}"
    );
    for tags in [&[][..], &["en"][..], fr] {
        assert!(verify(ar, FLAG, tags).unwrap_err().contains("localeConfig"));
    }
    for flag in ["", &FLAG.replace("true", "false"), &FLAG.repeat(2)] {
        let error = verify(ar, flag, ar).unwrap_err();
        assert!(error.contains("supportsRtl"), "{flag:?}: {error}");
    }
    assert!(verify(fr, FLAG, fr).is_err());
}
