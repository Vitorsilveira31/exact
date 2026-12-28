use exact_macos::build::{emit_links, select_for_plan};
use exact_macos::MacosAppConfig;

#[test]
fn macos_links_announcements_only_for_live_regions() {
    let config = MacosAppConfig::defaults_for("Regions");
    for (attribute, live) in [
        ("aria-live=\"polite\"", true),
        ("role=\"alert\"", true),
        ("role=\"status\"", true),
        ("role=\"group\"", false),
        ("", false),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    box {attribute}:\n      text \"Saved\"\n"
        ))
        .unwrap();
        let selected = select_for_plan(&plan, &config, true);
        let swift = emit_links(&selected).1;
        assert_eq!(
            swift.contains(".announcementRequested"),
            live,
            "{attribute}"
        );
    }
}

#[test]
fn macos_links_the_first_voiceover_target_only_for_a_marked_element() {
    let config = MacosAppConfig::defaults_for("Review");
    for (mark, linked) in [
        ("-exact-accessibility-default-focus=true", true),
        ("", false),
    ] {
        let source = format!("component App:\n  view:\n    text \"Question\" {mark}\n");
        let plan = contract::compile(&source).unwrap();
        let swift = emit_links(&select_for_plan(&plan, &config, true)).1;
        assert_eq!(swift.contains(".layoutChanged"), linked, "{mark}");
    }
}

#[test]
fn macos_links_element_actions_only_for_an_element_that_names_buttons() {
    let config = MacosAppConfig::defaults_for("Player");
    for (attribute, linked) in [("aria-actions=\"listen\"", true), ("", false)] {
        let source = format!(
            "component App:\n  state plays = 0\n  action play:\n    plays = plays + 1\n  view:\n    column:\n      text \"Sentence\" {attribute}\n      button \"Listen\" id=\"listen\" press=play\n"
        );
        let plan = contract::compile(&source).unwrap();
        let swift = emit_links(&select_for_plan(&plan, &config, true)).1;
        assert_eq!(swift.contains(".accessactions"), linked, "{attribute}");
    }
}

#[test]
fn macos_links_details_and_speech_only_for_an_element_that_asks() {
    let config = MacosAppConfig::defaults_for("Words");
    for (attribute, links) in [
        ("aria-details=\"history\"", [true, false, false]),
        ("speak-as=\"spell-out\"", [false, true, false]),
        ("lang=\"ja\"", [false, true, true]),
        ("", [false, false, false]),
    ] {
        let source = format!(
            "component App:\n  view:\n    column:\n      text \"Cat\" {attribute}\n      dl id=\"history\":\n        dt:\n          text \"Seen\"\n        dd:\n          text \"Twice\"\n"
        );
        let plan = contract::compile(&source).unwrap();
        let selected = select_for_plan(&plan, &config, true);
        // The rows of the details are in the native tables alone.
        assert_eq!(selected.native_hints, links[0], "{attribute}");
        let swift = emit_links(&selected).1;
        let parts = [
            ".accessdetails",
            "enum SpokenState",
            "kCTLanguageAttributeName",
        ];
        for (part, linked) in parts.iter().zip(links) {
            assert_eq!(swift.contains(part), linked, "{part} for {attribute}");
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn voiceover_announces_visible_changes_in_reading_order() {
    use exact_scene::state::{LIVEASSERTIVE, LIVEOFF, LIVEPOLITE};
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("main.swift");
    let masks = format!(
        "let macLivePoliteMask: UInt32 = {LIVEPOLITE}, macLiveAssertiveMask: UInt32 = {LIVEASSERTIVE}, macLiveOffMask: UInt32 = {LIVEOFF}"
    );
    std::fs::write(
        &source,
        [
            &masks,
            include_str!("../swift/ShownNodes.swift"),
            include_str!("../swift/LiveRegions.swift"),
            include_str!("LiveRegions.swift"),
        ]
        .join("\n"),
    )
    .unwrap();
    let result = std::process::Command::new("xcrun")
        .arg("swift")
        .arg(source)
        .output()
        .unwrap();
    assert!(
        result.status.success(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}
