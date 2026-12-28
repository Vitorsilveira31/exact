//! A stroke that draws itself and the ring of a timer, against the browser's ink in
//! `vector/tests/dashes`. An app's session sends each state, and an app's renderer draws it on a
//! device or an emulator:
//!
//! `RUSTFLAGS='--cfg exact_native --cfg exact_android_canvas --cfg exact_typography --cfg exact_vectors
//! --cfg exact_bound_shapes --cfg exact_bound_dashes --cfg exact_bound_path' cargo test -p exact-android
//! --test dashes -- --ignored`
#![cfg(exact_bound_dashes)]

#[path = "../../../vector/tests/dashes/fixtures.rs"]
mod fixtures;
#[path = "jvm/tools.rs"]
mod tools;

use exact_android::{vectors::VECTOR_TAIL_MAGIC, FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};
use fixtures::{DRAWING, LARGE_UNITS, RING, RING_SEEDS, SEEDS};
use std::{fs, path::Path, process::Command};

/// The drawing's table in the first frame of an app and after each press of a button.
fn tails(source: &str, presses: &[&str]) -> Vec<Vec<u8>> {
    let plan = contract::compile(source).unwrap().encode();
    let page = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let safe = SafeAreaInsets::default();
    let mut session = Session::boot(&plan, 1, page, safe, FixedMeasure).unwrap();
    let mut tail = |press: Option<&&str>| {
        if let Some(label) = press {
            let scene = session.snapshot();
            let text = |id| scene.row::<exact_scene::Text>(id).map(|(_, text)| text);
            let (button, generation) = scene
                .all_reading_order()
                .into_iter()
                .filter_map(|id| Some((id, scene.item(id)?)))
                .find(|(_, item)| {
                    item.children
                        .iter()
                        .any(|&child| text(child).is_some_and(|text| text == *label))
                })
                .map(|(id, item)| (id, item.node.generation))
                .unwrap();
            let revision = scene.header.revision;
            assert!(session.press(revision, button, generation, 16));
        }
        let frame = session.take_and_acknowledge_delta().unwrap();
        let magic = VECTOR_TAIL_MAGIC.to_le_bytes();
        let start = frame.windows(4).rposition(|word| word == magic).unwrap();
        frame[start..].to_vec()
    };
    std::iter::once(None)
        .chain(presses.iter().map(Some))
        .map(&mut tail)
        .collect()
}

/// Writes what `Dashes.kt` reads: the catalogue of each fixture and of its seeds, the table of each
/// state, and the browser's ink.
fn write(dir: &Path) {
    let save = |name: String, bytes: &[u8]| fs::write(dir.join(name), bytes).unwrap();
    let bake = |source: &str| {
        let plan = contract::compile(source).unwrap();
        exact_vector::bake_android(&plan).unwrap()
    };
    let change = |source: &str, from: &str, to: &str| {
        assert!(source.contains(from), "{from}");
        source.replace(from, to)
    };
    let strokes = include_str!("../../../vector/tests/dashes/pixels.txt");
    let ring = include_str!("../../../vector/tests/dashes/ring.txt");
    for (name, source, seeds, ink) in [
        ("strokes", DRAWING, &SEEDS[..], strokes),
        ("ring", RING, &RING_SEEDS, ring),
    ] {
        save(format!("{name}-ink"), ink.as_bytes());
        save(format!("{name}-0"), &bake(source));
        for (i, (from, to)) in seeds.iter().enumerate() {
            save(
                format!("{name}-{}", i + 1),
                &bake(&change(source, from, to)),
            );
        }
    }
    let presses = ["Draw", "More", "More", "Clear"];
    for (i, tail) in tails(DRAWING, &presses).iter().skip(1).enumerate() {
        save(format!("strokes-tail{i}"), tail);
    }
    let of_pages = |ink: &str, name: &str, source: &str, (prefix, from, to): (&str, &str, &str)| {
        let states = ink.lines().filter_map(|line| line.strip_prefix(prefix));
        for (i, state) in states.enumerate() {
            let source = change(source, from, &format!("{to}{state}"));
            save(format!("{name}-tail{i}"), &tails(&source, &[])[0]);
        }
    };
    let percent = ("percent ", "state percent = 0", "state percent = ");
    of_pages(ring, "ring", RING, percent);
    let offset = ("offset ", "state offset = 0.5", "state offset = ");
    of_pages(strokes, "large", LARGE_UNITS, offset);
    save("large-0".into(), &bake(LARGE_UNITS));
    // More dashes than a host cuts.
    let many = "component App:\n  state d = \"M-3000 90H3000\"\n  view:\n    svg width=240 height=180 viewBox=\"0 0 240 180\" fill=\"none\" stroke=\"#000000\" stroke-width=10:\n      path d=d stroke-dasharray=\"6 4\"\n";
    save("many-0".into(), &bake(many));
    save("many-tail0".into(), &tails(many, &[])[0]);
    let timing = "stroke-dashoffset 1s cubic-bezier(0.333333, 1, 0.666667, 0.444444) 200ms";
    let moving = format!("transition=\"{timing}\" stroke-dashoffset=(");
    let moving = change(DRAWING, "stroke-dashoffset=(", &moving);
    // A transition of the colour around them leaves nothing in the catalogue.
    let color =
        "stroke=(radius > 99 ? \"red\" : \"black\") transition=\"stroke 1s\" stroke-width=10";
    let moving = change(&moving, "stroke=\"#000000\" stroke-width=10", color);
    save("moving-0".into(), &bake(&moving));
}

fn run(command: &mut Command) -> String {
    let out = command
        .output()
        .unwrap_or_else(|e| panic!("{command:?}: {e}"));
    let text = |bytes: &[u8]| String::from_utf8_lossy(bytes).into_owned();
    let (stdout, stderr) = (text(&out.stdout), text(&out.stderr));
    assert!(out.status.success(), "{command:?}\n{stdout}\n{stderr}");
    stdout
}

#[test]
#[ignore = "draws on a connected Android device"]
fn android_draws_dashes_that_follow_state_as_the_browser_does() {
    let device = Command::new("adb").arg("get-state").output();
    if !device.is_ok_and(|out| out.status.success()) {
        tools::unavailable("no Android device, or several without ANDROID_SERIAL");
    }
    let jdk = tools::Jdk::resolve(&["java"]);
    let android_jar = tools::android_jar(36, false);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    let sdk = android_jar.ancestors().nth(3).unwrap();
    let d8 = fs::read_dir(sdk.join("build-tools"))
        .unwrap()
        .map(|entry| entry.unwrap().path().join("lib/d8.jar"))
        .filter(|jar| jar.is_file())
        .max()
        .expect("d8 in the build tools of the SDK");

    let stage = tempfile::tempdir().unwrap();
    let dir = stage.path();
    let data = dir.join("exact-dashes");
    fs::create_dir(&data).unwrap();
    write(&data);

    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    let vectors = root.join("app/src/main/java/exact/android/vectors");
    let sources = ["BoundDashes.kt", "ExactVectorRenderer.kt"]
        .map(|file| (file, fs::read_to_string(vectors.join(file)).unwrap()))
        .map(|(file, code)| (file, code.replace("SystemClock.uptimeMillis()", "clock")));
    // The host's own code first, then a seeded fault each.
    let faults = [
        ("", ""),
        ("length * 1.00001f / units", "1f"),
        ("const val LARGE = 64f", "const val LARGE = 1f"),
        ("now?.lengths ?: NONE", "NONE"),
        ("now?.offset ?: 0f", "0f"),
        ("offset % period", "0f"),
        (
            "const val MAX_DASHES = 1_000f",
            "const val MAX_DASHES = 1e9f",
        ),
        ("timing.curve?.getInterpolation(part) ?: part", "part"),
        ("running.to, running.back()", "running.to, 1f"),
        (
            "if (running != null) glides[dashes] = running",
            "if (running != null) return false",
        ),
        (
            "if (still) glides.values.removeAll { it.fresh }",
            "if (still) return",
        ),
        ("if (shown == next) continue", ""),
        ("?.takeIf { it.runs(time) }", ""),
        ("scene.landed = {", "run {"),
        ("scene.markEnclosingRowDirty(id)", ""),
        ("replaced = HashMap(nodeStates)", "replaced = null"),
        (
            "?: return false\n        ensureCatalogue()",
            "?: return false",
        ),
        (" && it.mount == next.mount", ""),
        ("if (BOUND_DASHES) moving.remove(nodeId)", ""),
        ("if (BOUND_DASHES) moving.clear()", ""),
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
                .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-nowarn"])
                .arg("-cp")
                .arg(std::env::join_paths([&android_jar, &stdlib]).unwrap())
                .arg(vectors.join("BoundShapes.kt"))
                .arg(root.join("app/src/main/java/exact/android/VectorLoopsStub.kt"))
                .args(sources.each_ref().map(|(file, _)| folder.join(file)))
                .arg(root.join("../../vector/tests/dashes/Dashes.kt"))
                .arg("-d")
                .arg(dir.join(format!("fault{i}.jar")));
            compile.spawn().unwrap()
        })
        .collect();
    for (i, mut build) in builds.into_iter().enumerate() {
        assert!(build.wait().unwrap().success(), "{:?}", faults[i]);
        run(jdk
            .command("java")
            .arg("-cp")
            .arg(&d8)
            .arg("com.android.tools.r8.D8")
            .args(["--min-api", "29", "--lib"])
            .arg(&android_jar)
            .arg("--output")
            .arg(data.join(format!("dashes{i}.jar")))
            .args([&dir.join(format!("fault{i}.jar")), &stdlib]));
    }
    let device = "/data/local/tmp/exact-dashes";
    run(Command::new("adb")
        .arg("push")
        .arg(data.join("."))
        .arg(device));
    for (i, fault) in faults.iter().enumerate() {
        let start = format!(
            "CLASSPATH={device}/dashes{i}.jar app_process / exact.android.DashesKt {device} 2>&1; true"
        );
        let shown = run(Command::new("adb").args(["shell", &start]));
        println!("{fault:?}\n{shown}");
        assert_eq!(shown.contains("every drawing matches"), i == 0, "{shown}");
        let seen = shown.contains(" for ") || shown.contains(" is not ");
        assert!(i == 0 || seen, "a fault must change a picture: {shown}");
    }
}
