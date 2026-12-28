//! Several drawn canvases in one session, each with what is its own (LLP 1009).
#![cfg(target_os = "macos")]
use exact_macos::build::{emit_links, SelectedPlan};
use std::{fs, process::Command};

/// A function that the host's build writes.
fn hook<'a>(links: &'a str, name: &str) -> &'a str {
    let from = &links[links.find(&format!("@MainActor func {name}")).unwrap()..];
    &from[..from.find("\n}\n").unwrap() + 3]
}

#[test]
fn canvases_of_one_name_are_apart_and_a_fifth_is_refused() {
    let mut plan = SelectedPlan::default();
    (plan.worlds, plan.surfaces) = (true, true);
    let links = emit_links(&plan).1;
    let hooks = [
        "turnMacSurfaces",
        "drainMacWorldCommands",
        "forwardMacWorldKey",
    ];
    let source = [
        include_str!("../../../apple/surface/swift/SurfaceView.swift"),
        include_str!("../../../apple/surface/swift/MouseReader.swift"),
        &hooks.map(|name| hook(&links, name)).concat(),
        include_str!("SurfacePanes.swift"),
    ]
    .join("\n")
    .replace("NSAccessibility.post(", "note(");
    // Each is the source with one fault, under names of its own.
    let variants = [
        ("Whole", "", ""),
        (
            "Once",
            "reader.rows = rows",
            "if reader.text != nil { return }\n    reader.rows = rows",
        ),
        (
            "ArgumentsOfTheFirst",
            "surface_args(session, node,",
            "surface_args(session, 1,",
        ),
        (
            "MessagesOfTheFirst",
            "postSurfaceEvent(node, message",
            "postSurfaceEvent(1, message",
        ),
        (
            "PostsToOne",
            "wv.sendCommand(msg)",
            "wv.sendCommand(msg); break",
        ),
        (
            "AnyNumber",
            "running < Self.most",
            "running < Self.most + 1",
        ),
        ("CountsTheEnded", "?.handle != nil }", " != nil }"),
        ("KeysToTheLast", "$0.key < $1.key", "$0.key > $1.key"),
    ];
    let dir = tempfile::tempdir().unwrap();
    let mut compiler = Command::new("xcrun");
    compiler.args(["swiftc", "-swift-version", "5"]);
    let mut add = |name: &str, text: &str| {
        let path = dir.path().join(format!("{name}.swift"));
        fs::write(&path, text).unwrap();
        compiler.arg(path);
    };
    let mut runs = String::from("import AppKit\nMainActor.assumeIsolated {\n");
    for (name, from, to) in variants {
        assert!(source.contains(from), "{from}");
        let mut seeded = source.replacen(from, to, 1);
        let own = [
            "SurfaceView",
            "SurfaceInput",
            "SurfaceReader",
            "SessionView",
            "MacWorldView",
        ];
        for word in own.into_iter().chain(hooks).chain(["panesAreApart"]) {
            seeded = seeded.replace(word, &format!("{word}{name}"));
        }
        add(name, &seeded);
        let right = name == "Whole";
        runs += &format!("  precondition(panesAreApart{name}() == {right}, \"{name}\")\n");
    }
    add("SurfacePanesC", include_str!("SurfacePanesC.swift"));
    add("main", &(runs + "}\n"));
    let binary = dir.path().join("panes");
    assert!(compiler.arg("-o").arg(&binary).status().unwrap().success());
    assert!(Command::new(binary).status().unwrap().success());
}
