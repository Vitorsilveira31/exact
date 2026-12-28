use exact_apple_tool::root;
#[path = "../../../../vector/tests/loops/chart.rs"]
mod chart;

/// A chart whose series come and go, against drawings without loops.
#[test]
fn uikit_draws_a_loop_as_its_shapes_without_one() {
    let dir = tempfile::tempdir().unwrap();
    let source = chart::write(dir.path(), true);
    let plan = contract::compile(&source).unwrap();
    exact_apple_tool::admit_ios_plan(&plan, dir.path(), false).unwrap();
    #[cfg(target_os = "macos")]
    compare(dir.path());
}

#[cfg(target_os = "macos")]
fn compare(path: &std::path::Path) {
    use super::motion::{catalyst, swift, VIEW};
    use std::{fs, process::Command};
    let (header, scene) = exact_scene_images::VECTORS_ADMISSION_HEADERS;
    let mut sources = vec![("Scene".to_owned(), scene.to_owned())];
    let role = exact_kernel_style::style::roles::role("-exact-system-red").unwrap() + 1;
    sources.push(("Colours".into(), format!("import UIKit\nfunc systemColour(_ role: UInt32) -> UIColor? {{ role == {role} ? .systemRed : nil }}")));
    let own = VIEW
        .iter()
        .chain(&["VectorLoops"])
        .map(|n| format!("vectors/swift/{n}"));
    let shared = [
        "vectors/Host",
        "vectors/Timing",
        "transform/TransitionTiming",
    ];
    for name in own.chain(shared.map(str::to_owned)) {
        let text = fs::read_to_string(swift(&name)).unwrap();
        // The probe is one module.
        let text = text.replacen("import ExactVectors\n", "", 1);
        sources.push((name.replace('/', "-"), text));
    }
    for name in ["dashes/Screen", "loops/Loops"] {
        let text = fs::read_to_string(root().join(format!("vector/tests/{name}.swift"))).unwrap();
        sources.push((name.replace('/', "-"), text));
    }
    let faults = [
        ("", ""),
        (
            "VectorView.paintColour(paint.0,",
            "VectorView.paintColour(1,",
        ),
        // Every element gets a new copy.
        ("old.site == part.site,", "false,"),
        ("layers[copy.nodes.lowerBound].removeFromSuperlayer()", ""),
        (
            "insertSublayer(layer, at: UInt32(place))",
            "addSublayer(layer)",
        ),
        // A dot takes the colour of its group from the template.
        (
            "owner = UInt32(exactly: copy.parent).flatMap { shown[$0] }",
            "owner = nil",
        ),
        // A copy keeps the values of the one that had its place.
        ("pathWires[node] = nil", ""),
        ("if supply.isNew { view.paints[supply.row] = none }", ""),
    ];
    let builds: Vec<_> = (0..faults.len())
        .map(|i| {
            let (from, to) = faults[i];
            let folder = path.join(format!("fault{i}"));
            fs::create_dir(&folder).unwrap();
            fs::write(folder.join("Scene.h"), header).unwrap();
            let mut found = false;
            let files: Vec<_> = sources
                .iter()
                .map(|(name, text)| {
                    let seeded = !found && text.contains(from);
                    found |= seeded;
                    let text = if seeded {
                        text.replacen(from, to, 1)
                    } else {
                        text.clone()
                    };
                    let file = folder.join(format!("{name}.swift"));
                    fs::write(&file, text).unwrap();
                    file
                })
                .collect();
            assert!(found, "{from}");
            let mut build = catalyst(&folder, &files);
            build.args([
                "-DVECTOR_SYSTEM_COLOURS",
                "-DVECTOR_LOOPS",
                "-import-objc-header",
                "Scene.h",
            ]);
            build.spawn().unwrap()
        })
        .collect();
    for (i, mut build) in builds.into_iter().enumerate() {
        assert!(build.wait().unwrap().success());
        let mut drawn = Command::new(path.join(format!("fault{i}/draw")));
        let drawn = drawn.current_dir(path).status().unwrap();
        assert_eq!(drawn.success(), i == 0, "{:?}", faults[i]);
    }
}
