//! A stroke that draws itself and the ring of a timer, against the browser's pixels in
//! `vector/tests/dashes`.
use std::{fs, process::Command};

#[path = "../../../../vector/tests/dashes/drawing.rs"]
mod drawing;

#[test]
fn appkit_draws_a_stroke_along_a_bound_outline_as_the_browser_does() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path();
    let seeds = drawing::write(path);
    let source = [
        &super::vector_sources(false),
        include_str!("../../../../apple/vectors/swift/VectorDashes.swift"),
        "protocol MacAccessibilityLeaf: AnyObject { var axHidden: Bool { get set } }",
        include_str!("../../../../vector/tests/dashes/Screen.swift"),
        include_str!("../../../../vector/tests/dashes/Dashes.swift"),
    ]
    .join("\n");
    let shift = "layer.lineDashPhase = boundShape(node, shape).phase(offset) * layer.dashUnit";
    // A new offset draws new geometry, too close to the old one to see.
    let again =
        format!("{shift}; layer.path = layer.path!.copy(using: [CGAffineTransform(translationX: offset / 1e6, y: 0)])");
    let list = "shapeLayer(node)?.setDashes(boundShape(node, shape))";
    let again_for_a_list = format!("{list}; shapeLayer(node).map {{ $0.path = $0.path!.copy(using: [CGAffineTransform(translationX: CGFloat(text.count) / 1e6, y: 0)]) }}");
    let faults = [
        ("", ""),
        // A new outline keeps the length of the one before it.
        (
            "let length = outline.length",
            "let length = dashUnit == dashScale ? outline.length : dashUnit / dashScale * s.pathLength!",
        ),
        ("let dashScale: CGFloat = 64", "let dashScale: CGFloat = 1"),
        ("lineWidth = width * scale", "lineWidth = width"),
        ("node.dashed ? node.reduced : ", ""),
        (shift, ""),
        (shift, &again),
        (list, ""),
        (list, &again_for_a_list),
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
                .args(["-D", "VECTOR_DASHES", "-o", &file, &format!("{file}.swift")])
                .current_dir(path)
                .spawn()
                .unwrap()
        })
        .collect();
    for (i, mut build) in builds.into_iter().enumerate() {
        assert!(build.wait().unwrap().success());
        let seeds = if i == 0 { seeds } else { [0; 2] };
        let drawn = Command::new(path.join(format!("fault{i}")))
            .args(seeds.map(|n| n.to_string()))
            .current_dir(path)
            .status()
            .unwrap();
        assert_eq!(drawn.success(), i == 0, "{:?}", faults[i]);
    }
}
