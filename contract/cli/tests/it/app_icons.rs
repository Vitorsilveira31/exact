//! `alternate_icons` on Android: the names that a call can pass, and those that a release had.
use contract::{Manifest, RELEASED_ICONS};
use std::fs;
use std::path::PathBuf;

/// A copy of the package's sample app.
fn app(name: &str) -> PathBuf {
    let from = format!(
        "{}/../../modules/packages/app-icon/tests/settings",
        env!("CARGO_MANIFEST_DIR")
    );
    let dir =
        std::env::temp_dir().join(format!("contract-app-icons-{name}-{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(dir.join("assets")).unwrap();
    for file in [
        "app.json",
        "app.contract",
        "assets/icon.png",
        "assets/icon-paper.png",
        "assets/icon-night.png",
    ] {
        fs::copy(format!("{from}/{file}"), dir.join(file)).unwrap();
    }
    dir
}

#[test]
fn a_literal_icon_is_one_that_the_app_lists() {
    let dir = app("literal");
    let file = dir.join("app.contract");
    let source = fs::read_to_string(&file).unwrap();
    contract::compile_path(&file).unwrap();
    // Case counts, and an unlisted icon is refused where it is written.
    for icon in ["linen", "Paper", ""] {
        fs::write(&file, source.replace("\"paper\")", &format!("\"{icon}\")"))).unwrap();
        let error = contract::compile_path(&file).unwrap_err();
        assert_eq!(error.id, "contract-module-declared", "{error:?}");
        assert!(error.message.contains(&format!("`{icon}`")), "{error:?}");
    }
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_build_for_android_keeps_every_icon_that_a_release_had() {
    let dir = app("released");
    let list = dir.join(RELEASED_ICONS);
    let manifest = Manifest::read(&dir).unwrap();
    let check = |text: &str| {
        fs::write(&list, text).unwrap();
        manifest.check_files(&dir, "android")
    };
    assert_eq!(
        manifest.record_launcher_icons(&dir).unwrap(),
        ["paper", "Night"]
    );
    let first = fs::read_to_string(&list).unwrap();
    manifest.check_files(&dir, "android").unwrap();
    assert!(manifest.record_launcher_icons(&dir).unwrap().is_empty());
    assert_eq!(fs::read_to_string(&list).unwrap(), first);

    let dropped = check("paper\nlinen\n").unwrap_err();
    assert!(
        dropped.contains("`linen retired`") && dropped.contains(RELEASED_ICONS),
        "{dropped}"
    );
    check("paper\nlinen retired").unwrap();
    let icons = manifest.launcher_icons(&dir).unwrap();
    assert_eq!(
        (icons.current.len(), icons.retired),
        (2, vec!["linen".to_owned()])
    );
    // A name goes on a line of its own, even after a file without a last line break.
    assert_eq!(manifest.record_launcher_icons(&dir).unwrap(), ["Night"]);
    assert_eq!(
        fs::read_to_string(&list).unwrap(),
        "paper\nlinen retired\nNight\n"
    );

    assert!(check("paper retired")
        .unwrap_err()
        .contains("Remove retired"));
    for retired in [
        "Paper retired",
        "linen retired\nLinen retired",
        "AppIcon retired",
    ] {
        assert!(
            check(retired).unwrap_err().contains(RELEASED_ICONS),
            "{retired}"
        );
        assert!(manifest.record_launcher_icons(&dir).is_err());
        assert_eq!(fs::read_to_string(&list).unwrap(), retired);
    }
    for bad in [
        "linen gone",
        "linen retired twice",
        "paper\npaper",
        "a/b retired",
        "9 retired",
    ] {
        assert!(check(bad).unwrap_err().contains("line "), "{bad}");
    }
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn an_alternate_icon_for_android_needs_a_name_of_its_own_and_a_png() {
    let dir = app("listed");
    let mut manifest = Manifest::read(&dir).unwrap();
    let mut check = |icons: &str| {
        manifest.json["alternate_icons"] = serde_json::from_str(icons).unwrap();
        manifest.check_files(&dir, "android").unwrap_err()
    };
    let png = r#""icons":[{"src":"assets/icon-paper.png"}]"#;
    for twice in [
        format!(r#"[{{"name":"a",{png}}},{{"name":"A",{png}}}]"#),
        format!(r#"[{{"name":"AppIcon",{png}}}]"#),
    ] {
        assert!(check(&twice).contains("unique"), "{twice}");
    }
    assert!(check(r#"[{"name":"a","icons":[{"src":"assets/a.svg"}]}]"#).contains("needs a PNG"));
    fs::write(
        dir.join("assets/icon-paper.png"),
        &fs::read(dir.join("assets/icon.png")).unwrap()[..200],
    )
    .unwrap();
    let damaged = check(&format!(r#"[{{"name":"a",{png}}}]"#));
    assert!(
        damaged.contains(r#""assets/icon-paper.png" cannot be decoded"#),
        "{damaged}"
    );
    fs::remove_dir_all(dir).unwrap();
}
