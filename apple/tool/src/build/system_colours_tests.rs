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

#[test]
fn only_a_system_background_selects_its_reader() {
    let links = |body: &str, reloadable| {
        let source = format!("theme:\n  card=\"-exact-fill\"\n  -exact-label=\"#112233\"\ncomponent App:\n  state on = false\n  state ink = \"card\"\n  state pick: string? = none\n  action set(next: string):\n    ink = next\n  view:\n    view width=4 height=4 {body}\n");
        let plan = contract::compile(&source).unwrap();
        let (mut hooks, mut sources) = Default::default();
        crate::build::swift_hooks::window_hooks::attach_effect_hosts(
            &mut hooks,
            &plan,
            false,
            reloadable,
            &mut sources,
        );
        let linked = sources
            .iter()
            .any(|p| p.ends_with("SystemBackground.swift"));
        assert_eq!(linked, !hooks.background_colours.is_empty(), "{body}");
        assert!(
            reloadable || !crate::selection::native_hints(&plan),
            "{body}"
        );
        hooks.background_colours
    };
    let [canvas, fill] = ["Canvas", "-exact-fill"].map(role);
    for (body, roles) in [
        ("background-color=\"Canvas\"", vec![canvas]),
        ("background-color=\"card\"", vec![fill]),
        (
            "background-color=(on ? \"card\" : \"Canvas\")",
            vec![canvas, fill],
        ),
        // Only a token of the design can name a role through state.
        ("background-color=ink", vec![fill]),
        ("background-color=(pick ?? \"Canvas\")", vec![canvas, fill]),
        ("background-color=\"-exact-label\"", vec![]),
        ("background-color=\"light-dark(#ffffff, #000000)\"", vec![]),
        ("background-color=\"AccentColor\"", vec![]),
        ("border=\"1px solid Canvas\"", vec![]),
    ] {
        assert_eq!(links(body, false), BTreeSet::from_iter(roles), "{body}");
        assert_eq!(links(body, true), all());
    }
    let table = backgrounds(&BTreeSet::from([canvas, role("-exact-secondary-label")]));
    let cases = [
        "(0xffffffff, 0x000000ff): return .systemBackground\n",
        "(0x3c3c4399, 0xebebf599): return .secondaryLabel\n",
    ];
    assert!(cases.iter().all(|case| table.contains(case)), "{table}");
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
