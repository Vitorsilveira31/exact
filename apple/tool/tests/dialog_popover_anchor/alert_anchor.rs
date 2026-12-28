use super::*;

#[test]
fn dialog_alert_skips_popover_and_action_sheet_uses_safe_anchor_with_w1_seed() {
    let applier_src = fs::read_to_string(repo_root().join("apple/swift/Applier.swift")).unwrap();
    let dialogs_src = fs::read_to_string(repo_root().join("apple/swift/Dialogs.swift")).unwrap()
        + &fs::read_to_string(repo_root().join("apple/swift/DialogPresentation.swift")).unwrap();
    let tmp = tempfile::tempdir().unwrap();
    let anim_path = tmp.path().join("AnimHelpers.swift");
    let dialogs_path = tmp.path().join("Dialogs.swift");
    let harness_path = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("dialog_anchor");

    fs::write(
        &anim_path,
        applier_helpers::extract_applier_animation_helpers(&applier_src),
    )
    .unwrap();
    fs::write(&dialogs_path, &dialogs_src).unwrap();
    let excerpt = include_str!("../ExcerptShare.swift");
    let harness = [DIALOG_TYPES, ALERT_ANCHOR_HARNESS, excerpt].concat();
    fs::write(&harness_path, harness).unwrap();

    // Verify Dialogs.swift never attaches popoverPresentationController to `.alert` (`r.kind == 0`),
    // and never passes `host.bounds` as a popover `sourceRect`.
    assert!(
        dialogs_src.contains("if r.kind == 2 {"),
        "Dialogs.swift must restrict UIAlertController popover anchoring to actionSheet (kind == 2)"
    );
    assert!(
        !dialogs_src.contains(".sourceRect = host.bounds"),
        "Dialogs.swift must never anchor popovers to full host.bounds"
    );

    let seeds: [(&str, String, &str); 9] = [
        (
            "sheet",
            dialogs_src.replacen(
                "popover.sourceRect = CGRect(\n      x: container.bounds.midX, y: container.bounds.midY, width: 1, height: 1)",
                "popover.sourceRect = container.bounds",
                1,
            ),
            "actionSheet fallback must use centered 1x1 rect",
        ),
        (
            "clip",
            dialogs_src.replacen(
                "if view.clipsToBounds || scrolls && view is UIScrollView {",
                "if false {",
                1,
            ),
            "off-screen scrolled invoker must fall back",
        ),
        (
            "surface",
            dialogs_src.replacen(
                "if r.kind != 3 { content.backgroundColor = .systemBackground }",
                "content.backgroundColor = .systemBackground",
                1,
            ),
            "popover must leave container backgroundColor nil",
        ),
        (
            "adaptive",
            dialogs_src.replacen("if row.kind == 3 && row.has_detents == 0 {", "if row.kind == 3 {", 1),
            "adaptive popover must install the requested sheet heights and grabber",
        ),
        (
            "refresh-size",
            dialogs_src.replacen(
                "configure(panel, r, resized: reframed.contains(id))",
                "configure(panel, r, resized: false)",
                1,
            ),
            "refresh(reframed:) must update popover preferredContentSize",
        ),
        (
            "show-size",
            dialogs_src.replacen(
                "configure(panel, dialog, resized: dialog.kind == 3)",
                "configure(panel, dialog, resized: false)",
                1,
            ),
            "show() must sync popover preferredContentSize",
        ),
        (
            "item",
            dialogs_src.replacen("    if whole {", "    if false {", 1),
            "invoker-triggered popover must bind sourceItem",
        ),
        (
            "stale-rect",
            dialogs_src.replacen("      popover.sourceRect = .null\n", "", 1),
            "must clear sourceRect to .null",
        ),
        (
            "partial-clip",
            dialogs_src.replacen("    if whole {", "    if true {", 1),
            "partially clipped invoker must anchor to its visible rect",
        ),
    ];
    let mut seed_targets = Vec::with_capacity(seeds.len());
    for (name, src, expected) in &seeds {
        assert_ne!(
            src, &dialogs_src,
            "W1 {name} seed anchor missed in Dialogs.swift"
        );
        let src_path = tmp.path().join(format!("Dialogs-{name}-seed.swift"));
        let bin_path = tmp.path().join(format!("dialog_anchor_{name}_seed"));
        fs::write(&src_path, src).unwrap();
        seed_targets.push((*name, src_path, bin_path, *expected));
    }

    let update_path = repo_root().join("apple/swift/AlertUpdate.swift");
    let compile = |dialogs: &Path, bin: &Path| {
        compile_swift(&[&anim_path, dialogs, &update_path, &harness_path], bin)
    };
    std::thread::scope(|scope| {
        let ctrl = scope.spawn(|| compile(&dialogs_path, &bin));
        let built: Vec<_> = seed_targets
            .iter()
            .map(|(_, src_path, bin_path, _)| scope.spawn(|| compile(src_path, bin_path)))
            .collect();
        ctrl.join().unwrap();
        for handle in built {
            handle.join().unwrap();
        }
    });

    let Some(sim) = create_ephemeral_simulator(
        &format!("dialog-popover-anchor-{}", std::process::id()),
        false,
    )
    .expect("simulator setup failed") else {
        eprintln!("no simulator runtime; verified compilation only");
        return;
    };
    let run = |path: &Path| {
        Command::new("xcrun")
            .args(["simctl", "spawn", &sim.udid, path.to_str().unwrap()])
            .output()
            .expect("simctl spawn")
    };
    let res = run(&bin);
    let stdout = String::from_utf8_lossy(&res.stdout);
    let stderr = String::from_utf8_lossy(&res.stderr);
    assert!(
        res.status.success() && stdout.contains("DIALOG_POPOVER_ANCHOR_PASSED"),
        "dialog popover anchor test failed:\nstdout:\n{stdout}\nstderr:\n{stderr}"
    );

    for (name, _, bin_path, expected) in &seed_targets {
        let seed_res = run(bin_path);
        let seed_err = String::from_utf8_lossy(&seed_res.stderr);
        assert!(!seed_res.status.success(), "W1 {name} seed must fail");
        assert!(
            seed_err.contains(expected),
            "unexpected W1 {name} seed stderr: {seed_err}"
        );
    }
}
