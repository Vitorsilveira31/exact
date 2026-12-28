use super::*;

#[test]
#[ignore = "exercises Accessibility.swift and TestIdentifiers.swift on an iOS simulator for reused views/elements and nested inline modals"]
fn reused_accessibility_and_nested_inline_modals() -> Result<()> {
    let dir = root()
        .join("target/accessibility-reuse-modal-probe")
        .join(format!("{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    let bundle = dir.join("AccessProbe.app");
    fs::create_dir_all(&bundle).map_err(|e| e.to_string())?;
    fs::write(dir.join("Scene.h"), exact_scene::ADMISSION_HEADERS[0].0)
        .map_err(|e| e.to_string())?;
    fs::write(dir.join("Scene.swift"), exact_scene::ADMISSION_HEADERS[0].1)
        .map_err(|e| e.to_string())?;
    fs::write(
        dir.join("SceneAccessibility.swift"),
        exact_scene::ACCESSIBILITY_SWIFT,
    )
    .map_err(|e| e.to_string())?;

    let bridge_h = r#"#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "Scene.h"
struct ExactIdentifierCursor;
typedef void (*ExactIdentifierCallback)(void *, uint32_t, uint32_t, const uint8_t *, size_t);
struct ExactIdentifierCursor *exact_session_identifiers(void *session, struct ExactIdentifierCursor *cursor, void *context, ExactIdentifierCallback cb);
"#;
    let stubs_c = r#"#include "AccessProbe.h"
struct ExactIdentifierCursor *exact_session_identifiers(void *session, struct ExactIdentifierCursor *cursor, void *context, ExactIdentifierCallback cb) {
    (void)session; (void)context; (void)cb;
    return cursor;
}
"#;
    let id = "org.exact.accessibility-reuse-modal-probe".to_string();
    let plist = format!(
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>AccessProbe</string>
<key>CFBundleIdentifier</key><string>{id}</string>
<key>CFBundleName</key><string>AccessProbe</string>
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
      <key>UISceneDelegateClassName</key><string>AccessProbe.SceneDelegate</string>
    </dict></array>
  </dict>
</dict>
</dict></plist>"#
    );
    fs::write(bundle.join("Info.plist"), plist).map_err(|e| e.to_string())?;
    fs::write(dir.join("AccessProbe.h"), bridge_h).map_err(|e| e.to_string())?;
    fs::write(dir.join("stubs.c"), stubs_c).map_err(|e| e.to_string())?;

    let probe_swift = r#"import UIKit

func argument(_ name: String) -> String? { nil }

final class Revision {
    var nodes: [ExactSceneNode] = []
    var roles: [ExactSceneAuthored] = []
    var texts: [ExactSceneText] = []
    var removals: [ExactSceneRemoval] = []
}

final class Snapshot {
    var nodesMap: [UInt32: ExactSceneNode] = [:]
    var parents: [UInt32: Int64] = [:]
    var childrenMap: [UInt32: [UInt32]] = [:]
    var rolesMap: [UInt32: SceneRole] = [:]
    var namesMap: [UInt32: String] = [:]
    var textsMap: [UInt32: String] = [:]
    var authoredMap: [UInt32: ExactSceneAuthored] = [:]
    var inertSet: Set<UInt32> = []
    var orderList: [UInt32] = []

    var all: [UInt32] { orderList }
    var order: [UInt32] { orderList }
    var hasModal: Bool { rolesMap.values.contains { $0.access?.modal == true } }
    func node(_ id: UInt32) -> ExactSceneNode? { nodesMap[id] }
    func parent(_ id: UInt32) -> Int64 { parents[id] ?? -1 }
    func children(_ id: UInt32) -> [UInt32] { childrenMap[id] ?? [] }
    func place(_ id: UInt32) -> Int? { orderList.firstIndex(of: id) }
    func role(_ id: UInt32) -> SceneRole { rolesMap[id] ?? .none }
    func name(_ id: UInt32) -> String { namesMap[id] ?? "" }
    func text(_ id: UInt32) -> String { textsMap[id] ?? "" }
    func inert(_ id: UInt32) -> Bool { inertSet.contains(id) }
    func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
        guard table == .authored else { return nil }
        return authoredMap[id] as? T
    }
    func subtree(_ roots: [UInt32]) -> [UInt32] {
        var stack = Array(roots.reversed()), seen = Set<UInt32>(), out: [UInt32] = []
        while let id = stack.popLast() {
            if nodesMap[id] != nil && seen.insert(id).inserted {
                out.append(id)
                stack.append(contentsOf: children(id).reversed())
            }
        }
        return out
    }
    func add(_ id: UInt32, parent: Int64, role: SceneRole, name: String = "", text: String = "",
             state: UInt32 = 0, value: UInt32 = 0, kind: SceneKind = .box, gen: UInt32 = 1) {
        nodesMap[id] = ExactSceneNode(node: id, generation: gen, kind: kind.rawValue, flags: 0,
                                      x: 0, y: Float(id * 20), width: 200, height: 40,
                                      children_offset: 0, children_count: 0)
        parents[id] = parent
        if parent >= 0 { childrenMap[UInt32(parent), default: []].append(id) }
        rolesMap[id] = role
        namesMap[id] = name
        textsMap[id] = text
        if state != 0 || value != 0 || role != .none {
            authoredMap[id] = ExactSceneAuthored(node: id, role: role.rawValue, state: state, value: value)
        }
        orderList.append(id)
    }
}

final class SessionView: UIView {
    var snapshot: Snapshot?
    var views: [UInt32: UIView] = [:]
    var accessObjects: [UInt32: (UInt32, UIAccessibilityElement)] = [:]
    var presentedStates: [UInt32: UInt32] = [:]
    var containerAccess = Set<ObjectIdentifier>()
    var liveRegionCadence: [UInt32: (TimeInterval, String)] = [:]
    var liveRegionHeld: Set<UInt32> = []
    var openModal: UInt32?
    var announcements: [[String: Any]] = []
    var testIdentifiers = TestIdentifiers()
    var activeSeed = ""

    func seeded(_ name: String) -> Bool { activeSeed == name }
    func placement(_ id: UInt32) -> (UIView, CGRect)? {
        snapshot?.node(id).map { (self, $0.frame) }
    }
    func isStructure(_ id: UInt32) -> Bool { false }
    func accessibleContent(_ root: UInt32?) -> [Any] { accessibleTree(root) }
}

nonisolated(unsafe) var suggestions: [NSObject] = []
extension UIAccessibility {
    // Swift prefers this overload to UIKit's where the element is not optional.
    static func post(notification: UIAccessibility.Notification, argument: Any) {
        if notification == .screenChanged { suggestions.append(argument as! NSObject) }
    }
}

/// A window suggests its first marked element that VoiceOver can reach, once (LLP 1172.015 E3).
@MainActor func checkDefaultFocus(_ rootView: UIView) async -> [String] {
    var failures: [String] = []
    func check(_ made: [NSObject], _ message: String) async {
        await withCheckedContinuation { done in DispatchQueue.main.async { done.resume() } }
        if !suggestions.elementsEqual(made, by: ===) { failures.append("\(message): \(suggestions)") }
        suggestions = []
    }
    func scene(_ host: SessionView, _ question: String) -> UILabel {
        let marked = SceneState.defaultFocus
        let s = Snapshot()
        s.add(1, parent: -1, role: .none)
        s.add(2, parent: 1, role: .button, name: "Next", kind: .button)
        s.add(3, parent: 1, role: .none, state: marked | SceneState.hidden)
        s.add(4, parent: 3, role: .text, text: "Hidden", kind: .text)
        s.add(5, parent: 1, role: .none, state: marked)
        s.add(6, parent: 5, role: .text, text: question, kind: .text)
        s.add(7, parent: 1, role: .text, text: "Hint", state: marked, kind: .text)
        host.snapshot = s
        func label(_ text: String) -> UILabel {
            let label = UILabel()
            (label.text, label.isAccessibilityElement) = (text, true)
            return label
        }
        host.views = [2: UIButton(type: .system), 4: label("Hidden"), 6: label(question), 7: label("Hint")]
        return host.views[6] as! UILabel
    }
    let active = NotificationCenter.default.notifications(named: UIScene.didActivateNotification)
    if rootView.window?.windowScene?.activationState != .foregroundActive {
        for await _ in active { break }
    }
    let first = SessionView(), second = SessionView()
    var question = scene(first, "Question 0")
    offerDefaultFocus(first)
    await check([], "a session outside a window")
    rootView.addSubview(first)
    offerDefaultFocus(first)
    await check([question], "the first scene")
    question = scene(first, "Question 1")
    offerDefaultFocus(first)
    await check([], "the next question")
    question = scene(second, "Question 0")
    rootView.addSubview(second)
    offerDefaultFocus(second)
    await check([question], "a second window")
    NotificationCenter.default.post(name: UIScene.didActivateNotification, object: rootView.window?.windowScene)
    await check([], "returning to a window")
    let modal = SessionView()
    _ = scene(modal, "Behind")
    modal.openModal = 9
    rootView.addSubview(modal)
    offerDefaultFocus(modal)
    await check([], "a question behind a modal")
    [first, second, modal].forEach { $0.removeFromSuperview() }
    return failures
}

// UIKit may return accessibilityElements in place of the assigned automation children.
final class ReusedView: UIView {
    var assignedAutomation: [Any]?
    @available(iOS 17.0, *)
    override var automationElements: [Any]? {
        get { super.automationElements }
        set {
            assignedAutomation = newValue
            super.automationElements = newValue
        }
    }
}

func runChecks(_ rootView: UIView) -> [String] {
    var failures: [String] = []
    func check(_ cond: Bool, _ msg: String) { if !cond { failures.append(msg) } }

    func checkAutomation(_ owner: NSObject, _ expected: [NSObject], _ context: String) {
        if #available(iOS 17.0, *) {
            func matches(_ children: [Any]?) -> Bool {
                (children ?? []).elementsEqual(expected) { ($0 as? NSObject) === $1 }
            }
            check(matches(owner.automationElements), "\(context): unexpected automation children")
            if let view = owner as? ReusedView {
                check(matches(view.assignedAutomation), "\(context): unexpected assigned automation children")
            }
        }
    }

    // A text heading keeps the label trait and the heading rotor entry.
    do {
        let host = SessionView(frame: rootView.bounds)
        rootView.addSubview(host)
        let s = Snapshot()
        s.add(1, parent: -1, role: .none)
        s.add(2, parent: 1, role: .heading, name: "Asia", text: "Asia", kind: .text)
        s.add(3, parent: 1, role: .heading, name: "Region")
        host.snapshot = s
        let label = UILabel()
        let expected: UIAccessibilityTraits = [.staticText, .header]
        host.presentAccess(label, 2)
        check(label.accessibilityTraits == expected, "mounted heading lost its text trait")
        _ = host.accessibleTree(nil)
        check(host.accessObjects[2]?.1.accessibilityTraits == expected,
              "viewless heading lost its text trait")
        check(host.accessObjects[3]?.1.accessibilityTraits == .header, "group became static text")
        s.rolesMap[2] = .button
        host.presentAccess(label, 2)
        _ = host.accessibleTree(nil, forAutomation: true)
        check(label.accessibilityTraits == .button && host.accessObjects[2]?.1.accessibilityTraits == .button,
              "button retained heading traits on reuse")
        host.removeFromSuperview()
    }

    // --- Case A: Reused UIView across role transitions ---
    do {
        let host = SessionView(frame: CGRect(x: 0, y: 0, width: 320, height: 600))
        rootView.addSubview(host)
        let s = Snapshot()
        s.add(1, parent: -1, role: .none)
        s.add(2, parent: 1, role: .button, name: "Outside", kind: .button)
        s.add(3, parent: 1, role: .alertdialog, name: "Confirm?")
        s.add(4, parent: 3, role: .text, name: "Detail", text: "Detail", kind: .text)
        host.snapshot = s

        let outside = UIButton(type: .system)
        outside.accessibilityLabel = "Outside"; outside.isAccessibilityElement = true
        let target = ReusedView(frame: CGRect(x: 0, y: 60, width: 200, height: 80))
        target.accessibilityLabel = "Confirm?"
        let child = UILabel(frame: CGRect(x: 0, y: 0, width: 100, height: 30))
        child.accessibilityLabel = "Detail"; child.isAccessibilityElement = true
        host.views = [2: outside, 3: target, 4: child]
        host.testIdentifiers.names[3] = (1, "box-id")

        host.presentAccess(target, 3)
        let modalVO = host.accessibleTree(nil)
        let modalAuto = host.accessibleTree(nil, forAutomation: true)
        check(target.accessibilityViewIsModal, "A1 setup: target should be modal")
        check(target.accessibilityContainerType == .semanticGroup, "A1 setup: semanticGroup")
        check(target.accessibilityElements?.count == 1, "A1 setup: accessibilityElements populated")
        check(modalVO.count == 1 && (modalVO.first as? UIView) === target, "A1 setup: modal isolates tree")
        check(modalAuto.count == 1 && (modalAuto.first as? UIView) === target, "A1 setup: modal isolates automation")
        checkAutomation(target, [child], "A1 setup")

        // A1: alertdialog -> status on same reused UIView.
        s.rolesMap[3] = .status; s.namesMap[3] = "Ready"
        target.accessibilityLabel = "Ready"; target.isAccessibilityElement = true
        host.presentAccess(target, 3)
        check(!target.accessibilityViewIsModal, "A1: alertdialog -> status kept accessibilityViewIsModal")
        check(target.accessibilityContainerType == .none, "A1: alertdialog -> status kept containerType")
        check(target.accessibilityElements == nil, "A1: alertdialog -> status kept accessibilityElements")
        checkAutomation(target, [], "A1: alertdialog -> status")
        let statusVO = host.accessibleTree(nil).compactMap { $0 as? NSObject }
        check(statusVO.contains(where: { $0 === outside }) && statusVO.contains(where: { $0 === target }),
              "A1: alertdialog -> status blacked out siblings (\(statusVO.count))")

        // A2: alertdialog -> role="" (.none) with testId on same reused UIView.
        s.rolesMap[3] = .alertdialog; s.namesMap[3] = "Again?"
        target.accessibilityLabel = "Again?"; host.presentAccess(target, 3)
        _ = host.accessibleTree(nil); _ = host.accessibleTree(nil, forAutomation: true)
        checkAutomation(target, [child], "A2 setup")
        s.rolesMap[3] = SceneRole.none; s.namesMap[3] = ""
        target.accessibilityLabel = ""; target.isAccessibilityElement = false
        host.presentAccess(target, 3)
        check(!target.accessibilityViewIsModal, "A2: alertdialog -> none kept accessibilityViewIsModal")
        check(target.accessibilityContainerType == .none, "A2: alertdialog -> none kept containerType")
        check(target.accessibilityElements == nil, "A2: alertdialog -> none kept accessibilityElements")
        checkAutomation(target, [], "A2: alertdialog -> none")
        let noneAuto = host.accessibleTree(nil, forAutomation: true).compactMap { $0 as? NSObject }
        check(noneAuto.contains(where: { $0 === outside }) && noneAuto.contains(where: { $0 === child }),
              "A2: alertdialog -> none blacked out automation tree")

        // A3: named group -> unnamed group, and region -> tabpanel -> none.
        s.rolesMap[3] = .group; s.namesMap[3] = "Options"
        target.accessibilityLabel = "Options"; host.presentAccess(target, 3)
        _ = host.accessibleTree(nil); _ = host.accessibleTree(nil, forAutomation: true)
        check(target.accessibilityContainerType == .semanticGroup, "A3 setup: group container")
        checkAutomation(target, [child], "A3 group setup")
        s.namesMap[3] = ""; target.accessibilityLabel = ""; target.isAccessibilityElement = true
        host.presentAccess(target, 3)
        check(!target.isAccessibilityElement, "A3: unnamed group should not be an accessibility element")
        check(target.accessibilityContainerType == .none, "A3: unnamed group kept containerType")
        check(target.accessibilityElements == nil, "A3: unnamed group kept accessibilityElements")
        checkAutomation(target, [], "A3: unnamed group")

        s.rolesMap[3] = .region; s.namesMap[3] = "Main"
        target.accessibilityLabel = "Main"; host.presentAccess(target, 3)
        _ = host.accessibleTree(nil); _ = host.accessibleTree(nil, forAutomation: true)
        check(target.accessibilityContainerType == .landmark, "A3 setup: region landmark")
        checkAutomation(target, [child], "A3 region setup")
        s.rolesMap[3] = .tabpanel; s.namesMap[3] = ""
        target.accessibilityLabel = ""; host.presentAccess(target, 3)
        check(target.accessibilityContainerType == .none, "A3: region -> tabpanel kept landmark")
        check(target.accessibilityElements == nil, "A3: region -> tabpanel kept accessibilityElements")
        checkAutomation(target, [], "A3: region -> tabpanel")
        host.removeFromSuperview()
    }

    // --- Case B: Reused viewless UIAccessibilityElement ---
    do {
        let host = SessionView(frame: CGRect(x: 0, y: 0, width: 320, height: 600))
        rootView.addSubview(host)
        let s = Snapshot()
        s.add(1, parent: -1, role: .none)
        s.add(2, parent: 1, role: .button, name: "Sibling", kind: .button)
        s.add(5, parent: 1, role: .progressbar, name: "Upload", state: SceneState.valued, value: 500_000)
        s.add(6, parent: 5, role: .text, name: "Body", text: "Body", kind: .text)
        host.snapshot = s

        let sibling = UIButton(type: .system)
        sibling.accessibilityLabel = "Sibling"; sibling.isAccessibilityElement = true
        let body = UILabel(); body.accessibilityLabel = "Body"; body.isAccessibilityElement = true
        host.views = [2: sibling, 6: body]

        _ = host.accessibleTree(nil)
        guard let elem = host.accessObjects[5]?.1 else {
            check(false, "B setup: missing viewless progressbar element")
            return failures
        }
        check(elem.accessibilityValue?.contains("50") == true,
              "B1 setup: expected 50% value, got \(String(describing: elem.accessibilityValue))")

        // B1: progressbar valued -> indeterminate clears accessibilityValue.
        s.authoredMap[5] = ExactSceneAuthored(node: 5, role: SceneRole.progressbar.rawValue, state: 0, value: 0)
        _ = host.accessibleTree(nil)
        check(host.accessObjects[5]?.1 === elem, "B1: element was not reused")
        check(elem.accessibilityValue == nil,
              "B1: indeterminate progressbar retained value \(String(describing: elem.accessibilityValue))")

        // B2: valued progressbar -> alertdialog clears value and sets modal/container/children.
        s.authoredMap[5] = ExactSceneAuthored(node: 5, role: SceneRole.progressbar.rawValue, state: SceneState.valued, value: 500_000)
        _ = host.accessibleTree(nil)
        s.rolesMap[5] = .alertdialog; s.namesMap[5] = "Confirm?"
        s.authoredMap[5] = ExactSceneAuthored(node: 5, role: SceneRole.alertdialog.rawValue, state: 0, value: 0)
        _ = host.accessibleTree(nil); _ = host.accessibleTree(nil, forAutomation: true)
        check(host.accessObjects[5]?.1 === elem, "B2: element was not reused")
        check(elem.accessibilityValue == nil, "B2: progressbar -> alertdialog retained accessibilityValue")
        check(elem.accessibilityViewIsModal && elem.accessibilityContainerType == .semanticGroup,
              "B2 setup: alertdialog modal/container missing")
        checkAutomation(elem, [body], "B2 setup")

        // B3: alertdialog -> status clears modal, containerType, accessibilityElements, automationElements.
        s.rolesMap[5] = .status; s.namesMap[5] = "Saved"
        s.authoredMap[5] = ExactSceneAuthored(node: 5, role: SceneRole.status.rawValue, state: 0, value: 0)
        let afterStatus = host.accessibleTree(nil).compactMap { $0 as? NSObject }
        check(host.accessObjects[5]?.1 === elem, "B3: element was not reused")
        check(!elem.accessibilityViewIsModal, "B3: alertdialog -> status kept accessibilityViewIsModal")
        check(elem.accessibilityContainerType == .none, "B3: alertdialog -> status kept containerType")
        check(elem.accessibilityElements == nil, "B3: alertdialog -> status kept accessibilityElements")
        checkAutomation(elem, [], "B3: alertdialog -> status")
        check(afterStatus.contains(where: { $0 === sibling }) && afterStatus.contains(where: { $0 === elem }),
              "B3: viewless alertdialog -> status blacked out siblings")

        // B4: alertdialog / progressbar -> identifiedContainer (role=.none + testId) clears all stale fields.
        s.rolesMap[5] = .progressbar; s.namesMap[5] = "Upload"
        s.authoredMap[5] = ExactSceneAuthored(node: 5, role: SceneRole.progressbar.rawValue, state: SceneState.valued, value: 750_000)
        _ = host.accessibleTree(nil)
        s.rolesMap[5] = .alertdialog; s.namesMap[5] = "Confirm?"
        s.authoredMap[5] = ExactSceneAuthored(node: 5, role: SceneRole.alertdialog.rawValue, state: 0, value: 0)
        _ = host.accessibleTree(nil); _ = host.accessibleTree(nil, forAutomation: true)
        checkAutomation(elem, [body], "B4 setup")
        s.rolesMap[5] = SceneRole.none; s.namesMap[5] = ""; s.authoredMap[5] = nil
        host.testIdentifiers.names[5] = (2, "viewless-id")
        if #available(iOS 17.0, *) {
            let afterId = host.accessibleTree(nil, forAutomation: true).compactMap { $0 as? NSObject }
            check(host.accessObjects[5]?.1 === elem, "B4: element was not reused")
            check(!elem.accessibilityViewIsModal, "B4: identifiedContainer kept accessibilityViewIsModal")
            check(elem.accessibilityContainerType == .none, "B4: identifiedContainer kept containerType")
            check(elem.accessibilityElements == nil, "B4: identifiedContainer kept accessibilityElements")
            checkAutomation(elem, [], "B4: identifiedContainer")
            check(elem.accessibilityValue == nil, "B4: identifiedContainer kept accessibilityValue")
            check(elem.accessibilityTraits.isEmpty, "B4: identifiedContainer kept traits")
            check(afterId.contains(where: { $0 === sibling }) && afterId.contains(where: { $0 === elem }),
                  "B4: identifiedContainer blacked out automation siblings")
        }
        host.removeFromSuperview()
    }

    // --- Case C1: Nested inline alertdialog inside named containers ---
    for containerRole in [SceneRole.region, .group, .radiogroup, .tablist] {
        for dialogHasView in [false, true] {
            for containerHasView in [false, true] {
                let tag = "C1(\(containerRole), dlgView=\(dialogHasView), ctrView=\(containerHasView))"
                let host = SessionView(frame: CGRect(x: 0, y: 0, width: 320, height: 600))
                rootView.addSubview(host)
                let s = Snapshot()
                s.add(1, parent: -1, role: .none)
                s.add(2, parent: 1, role: .button, name: "Header", kind: .button)
                s.add(3, parent: 1, role: containerRole, name: "Section")
                s.add(4, parent: 3, role: .button, name: "Inside Before", kind: .button)
                s.add(5, parent: 3, role: .alertdialog, name: "Delete item?")
                s.add(6, parent: 5, role: .text, name: "Cannot undo", text: "Cannot undo", kind: .text)
                s.add(7, parent: 5, role: .button, name: "Cancel", kind: .button)
                s.add(8, parent: 3, role: .button, name: "Inside After", kind: .button)
                s.add(9, parent: 1, role: .button, name: "Footer", kind: .button)
                host.snapshot = s

                let header = UIButton(type: .system); header.accessibilityLabel = "Header"; header.isAccessibilityElement = true
                let insideBefore = UIButton(type: .system); insideBefore.accessibilityLabel = "Inside Before"; insideBefore.isAccessibilityElement = true
                let msg = UILabel(); msg.accessibilityLabel = "Cannot undo"; msg.isAccessibilityElement = true
                let cancel = UIButton(type: .system); cancel.accessibilityLabel = "Cancel"; cancel.isAccessibilityElement = true
                let insideAfter = UIButton(type: .system); insideAfter.accessibilityLabel = "Inside After"; insideAfter.isAccessibilityElement = true
                let footer = UIButton(type: .system); footer.accessibilityLabel = "Footer"; footer.isAccessibilityElement = true
                host.views = [2: header, 4: insideBefore, 6: msg, 7: cancel, 8: insideAfter, 9: footer]
                if containerHasView {
                    _ = host.accessibleTree(nil)
                    _ = host.accessibleTree(nil, forAutomation: true)
                    guard let old = host.accessObjects[3]?.1 else {
                        failures.append("\(tag): missing viewless container")
                        continue
                    }
                    let cv = UIView(); cv.accessibilityLabel = "Section"
                    host.views[3] = cv; host.presentAccess(cv, 3)
                    check(host.accessObjects[3] == nil && !host.containerAccess.contains(ObjectIdentifier(old)),
                          "\(tag): retained viewless container after mounting a view")
                    check(old.accessibilityElements == nil, "\(tag): retired container retained children")
                    checkAutomation(old, [], "\(tag): retired container")
                }
                if dialogHasView {
                    let dv = UIView(); dv.accessibilityLabel = "Delete item?"
                    host.views[5] = dv; host.presentAccess(dv, 5)
                }

                host.announceModal()
                check(host.openModal == 5, "\(tag): openModal expected 5, got \(String(describing: host.openModal))")
                check(host.announcements.count == 1 && (host.announcements.first?["label"] as? String) == "Delete item?",
                      "\(tag): announceModal posted \(host.announcements)")

                let vo = host.accessibleTree(nil)
                let expectedModal: NSObject? = dialogHasView ? host.views[5] : host.accessObjects[5]?.1
                check(vo.count == 1 && (vo.first as? NSObject) === expectedModal,
                      "\(tag): VoiceOver tree exposed \(vo.count) roots instead of only modal")

                let auto = host.accessibleTree(nil, forAutomation: true)
                check(auto.count == 1 && (auto.first as? NSObject) === expectedModal,
                      "\(tag): automation tree exposed \(auto.count) roots instead of only modal")

                let containerObj: NSObject? = containerHasView ? host.views[3] : host.accessObjects[3]?.1
                let containerKids = containerObj?.accessibilityElements ?? []
                check(containerKids.count == 1 && (containerKids.first as? NSObject) === expectedModal,
                      "\(tag): enclosing container kept same-container siblings (\(containerKids.count))")

                // Seeded regression: dialog-behind-reachable still exposes background controls.
                host.activeSeed = "dialog-behind-reachable"
                if let dv = host.views[5] { host.presentAccess(dv, 5) }
                let seededTree = host.accessibleTree(nil)
                check(seededTree.count == 3, "\(tag): dialog-behind-reachable seed expected 3 roots, got \(seededTree.count)")
                host.removeFromSuperview()
            }
        }
    }

    // --- Case C2: Inline alertdialog inside aria-hidden ancestor ---
    do {
        let host = SessionView(frame: CGRect(x: 0, y: 0, width: 320, height: 600))
        rootView.addSubview(host)
        let s = Snapshot()
        s.add(1, parent: -1, role: .none)
        s.add(2, parent: 1, role: .button, name: "Header", kind: .button)
        s.add(3, parent: 1, role: .none, state: SceneState.hidden)
        s.add(4, parent: 3, role: .alertdialog, name: "Hidden modal?")
        s.add(5, parent: 4, role: .button, name: "Close", kind: .button)
        host.snapshot = s

        let header = UIButton(type: .system); header.accessibilityLabel = "Header"; header.isAccessibilityElement = true
        let close = UIButton(type: .system); close.accessibilityLabel = "Close"; close.isAccessibilityElement = true
        host.views = [2: header, 5: close]

        // Step 1: Hidden ancestor suppresses modal isolation and announcement.
        host.announceModal()
        check(host.openModal == nil, "C2 step1: openModal set while ancestor aria-hidden=true")
        check(host.announcements.isEmpty, "C2 step1: posted announcement while ancestor hidden: \(host.announcements)")
        let treeHidden = host.accessibleTree(nil)
        check(treeHidden.count == 1 && (treeHidden.first as? UIView) === header,
              "C2 step1: expected only Header while modal ancestor hidden")

        // Step 2: Revealing ancestor announces modal and isolates tree.
        s.authoredMap[3] = nil
        host.announceModal()
        check(host.openModal == 4, "C2 step2: openModal not updated on reveal")
        check(host.announcements.count == 1 && (host.announcements[0]["label"] as? String) == "Hidden modal?",
              "C2 step2: modal not announced on reveal: \(host.announcements)")
        let treeShown = host.accessibleTree(nil)
        check(treeShown.count == 1 && (treeShown.first as? NSObject)?.accessibilityLabel == "Hidden modal?",
              "C2 step2: modal did not isolate tree on reveal")

        // Step 3: Hiding ancestor again clears openModal and posts dismissal.
        s.authoredMap[3] = ExactSceneAuthored(node: 3, role: SceneRole.none.rawValue, state: SceneState.hidden, value: 0)
        host.announceModal()
        check(host.openModal == nil, "C2 step3: openModal not cleared when ancestor re-hidden")
        check(host.announcements.count == 2 && (host.announcements[1]["label"] as? String) == "",
              "C2 step3: dismissal announcement missing: \(host.announcements)")
        let treeRehidden = host.accessibleTree(nil)
        check(treeRehidden.count == 1 && (treeRehidden.first as? UIView) === header,
              "C2 step3: Header not restored when ancestor re-hidden")
        host.removeFromSuperview()
    }

    // --- Case D: role="switch" pressable, button, and viewless element toggle checked state ---
    do {
        let host = SessionView(frame: CGRect(x: 0, y: 0, width: 320, height: 600))
        rootView.addSubview(host)
        let s = Snapshot()
        s.add(1, parent: -1, role: .none)
        s.add(2, parent: 1, role: .`switch`, name: "Enabled", kind: .button)
        s.add(3, parent: 1, role: .`switch`, name: "Silent", state: SceneState.checked)
        s.add(4, parent: 1, role: .`switch`, name: "Wi-Fi", kind: .pressable)
        host.snapshot = s

        let toggle = UIButton(type: .system)
        toggle.accessibilityLabel = "Enabled"; toggle.isAccessibilityElement = true
        let pressable = UIControl(frame: CGRect(x: 0, y: 80, width: 200, height: 40))
        pressable.accessibilityLabel = "Wi-Fi"; pressable.isAccessibilityElement = true
        host.views = [2: toggle, 4: pressable]

        host.presentAccess(toggle, 2)
        check(toggle.accessibilityTraits.contains(.button), "D1: switch button missing .button trait")
        if #available(iOS 17.0, *) {
            check(toggle.accessibilityTraits.contains(.toggleButton), "D1: switch button missing .toggleButton trait")
        }
        check(!toggle.accessibilityTraits.contains(.selected) && !toggle.isSelected, "D1: unchecked switch selected")

        s.authoredMap[2] = ExactSceneAuthored(node: 2, role: SceneRole.`switch`.rawValue, state: SceneState.checked, value: 0)
        host.presentAccess(toggle, 2)
        check(toggle.accessibilityTraits.contains(.button), "D2: checked switch missing .button trait")
        if #available(iOS 17.0, *) {
            check(toggle.accessibilityTraits.contains(.toggleButton), "D2: checked switch missing .toggleButton trait")
        }
        check(toggle.accessibilityTraits.contains(.selected) && toggle.isSelected, "D2: checked switch not selected")

        s.nodesMap[2]?.flags = SceneFlag.disabled
        host.presentAccess(toggle, 2)
        check(toggle.accessibilityTraits.contains(.notEnabled) && toggle.isSelected, "D3: disabled switch lost traits")

        s.nodesMap[2]?.flags = 0
        s.rolesMap[2] = .button
        s.authoredMap[2] = nil
        host.presentAccess(toggle, 2)
        check(!toggle.isSelected && !toggle.accessibilityTraits.contains(.selected), "D4: switch -> button kept selection")
        if #available(iOS 17.0, *) {
            check(!toggle.accessibilityTraits.contains(.toggleButton), "D4: switch -> button kept .toggleButton")
        }

        host.presentAccess(pressable, 4)
        check(pressable.accessibilityTraits.contains(.button) && !pressable.accessibilityTraits.contains(.selected),
              "D5: unchecked pressable switch traits")
        if #available(iOS 17.0, *) {
            check(pressable.accessibilityTraits.contains(.toggleButton), "D5: pressable switch missing .toggleButton")
        }
        s.authoredMap[4] = ExactSceneAuthored(node: 4, role: SceneRole.`switch`.rawValue, state: SceneState.checked, value: 0)
        host.presentAccess(pressable, 4)
        check(pressable.accessibilityTraits.contains(.button) && pressable.accessibilityTraits.contains(.selected),
              "D6: checked pressable switch traits")

        s.rolesMap[4] = .checkbox
        for checked in [false, true, false] {
            s.authoredMap[4] = ExactSceneAuthored(node: 4, role: SceneRole.checkbox.rawValue,
                state: checked ? SceneState.checked : 0, value: 0)
            host.presentAccess(pressable, 4)
            check(pressable.accessibilityTraits.contains(.selected) == checked, "Checkbox selection went stale")
            if #available(iOS 17.0, *) {
                check(pressable.accessibilityTraits.contains(.toggleButton), "Checkbox missing toggle trait")
            }
        }

        _ = host.accessibleTree(nil)
        if let elem = host.accessObjects[3]?.1 {
            check(elem.accessibilityTraits.contains(.button) && elem.accessibilityTraits.contains(.selected),
                  "D7: viewless checked switch missing .button/.selected")
            if #available(iOS 17.0, *) {
                check(elem.accessibilityTraits.contains(.toggleButton), "D7: viewless switch missing .toggleButton")
            }
        } else {
            check(false, "D7: missing viewless switch element")
        }
        host.removeFromSuperview()
    }

    return failures
}

@main final class AppDelegate: UIResponder, UIApplicationDelegate {
    func application(_ app: UIApplication, configurationForConnecting s: UISceneSession, options: UIScene.ConnectionOptions) -> UISceneConfiguration {
        let cfg = UISceneConfiguration(name: "Exact", sessionRole: s.role)
        cfg.delegateClass = SceneDelegate.self
        return cfg
    }
}
final class SceneDelegate: UIResponder, UIWindowSceneDelegate {
    var window: UIWindow?
    func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions) {
        guard let ws = scene as? UIWindowScene else { return }
        let vc = UIViewController()
        vc.view.backgroundColor = .systemBackground
        let w = UIWindow(windowScene: ws)
        w.rootViewController = vc
        self.window = w
        w.makeKeyAndVisible()
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
            let failures = runChecks(vc.view)
            Task { @MainActor in
                let all = failures + (await checkDefaultFocus(vc.view))
                let docs = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
                let data = try! JSONSerialization.data(withJSONObject: ["failures": all])
                try! data.write(to: docs.appendingPathComponent("result.json"), options: .atomic)
            }
        }
    }
}
"#;
    fs::write(dir.join("ProbeApp.swift"), probe_swift).map_err(|e| e.to_string())?;

    let sdk = exact_apple_tool::sdk_tool(
        "xcrun",
        &strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]),
    )?;
    let triple = "arm64-apple-ios16.0-simulator";
    let stub_obj = dir.join("stubs.o");
    run(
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

    let executable = bundle.join("AccessProbe");
    exact_apple_tool::run_swift(
        &[
            "swiftc".into(),
            "-sdk".into(),
            sdk,
            "-target".into(),
            triple.into(),
            "-swift-version".into(),
            "5".into(),
            "-module-name".into(),
            "AccessProbe".into(),
            "-D".into(),
            "ACCESSIBILITY".into(),
            "-D".into(),
            "LANDMARKS".into(),
            "-D".into(),
            "TEST_IDENTIFIERS".into(),
            "-D".into(),
            "STATUS_ANNOUNCEMENTS".into(),
            "-D".into(),
            "DEVELOPMENT".into(),
            "-import-objc-header".into(),
            dir.join("AccessProbe.h").display().to_string(),
            dir.join("Scene.swift").display().to_string(),
            dir.join("SceneAccessibility.swift").display().to_string(),
            build::seed_patches::stage_file(
                &root().join("apple/accessibility/Accessibility.swift"),
                &dir.join("seeded_swift"),
                build::seed_patches::SeedSelection::All,
            )?
            .display()
            .to_string(),
            root()
                .join("apple/accessibility/TestIdentifiers.swift")
                .display()
                .to_string(),
            root()
                .join("apple/accessibility/DefaultFocus.swift")
                .display()
                .to_string(),
            dir.join("ProbeApp.swift").display().to_string(),
            stub_obj.display().to_string(),
            "-o".into(),
            executable.display().to_string(),
        ],
        &dir,
    )?;
    run(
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
    let mut device = Simulator::named(&format!("access-probe-{}", std::process::id()))?;
    let outcome = (|| -> Result<()> {
        device.install(&product)?;
        let _ = fs::remove_file(device.documents(&product)?.join("result.json"));
        let pid = device.start(&product, &[])?;
        let record = device.tree(&product, "result.json", pid);
        device.stop(pid)?;
        let record = record?;
        let failures = record["failures"].as_array().ok_or("missing failures")?;
        assert!(
            failures.is_empty(),
            "accessibility reuse/modal probe failed: {failures:#?}"
        );
        Ok(())
    })();
    let deleted = device.delete();
    let _ = fs::remove_dir_all(&dir);
    outcome?;
    deleted
}
