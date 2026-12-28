//! What the Android dialog sources must hold, read as text.

fn body<'a>(source: &'a str, name: &str, end: &str) -> &'a str {
    let after = source.split_once(name).unwrap().1;
    after.split_once(end).unwrap().0
}

#[test]
fn android_dialog_source_contracts_p9_selection_and_line_caps_hold() {
    let root = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let kotlin = root.join("app/src/main/java/exact/android");
    let read = |name: &str| std::fs::read_to_string(kotlin.join(name)).unwrap();
    let stub = read("ExactDialogHostStub.kt");
    let real = read("dialogs/ExactDialogHost.kt");
    let alerts = read("dialogs/Alerts.kt");
    let detent_kt = read("dialogs/SheetDetentState.kt");
    let pb_kt = read("dialogs/SheetPredictiveBackState.kt");
    let build_sh = ["build.sh", "host-sources.sh", "plan-features.sh"]
        .map(|file| std::fs::read_to_string(root.join(file)).unwrap())
        .concat();
    let canvas_kt = read("ExactCanvasView.kt");
    let ax_kt = read("CanvasAccessibility.kt");
    let field_kt = read("ExactFieldHost.kt");
    let scene_kt = read("Scene.kt");
    let activity_kt = read("ExactActivity.kt");
    let native_kt = read("Native.kt");
    let lib_rs = std::fs::read_to_string(root.join("src/lib.rs")).unwrap();

    // P9 zero-cost stub and core Native bridge have no dialog / AlertDialog / detent references.
    assert!(!stub.contains("AlertDialog"));
    assert!(!stub.contains("android.app.Dialog"));
    assert!(!stub.contains("DialogNative"));
    assert!(!stub.contains("SheetDetent"));
    assert!(!stub.contains("SheetCardLayout"));
    assert!(!stub.contains("parseSheetDetents"));
    assert!(!stub.contains("GRABBER_VISIBLE"));
    assert!(!native_kt.contains("activateDialogAction"));
    assert!(!native_kt.contains("dismissDialog"));
    for needle in [
        "object DialogNative",
        "AlertDialog",
        "DIALOG_TAIL_MAGIC",
        "renderRootOverride",
        "KEYCODE_BACK",
        "OnBackInvokedCallback",
        "AlertActionAdapter",
        "onCreateSheetFieldHost",
        "installOutsideTouchInterceptor",
        "hasEditableDescendant",
        "resolveSheetAvailSize",
        "addOnLayoutChangeListener",
        "cancelHeightAnimator",
    ] {
        assert!(
            real.contains(needle),
            "dialogs/ExactDialogHost.kt missing `{needle}`"
        );
    }
    assert!(build_sh.contains("--has-dialogs"));
    assert!(build_sh.contains("--has-popovers"));
    assert!(build_sh.contains("--has-route-sheets"));
    assert!(build_sh.contains("--cfg exact_route_sheets"));
    assert!(build_sh.contains("--cfg exact_popovers"));
    assert!(build_sh.contains("--cfg exact_dialogs"));
    assert!(build_sh.contains("Java_exact_android_DialogNative_*;"));
    #[cfg(not(unix))]
    assert!(build_sh.contains("$has_dialogs:dialogs"));
    #[cfg(unix)]
    {
        let start = build_sh.find("jni_map_file=").unwrap();
        let (select, _) = build_sh[start..].split_once("\nif ! cmp").unwrap();
        let stage = std::path::Path::new(env!("CARGO_TARGET_TMPDIR"));
        let selected = |options: &[(&str, &str)]| {
            let result = std::process::Command::new("/bin/sh")
                .args(["-ec", &format!("{select}\necho \"$jni_map_file\"")])
                .env_clear()
                .env("storage", "maps")
                .env("stage", stage)
                .envs(options.iter().copied())
                .output()
                .unwrap();
            assert!(result.status.success());
            String::from_utf8(result.stdout).unwrap()
        };
        let every: Vec<_> = select
            .split(|c: char| !c.is_ascii_alphanumeric() && c != '_')
            .filter(|word| word.starts_with("has_"))
            .map(|name| (name, "1"))
            .collect();
        let long = selected(&every);
        assert!(long.trim_end().len() < 200, "{long}");
        let mut fewer = every;
        fewer.retain(|(name, _)| *name != "has_dialogs");
        assert_ne!(long, selected(&fewer), "another set, another file");
        for (dialogs, name) in [("0", "jni.map"), ("1", "jni-dialogs.map")] {
            assert_eq!(
                selected(&[("has_dialogs", dialogs)]),
                format!("maps/{name}\n")
            );
            let map = std::fs::read_to_string(stage.join("jni.map")).unwrap();
            assert!(map.contains("Java_exact_android_Native_*;"));
            assert_eq!(map.contains("DialogNative_*;"), dialogs == "1", "{map}");
        }
    }
    // Each event with a `clientX` needs the page's own origin inside a dialog.
    assert!(real.contains(
        "if (PRESS_DETAIL || CONTEXT_MENUS || POINTER_EVENTS || PINCHES) pressViewport = hostCanvas()"
    ));
    assert!(build_sh.contains("ExactDialogHostStub.kt"));
    assert!(build_sh.contains("dialogs/ExactDialogHost.kt"));
    assert!(build_sh.contains("dialogs/Alerts.kt"));
    assert!(build_sh.contains("dialogs/SheetDetentState.kt"));

    // AlertDialog fixes:
    // 1. No auto-dismissing Builder button lambdas; bind click listeners after dialog.show().
    assert!(alerts.contains("builder.setNegativeButton(cancelAction.title, null)"));
    // An alert whose buttons are all hidden still has one that closes it.
    assert!(alerts.contains("builder.setNegativeButton(android.R.string.ok, null)"));
    assert!(alerts.contains("builder.setPositiveButton(act.title, null)"));
    assert!(alerts.contains("builder.setNeutralButton(act.title, null)"));
    assert!(alerts.contains("btn.setOnClickListener {"));
    // Android decides whether the alert can use the IME when it installs its content.
    let alert = body(&alerts, "fun ExactDialogHost.presentAlert(", "\n}\n");
    let (before_show, after_show) = alert.split_once("dialog.show()").unwrap();
    assert!(before_show.contains("syncPromptDialogFields("));
    assert!(before_show
        .contains("chooseAlertAction(record, record.spec.actions.firstOrNull { it.style == 0 })"));
    // The buttons do not exist until the content is installed.
    assert!(!before_show.contains("bindAlertButtons("));
    assert!(after_show.contains("bindAlertButtons("));
    // A field that wakes up later needs a window that takes the keyboard.
    assert!(after_show.contains("clearFlags(WindowManager.LayoutParams.FLAG_ALT_FOCUSABLE_IM)"));
    // A press blurs the editor before the engine runs the action.
    let listener = body(&alerts, "btn.setOnClickListener {", "\n}\n");
    assert!(listener.trim_start().starts_with("chooseAlertAction("));
    let choose = body(&real, "internal fun chooseAlertAction(", "\n    }\n");
    let (before_action, _) = choose.split_once("activateDialogAction(").unwrap();
    let (before_blur, before_action) = before_action.split_once("clearFocus()").unwrap();
    assert!(before_action.contains("finishChange("));
    assert!(!before_blur.contains("act.enabled") && !before_action.contains("act.enabled"));
    let submit = field_kt.split_once("setOnEditorActionListener").unwrap().1;
    assert!(submit.contains("prompt()"));
    assert!(submit.contains("prompt != null || binding.acceptsSubmit"));
    // A draft a service set before focus is still a draft after it.
    assert!(field_kt.contains("if (!binding.changeDraftDirty) binding.changeDraftOriginal ="));
    assert!(field_kt.contains("fun syncPromptDialogFields("));
    // 3. Disabled destructive buttons use ColorStateList + alpha dimming.
    assert!(real.contains("destructiveButtonColorStateList()"));
    assert!(alerts.contains("btn.alpha = if (spec.enabled) 1f else 0.38f"));
    // Sheet callbacks can run before the next sync. Palette changes still rebuild alerts.
    let (_, theme) = real.split_once("fun onThemeChanged(").unwrap();
    let (before_redraw, _) = theme.split_once("for (").unwrap();
    assert!(before_redraw.contains("lastDarkMode = darkMode"));
    assert!(before_redraw.contains("pendingThemeRebuild = true"));
    assert!(before_redraw.contains("if (syncingDialogs) return"));
    // 4. presentSheet constructs PresentedDialog before attaching OnApplyWindowInsetsListener (no lateinit race).
    let sheet_fn = &real[real.find("private fun presentSheet(").unwrap()..];
    assert!(
        !sheet_fn.contains("lateinit var record: PresentedDialog"),
        "presentSheet must initialize record before installing window insets listener"
    );
    let rec_pos = sheet_fn.find("val record = PresentedDialog(").unwrap();
    let insets_pos = sheet_fn
        .find("record.sheetBackdrop?.setOnApplyWindowInsetsListener")
        .unwrap();
    assert!(
        rec_pos < insets_pos,
        "presentSheet must initialize record before setOnApplyWindowInsetsListener"
    );
    let (_, modal) = sheet_fn.split_once("return@let").unwrap();
    assert!(modal.contains("configureSheet(Build.VERSION.SDK_INT)"));
    assert!(modal.contains("applyEdgeToEdge(Color.TRANSPARENT)"));
    assert!(scene_kt.contains("FLAG_DIALOG_ROOT"));
    assert!(scene_kt.contains("gesturesVersion"));
    assert!(canvas_kt.contains("renderRootOverride"));
    assert!(ax_kt.contains("renderRootOverride"));
    assert!(field_kt.contains("renderRootOverride"));

    // Sheet setup runs before the row command. Finishing the canvas there would
    // report an intermediate scrollTop and could unmount the requested row.
    for name in ["private fun updateSheet(", "private fun updateCard("] {
        assert!(!body(&real, name, "private fun ").contains(".onSceneUpdated()"));
    }
    let after_reveal = activity_kt.split_once("it.revealRows(").unwrap().1;
    assert!(after_reveal.contains("dialogHost.onSceneUpdated()"));

    // 1,500-line source cap invariant across touched files.
    for (name, src) in [
        ("src/lib.rs", &lib_rs),
        ("ExactActivity.kt", &activity_kt),
        ("ExactCanvasView.kt", &canvas_kt),
        ("dialogs/ExactDialogHost.kt", &real),
        ("dialogs/SheetDetentState.kt", &detent_kt),
        ("dialogs/SheetPredictiveBackState.kt", &pb_kt),
    ] {
        let lines = src.lines().count();
        assert!(lines <= 1500, "{name} has {lines} lines (cap 1500)");
    }
}
