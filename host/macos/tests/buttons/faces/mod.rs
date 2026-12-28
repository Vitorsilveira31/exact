use super::*;

/// The rule in `Links.swift` that a fixture of this name breaks, and what it reads instead.
pub(in super::super) fn seed(name: &str) -> Option<(&'static str, &'static str)> {
    match name {
        "FacesRole" => Some((
            "button.hasDestructiveAction = destructive",
            "button.hasDestructiveAction = false",
        )),
        "FacesAttach" => Some(("cell.destructive != destructive", "true")),
        "FacesShape" => Some(("corner == 5 ? .capsule : .roundedRectangle", ".automatic")),
        "FacesOblong" => Some((
            "size.width = size.height + CGFloat(max(0, -difference))",
            "size.width = size.height + 1",
        )),
        "FacesUntinted" => Some((
            "let pair = macButtonAccent(snapshot, id).map { [$0.light, $0.dark] }",
            "let pair: [UInt32]? = nil",
        )),
        "FacesOneFont" => Some(("if id == texts[1] {", "if id == 0 {")),
        _ => None,
    }
}

/// Each face is drawn beside an `NSButton` with the same bezel colour and title, in light and
/// dark, pressed and disabled, and the two pictures are equal.
#[test]
#[ignore = "draws accented and two-line buttons in an offscreen AppKit window"]
fn seeded_button_faces_take_the_accent_and_two_lines() {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/buttons/faces");
    let out = workspace_root().join("target/macos-faces");
    let window = include_str!("FacesWindow.swift");
    let home = exercise_window(&app, &out, "Faces", window, false);
    for name in [
        "step0-light",
        "step0-dark",
        "step1-light",
        "stacks",
        "stacks-dark",
    ] {
        let picture = format!("{name}.png");
        fs::copy(home.path().join(&picture), out.join(&picture)).unwrap();
    }
    for (name, refusal) in [
        ("FacesRole", "wrong destructive role"),
        ("FacesAttach", "unchanged role reattached cell"),
        ("FacesShape", "focus mask"),
        ("FacesOblong", "circle diameter"),
        (
            "FacesUntinted",
            "prominent NSAppearanceNameAqua pressed false differs",
        ),
        (
            "FacesOneFont",
            "plain NSAppearanceNameAqua pressed false is",
        ),
    ] {
        if name == "FacesShape" && !home.path().join("shape-supported").exists() {
            continue;
        }
        let home = build_window_fixture(&app, &out, name, window, WindowMode::Offscreen);
        let root = home.path().canonicalize().unwrap();
        let result = launch_window(&root, name, ["--exact-background"]);
        let stderr = String::from_utf8_lossy(&result.stderr);
        assert!(
            !result.status.success() && stderr.contains(refusal),
            "{name}: {stderr}"
        );
    }
}
