//! `SurfaceKeys` repeats a held key on a clock that `Repeat.swift` moves.
use super::sim_target;
use exact_apple_tool::{root, sdk_tool, simulator::Simulator, strings};
use std::{fs, process::Command};

#[test]
#[ignore = "runs a held key and its seeded faults on a dedicated iOS simulator"]
fn a_held_key_repeats_until_it_ends_or_its_surface_goes() {
    let sdk = strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]);
    let sdk = sdk_tool("xcrun", &sdk).unwrap();
    let source = include_str!("../../../keyboard/KeySurface.swift");
    let dir = tempfile::tempdir().unwrap();
    let compile = |name: &str, source: &str| {
        let file = dir.path().join(format!("{name}.swift"));
        let bin = dir.path().join(name);
        fs::write(&file, source).unwrap();
        let out = Command::new("xcrun")
            .args(["swiftc", "-parse-as-library", "-swift-version", "5"])
            .args(["-module-name", "Repeat", "-sdk", &sdk, "-target"])
            .arg(sim_target())
            .arg(&file)
            .arg("-DNAVIGATION")
            .arg(root().join("apple/keyboard/FieldKeys.swift"))
            .arg(root().join("apple/press/PressDetail.swift"))
            .arg(root().join("apple/tool/tests/keyboard/EventFacts.swift"))
            .arg(root().join("apple/keyboard/KeyRelease.swift"))
            .arg(root().join("apple/swift/TakeFocus.swift"))
            .arg(root().join("apple/tool/tests/keyboard/Repeat.swift"))
            .arg("-o")
            .arg(&bin)
            .output()
            .unwrap();
        let error = String::from_utf8_lossy(&out.stderr);
        assert!(out.status.success(), "{name}: {error}");
        bin
    };
    let clean = compile("clean", source);
    let seeds = [
        ("0.4)", "0)", "a key repeated before the delay"),
        (
            "interval: 0.1",
            "interval: 0.2",
            "a held key missed its interval",
        ),
        (
            "    keys.ended(presses)\n    super.pressesEnded",
            "    super.pressesEnded",
            "a released key repeated",
        ),
        (
            "    keys.ended(presses)\n    super.pressesCancelled",
            "    super.pressesCancelled",
            "a cancelled press did not end the repeat",
        ),
        (
            "view.isFirstResponder, view.window",
            "view.window",
            "a lost focus did not end the repeat",
        ),
        (
            "view.window?.isKeyWindow == true",
            "view.window?.isKeyWindow != false",
            "a lost window did not end the repeat",
        ),
        (
            "    keys.release()\n    return super.resignFirstResponder()",
            "    return super.resignFirstResponder()",
            "blur kept the held key",
        ),
        (
            "session.heldKeys[key.keyCode]?.node == id",
            "true",
            "an inactive scene kept its held key: [\"Alt+a KeyA false false\", \"a KeyA false false up\"",
        ),
        (
            "    session.releaseKey(id, target.target.generation, record)\n",
            "",
            "a software key did not go up: [\"b  false false\"]",
        ),
    ];
    let seeded = seeds
        .iter()
        .enumerate()
        .map(|(index, (from, to, failure))| {
            assert_eq!(source.matches(from).count(), 1, "{from}");
            let bin = compile(&format!("seed{index}"), &source.replace(from, to));
            (bin, *failure)
        });
    let seeded = seeded.collect::<Vec<_>>();

    let sim = Simulator::fresh_named("key-repeat").expect("owned simulator");
    let run = |bin| {
        let out = sim.run_probe(bin).expect("run the key repeat probe");
        String::from_utf8_lossy(&out.stdout).into_owned()
    };
    let passed = run(&clean);
    let refused = seeded.iter().map(|(bin, failure)| (run(bin), *failure));
    let refused = refused.collect::<Vec<_>>();
    assert_eq!(passed.trim(), "KEY_REPEAT_PASSED");
    for (output, failure) in refused {
        let failure = format!("FAIL: {failure}");
        assert!(output.trim().starts_with(&failure), "{output}");
    }
}
