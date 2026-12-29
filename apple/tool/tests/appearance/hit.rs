use super::super::core_product::Own;
use super::super::{BuildAction, Options};
use super::{included_sources, Linked};
use crate::{build, root, simulator::Simulator, Result};
use std::fs;

#[path = "gesture.rs"]
mod gesture;

mod ui {
    use crate as exact_apple_tool;
    include!("../support/ui.rs");
}

// The probe supplies its own session and snapshot so it can inject individual hit faults.
// Keep the presenters and their Swift conditions from the app that exercises them.
fn hit_inputs() -> Result<Vec<String>> {
    let app = root().join("apple/tool/tests/appearance/hit/app.contract");
    let build = BuildAction::LinkOwn(Own::Core);
    let linked = Linked::of(build, Options::release(true), &app, &included_sources())?;
    let mut args = Vec::new();
    for name in linked.names {
        if let Some(flag) = name.strip_prefix("-D ") {
            // The snapshot double has no accessibility tree, paint boxes or styled runs.
            if !matches!(
                flag,
                "ACCESSIBILITY" | "BOX_PAINT" | "TEXT_STYLES" | "TYPOGRAPHY"
            ) {
                args.extend(["-D".into(), flag.into()]);
            }
            continue;
        }
        let Some((folder, file)) = name
            .strip_prefix("apple/")
            .and_then(|p| p.strip_suffix(".swift"))
            .and_then(|p| p.split_once('/'))
        else {
            continue;
        };
        let path = root().join(&name);
        let presenter = match folder {
            "accessibility" => file.starts_with("Navigation"),
            "scroll" => file.starts_with("Chain"),
            "controls" | "gradient" | "hover" | "selection" | "transform" | "glass" => true,
            "swift" => {
                matches!(file, "App" | "NoTestIdentifiers")
                    || [
                        "Button",
                        "ScrollTouch",
                        "ScrollButton",
                        "GestureScroll",
                        "Style",
                        "NativeAppearance",
                        "Href",
                    ]
                    .iter()
                    .any(|part| file.starts_with(part))
            }
            _ => false,
        };
        if presenter {
            args.push(path.display().to_string());
        }
    }
    Ok(args)
}

#[test]
#[ignore = "exercises SceneContent hitTest on navigation routes and modal sheets on an iOS simulator"]
fn scene_content_hit_testing_on_routes_and_sheets() -> Result<()> {
    let dir = root()
        .join("target/scene-content-hit-probe")
        .join(format!("{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    let bundle = dir.join("HitProbe.app");
    fs::create_dir_all(&bundle).map_err(|e| e.to_string())?;
    fs::write(dir.join("Scene.h"), exact_scene::ADMISSION_HEADERS[0].0)
        .map_err(|e| e.to_string())?;
    fs::write(dir.join("Scene.swift"), exact_scene::ADMISSION_HEADERS[0].1)
        .map_err(|e| e.to_string())?;

    let bridge_h = r#"#include <stddef.h>
#include <stdint.h>
#include "Scene.h"
const uint8_t *exact_snapshot_side_text(const void *s, uint32_t t, uint64_t k, size_t *n);
"#;
    let stubs_c = r#"#include "HitProbe.h"
const uint8_t *exact_snapshot_side_text(const void *s, uint32_t t, uint64_t k, size_t *n) {
    (void)t;
    if (k == 90 && *(const uint8_t *)s == 1) {
        static const uint8_t links[] = "4:8:https://example.org/peak\n0:3:file:///tmp\n3:9876543210:https://example.org/\n";
        *n = sizeof(links) - 1;
        return links;
    }
    if (k == 90 && *(const uint8_t *)s == 2) {
        static const uint8_t next[] = "4:8:https://example.org/trail\n";
        *n = sizeof(next) - 1;
        return next;
    }
    *n = 0; return (const uint8_t *)"";
}
"#;
    let id = "org.exact.scene-content-hit-probe".to_string();
    let plist = format!(
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>HitProbe</string>
<key>CFBundleIdentifier</key><string>{id}</string>
<key>CFBundleName</key><string>HitProbe</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>CFBundleVersion</key><string>1</string>
<key>MinimumOSVersion</key><string>16.0</string><key>UIDeviceFamily</key><array><integer>1</integer><integer>2</integer></array>
<key>UILaunchScreen</key><dict/>
<key>UIApplicationSceneManifest</key><dict>
  <key>UIApplicationSupportsMultipleScenes</key><false/>
  <key>UISceneConfigurations</key><dict>
    <key>UIWindowSceneSessionRoleApplication</key><array><dict>
      <key>UISceneConfigurationName</key><string>Exact</string>
      <key>UISceneClassName</key><string>UIWindowScene</string>
      <key>UISceneDelegateClassName</key><string>HitProbe.SceneDelegate</string>
    </dict></array>
  </dict>
</dict>
</dict></plist>"#
    );
    fs::write(bundle.join("Info.plist"), plist).map_err(|e| e.to_string())?;
    fs::write(dir.join("HitProbe.h"), bridge_h).map_err(|e| e.to_string())?;
    fs::write(dir.join("stubs.c"), stubs_c).map_err(|e| e.to_string())?;

    let probe_swift = concat!(
        r#"import UIKit

// Gesture input
private func gestureMotionVisual(_: SessionView?, _: UInt64, _: GestureProbe.Sample) -> (CATransform3D, CGFloat)? { nil }
private func followDragTimeline(_: SessionView?, _: UInt64, _: CGPoint) {}

typealias ChainScrollBase = SceneTapScroll
typealias SceneScrollBase = ChainScroll
typealias SceneContentBase = UIView
extension SceneBox { func refreshScopedPaint(after _: UITraitCollection?) {} }
func bindLinkDestination(_: SessionView, _: UIView) {}
@MainActor func routePage(_ page: UIViewController?) -> UIViewController? { page }
@MainActor func makePolicyPan(_ policy: UInt32, in host: SessionView, node: UInt32) -> ScrollPolicyPan {
    if policy & 4 != 0 {
        return LayoutPan { [weak host] sample in
            switch sample {
            case .move(let point): host?.moves.append(point.x)
            case .release: host?.panEnds.append("release")
            case .cancel: host?.panEnds.append("cancel")
            }
        }
    }
    return ScrollPolicyPan(target: nil, action: nil)
}
@MainActor func outerShadowLayers(_ view: SessionView, _ id: UInt32) -> [CALayer] {
    if view.fault == "omit-fade-shadow" { return [] }
    return view.shadows[id] ?? []
}
@MainActor func syncBoxShadowTransformHook(_ view: SessionView, _ id: UInt32, _ matrix: CATransform3D) {
    if matrix.m43 != 0 && view.fault == "omit-translation-shadow" { return }
    for shadow in view.shadows[id] ?? [] { shadow.transform = matrix }
}
final class TranslationLayer: CALayer {
    var readsSinceWrite = 0
    override var transform: CATransform3D {
        get {
            readsSinceWrite += 1
            return super.transform
        }
        set {
            super.transform = newValue
            readsSinceWrite = 0
        }
    }
}
final class TranslationBox: UIView {
    override class var layerClass: AnyClass { TranslationLayer.self }
}
func reapplyMotionTransformsHook(_: SessionView, _: SceneRevision) {}
func presentsTransforms(_: SessionView) -> Bool { true }

func nativeSearchField(_ view: UIView?) -> Bool { false }
@MainActor
func floatingSearchEditor(_ controller: UINavigationController) -> UIView? {
    controller.viewIfLoaded?.subviews.last?.subviews.first as? UISearchTextField
}
func hasGestureBridge(_ view: UIView) -> Bool { false }
func applyTextAreaGate(_: SessionView, _: UIView, enabled: Bool, node: ExactSceneNode) {}

@MainActor func isSceneScrollSurface(_ view: UIView) -> Bool {
    guard let scroll = view as? SceneScroll else { return false }
    return scroll.host?.fault != "scroll-surface-occludes"
}
@MainActor func hasMenuInteraction(_ view: UIView) -> Bool {
    view.interactions.contains { $0 is UIContextMenuInteraction || $0 is UIEditMenuInteraction }
}
final class MenuDelegate: NSObject, UIContextMenuInteractionDelegate {
    func contextMenuInteraction(
        _ interaction: UIContextMenuInteraction, configurationForMenuAtLocation location: CGPoint
    ) -> UIContextMenuConfiguration? { nil }
}

func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
    var count = 0
    return String(decoding: UnsafeBufferPointer(start: read(&count), count: count), as: UTF8.self)
}
struct NativeTarget { var target: ExactSceneTarget }

final class HoverEvent: UIEvent {
    override var type: UIEvent.EventType { .hover }
}

final class Snapshot {
    var mounts: [UInt32: ExactSceneEntry] = [:]
    var entryReads = 0
    var entries: [ExactSceneEntry] {
        entryReads += 1
        return Array(mounts.values)
    }
    let raw = UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1)
    deinit { raw.deallocate() }
    var nodesMap: [UInt32: ExactSceneNode] = [:]
    var parents: [UInt32: Int64] = [:]
    var childrenMap: [UInt32: [UInt32]] = [:]
    var effects: [UInt32: ExactSceneEffect] = [:]
    var orderList: [UInt32] = []
    var gradient: ExactSceneLinearGradient?
    var material: ExactSceneMaterial?
    var transform: ExactSceneTransform?
    var paint: ExactScenePaint?
    func tier(_ node: ExactSceneNode) -> SceneTier { .view }

    var all: [UInt32] { orderList }
    var order: [UInt32] { orderList }
    func node(_ id: UInt32) -> ExactSceneNode? { nodesMap[id] }
    func parent<T: BinaryInteger>(_ id: T) -> Int64 { parents[UInt32(id)] ?? -1 }
    func children(_ id: UInt32) -> [UInt32] { childrenMap[id] ?? [] }
    func role(_ id: UInt32) -> SceneRole { .none }
    func name(_ id: UInt32) -> String { "" }
    var link: UInt32?
    var styledPress = false
    var reader: ExactSceneText?
    var readerText = "One mountain"
    func text(_ id: UInt32) -> String { id == reader?.node ? readerText : "" }
    func font(_ id: UInt32) -> Float? { nil }
    func inert(_ id: UInt32) -> Bool { false }
    func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool {
        nodesMap[id]?.generation == generation && !inert(id)
    }
    func subtree(_ roots: [UInt32]) -> [UInt32] { roots }
    func nativeTarget(_ id: UInt32) -> NativeTarget? {
        nodesMap[id].map { NativeTarget(target: ExactSceneTarget(revision: 1, node: id, generation: $0.generation)) }
    }
    func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
        if table == .href, id == link { return ExactSceneHref() as? T }
        if table == .pressfeedback, styledPress { return ExactScenePressFeedback() as? T }
        if table == .text, id == reader?.node { return reader as? T }
        if table == .lineargradient, id == gradient?.node { return gradient as? T }
        if table == .effect { return effects[id] as? T }
        if table == .material, id == material?.node { return material as? T }
        if table == .transform, id == transform?.node { return transform as? T }
        if table == .paint, id == paint?.node { return paint as? T }
        return nil
    }
    func add(_ id: UInt32, parent: Int64, kind: SceneKind, flags: UInt32, frame: CGRect,
             opacity: Float? = nil, interactive: UInt32 = 1) {
        nodesMap[id] = ExactSceneNode(node: id, generation: 1, kind: kind.rawValue, flags: flags,
                                      x: Float(frame.minX), y: Float(frame.minY),
                                      width: Float(frame.width), height: Float(frame.height),
                                      children_offset: 0, children_count: 0)
        parents[id] = parent
        if parent >= 0 { childrenMap[UInt32(parent), default: []].append(id) }
        if let opacity {
            effects[id] = ExactSceneEffect(node: id, opacity: opacity, interactive: interactive, disabled_styled: 0)
        }
        orderList.append(id)
    }
}

final class ProbeSheets {
    func group(of nav: UINavigationController) -> UInt32? { nil }
    let dismissalOwners: [UInt32: (UInt64, UInt32, UInt32)] = [:]
    var navigation: [UInt32: UINavigationController] = [:]
}

final class DialogStub {
    func coversAccessibility(of controller: UIViewController?) -> Bool { false }
    func hostController() -> UIViewController? { nil }
}

typealias LaunchAppDelegate = UIResponder
typealias WindowScreen = UIViewController
func prepareAppTransport(_ screen: ScreenController) {}
func installAppTransport(_ screen: ScreenController, _ view: SessionView) {}
func observeLaunchForeground(_ screen: ScreenController) {}

typealias PlatformLabel = UILabel
"#,
        include_str!("HitSession.swift")
    );
    let inputs = hit_inputs()?;
    let probe_swift = probe_swift.replace("// Gesture input", &gesture::swift());
    fs::write(dir.join("Probe.swift"), probe_swift).map_err(|e| e.to_string())?;

    let sdk = crate::sdk_tool(
        "xcrun",
        &crate::strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]),
    )?;
    let triple = "arm64-apple-ios16.0-simulator";
    let stub_obj = dir.join("stubs.o");
    crate::run(
        "xcrun",
        &[
            "clang".into(),
            "-isysroot".into(),
            sdk.clone(),
            "-target".into(),
            triple.into(),
            "-c".into(),
            dir.join("stubs.c").display().to_string(),
            "-I".into(),
            dir.display().to_string(),
            "-o".into(),
            stub_obj.display().to_string(),
        ],
    )?;

    let source = |path: &str| root().join("apple").join(path).display().to_string();
    let executable = bundle.join("HitProbe");
    let mut args = vec![
        "swiftc".into(),
        "-parse-as-library".into(),
        "-sdk".into(),
        sdk,
        "-target".into(),
        triple.into(),
        "-swift-version".into(),
        "5".into(),
        "-module-name".into(),
        "HitProbe".into(),
    ];
    args.extend(inputs);
    args.extend([
        "-import-objc-header".into(),
        dir.join("HitProbe.h").display().to_string(),
        dir.join("Scene.swift").display().to_string(),
        source("tool/tests/appearance/Gradient.swift"),
        source("transform/MotionTransaction.swift"),
        source("motion/MotionResults.swift"),
        source("motion/GestureResults.swift"),
        source("tool/tests/appearance/TransitionChoices.swift"),
        dir.join("Probe.swift").display().to_string(),
        stub_obj.display().to_string(),
        "-o".into(),
        executable.display().to_string(),
    ]);
    crate::run_swift(&args, &dir)?;
    crate::run(
        "/usr/bin/codesign",
        &[
            "--force".into(),
            "--sign".into(),
            "-".into(),
            bundle.display().to_string(),
        ],
    )?;

    let product = build::Product {
        bundle: bundle.clone(),
        executable,
        identifier: id,
        executable_bytes: 0,
        bundle_bytes: 0,
        ledger: Default::default(),
    };
    let mut device = Simulator::named(&format!("hit-probe-{}", std::process::id()))?;
    let outcome = (|| -> Result<()> {
        device.install(&product)?;
        let expected = serde_json::json!({
            "baseline": [],
            "only-top-sheet": ["the inner sheet bypassed the outer sheet"],
            "stale-gradient": ["the gradient reversed or missed the box"],
            "flush-gesture": ["gesture drew before the rest of the frame"],
            "omit-fade-shadow": ["the outer shadows did not follow the highlight opacity", "the outer shadows did not follow the moving box"],
            "omit-translation-shadow": ["translation missed the shadow"],
            "omit-gesture-shadow": ["outer shadow missed the first gesture sample"],
            "scroll-surface-occludes": ["front scroller hides overflowing control behind it"],
            "unconditional-label-gate": ["plain label with edit menu lost touch hit", "plain label with context menu lost touch hit"],
        });
        let cases = expected
            .as_object()
            .unwrap()
            .keys()
            .cloned()
            .collect::<Vec<_>>()
            .join(",");
        let (reports, pid) = device.launch(&product, "result.json", &["--hit-cases", &cases])?;
        device.stop(pid)?;
        assert_eq!(reports, expected);
        eprintln!("SceneContent hit-testing: {reports}");
        ui::run_xctest(
            &device,
            "testVerticalPans",
            include_str!("VerticalPans.swift"),
        )
    })();
    let deleted = device.delete();
    let _ = fs::remove_dir_all(&dir);
    outcome?;
    deleted
}
