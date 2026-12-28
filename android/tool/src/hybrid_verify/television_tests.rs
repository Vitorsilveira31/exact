use crate::hybrid_verify::{
    hybrid_manifest, hybrid_settings, package::with_television, stage_icon, television_tree,
};
use std::fs;

/// The lines about the banner that `aapt2 dump badging` prints.
const BADGE: &str =
    "application: label='TV' icon='' banner='res/drawable-xhdpi-v4/exact_tv_banner.png'
leanback-launchable-activity: name='exact.android.ExactActivity'  label='' icon='' banner=''
";

fn tv_tree(tree: &str, declared: Option<bool>) -> Result<String, String> {
    television_tree(tree, BADGE, declared)
}

const PACKAGED: &str = r#"N: android=http://schemas.android.com/apk/res/android (line=2)
  E: manifest (line=2)
      E: uses-feature (line=8)
        A: http://schemas.android.com/apk/res/android:name(0x01010003)="android.hardware.touchscreen" (Raw: "android.hardware.touchscreen")
        A: http://schemas.android.com/apk/res/android:required(0x0101028e)=false
      E: uses-feature (line=9)
        A: http://schemas.android.com/apk/res/android:name(0x01010003)="android.software.leanback" (Raw: "android.software.leanback")
        A: http://schemas.android.com/apk/res/android:required(0x0101028e)=false
      E: application (line=10)
        A: http://schemas.android.com/apk/res/android:banner(0x010103f2)=@0x7f010000
        A: http://schemas.android.com/apk/res/android:extractNativeLibs(0x010104ea)=false
          E: activity (line=18)
              E: intent-filter (line=24)
                  E: action (line=25)
                    A: http://schemas.android.com/apk/res/android:name(0x01010003)="android.intent.action.MAIN" (Raw: "android.intent.action.MAIN")
                  E: category (line=26)
                    A: http://schemas.android.com/apk/res/android:name(0x01010003)="android.intent.category.LAUNCHER" (Raw: "android.intent.category.LAUNCHER")
                  E: category (line=26)
                    A: http://schemas.android.com/apk/res/android:name(0x01010003)="android.intent.category.LEANBACK_LAUNCHER" (Raw: "android.intent.category.LEANBACK_LAUNCHER")
"#;

#[test]
fn a_tv_app_is_listed_on_a_tv_and_needs_no_touchscreen() {
    let phone = tv_tree(PACKAGED, Some(true)).unwrap();
    assert!(!phone.contains("LEANBACK") && !phone.contains("banner"));
    assert!(!phone.contains("uses-feature"));
    assert!(phone.contains("intent.category.LAUNCHER"));
    assert_eq!(tv_tree(&phone, Some(false)).unwrap(), phone);

    for (from, to, lacks) in [
        ("LEANBACK_LAUNCHER", "HOME", "LEANBACK_LAUNCHER"),
        ("android:banner(", "android:logo(", "a banner"),
        (
            "=false\n      E: uses",
            "=true\n      E: uses",
            "touchscreen",
        ),
        ("software.leanback", "software.other", "optional leanback"),
    ] {
        let seeded = PACKAGED.replace(from, to);
        let error = tv_tree(&seeded, Some(true)).unwrap_err();
        assert!(error.contains(lacks), "{from}: {error}");
    }
}

#[test]
fn a_phone_app_is_not_listed_on_a_tv() {
    for kept in ["LEANBACK_LAUNCHER", "android:banner("] {
        let seeded = match kept {
            "LEANBACK_LAUNCHER" => PACKAGED.replace("android:banner(", "android:logo("),
            _ => PACKAGED.replace("LEANBACK_LAUNCHER", "HOME"),
        };
        assert!(tv_tree(&seeded, Some(false)).is_err(), "{kept}");
    }
    let library = PACKAGED
        .replace("LEANBACK_LAUNCHER", "HOME")
        .replace("android:banner(", "android:logo(");
    assert_eq!(tv_tree(&library, Some(false)).unwrap(), library);
}

/// Only the entry and the banner that the packager adds are taken out of the tree. The checks that
/// follow refuse what stays.
#[test]
fn a_tv_declaration_in_another_place_is_not_the_packagers() {
    let moved = PACKAGED
        .replace("LEANBACK_LAUNCHER", "HOME")
        .replace("category.LAUNCHER", "category.LEANBACK_LAUNCHER");
    let banner = PACKAGED.replace("E: application (", "E: instrumentation (");
    for (tree, lacks) in [(moved, "LEANBACK_LAUNCHER"), (banner, "a banner")] {
        for declared in [Some(true), None] {
            let error = tv_tree(&tree, declared).unwrap_err();
            assert!(error.contains(lacks), "{error}");
        }
    }
    let other = PACKAGED
        .replace("android:banner(", "android:logo(")
        .replace("category.LAUNCHER", "category.DEFAULT");
    assert_eq!(tv_tree(&other, Some(false)).unwrap(), other);
}

/// The home screen shows the picture that the reference finds, and nothing when it finds none.
#[test]
fn a_tv_banner_is_the_picture_of_the_app() {
    let banner = "res/drawable-xhdpi-v4/exact_tv_banner.png";
    let icon = BADGE.replace(banner, "res/mipmap-anydpi-v26/exact_app_icon.xml");
    let own = BADGE.replace("icon='' banner=''", "icon='' banner='res/drawable/a.png'");
    for badge in [icon, BADGE.replace(banner, ""), own] {
        for declared in [Some(true), None] {
            let error = television_tree(PACKAGED, &badge, declared).unwrap_err();
            assert!(error.contains("banner"), "{error}");
        }
    }
}

#[test]
fn an_apk_checked_without_its_app_declares_all_of_tv_or_none() {
    let phone = tv_tree(PACKAGED, None).unwrap();
    assert_eq!(tv_tree(&phone, None).unwrap(), phone);
    let partial = PACKAGED.replace("LEANBACK_LAUNCHER", "HOME");
    let error = tv_tree(&partial, None).unwrap_err();
    assert!(error.contains("LEANBACK_LAUNCHER"), "{error}");
}

/// A black PNG of 320 by 180 pixels.
const BANNER: &[u8] = b"\
\x89\x50\x4e\x47\x0d\x0a\x1a\x0a\x00\x00\x00\x0d\x49\x48\x44\x52\x00\x00\x01\x40\x00\x00\
\x00\xb4\x01\x00\x00\x00\x00\xcd\x9f\xc8\xbc\x00\x00\x00\x1e\x49\x44\x41\x54\x78\xda\xed\
\xc1\x31\x01\x00\x00\x00\xc2\xa0\xf5\x4f\x6d\x0d\x0f\xa0\x00\x00\x00\x00\x00\x00\x00\x7e\
\x0d\x1c\xd4\x00\x01\xbd\xf8\x70\x4a\x00\x00\x00\x00\x49\x45\x4e\x44\xae\x42\x60\x82";

#[test]
fn a_tv_banner_is_staged_and_a_play_build_refuses_it() {
    let dir = tempfile::tempdir().unwrap();
    let (app, res) = (dir.path(), dir.path().join("res"));
    fs::create_dir(app.join("assets")).unwrap();
    fs::write(app.join("assets/tv.png"), BANNER).unwrap();
    let config = r#"{"app":{"id":"org.exact.probe","name":"Probe"},
"host":{"android":{"television":{"banner":"assets/tv.png"}}}}"#;
    fs::write(app.join("app.json"), config).unwrap();
    assert!(!stage_icon(app, &res).unwrap(), "there is no icon");
    let staged = fs::read(res.join("drawable-xhdpi/exact_tv_banner.png")).unwrap();
    assert_eq!(staged, BANNER);
    assert!(hybrid_settings(app, false).is_ok());
    let refused = hybrid_settings(app, true).unwrap_err();
    assert!(refused.contains("host.android.television"), "{refused}");

    let phone = hybrid_manifest(30);
    let tv = with_television(&phone);
    for part in ["LEANBACK_LAUNCHER", "@drawable/exact_tv_banner"] {
        assert!(tv.contains(part) && !phone.contains(part), "{part}");
    }
}
