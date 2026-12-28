//! Views from the older `modules/apple` folder, alone and beside a local package.
use super::*;

#[test]
fn ios_hatches_discover_legacy_module_without_selecting_arranged_panes_or_other_platforms() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        "component App:\n  view:\n    column hatch=\"marker\":\n      text \"Hi\"\n",
    )
    .unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"dev.exact.hatch","name":"Hatch"},"hatches":{"marker":["ios"],"unused":["ios"]}}"#,
    )
    .unwrap();
    let plan = contract::compile_path(&entry).unwrap();
    assert_eq!(reachable_ios_app_hatches(&plan), vec!["marker"]);
    // Without modules/apple/*.swift, hatches stay a zero-cost no-op (P9).
    let absent = resolve(&plan, root, Target::Ios).unwrap();
    assert!(!absent.has_hatches() && !absent.views && !absent.selected());

    fs::create_dir_all(root.join("modules/apple")).unwrap();
    fs::write(root.join("modules/apple/Hatch.swift"), "").unwrap();
    let ios = resolve(&plan, root, Target::Ios).unwrap();
    assert_eq!(ios.hatches, vec!["marker"]);
    assert!(ios.has_hatches() && !ios.views && ios.selected() && ios.legacy.len() == 1);
    let mac = resolve(&plan, root, Target::Macos).unwrap();
    assert!(!mac.has_hatches() && !mac.views && !mac.selected());

    // macOS legacy custom-view apps must never receive UIKit's ExactHatchProvider.swift.
    let mac_app = tempfile::tempdir().unwrap();
    let mac_root = mac_app.path();
    fs::write(
        mac_root.join("app.json"),
        r#"{"app":{"id":"dev.exact.macview","name":"MacView"},"modules":["sample-panel"]}"#,
    )
    .unwrap();
    fs::write(
        mac_root.join("app.contract"),
        "component App:\n  view:\n    sample-panel\n",
    )
    .unwrap();
    fs::create_dir_all(mac_root.join("modules/apple")).unwrap();
    fs::write(
        mac_root.join("modules/apple/Panel.swift"),
        "import AppKit\nfinal class MacPanelModule: ExactModule {}\nlet exactModule: ExactModule.Type = MacPanelModule.self\n",
    )
    .unwrap();
    let mac_view_plan = contract::compile_path(&mac_root.join("app.contract")).unwrap();
    let mac_views = resolve(&mac_view_plan, mac_root, Target::Macos).unwrap();
    assert!(mac_views.views && !mac_views.has_hatches() && !mac_views.legacy.is_empty());
    let mac_out = tempfile::tempdir().unwrap();
    let mut mac_sources = Vec::new();
    let mac_ctx = Build {
        out: mac_out.path(),
        cache: mac_out.path(),
        resources: mac_out.path(),
        sdk: "",
        sdk_name: "macosx",
        triple: "arm64-apple-macos14.0",
        has_exact_modules: false,
    };
    let _ = mac_views.attach(&mac_ctx, &mut mac_sources).unwrap();
    assert!(
        !mac_sources
            .iter()
            .any(|s| s.ends_with("ExactHatchProvider.swift")),
        "macOS legacy custom views must not link UIKit ExactHatchProvider.swift: {mac_sources:?}"
    );
    #[cfg(target_os = "macos")]
    {
        let tc = std::process::Command::new("xcrun")
            .args([
                "--sdk",
                "macosx",
                "swiftc",
                "-typecheck",
                "-parse-as-library",
                "-swift-version",
                "5",
            ])
            .args(
                mac_sources
                    .iter()
                    .filter(|p| !p.ends_with("NativeMount.swift")),
            )
            .output()
            .expect("typecheck macOS legacy panel sources");
        assert!(
            tc.status.success(),
            "macOS legacy panel sources failed native macOS typecheck:\n{}",
            String::from_utf8_lossy(&tc.stderr)
        );
    }

    // Unused declared iOS hatch words must not select modules/apple or hatch hooks.
    fs::write(
        &entry,
        "component App:\n  view:\n    column:\n      text \"Plain\"\n",
    )
    .unwrap();
    let unused_plan = contract::compile_path(&entry).unwrap();
    assert!(reachable_ios_app_hatches(&unused_plan).is_empty());
    let unused = resolve(&unused_plan, root, Target::Ios).unwrap();
    assert!(!unused.has_hatches() && !unused.selected());

    // Non-iOS and arranged-panes hatches must not select app hatch hooks.
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"dev.exact.hatch","name":"Hatch"},"hatches":{"web-only":["web"],"mac-only":["macos"],"arranged-panes":["ios"]}}"#,
    )
    .unwrap();
    fs::write(
        &entry,
        "component App:\n  view:\n    column hatch=\"arranged-panes\":\n      text \"Hi\" hatch=\"web-only\"\n",
    )
    .unwrap();
    let non_app = contract::compile_path(&entry).unwrap();
    assert!(reachable_ios_app_hatches(&non_app).is_empty());
    let skipped = resolve(&non_app, root, Target::Ios).unwrap();
    assert!(!skipped.has_hatches() && !skipped.views && !skipped.selected());
}

#[cfg(target_os = "macos")]
#[test]
fn mixed_local_view_and_legacy_hatch_emits_and_typechecks_sdk_imports() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let pkg = root.join("modules/panel");
    fs::create_dir_all(pkg.join("ios")).unwrap();
    fs::write(
        pkg.join("module.contract"),
        "module:\n  view panel-box:\n    prop label: string?\n",
    )
    .unwrap();
    fs::write(
        pkg.join("ios/PanelBox.swift"),
        "import ExactAppModules\nimport UIKit\n\
         @MainActor final class PanelBoxView: ExactNativeInstance {\n\
           private let label = UILabel()\n\
           override var view: ExactNativeView { label }\n\
           override func setProps(_ props: [String: String]) throws { label.text = props[\"label\"] }\n\
         }\n\
         @MainActor public final class PanelModule: ExactModule {\n\
           public override class var views: [String: ExactNativeFactory] {\n\
             [\"panel-box\": ExactNativeFactory(for: PanelModule.self) { _, _, events in PanelBoxView(events: events) }]\n\
           }\n\
         }\n\
         @MainActor public let exactModule: ExactModule.Type = PanelModule.self\n",
    )
    .unwrap();
    fs::create_dir_all(root.join("modules/apple")).unwrap();
    fs::write(
        root.join("modules/apple/LegacyHatch.swift"),
        "import UIKit\n\
         @MainActor final class LegacyHatchModule: ExactModule, ExactHatchProvider {\n\
           func updateHatch(_ name: String, view: UIView, data: [String: String]) {}\n\
         }\n\
         @MainActor let exactModule: ExactModule.Type = LegacyHatchModule.self\n",
    )
    .unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"dev.exact.mixed","name":"Mixed"},"packages":["local/panel"],"hatches":{"marker":["ios"]}}"#,
    )
    .unwrap();
    let entry = root.join("app.contract");
    fs::write(
        &entry,
        "use panel-box from \"local/panel\"\ncomponent App:\n  view:\n    column hatch=\"marker\":\n      panel-box label=\"ok\"\n",
    )
    .unwrap();

    let plan = contract::compile_path(&entry).unwrap();
    let resolved = resolve(&plan, root, Target::Ios).unwrap();
    assert!(resolved.views && resolved.has_hatches() && !resolved.providers.is_empty());

    let sdk_out = std::process::Command::new("xcrun")
        .args(["--sdk", "iphonesimulator", "--show-sdk-path"])
        .output()
        .expect("iphonesimulator sdk path");
    assert!(sdk_out.status.success());
    let sdk = String::from_utf8(sdk_out.stdout).unwrap();
    let out = tempfile::tempdir().unwrap();
    let cache = tempfile::tempdir().unwrap();
    let mut sources = Vec::new();
    let ctx = Build {
        out: out.path(),
        cache: cache.path(),
        resources: out.path(),
        sdk: sdk.trim(),
        sdk_name: "iphonesimulator",
        triple: "arm64-apple-ios16.0-simulator",
        has_exact_modules: false,
    };
    let _ = resolved.attach(&ctx, &mut sources).unwrap();
    assert!(sources
        .iter()
        .any(|s| s.ends_with("ExactHatchProvider.swift")));
    assert!(sources.iter().any(|s| s.ends_with("AppModules.swift")));
    let (scene_h_src, scene_swift_src) =
        exact_scene::optional_headers((false, true, false, false, false, false));
    let scene_h = out.path().join("Scene.h");
    let scene_swift = out.path().join("Scene.swift");
    let probe_swift = out.path().join("Probe.swift");
    fs::write(&scene_h, scene_h_src).unwrap();
    fs::write(&scene_swift, scene_swift_src).unwrap();
    fs::write(
        &probe_swift,
        r#"import ExactAppModules
@MainActor func checkGeneratedHatchLookup() -> Bool {
  exactAppHatch("marker") == LegacyHatchModule.self && exactAppHatch("undeclared") == nil
}
"#,
    )
    .unwrap();
    sources.push(scene_swift);
    sources.push(probe_swift);

    let tc = std::process::Command::new("xcrun")
        .args([
            "--sdk",
            "iphonesimulator",
            "swiftc",
            "-typecheck",
            "-parse-as-library",
            "-swift-version",
            "5",
            "-target",
            "arm64-apple-ios16.0-simulator",
            "-import-objc-header",
        ])
        .arg(&scene_h)
        .arg("-I")
        .arg(out.path())
        .args(&sources)
        .output()
        .expect("typecheck mixed local view + legacy hatch sources");
    assert!(
        tc.status.success(),
        "mixed local/* view + legacy hatch sources failed typecheck:\n{}",
        String::from_utf8_lossy(&tc.stderr)
    );

    // Compile and execute the unmodified emitted AppModules.swift exactAppHatch(_:) lookup.
    let app_modules = sources
        .iter()
        .find(|s| s.ends_with("AppModules.swift"))
        .cloned()
        .unwrap();
    let hatch_proto = sources
        .iter()
        .find(|s| s.ends_with("ExactHatchProvider.swift"))
        .cloned()
        .unwrap();
    let legacy_hatch = root.join("modules/apple/LegacyHatch.swift");
    let runtime = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .parent()
        .unwrap()
        .join("modules/apple-runtime/ExactAppModules.swift");
    let mac_sdk = String::from_utf8(
        std::process::Command::new("xcrun")
            .args(["--sdk", "macosx", "--show-sdk-path"])
            .output()
            .unwrap()
            .stdout,
    )
    .unwrap();
    let ios_support = std::path::PathBuf::from(mac_sdk.trim()).join("System/iOSSupport");
    let arch = if cfg!(target_arch = "aarch64") {
        "arm64"
    } else {
        "x86_64"
    };
    let cat_target = format!("{arch}-apple-ios17.0-macabi");
    let cat_dir = tempfile::tempdir().unwrap();
    let base_flags = |cmd: &mut std::process::Command| {
        cmd.args([
            "--sdk",
            "macosx",
            "swiftc",
            "-parse-as-library",
            "-swift-version",
            "5",
            "-target",
            &cat_target,
            "-I",
        ])
        .arg(cat_dir.path())
        .arg("-Fsystem")
        .arg(ios_support.join("System/Library/Frameworks"))
        .arg("-L")
        .arg(ios_support.join("usr/lib"));
    };
    let panel_bridge = cat_dir.path().join("LocalPanelBridge.swift");
    fs::write(
        &panel_bridge,
        "import ExactAppModules\n@MainActor public func LocalPanelProvider() -> ExactModule.Type { exactModule }\n",
    )
    .unwrap();
    for (mod_name, srcs, obj_name) in [
        (
            "ExactAppModules",
            vec![runtime.as_path()],
            "ExactAppModules.o",
        ),
        (
            "LocalPanel",
            vec![
                pkg.join("ios/PanelBox.swift").as_path(),
                panel_bridge.as_path(),
            ],
            "LocalPanel.o",
        ),
    ] {
        let mut cmd = std::process::Command::new("xcrun");
        base_flags(&mut cmd);
        let st = cmd
            .args([
                "-whole-module-optimization",
                "-module-name",
                mod_name,
                "-emit-module",
                "-emit-object",
            ])
            .arg("-emit-module-path")
            .arg(cat_dir.path().join(format!("{mod_name}.swiftmodule")))
            .arg("-o")
            .arg(cat_dir.path().join(obj_name))
            .args(srcs)
            .output()
            .expect("build catalyst module");
        assert!(
            st.status.success(),
            "build {mod_name} failed:\n{}",
            String::from_utf8_lossy(&st.stderr)
        );
    }
    let run_main = cat_dir.path().join("LookupMain.swift");
    fs::write(
        &run_main,
        r#"import Foundation
@main struct LookupMain {
  @MainActor static func main() {
    guard exactAppHatch("marker") == LegacyHatchModule.self else { exit(1) }
    guard exactAppHatch("undeclared") == nil else { exit(2) }
    exit(0)
  }
}
"#,
    )
    .unwrap();
    let bin = cat_dir.path().join("lookup_probe");
    let mut link = std::process::Command::new("xcrun");
    base_flags(&mut link);
    let compile_run = link
        .arg(&hatch_proto)
        .arg(&legacy_hatch)
        .arg(&app_modules)
        .arg(&run_main)
        .arg(cat_dir.path().join("ExactAppModules.o"))
        .arg(cat_dir.path().join("LocalPanel.o"))
        .arg("-o")
        .arg(&bin)
        .output()
        .expect("compile generated exactAppHatch runtime probe");
    assert!(
        compile_run.status.success(),
        "compile generated exactAppHatch runtime probe failed:\n{}",
        String::from_utf8_lossy(&compile_run.stderr)
    );
    let exec = std::process::Command::new(&bin)
        .output()
        .expect("run generated exactAppHatch runtime probe");
    assert!(
        exec.status.success(),
        "generated exactAppHatch lookup failed: {:?}",
        exec.status
    );
}
