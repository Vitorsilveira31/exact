use super::*;

const DRAWING: &str = r##"theme:
  surface="-exact-secondary-grouped-background"
component App:
  view:
    svg width=60 height=20 viewBox="0 0 60 20":
      linearGradient id="g":
        stop stop-color="-exact-system-red"
        stop offset=1 stop-color="surface"
      rect width=20 height=20 fill="surface" stroke="-exact-secondary-label"
      rect x=20 width=20 height=20 fill="canvas"
      rect x=40 width=20 height=20 fill="url(#g)"
"##;

fn role(name: &str) -> u8 {
    roles::role(name).unwrap() + 1
}

#[test]
fn every_role_that_uikit_has_a_colour_for_names_a_property() {
    let all = all();
    for (id, row) in exact_kernel_style::COLOR_ROLES.iter().enumerate() {
        let tint = row.ios.starts_with('@');
        assert_eq!(all.contains(&(id as u8 + 1)), !tint, "{}", row.name);
    }
    let two = swift(&BTreeSet::from([role("Canvas"), role("-exact-system-red")]));
    assert_eq!(two.matches("case ").count(), 2);
    assert!(two.contains(": return .systemBackground\n") && two.contains(": return .systemRed\n"));
}

#[test]
fn a_drawing_names_the_colours_that_it_paints() {
    let plan = contract::compile(DRAWING).unwrap();
    let named = [
        "-exact-secondary-grouped-background",
        "-exact-secondary-label",
        "Canvas",
        "-exact-system-red",
    ]
    .map(role);
    assert_eq!(
        exact_vector::uikit_system_colors(&plan),
        BTreeSet::from(named)
    );
    // A shared host draws the plans of other apps too.
    for (reloadable, expected) in [(false, BTreeSet::from(named)), (true, all())] {
        let (mut hooks, mut sources) = Default::default();
        crate::build::swift_hooks::window_hooks::attach_effect_hosts(
            &mut hooks,
            &plan,
            false,
            reloadable,
            &mut sources,
        );
        assert_eq!(hooks.vector_colours, expected);
    }
    let plain = contract::compile(include_str!("../../../../apps/apple-vectors/app.contract"));
    assert!(exact_vector::uikit_system_colors(&plain.unwrap()).is_empty());
}

/// Mac Catalyst runs the UIKit view itself without a simulator.
#[cfg(target_os = "macos")]
#[test]
fn a_drawing_follows_the_appearance_and_the_contrast_of_its_view() {
    use crate::root;
    use std::{fs, process::Command};
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path();
    let plan = contract::compile(DRAWING).unwrap();
    let bytes = exact_vector::bake_uikit(&plan).unwrap();
    fs::write(path.join("drawing"), &bytes[12..]).unwrap();
    let colours = swift(&exact_vector::uikit_system_colors(&plan));
    fs::write(path.join("colours.swift"), colours).unwrap();
    let sdk = Command::new("xcrun")
        .args(["--sdk", "macosx", "--show-sdk-path"])
        .output()
        .unwrap();
    let sdk = String::from_utf8(sdk.stdout).unwrap();
    let sdk = sdk.trim();
    let support = format!("{sdk}/System/iOSSupport");
    let arch = if cfg!(target_arch = "x86_64") {
        "x86_64"
    } else {
        "arm64"
    };
    let build = |out: &str, flags: &[&str]| {
        assert!(Command::new("xcrun")
            .args(["--sdk", "macosx", "swiftc", "-sdk", sdk, "-target"])
            .arg(format!("{arch}-apple-ios17.0-macabi"))
            .args(["-F", &format!("{support}/System/Library/Frameworks")])
            .args(["-L", &format!("{support}/usr/lib")])
            .args([
                "-suppress-warnings",
                "-swift-version",
                "5",
                "-parse-as-library"
            ])
            .args(["-D", "VECTOR_GRADIENTS"])
            .args(flags)
            .args(
                ["VectorRecord", "VectorView", "VectorGradients"]
                    .map(|n| root().join(format!("apple/vectors/swift/{n}.swift")))
            )
            .arg(root().join("apple/tool/tests/vectors/SystemColours.swift"))
            .args(["colours.swift", "-o", out])
            .current_dir(path)
            .status()
            .unwrap()
            .success());
        let run = Command::new(path.join(out)).current_dir(path).status();
        assert!(run.unwrap().success(), "{out}");
    };
    build("draw", &["-D", "VECTOR_SYSTEM_COLOURS"]);
    // A reader without the colours refuses the drawing.
    build("refuse", &[]);
}
