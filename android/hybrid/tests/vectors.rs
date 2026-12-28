//! Integration & P9 opt-in tests for inline `<svg>` vector rendering on Android hybrid
//! (`exact-vector` `vectors.bin`, `EXVC` delta wire tail, `plan_uses_vectors`, and stub isolation).

mod wire;

#[cfg(exact_vector_loops)]
#[path = "../../../vector/tests/loops/desktop.rs"]
mod chart;
#[cfg(exact_vector_loops)]
#[path = "jvm/tools.rs"]
mod tools;

#[cfg(exact_vectors)]
mod vector_tests {
    use exact_android::vectors::{decode_vector_tail, VECTOR_TAIL_MAGIC};
    use exact_android::{FixedMeasure, Session};
    use exact_engine_api::{SafeAreaInsets, Viewport};

    fn viewport() -> Viewport {
        Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        }
    }

    const SVG_APP: &str = r##"
component App
  state tint = "#64748b"
  state showIcon = true
  action toggleColor
    tint = "#2563eb"
  action toggleIcon
    showIcon = !showIcon
  view
    column width="100%" height="100%"
      if showIcon
        svg width=24 height=24 viewBox="0 0 24 24" color=tint
          path d="M4 12 L20 12" stroke="currentColor" stroke-width=2
      button press=toggleColor
        text "Color"
      button press=toggleIcon
        text "Toggle"
"##;

    fn extract_exvc(delta: &[u8]) -> Option<exact_android::vectors::VectorTail> {
        let magic = VECTOR_TAIL_MAGIC.to_le_bytes();
        let pos = delta.windows(4).rposition(|w| w == magic)?;
        decode_vector_tail(&delta[pos..])
    }

    fn find_button(session: &Session, label: &str) -> (u32, u32) {
        for id in session.snapshot().all_reading_order() {
            if let Some(item) = session.snapshot().item(id) {
                for &child in &item.children {
                    if let Some((_, t)) = session.snapshot().row::<exact_scene::Text>(child) {
                        if t == label {
                            return (id, item.node.generation);
                        }
                    }
                }
            }
        }
        panic!("button `{label}` not found");
    }

    #[test]
    fn svg_name_changes_reach_the_same_image_without_new_paint_rows() {
        let source = r#"component App:
  state label = "Food"
  action change:
    label = (label == "Food" ? "Lunch" : "")
  view:
    column:
      svg width=30 height=30 aria-label=label:
        circle cx=15 cy=15 r=10
      button "Change" press=change
"#;
        let plan = contract::compile(source).unwrap();
        let mut session = Session::boot(
            &plan.encode(),
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();
        let mut scene = super::wire::Mirror::default();
        let first = session.take_and_acknowledge_delta().unwrap();
        scene.apply(&first);
        let svg = extract_exvc(&first).unwrap().upserts[0].node;
        let (button, generation) = find_button(&session, "Change");
        let image = exact_android::wire_role(exact_scene::Role::Image);
        assert_eq!(scene.nodes[&svg].role, image);
        assert_eq!(scene.nodes[&svg].label, "Food");
        for (time, name, role) in [
            (16, "Lunch", image),
            (32, "", exact_android::wire_role(exact_scene::Role::None)),
        ] {
            assert!(session.press(scene.revision, button, generation, time));
            let delta = session
                .take_and_acknowledge_delta()
                .expect("SVG name change");
            assert!(extract_exvc(&delta).is_none());
            scene.apply(&delta);
            assert_eq!(scene.nodes[&svg].role, role);
            assert_eq!(scene.nodes[&svg].label, name);
        }
    }

    const CHART: &str = r##"component App:
  state n = 0
  action step:
    n = n + 1
  view:
    column:
      svg width=100 height=60 viewBox="0 0 100 60" fill="none" stroke="#ff5a47":
        path d=(n == 1 ? "" : n == 2 ? "M0 0L1 1 Q" : n == 3 ? "M0 0L100001 1" : `M0 ${n}L9 8`)
        circle cx=5 cy=5 r=(n + 0.5) stroke-width=(n * 2) stroke-opacity=(1 - n * 0.25)
        line x1=0 y1=n x2=9 y2=9
        g fill="#0000ff" stroke-dasharray="4 2":
          rect x=2 y=3 width=(n + 4) height=5 stroke="none" stroke-dasharray=(n + 1)
          path d="M0 0L9 9" stroke-width=(n * 2)
        path d="M0 0L9 9"
      button "Step" press=step
"##;

    #[cfg(not(exact_bound_shapes))]
    #[test]
    fn a_bound_shape_needs_the_library_that_sends_it() {
        let plan = contract::compile(CHART).unwrap().encode();
        let safe = SafeAreaInsets::default();
        let err = Session::boot(&plan, 1, viewport(), safe, FixedMeasure)
            .err()
            .unwrap();
        assert!(err.contains("exact_bound_shapes"), "{err}");
    }

    #[cfg(not(exact_vector_loops))]
    #[test]
    fn a_loop_needs_the_library_that_sends_its_items() {
        let plan = contract::compile(
            "component App:\n  view:\n    svg width=9 height=9:\n      for k in range(2) key=k:\n        circle r=4\n",
        )
        .unwrap();
        let safe = SafeAreaInsets::default();
        let err = Session::boot(&plan.encode(), 1, viewport(), safe, FixedMeasure)
            .err()
            .unwrap();
        assert!(err.contains("exact_vector_loops"), "{err}");
    }

    #[test]
    fn a_reader_refuses_a_part_from_a_build_that_differs_on_loops() {
        let plan = contract::compile(SVG_APP).unwrap().encode();
        let safe = SafeAreaInsets::default();
        let mut session = Session::boot(&plan, 1, viewport(), safe, FixedMeasure).unwrap();
        let delta = session.take_and_acknowledge_delta().unwrap();
        let magic = VECTOR_TAIL_MAGIC.to_le_bytes();
        let start = delta.windows(4).rposition(|word| word == magic).unwrap();
        let mut tail = delta[start..].to_vec();
        assert!(decode_vector_tail(&tail).is_some());
        // The flags of the first part: the magic, the counts and the drawing's row come before.
        tail[34] ^= 32;
        assert_eq!(decode_vector_tail(&tail), None);
    }

    /// The drawing's table in the first frame of an app and after a press of each button.
    #[cfg(exact_vector_loops)]
    fn tails(source: &str, presses: usize) -> Vec<Vec<u8>> {
        let plan = contract::compile(source).unwrap().encode();
        let safe = SafeAreaInsets::default();
        let mut session = Session::boot(&plan, 1, viewport(), safe, FixedMeasure).unwrap();
        let mut frame = |press: usize| {
            if press > 0 {
                let (button, generation) = find_button(&session, &press.to_string());
                let revision = session.snapshot().header.revision;
                assert!(session.press(revision, button, generation, 16 * press as u64));
            }
            let delta = session.take_and_acknowledge_delta().unwrap();
            let magic = VECTOR_TAIL_MAGIC.to_le_bytes();
            let start = delta.windows(4).rposition(|word| word == magic);
            delta[start.expect("a changed list draws again")..].to_vec()
        };
        (0..=presses).map(&mut frame).collect()
    }

    #[cfg(exact_vector_loops)]
    #[test]
    fn a_changed_list_sends_the_elements_it_has_now_in_their_order() {
        let still = super::chart::stills();
        let mut ids = std::collections::BTreeSet::new();
        for (i, tail) in tails(&super::chart::app(), still.len() - 1)
            .iter()
            .enumerate()
        {
            let tail = decode_vector_tail(tail).unwrap();
            assert_eq!(tail.upserts.len(), 1);
            let parts = &tail.upserts[0].overrides;
            let written = decode_vector_tail(&tails(&still[i], 0)[0]).unwrap();
            assert_eq!(parts.len(), written.upserts[0].overrides.len(), "state {i}");
            let fills = |parts: &[exact_android::vectors::VectorPartOverride]| -> Vec<_> {
                parts.iter().map(|p| (p.fill_argb, p.stroke_argb)).collect()
            };
            assert_eq!(
                fills(parts),
                fills(&written.upserts[0].overrides),
                "state {i}"
            );
            for (at, part) in parts.iter().enumerate().skip(1) {
                let parent = part.place.parent;
                assert!(parts[..at].iter().any(|p| p.place.node == parent));
            }
            ids.insert(parts.iter().map(|p| p.place.node).collect::<Vec<_>>());
        }
        assert_eq!(ids.len(), still.len() - 1, "a changed value keeps its ids");
    }

    /// Three rings, of which the first moves and turns to the end before another leaves.
    #[cfg(exact_vector_loops)]
    const MOVING: &str = r##"type Ring = { id: string, offset: number }
component App:
  state rings = [Ring(id="b", offset=0), Ring(id="c", offset=1), Ring(id="d", offset=2)]
  action turn():
    rings = [Ring(id="d", offset=2), Ring(id="c", offset=1), Ring(id="b", offset=8)]
  action replace():
    rings = [Ring(id="e", offset=5), Ring(id="d", offset=2), Ring(id="c", offset=1)]
  view:
    column:
      svg width=24 height=24 viewBox="0 0 24 24" stroke="#ff0000" fill="none":
        for ring in rings key=ring.id:
          path d="M0 0H20" stroke-dasharray="20 20" stroke-dashoffset=ring.offset transition="stroke-dashoffset 1s linear"
      button "1" press=turn
      button "2" press=replace
"##;

    /// As many equal dots as the list has items, in a drawing that binds no value.
    #[cfg(exact_vector_loops)]
    const PLAIN: &str = r##"component App:
  state dots = ["a", "b"]
  action more():
    dots = ["a", "b", "c"]
  view:
    column:
      svg width=24 height=24 viewBox="0 0 24 24":
        for dot in dots key=dot:
          circle cx=4 cy=4 r=4 fill="#ff0000"
      button "1" press=more
"##;

    /// Compiles the parts of `android.graphics` that record what a test draws.
    #[cfg(exact_vector_loops)]
    fn graphics(jdk: &super::tools::Jdk, android_jar: &std::path::Path, out: &std::path::Path) {
        std::fs::create_dir(out).unwrap();
        let folder = concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/tests/jvm/stubs/android/graphics"
        );
        let java = std::fs::read_dir(folder).unwrap();
        let java = java
            .map(|entry| entry.unwrap().path())
            .filter(|p| p.is_file());
        let mut compile = jdk.command("javac");
        compile.args(["--release", "17", "-cp"]).arg(android_jar);
        let built = compile.arg("-d").arg(out).args(java).status().unwrap();
        assert!(built.success());
    }

    #[cfg(exact_vector_loops)]
    #[test]
    #[ignore = "compiles the vector renderer and draws on the JVM"]
    fn a_loop_draws_the_items_it_has_now() {
        use super::tools;
        use std::{fs, path::Path, process::Command};
        let jdk = tools::Jdk::resolve(&["java", "javac"]);
        let android_jar = tools::android_jar(36, false);
        let (kotlinc, stdlib) = tools::kotlin(&jdk);
        let stage = tempfile::tempdir().unwrap();
        let dir = stage.path();
        let save = |name: &str, source: &str, presses: usize| {
            let baked = exact_vector::bake_android(&contract::compile(source).unwrap()).unwrap();
            fs::write(dir.join(format!("{name}-baked")), baked).unwrap();
            for (i, tail) in tails(source, presses).iter().enumerate() {
                fs::write(dir.join(format!("{name}-tail{i}")), tail).unwrap();
            }
        };
        let stills = super::chart::stills();
        save("loops", &super::chart::app(), stills.len() - 1);
        for (i, still) in stills.iter().enumerate() {
            save(&format!("still{i}"), still, 0);
        }
        save("moving", MOVING, 2);
        save("plain", PLAIN, 1);

        let run = |command: &mut Command| {
            let out = command.output().unwrap();
            let text = [&out.stdout, &out.stderr].map(|text| String::from_utf8_lossy(text));
            (out.status.success(), text.concat())
        };
        let root = Path::new(env!("CARGO_MANIFEST_DIR"));
        let stubs = dir.join("stubs");
        graphics(&jdk, &android_jar, &stubs);

        let vectors = root.join("app/src/main/java/exact/android/vectors");
        let sources = ["VectorLoops.kt", "ExactVectorRenderer.kt"]
            .map(|file| (file, fs::read_to_string(vectors.join(file)).unwrap()))
            .map(|(file, code)| (file, code.replace("SystemClock.uptimeMillis()", "clock")));
        // The host's own code first, then a seeded fault each.
        let faults = [
            ("", ""),
            ("?: NONE.takeIf { loops.isGroup(node) }", ""),
            ("at = places[items[at].parent]", "at = null"),
            (
                "?.takeIf { loops.has(items[it].site) }",
                "?.takeIf { false }",
            ),
            ("if (old.generation == item.generation", "if (false"),
            ("!(VECTOR_LOOPS && record.loops != null)", "true"),
            ("((pflags and 32) != 0) == VECTOR_LOOPS", "true"),
            ("if (VECTOR_LOOPS) 29 else 17", "17"),
        ];
        let builds: Vec<_> = (0..faults.len())
            .map(|i| {
                let (from, to) = faults[i];
                assert!(
                    sources.iter().any(|(_, code)| code.contains(from)),
                    "{from}"
                );
                let folder = dir.join(format!("fault{i}"));
                fs::create_dir(&folder).unwrap();
                for (file, code) in &sources {
                    fs::write(folder.join(file), code.replacen(from, to, 1)).unwrap();
                }
                let mut compile = kotlinc();
                compile
                    .args([
                        "-jvm-target",
                        "17",
                        "-no-stdlib",
                        "-no-reflect",
                        "-nowarn",
                        "-cp",
                    ])
                    .arg(std::env::join_paths([&android_jar, &stdlib]).unwrap())
                    .args(["BoundShapes.kt", "BoundDashes.kt"].map(|file| vectors.join(file)))
                    .args(sources.each_ref().map(|(file, _)| folder.join(file)))
                    .arg(root.join("tests/jvm/VectorLoopsTest.kt"))
                    .arg("-d")
                    .arg(folder.join("classes"));
                compile.spawn().unwrap()
            })
            .collect();
        for (i, mut build) in builds.into_iter().enumerate() {
            assert!(build.wait().unwrap().success(), "{:?}", faults[i]);
            let classes = dir.join(format!("fault{i}/classes"));
            let path = std::env::join_paths([&classes, &stubs, &stdlib, &android_jar]).unwrap();
            let mut java = jdk.command("java");
            java.arg("-cp")
                .arg(path)
                .arg("exact.android.VectorLoopsTestKt");
            let (drawn, text) = run(java.arg(dir).arg(stills.len().to_string()));
            assert_eq!(drawn, i == 0, "{:?}: {text}", faults[i]);
            assert!(
                i == 0 || text.contains(": expected"),
                "{:?}: {text}",
                faults[i]
            );
        }
    }

    /// R8 stops at a call to the stub, which the packager leaves out, and D8 keeps each class.
    #[cfg(exact_vector_loops)]
    #[test]
    #[ignore = "needs a JDK, Kotlin and android.jar"]
    fn an_app_without_loops_links_nothing_of_them() {
        use super::tools;
        use std::{fs, path::Path};
        let jdk = tools::Jdk::resolve(&["java"]);
        let android_jar = tools::android_jar(36, false);
        let (kotlinc, stdlib) = tools::kotlin(&jdk);
        let stage = tempfile::tempdir().unwrap();
        let root = Path::new(env!("CARGO_MANIFEST_DIR"));
        let host = root.join("app/src/main/java/exact/android");
        let mut compile = kotlinc();
        compile
            .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-nowarn"])
            .arg("-cp")
            .arg(std::env::join_paths([&android_jar, &stdlib]).unwrap())
            .args(["BoundShapes.kt", "BoundDashes.kt"].map(|f| host.join("vectors").join(f)))
            .arg(host.join("vectors/ExactVectorRenderer.kt"))
            .arg(host.join("VectorLoopsStub.kt"))
            .arg(root.join("tests/jvm/VectorLoopsTest.kt"));
        let built = compile.arg("-d").arg(stage.path()).status().unwrap();
        assert!(built.success());
        let stub = "VectorLoopsStubKt";
        assert!(include_str!("../compile/compile-only.txt").contains(&format!("{stub}.class")));
        let classes = stage.path().join("exact/android");
        fs::remove_file(classes.join(format!("{stub}.class"))).unwrap();
        for entry in fs::read_dir(&classes).unwrap() {
            let path = entry.unwrap().path();
            let name = path.file_name().unwrap().to_str().unwrap();
            assert!(!name.starts_with("Loop"), "{name}");
            let code = fs::read(&path).unwrap();
            let calls = code.windows(stub.len()).any(|w| w == stub.as_bytes());
            assert!(!calls, "{name} calls {stub}");
        }
        let javap = jdk
            .command("javap")
            .args(["-p", "-c", "-cp"])
            .arg(stage.path())
            .arg("exact.android.ExactVectorRenderer")
            .output()
            .unwrap();
        let code = String::from_utf8(javap.stdout).unwrap();
        let mut steps = code
            .split("\n\n")
            .filter(|method| method.contains(" step$") && method.contains("DashCuts.advance"));
        let step = steps.next().expect("a frame moves the dashes");
        assert!(
            !step.contains("java/util/List"),
            "a frame makes a list: {step}"
        );

        let tail = &tails(PLAIN, 0)[0];
        fs::write(stage.path().join("plain-tail0"), tail).unwrap();
        fs::write(stage.path().join("plain-baked"), []).unwrap();
        let stubs = stage.path().join("stubs");
        graphics(&jdk, &android_jar, &stubs);
        let path = [stage.path(), &stubs, &stdlib, &android_jar];
        let mut java = jdk.command("java");
        java.arg("-cp")
            .arg(std::env::join_paths(path).unwrap())
            .arg("exact.android.VectorLoopsTestKt");
        let read = java.arg(stage.path()).arg("0").output().unwrap();
        assert!(
            read.status.success(),
            "{}",
            String::from_utf8_lossy(&read.stderr)
        );
    }

    #[cfg(not(exact_bound_dashes))]
    #[test]
    fn a_bound_dash_needs_the_library_that_sends_it() {
        let plan = contract::compile(
            "component App:\n  state n = 1\n  view:\n    svg width=9 height=9 stroke=\"red\":\n      circle r=4 stroke-dasharray=n\n",
        )
        .unwrap();
        let safe = SafeAreaInsets::default();
        let err = Session::boot(&plan.encode(), 1, viewport(), safe, FixedMeasure)
            .err()
            .unwrap();
        assert!(err.contains("exact_bound_dashes"), "{err}");
    }

    #[cfg(exact_bound_shapes)]
    #[test]
    fn a_press_sends_the_new_outline_and_scalars_of_its_drawing() {
        use base64::{engine::general_purpose::STANDARD, Engine as _};
        use exact_android::vectors::ShapeValues;
        use exact_vector::lower::{line_wire, path_wire};
        let plan = contract::compile(CHART).unwrap().encode();
        let safe = SafeAreaInsets::default();
        let mut session = Session::boot(&plan, 1, viewport(), safe, FixedMeasure).unwrap();
        let mut scene = super::wire::Mirror::default();
        for n in 0..5 {
            let delta = session
                .take_and_acknowledge_delta()
                .expect("a change of shape");
            scene.apply(&delta);
            let tail = extract_exvc(&delta).unwrap();
            assert_eq!(tail.upserts.len(), 1);
            let parts = &tail.upserts[0].overrides;
            let shapes: Vec<&ShapeValues> = parts.iter().filter_map(|p| p.shape.as_ref()).collect();
            let sent = |outline: &str| shapes.iter().any(|s| s.outline == outline);
            let text = |wire: Option<Vec<u8>>| STANDARD.encode(wire.unwrap());
            assert!(sent(&text(line_wire([0., n as f32, 9., 9.]))), "{n}");
            assert_eq!(
                sent(&text(path_wire(&format!("M0 {n}L9 8")))),
                n % 4 == 0,
                "{n}"
            );
            // The line, the rectangle and, when it is good, the path. A cleared path sends no values.
            let outlines = shapes.iter().filter(|s| !s.outline.is_empty()).count();
            assert_eq!(outlines, if n % 4 == 0 { 3 } else { 2 }, "{n}");
            let circle = shapes.iter().find(|s| s.radius != 0.).unwrap();
            let scalars = [circle.radius, circle.stroke_width, circle.stroke_opacity];
            // The rectangle binds dashes that no stroke draws.
            assert!(shapes.iter().all(|s| !s.outline.contains(';')));
            #[cfg(exact_bound_dashes)]
            assert_eq!(parts.iter().filter(|p| p.dashes.is_some()).count(), 1);
            let n = n as f32;
            assert_eq!(scalars, [n + 0.5, n * 2., 1. - n * 0.25]);
            assert!(circle.outline.is_empty());

            let (button, generation) = find_button(&session, "Step");
            let time = 16 * (n as u64 + 1);
            assert!(session.press(scene.revision, button, generation, time));
        }
    }

    #[cfg(exact_bound_dashes)]
    #[test]
    fn a_press_sends_the_dashes_of_a_ring() {
        let source = r##"component App:
  state percent = 25
  action step:
    percent = percent + 25
  view:
    column:
      svg width=120 height=120 viewBox="0 0 120 120" fill="none" stroke="#1f6feb":
        circle cx=60 cy=60 r=54 pathLength=100 stroke-dasharray=(percent == 50 ? "none" : `${percent} 7 9`)
        circle cx=60 cy=60 r=20 stroke-dasharray="4 2" stroke-dashoffset=(50 - percent)
        path d=`M0 ${percent}H9` pathLength=1 stroke-dasharray="1"
      button "Step" press=step
"##;
        let plan = contract::compile(source).unwrap().encode();
        let safe = SafeAreaInsets::default();
        let mut session = Session::boot(&plan, 1, viewport(), safe, FixedMeasure).unwrap();
        let mut scene = super::wire::Mirror::default();
        // The list repeats to an even count. The path sends an outline, and its literal dash stays in
        // the catalogue.
        type Dashes<'a> = &'a [(f32, &'a [f32])];
        let steps: [(u64, Dashes); 3] = [
            (16, &[(0., &[25., 7., 9., 25., 7., 9.]), (25., &[])]),
            (32, &[]),
            (48, &[(0., &[75., 7., 9., 75., 7., 9.]), (-25., &[])]),
        ];
        for (time, expected) in steps {
            let delta = session.take_and_acknowledge_delta().unwrap();
            scene.apply(&delta);
            let parts = &extract_exvc(&delta).unwrap().upserts[0].overrides;
            let dashes = parts.iter().filter_map(|p| p.dashes.as_ref());
            let sent: Vec<_> = dashes.map(|d| (d.offset, d.lengths.as_slice())).collect();
            assert_eq!(sent, expected);
            let shapes = parts.iter().filter_map(|p| p.shape.as_ref());
            let outlines: Vec<_> = shapes
                .map(|shape| &shape.outline)
                .filter(|o| !o.is_empty())
                .collect();
            assert!(outlines.len() == 1 && !outlines[0].contains(';'));
            let (button, generation) = find_button(&session, "Step");
            assert!(session.press(scene.revision, button, generation, time));
        }
    }

    #[test]
    fn inline_svg_emits_exvc_tail_updates_dynamic_color_and_retires_cleanly() {
        let plan_bytes = contract::compile(SVG_APP)
            .expect("compile svg contract")
            .encode();
        let decoded = exact_plan::Plan::decode(&plan_bytes).unwrap();
        assert!(
            exact_core_link::plan_uses_vectors(&decoded),
            "plan with inline <svg> must report plan_uses_vectors == true"
        );
        let baked = exact_vector::bake_android(&decoded).expect("bake vectors.bin");
        assert!(
            baked.len() >= 12,
            "baked vectors.bin must hold header + record bytes"
        );
        let entry_count = u32::from_le_bytes(baked[0..4].try_into().unwrap());
        assert!(
            entry_count > 0,
            "baked vectors.bin must contain at least one vector record, got 0"
        );
        // Truncated EXVC frames must fail closed (return None).
        assert!(
            decode_vector_tail(&VECTOR_TAIL_MAGIC.to_le_bytes()).is_none(),
            "truncated EXVC header must return None"
        );

        let mut session = Session::boot(
            &plan_bytes,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();

        let d1 = session
            .take_and_acknowledge_delta()
            .expect("initial whole delta");
        let tail1 = extract_exvc(&d1).expect("initial EXVC vector tail");
        assert!(tail1.whole);
        assert_eq!(tail1.upserts.len(), 1);
        let r1 = &tail1.upserts[0];
        assert_ne!(r1.flags & 2, 0, "explicit currentColor bit set");
        assert_eq!(r1.current_argb, 0xFF64_748B);
        let svg_id = r1.node;

        let (color_btn, color_gen) = find_button(&session, "Color");
        let rev = session.snapshot().header.revision;
        assert!(session.press(rev, color_btn, color_gen, 16));
        let d2 = session
            .take_and_acknowledge_delta()
            .expect("color toggle delta");
        let tail2 = extract_exvc(&d2).expect("incremental EXVC color update");
        assert!(!tail2.whole);
        assert_eq!(tail2.upserts.len(), 1);
        assert_eq!(tail2.upserts[0].node, svg_id);
        assert_eq!(tail2.upserts[0].current_argb, 0xFF25_63EB);

        let (toggle_btn, toggle_gen) = find_button(&session, "Toggle");
        let rev = session.snapshot().header.revision;
        assert!(session.press(rev, toggle_btn, toggle_gen, 32));
        let d3 = session
            .take_and_acknowledge_delta()
            .expect("unmount svg delta");
        let tail3 = extract_exvc(&d3).expect("incremental EXVC removal");
        assert!(!tail3.whole);
        assert!(tail3.upserts.is_empty());
        assert_eq!(tail3.removals, vec![svg_id]);
    }
}

#[test]
fn non_vector_plan_has_plan_uses_vectors_false_and_stub_contracts_hold() {
    let plan = contract::compile("component App\n  view\n    text \"hello\"\n")
        .expect("compile plain contract");
    assert!(
        !exact_core_link::plan_uses_vectors(&plan),
        "non-vector plan must report plan_uses_vectors == false (P9)"
    );

    let encoded = plan.encode();
    let mut session = exact_android::Session::boot(
        &encoded,
        1,
        exact_engine_api::Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        exact_engine_api::SafeAreaInsets::default(),
        exact_android::FixedMeasure,
    )
    .unwrap();
    let delta = session.take_and_acknowledge_delta().expect("initial delta");
    assert!(
        !delta.windows(4).any(|w| w == 0x4558_5643u32.to_le_bytes()),
        "non-vector session must emit 0 EXVC tail bytes (P9)"
    );

    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let stub = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/ExactVectorRendererStub.kt"),
    )
    .unwrap();
    let real = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/vectors/ExactVectorRenderer.kt"),
    )
    .unwrap();
    let build_sh = ["build.sh", "host-sources.sh", "plan-features.sh"]
        .map(|file| std::fs::read_to_string(root.join(file)).unwrap())
        .concat();

    assert!(!stub.contains("vectors.bin"));
    assert!(!stub.contains("DashPathEffect"));
    assert!(real.contains("vectors.bin"));
    assert!(build_sh.contains("--has-vectors"));
    assert!(build_sh.contains("ExactVectorRendererStub.kt"));
    assert!(build_sh.contains("vectors/ExactVectorRenderer.kt"));
    assert!(build_sh.contains("--cfg exact_vectors"));
    assert!(build_sh.contains("bake-vectors"));
}

#[cfg(all(not(exact_core_product), not(exact_vectors)))]
#[test]
fn unlinked_vector_plan_fails_closed_without_exact_vectors_cfg() {
    let plan = contract::compile(
        "component App\n  view\n    svg width=24 height=24 viewBox=\"0 0 24 24\"\n      path d=\"M4 12 L20 12\"\n",
    )
    .expect("compile svg contract")
    .encode();
    let err = exact_android::Session::boot(
        &plan,
        1,
        exact_engine_api::Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        exact_engine_api::SafeAreaInsets::default(),
        exact_android::FixedMeasure,
    )
    .err()
    .expect("svg plan must fail closed without --cfg exact_vectors");
    assert!(
        err.contains("exact_vectors"),
        "expected exact_vectors refusal, got: {err}"
    );
}

#[test]
fn android_link_role_keeps_its_wire_number_with_or_without_vectors() {
    use exact_android::{FixedMeasure, Session};
    use exact_engine_api::{SafeAreaInsets, Viewport};
    let icon = if cfg!(exact_vectors) {
        "      svg width=24 height=24 viewBox=\"0 0 24 24\"\n        path d=\"M4 12 L20 12\"\n"
    } else {
        ""
    };
    let plan = contract::compile(&format!(
        "component App\n  view\n    column\n{icon}      text \"Details\" role=\"link\" testId=\"link\"\n"
    )).unwrap();
    assert!(!exact_core_link::plan_uses_images(&plan));
    assert_eq!(
        exact_core_link::plan_uses_vectors(&plan),
        cfg!(exact_vectors)
    );
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut host = Session::boot(
        &plan.encode(),
        1,
        viewport,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut view = wire::Mirror::default();
    view.apply(&host.take_and_acknowledge_delta().unwrap());
    let node = view.by_test_id("link").unwrap();
    assert_eq!(host.snapshot().role(node), Some(exact_scene::Role::Link));
    assert_eq!(view.nodes[&node].role, 39);
}

#[test]
fn image_and_link_fallbacks_are_independent_of_drawing_support() {
    let bitmap = "      image \"symbol:check\" width=24 height=24\n";
    let svg =
        "      svg width=24 height=24 viewBox=\"0 0 24 24\"\n        path d=\"M4 12 L20 12\"\n";
    for (image, vector) in [(false, false), (true, false), (false, true), (true, true)] {
        let icon = [
            if image { bitmap } else { "" },
            if vector { svg } else { "" },
        ]
        .concat();
        for role in ["img link", "IMAGE link", "future img link", "link image"] {
            let plan = contract::compile(&format!(
                "component App\n  view\n    column\n{icon}      text \"Details\" role=\"{role}\" testId=\"target\"\n"
            )).unwrap();
            assert_eq!(exact_core_link::plan_uses_images(&plan), image);
            assert_eq!(exact_core_link::plan_uses_vectors(&plan), vector);
            let link = role == "link image";
            assert_eq!(
                exact_core_link::plan_uses_link_role(&plan),
                link,
                "{role} {icon}"
            );
            if cfg!(exact_canvas_images) == image && cfg!(exact_vectors) == vector {
                let (role, tag) = published_role(&plan.encode());
                if link {
                    assert_eq!((role, tag), (exact_scene::Role::Link, 39));
                } else {
                    assert_eq!((role, tag), (exact_scene::Role::Image, 6));
                }
            }
        }
    }
}

#[test]
fn role_and_href_choices_respect_a_shared_condition() {
    for (href_guard, guard, yes, no, link) in [
        ("active", "active", "button", "", false),
        ("active", "active", "", "button", true),
        ("active", "active", "button", "link", true),
        ("active", "separate", "button", "", true),
        ("enabled", "enabled", "button", "", false),
        ("negated", "negated", "button", "", false),
        ("ready", "active", "button", "", false),
        ("active", "ready", "button", "", false),
        ("enabled", "active", "button", "", false),
        ("active", "enabled", "button", "", false),
        ("enabled", "enabled", "", "button", true),
        ("enabled", "other", "button", "", true),
        ("active", "other", "button", "", true),
    ] {
        for (url, role) in [
            (
                format!(r#"({href_guard} ? "https://example.com" : "")"#),
                format!(r#"({guard} ? "{yes}" : "{no}")"#),
            ),
            (
                format!(r#"({href_guard} ? "https://example.com" : "")"#),
                "displayRole".into(),
            ),
            ("address".into(), "displayRole".into()),
        ] {
            let plan = contract::compile(&format!(
                r#"component App
  state active = true
  state separate = false
  derive other = separate
  derive enabled = active
  derive ready = enabled
  derive negated = !active
  derive displayRole = {guard} ? "{yes}" : "{no}"
  derive address = {href_guard} ? "https://example.com" : ""
  view
    link href={url} role={role} testId="target"
      text "Details"
"#
            ))
            .unwrap();
            assert!(exact_core_link::plan_uses_hrefs(&plan));
            assert_eq!(
                exact_core_link::plan_uses_link_role(&plan),
                link,
                "{href_guard} {guard} {yes} {no} {url} {role}"
            );
            #[cfg(all(exact_native, exact_hrefs))]
            check_role(
                &plan.encode(),
                matches!(guard, "separate" | "other") || yes.is_empty(),
            );
        }
    }
}

#[cfg(all(exact_native, exact_hrefs))]
#[test]
fn shared_guard_updates_android_link_presentation_and_activation() {
    use exact_scene::Role::{Button, Link};

    const URL: &str = "https://example.com/details";
    for (yes, no, inactive_url, initial, inactive) in [
        ("button", "", None, Button, Button),
        ("", "button", None, Link, Button),
        ("button", "link", None, Button, Link),
        // With a fixed destination only the role changes on the wire.
        ("button", "", Some(URL), Button, Link),
    ] {
        let plan = contract::compile(&format!(
            r#"component App
  state active = true
  derive address = active ? "{URL}" : "{}"
  derive displayRole = active ? "{yes}" : "{no}"
  action toggle
    active = !active
  view
    column
      button press=toggle testId="toggle"
        text "Toggle"
      link href=address role=displayRole testId="target"
        text "Details"
"#,
            inactive_url.unwrap_or_default()
        ))
        .unwrap();
        assert!(exact_core_link::plan_uses_hrefs(&plan));
        assert_eq!(
            exact_core_link::plan_uses_link_role(&plan),
            initial == Link || inactive == Link
        );

        let mut host = role_session(&plan.encode());
        let mut view = wire::Mirror::default();
        let mut mounted = None;
        for (time, role, destination) in [
            (0, initial, Some(URL)),
            (16, inactive, inactive_url),
            (32, initial, Some(URL)),
        ] {
            if time != 0 {
                let toggle = view.by_test_id("toggle").unwrap();
                assert!(host.press(view.revision, toggle, view.nodes[&toggle].generation, time));
            }
            let change = view.apply(&host.take_and_acknowledge_delta().unwrap());
            assert_eq!(change.whole, time == 0);
            let id = view.by_test_id("target").unwrap();
            let node = &view.nodes[&id];
            let identity = (id, node.generation);
            assert_eq!(*mounted.get_or_insert(identity), identity);
            assert_eq!(host.snapshot().role(id), Some(role));
            assert_eq!(node.role, exact_android::wire_role(role));
            let href = host.snapshot().row::<exact_scene::Href>(id);
            assert_eq!(href.map(|(_, url)| url.as_str()), destination);
            if destination.is_some() {
                assert_ne!(node.flags & wire::PRESSABLE, 0);
            }
            assert_eq!(
                host.press_or_external_href(view.revision, id, node.generation, time + 1)
                    .as_deref(),
                destination
            );
        }
    }
}

#[test]
fn role_overrides_only_its_own_implicit_link() {
    for (role, link) in [
        (r#""button""#, false),
        (r#""button link""#, false),
        (r#""link""#, true),
        (r#""""#, true),
        (r#"(active ? "button" : "")"#, true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App
  state active = true
  view
    link href="https://example.com" role={role} testId="target"
      text "Details"
"#
        ))
        .unwrap();
        assert!(exact_core_link::plan_uses_hrefs(&plan));
        assert_eq!(exact_core_link::plan_uses_link_role(&plan), link, "{role}");
        #[cfg(all(exact_native, exact_hrefs))]
        check_role(&plan.encode(), role == r#""link""# || role == r#""""#);
    }
    let mixed = contract::compile(
        r#"component App
  view
    column
      link href="https://example.com" role="button"
        text "Button"
      link href="https://example.org" testId="target"
        text "Details"
"#,
    )
    .unwrap();
    assert!(exact_core_link::plan_uses_link_role(&mixed));
    #[cfg(all(exact_native, exact_hrefs))]
    check_role(&mixed.encode(), true);
}

#[cfg(all(exact_native, exact_hrefs))]
fn check_role(plan: &[u8], link: bool) {
    let (role, tag) = published_role(plan);
    assert_eq!(role == exact_scene::Role::Link, link);
    assert_eq!(tag == 39, link);
}

fn role_session(plan: &[u8]) -> exact_android::Session {
    use exact_android::{FixedMeasure, Session};
    use exact_engine_api::{SafeAreaInsets, Viewport};
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    Session::boot(plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap()
}

fn published_role(plan: &[u8]) -> (exact_scene::Role, u8) {
    let mut session = role_session(plan);
    let mut view = wire::Mirror::default();
    view.apply(&session.take_and_acknowledge_delta().unwrap());
    let id = view.by_test_id("target").expect("mounted role");
    let scene = session.snapshot();
    (
        scene.role(id).expect("published role"),
        view.nodes[&id].role,
    )
}
