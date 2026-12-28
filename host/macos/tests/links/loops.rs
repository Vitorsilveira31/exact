//! A chart whose series come and go, against drawings without loops.
use exact_macos::{
    build::{emit_links, select_for_plan},
    MacosAppConfig,
};
use std::{fs, process::Command};

#[path = "../../../../vector/tests/loops/chart.rs"]
mod chart;

#[test]
fn appkit_draws_a_loop_as_its_shapes_without_one() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path();
    let plan = contract::compile(&chart::write(path, false)).unwrap();
    let selected = select_for_plan(&plan, &MacosAppConfig::defaults_for("Chart"), true);
    assert!(selected.vector_loops);
    let (_, links) = emit_links(&selected);
    let start = links.find("func macVectorStore(").unwrap();
    let end = links.find("func addVectorTouched(").unwrap();
    let end = end + links[end..].find("\n}\n").unwrap() + 3;
    let (header, scene) = exact_scene_images::VECTORS_ADMISSION_HEADERS;
    fs::write(path.join("Scene.h"), header).unwrap();
    let source = [
        &super::vector_sources(false),
        include_str!("../../../../apple/vectors/swift/VectorDashes.swift"),
        include_str!("../../../../apple/vectors/swift/VectorLoops.swift"),
        "protocol MacAccessibilityLeaf: AnyObject { var axHidden: Bool { get set } }",
        scene,
        &links[start..end],
        include_str!("../../../../vector/tests/dashes/Screen.swift"),
        include_str!("../../../../vector/tests/loops/Loops.swift"),
    ]
    .join("\n");
    let faults = [
        ("", ""),
        // Every element gets a new copy.
        ("old.site == part.site,", "false,"),
        ("layers[copy.nodes.lowerBound].removeFromSuperlayer()", ""),
        ("insertSublayer(layer, at: UInt32(place))", "addSublayer(layer)"),
        // A dot takes the colour of its group from the template.
        ("owner = UInt32(exactly: copy.parent).flatMap { shown[$0] }", "owner = nil"),
        ("  for row in revision.nodes where row.kind == SceneKind.svgpart.rawValue { add(row.node) }", ""),
    ];
    let builds: Vec<_> = (0..faults.len())
        .map(|i| {
            let (from, to) = faults[i];
            assert!(source.contains(from), "{from}");
            let file = format!("fault{i}");
            fs::write(
                path.join(format!("{file}.swift")),
                source.replacen(from, to, 1),
            )
            .unwrap();
            Command::new("xcrun")
                .args([
                    "--sdk",
                    "macosx",
                    "swiftc",
                    "-suppress-warnings",
                    "-parse-as-library",
                ])
                .args(["-D", "VECTOR_DASHES", "-D", "VECTOR_LOOPS"])
                .args([
                    "-import-objc-header",
                    "Scene.h",
                    "-o",
                    &file,
                    &format!("{file}.swift"),
                ])
                .current_dir(path)
                .spawn()
                .unwrap()
        })
        .collect();
    for (i, mut build) in builds.into_iter().enumerate() {
        assert!(build.wait().unwrap().success());
        let mut drawn = Command::new(path.join(format!("fault{i}")));
        let drawn = drawn.current_dir(path).status().unwrap();
        assert_eq!(drawn.success(), i == 0, "{:?}", faults[i]);
    }
}
