//! What the sources and build scripts of the Android host keep apart.
use std::fs;
use std::path::PathBuf;

#[test]
fn android_predictive_back_structural_and_p9_isolation_contracts_hold() {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let manifest =
        fs::read_to_string(root.join("app/src/main/AndroidManifest.xml")).expect("read manifest");
    let stub_kt =
        fs::read_to_string(root.join("app/src/main/java/exact/android/ExactPredictiveBackStub.kt"))
            .expect("read ExactPredictiveBackStub.kt");
    let dialog_kt =
        fs::read_to_string(root.join("app/src/main/java/exact/android/dialogs/ExactDialogHost.kt"))
            .expect("read dialogs/ExactDialogHost.kt");
    let dialog_stub_kt =
        fs::read_to_string(root.join("app/src/main/java/exact/android/ExactDialogHostStub.kt"))
            .expect("read ExactDialogHostStub.kt");
    let build_sh = ["build.sh", "host-sources.sh", "plan-features.sh"]
        .map(|file| fs::read_to_string(root.join(file)).expect("read the build script"))
        .concat();

    // Manifest opt-in for Android 14+ predictive back animations.
    assert!(manifest.contains("android:enableOnBackInvokedCallback=\"true\""));

    // P9 zero-cost stub isolation: unrouted apps never link route-stack predictive back classes,
    // and dialog-only apps link dialogs/ExactDialogHost.kt without depending on ExactPredictiveBack.
    assert!(stub_kt.contains("const val ENABLED: Boolean = false"));
    for forbidden in [
        "OnBackAnimationCallback",
        "BackEvent",
        "RenderNode",
        "Path(",
    ] {
        assert!(
            !stub_kt.contains(forbidden),
            "ExactPredictiveBackStub.kt must not reference `{forbidden}`"
        );
    }
    assert!(
        !dialog_kt.contains("ExactPredictiveBack"),
        "dialogs/ExactDialogHost.kt must be self-contained so dialog-only apps need no route predictive-back code"
    );
    assert!(build_sh.contains("--has-routes"));
    assert!(build_sh.contains("--cfg exact_back_fence"));
    assert!(build_sh.contains("ExactPredictiveBackStub.kt"));
    assert!(build_sh.contains("predictiveback/*.kt"));

    // ExactDialogHostStub remains free of Android Dialog / AlertDialog / JNI references.
    for forbidden in ["AlertDialog", "android.app.Dialog", "DialogNative"] {
        assert!(!dialog_stub_kt.contains(forbidden));
    }

    // 1,500-line file cap on every predictive-back Kotlin file.
    for rel in [
        "app/src/main/java/exact/android/ExactActivity.kt",
        "app/src/main/java/exact/android/ExactCanvasView.kt",
        "app/src/main/java/exact/android/ExactFieldHost.kt",
        "app/src/main/java/exact/android/ExactPredictiveBackStub.kt",
        "app/src/main/java/exact/android/predictiveback/ExactPredictiveBack.kt",
        "app/src/main/java/exact/android/predictiveback/ExactPredictiveBackRenderer.kt",
        "app/src/main/java/exact/android/dialogs/ExactDialogHost.kt",
        "app/src/main/java/exact/android/dialogs/SheetDetentState.kt",
        "app/src/main/java/exact/android/dialogs/SheetPredictiveBackState.kt",
        "app/src/main/java/exact/android/ExactDialogHostStub.kt",
    ] {
        let content =
            fs::read_to_string(root.join(rel)).unwrap_or_else(|e| panic!("read {rel}: {e}"));
        let lines = content.lines().count();
        assert!(lines <= 1500, "{rel} has {lines} lines (cap 1500)");
    }
}
