//! The launcher aliases in the staged manifest and in a packaged one.

use super::run_generated_calls;
use crate::native_views::{app_icon, channels, stage_android_native_views};
use contract::LauncherIcons;
use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};

const LAUNCHER: &str = "exact.modules.exact_app_icon.LauncherActivity";

fn settings() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../modules/packages/app-icon/tests/settings")
}

fn icons() -> LauncherIcons {
    let manifest = contract::Manifest::read(&settings()).unwrap();
    manifest.launcher_icons(&settings()).unwrap()
}

#[test]
fn launcher_aliases_keep_the_firebase_notification_icon() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    std::fs::write(app.join("app.json"), r#"{"app":{"id":"dev.exact.push","name":"Push"},"host":{"android":{"notificationIcon":"assets/bell.png"}}}"#).unwrap();
    std::fs::create_dir(app.join("assets")).unwrap();
    std::fs::copy(
        settings().join("assets/icon.png"),
        app.join("assets/bell.png"),
    )
    .unwrap();
    let base = crate::hybrid_verify::hybrid_manifest(29);
    let push = channels::name_icon(app, &base).unwrap();
    let xml = app_icon::aliases(&push, &icons()).unwrap();
    let application = xml.split_once("</application>").unwrap().0;
    assert!(application.contains("com.google.firebase.messaging.default_notification_icon"));
    assert_eq!(application.matches("<activity-alias ").count(), 4);
}

#[test]
#[ignore = "requires the Android SDK, Kotlin and Java 17 or newer"]
fn through_generated_calls() {
    run_generated_calls("app-icon", "settings", "exact.android.AppIconTestKt");
}

#[test]
fn a_package_without_aliases_needs_no_launcher_activity() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.one","name":"One"},"packages":["@exact/app-icon"]}"#,
    )
    .unwrap();
    let file = app.join("app.contract");
    std::fs::write(&file, "use appIcon, AppIcon from \"@exact/app-icon\"\ncomponent App:\n  resource current = appIcon() as shape AppIcon\n  view:\n    text (current.icon ?? \"original\")\n").unwrap();
    let plan = contract::compile_path_for_build(&file, Default::default(), Some("android"))
        .unwrap()
        .compiled
        .0
        .unwrap()
        .0;
    let out = tempfile::tempdir().unwrap();
    let staged = out.path().join("staged");
    stage_android_native_views(&plan, app, &staged).unwrap();
    assert!(staged.join("AppIcon.kt").exists());
    assert!(!staged.join("LauncherIcons.kt").exists());
}

#[test]
fn only_an_app_with_alternate_icons_has_aliases() {
    let base = crate::hybrid_verify::hybrid_manifest(29);
    let xml = app_icon::aliases(&base, &icons()).unwrap();
    let (activity, aliases) = xml.split_once(LAUNCHER).unwrap();
    assert!(!activity.contains("android.intent.category.LAUNCHER"));
    assert_eq!(aliases.matches("<activity-alias ").count(), 4);
    let alias = |name: &str| {
        let (_, rest) = aliases
            .split_once(&format!("android:name=\"exact.android.AppIcon{name}\""))
            .unwrap();
        rest.split_once('>').unwrap().0
    };
    assert!(!alias("").contains("android:enabled") && !alias("").contains("android:icon"));
    assert!(alias(".Night").contains("@mipmap/exact_app_icon_night"));
    assert!(alias(".paper").contains(r#"android:enabled="false""#));
    // A retired name keeps the app in the launcher of an update, with the app's own icon.
    assert!(alias(".linen").contains(r#"android:enabled="false""#));
    assert!(!alias(".linen").contains("android:icon"));

    // An app without other icons keeps the prebuilt manifest.
    let app = tempfile::tempdir().unwrap();
    std::fs::write(
        app.path().join("app.contract"),
        "component App:\n  view:\n    text \"Hi\"\n",
    )
    .unwrap();
    std::fs::write(
        app.path().join("app.json"),
        r#"{"app":{"id":"dev.exact.plain","name":"Plain"}}"#,
    )
    .unwrap();
    let plan = contract::compile_path(&app.path().join("app.contract")).unwrap();
    let out = tempfile::tempdir().unwrap();
    let staged = out.path().join("staged");
    stage_android_native_views(&plan, app.path(), &staged).unwrap();
    assert!(!staged.exists());
}

fn tree(aliases: &str) -> String {
    let android = "http://schemas.android.com/apk/res/android:";
    format!(
        "      E: application (line=9)\n          E: activity (line=10)\n            A: {android}name(0x01010003)=\"exact.android.ExactActivity\" (Raw: \"\")\n            A: {android}exported(0x01010010)=true\n{aliases}      E: queries (line=90)\n"
    )
}

fn filter() -> String {
    let name = "A: http://schemas.android.com/apk/res/android:name(0x01010003)=";
    format!(
        "              E: intent-filter (line=12)\n                  E: action (line=13)\n                    {name}\"android.intent.action.MAIN\" (Raw: \"\")\n                  E: category (line=14)\n                    {name}\"android.intent.category.LAUNCHER\" (Raw: \"android.intent.category.LAUNCHER\")\n"
    )
}

/// What `aapt2` prints for the entries that `aliases` writes.
fn packaged() -> String {
    let android = "            A: http://schemas.android.com/apk/res/android:";
    let mut xml = format!(
        r#"          E: activity (line=11)
{android}theme(0x01010000)=@0x01030055
{android}name(0x01010003)="{LAUNCHER}" (Raw: "")
{android}exported(0x01010010)=false
{android}taskAffinity(0x01010012)=""
{android}excludeFromRecents(0x01010017)=true
{android}noHistory(0x0101022d)=true
"#
    );
    for (suffix, icon, enabled) in [
        ("", false, true),
        (".paper", true, false),
        (".Night", true, false),
        (".linen", false, false),
    ] {
        xml.push_str("          E: activity-alias (line=11)\n");
        if icon {
            xml.push_str(&format!("{android}icon(0x01010002)=@0x7f010000\n"));
        }
        xml.push_str(&format!(
            "{android}name(0x01010003)=\"exact.android.AppIcon{suffix}\" (Raw: \"\")\n"
        ));
        if !enabled {
            xml.push_str(&format!("{android}enabled(0x0101000e)=false\n"));
        }
        xml.push_str(&format!("{android}exported(0x01010010)=true\n{android}targetActivity(0x01010202)=\"{LAUNCHER}\" (Raw: \"\")\n{}", filter()));
    }
    tree(&xml)
}

#[test]
fn a_packaged_manifest_has_the_aliases_that_the_app_lists() {
    let png: &[u8] = b"";
    let files = ["paper", "night"].map(|n| format!("res/mipmap-anydpi-v26/exact_app_icon_{n}.xml"));
    let entries: HashMap<&str, &[u8]> = files.iter().map(|f| (f.as_str(), png)).collect();
    let dex = HashSet::from([LAUNCHER.to_owned()]);
    let icons = icons();
    let good = packaged();
    // The other checks see the app's activity with the launcher entry.
    let plain = tree(&filter());
    for icons in [Some(&icons), None] {
        let checked = app_icon::check(&good, icons, &entries, &dex).unwrap();
        assert_eq!(checked.as_deref(), Some(&*plain));
    }
    let none = LauncherIcons::default();
    assert_eq!(
        app_icon::check(&plain, Some(&none), &entries, &HashSet::new()),
        Ok(None)
    );

    let android = "            A: http://schemas.android.com/apk/res/android:";
    for (from, to) in [
        ("theme(".into(), "other("),
        ("taskAffinity(".into(), "other("),
        ("excludeFromRecents(".into(), "other("),
        ("noHistory(".into(), "other("),
        // A chosen or retired alias is missing.
        ("AppIcon.linen".into(), "AppIcon.other"),
        ("AppIcon.paper".into(), "AppIcon.other"),
        // An alias shows a second icon, has none, or cannot start.
        (format!("{android}enabled(0x0101000e)=false\n"), ""),
        (format!("{android}icon(0x01010002)=@0x7f010000\n"), ""),
        ("category.LAUNCHER".into(), "category.INFO"),
        (
            format!("targetActivity(0x01010202)=\"{LAUNCHER}\""),
            "targetActivity(0x01010202)=\"other\"",
        ),
        (
            "exported(0x01010010)=false".into(),
            "exported(0x01010010)=true",
        ),
    ] {
        let bad = good.replacen(&*from, to, 1);
        assert_ne!(bad, good, "{from}");
        assert!(
            app_icon::check(&bad, Some(&icons), &entries, &dex).is_err(),
            "{from}"
        );
    }
    assert!(app_icon::check(&good, Some(&none), &entries, &dex).is_err());
    assert!(app_icon::check(&plain, Some(&icons), &entries, &dex).is_err());
    assert!(app_icon::check(&good, Some(&icons), &HashMap::new(), &dex).is_err());
    assert!(app_icon::check(&good, Some(&icons), &entries, &HashSet::new()).is_err());
    let twice = good.replacen(
        &format!("{android}exported(0x01010010)=true\n"),
        &format!("{android}exported(0x01010010)=true\n{}", filter()),
        1,
    );
    assert!(app_icon::check(&twice, Some(&icons), &entries, &dex).is_err());
    assert!(app_icon::check(&twice, None, &entries, &dex).is_err());
    let no_dex = HashSet::new();
    assert!(app_icon::check(&plain, None, &entries, &dex).is_err());
    assert!(app_icon::check(&tree(&filter().repeat(2)), None, &entries, &no_dex).is_err());

    // Each alias is exported and has one filter with these entries only.
    let last = good.rfind("E: intent-filter ").unwrap();
    let (before, linen) = good.split_at(good[..last].rfind("E: activity-alias ").unwrap());
    let extra = r#"                  E: category (line=14)
                    A: http://schemas.android.com/apk/res/android:name(0x01010003)="android.intent.category.DEFAULT" (Raw: "")
"#;
    let priority = format!(
        "{}A: http://schemas.android.com/apk/res/android:priority(0x0101001c)=1\n",
        " ".repeat(16)
    );
    let (open, entries_of_filter) = filter()
        .split_once('\n')
        .map(|(a, b)| (format!("{a}\n"), b.to_owned()))
        .unwrap();
    let metadata = "              E: meta-data (line=13)\n";
    for (seed, to) in [
        ("an extra filter", filter().repeat(2)),
        ("an extra category", format!("{}{extra}", filter())),
        (
            "a filter attribute",
            format!("{open}{priority}{entries_of_filter}"),
        ),
        ("other content", format!("{}{metadata}", filter())),
        ("no filter", String::new()),
    ] {
        let bad = format!("{before}{}", linen.replacen(&filter(), &to, 1));
        for icons in [Some(&icons), None] {
            let refused = app_icon::check(&bad, icons, &entries, &dex).unwrap_err();
            assert!(refused.contains("AppIcon.linen"), "{seed}: {refused}");
        }
    }
    let exported = format!("{android}exported(0x01010010)=true\n");
    let bad = format!("{before}{}", linen.replacen(&exported, "", 1));
    let refused = app_icon::check(&bad, None, &entries, &dex).unwrap_err();
    assert!(refused.contains("AppIcon.linen"), "no exported: {refused}");

    // The refusal says how the APK and the app's files differ.
    let picture = format!("{android}icon(0x01010002)=@0x7f010000\n");
    let name = format!("{android}name(0x01010003)=\"exact.android.AppIcon.linen\"");
    for (bad, said) in [
        (
            good.replace("AppIcon.linen", "AppIcon.other"),
            "other is not in app.json or android-app-icons.txt, linen is missing",
        ),
        (good.replacen(&picture, "", 1), "paper has no picture"),
        (
            good.replace(&name, &format!("{picture}{name}")),
            "linen is retired but has a picture",
        ),
    ] {
        let mut entries = entries.clone();
        entries.insert("res/mipmap-anydpi-v26/exact_app_icon_linen.xml", png);
        let refused = app_icon::check(&bad, Some(&icons), &entries, &dex).unwrap_err();
        assert!(refused.contains(said), "{refused}");
    }

    // Every alternate, including a retired one, has the same TV entry as the app's own.
    let leanback = "                  E: category (line=14)\n                    A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"android.intent.category.LEANBACK_LAUNCHER\" (Raw: \"\")\n";
    let tv = good.replace(&filter(), &format!("{}{leanback}", filter()));
    assert!(app_icon::check(&tv, None, &entries, &dex).is_ok());
    let mixed = tv.replacen(leanback, "", 1);
    assert!(app_icon::check(&mixed, None, &entries, &dex).is_err());
}
