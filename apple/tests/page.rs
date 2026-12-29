//! LLP 1212.003 D3: a UIKit session follows the scene of its own window from before it
//! opens. A macOS `swiftc` runs the observer against stand-ins for the UIKit types it reads.
#![cfg(target_os = "macos")]

mod screen;
use screen::compile_and_run;

const OBSERVER: &str = include_str!("../page/PageVisibility.swift");

const UIKIT: &str = r#"
@MainActor final class UIScene: NSObject {
  nonisolated static let willEnterForegroundNotification = Notification.Name("willEnterForeground")
  nonisolated static let didActivateNotification = Notification.Name("didActivate")
  nonisolated static let willDeactivateNotification = Notification.Name("willDeactivate")
  nonisolated static let didEnterBackgroundNotification = Notification.Name("didEnterBackground")
  enum State { case foregroundActive, foregroundInactive, background, unattached }
  var activationState = State.unattached
}
@MainActor final class Window { var windowScene: UIScene? = UIScene() }
@MainActor final class View { var window: Window? = Window() }
@MainActor class UIViewController { let view: View! = View() }
@MainActor final class SessionView: NSObject {
  var session: Int? = 1
  var pages: [String] = []
  var answer: Int32 = 1
  var takes = 0
  var refusals: [String] = []
  func take() { takes += 1 }
  func sessionError() -> String { "refused" }
  func refuse(_ error: String) { refusals.append(error) }
}
@MainActor var current: SessionView!
@MainActor func setSessionPage(_ session: Int, _ focused: Bool, _ hidden: Bool) -> Int32 {
  current.pages.append((hidden ? "hidden" : "visible") + (focused ? " focused" : ""))
  return current.answer
}

@main struct Check {
  @MainActor static func main() {
    func check<T: Equatable>(_ got: T, _ wanted: T, line: UInt = #line) {
      guard got != wanted else { return }
      print("line \(line): got \(got), wanted \(wanted)")
      exit(1)
    }
    for (state, page) in [
      (UIScene.State.unattached, "visible"), (.foregroundInactive, "visible"),
      (.foregroundActive, "visible focused"), (.background, "hidden"),
    ] {
      let screen = UIViewController()
      screen.view.window!.windowScene!.activationState = state
      current = SessionView()
      followPage(screen, current)
      check(current.pages, [page])
    }

    let screen = UIViewController()
    let scene = screen.view.window!.windowScene!
    current = SessionView()
    followPage(screen, current)
    let send = { NotificationCenter.default.post(name: $0, object: $1) }
    // UIKit still reports the background state as the scene returns.
    scene.activationState = .background
    send(UIScene.willEnterForegroundNotification, scene)
    send(UIScene.didActivateNotification, scene)
    send(UIScene.willDeactivateNotification, scene)
    send(UIScene.didEnterBackgroundNotification, scene)
    check(current.pages, ["visible", "visible", "visible focused", "visible", "hidden"])
    check(current.takes, 5)
    send(UIScene.didActivateNotification, UIScene())
    check(current.pages.count, 5)

    current.answer = 0
    send(UIScene.didActivateNotification, scene)
    check(current.takes, 5)
    current.answer = -1
    send(UIScene.didActivateNotification, scene)
    check(current.refusals, ["refused"])
    current.session = nil
    send(UIScene.didActivateNotification, scene)
    check(current.pages.count, 7)
  }
}
"#;

fn run(tag: &str, observer: &str) -> std::process::Output {
    let source = observer.replacen("import UIKit", "import Foundation", 1);
    let source = format!("{source}\n{UIKIT}");
    compile_and_run(tag, &[("Page.swift", &source)], &["-parse-as-library"])
}

#[test]
fn a_session_follows_its_own_scene() {
    let output = run("page", OBSERVER);
    let log = String::from_utf8_lossy(&output.stdout);
    assert!(output.status.success(), "{log}");
}

#[test]
fn seeded_observers_are_refused() {
    for (index, (found, seeded)) in [
        ("hidden: state == .background", "hidden: false"),
        ("name: name, object: scene", "name: name, object: nil"),
        (
            "change.name == UIScene.didEnterBackgroundNotification",
            "(change.object as? UIScene)?.activationState == .background",
        ),
        ("case 1: take()", "case 1: break"),
    ]
    .into_iter()
    .enumerate()
    {
        assert_eq!(OBSERVER.matches(found).count(), 1, "{found}");
        let output = run(&format!("page-{index}"), &OBSERVER.replace(found, seeded));
        assert!(!output.status.success(), "{seeded}");
    }
}

#[test]
fn restart_decodes_one_route_and_waits_for_the_last_cache_write() {
    let transport = include_str!("../transport/TransportHost.swift");
    let prepare = &transport[transport
        .find("@MainActor func prepareAppTransport")
        .unwrap()
        ..transport.find("func installAppTransport").unwrap()];
    let result = compile_and_run(
        "restart",
        &[
            ("Prepare.swift", prepare),
            ("Route.swift", include_str!("../restart/Route.swift")),
            (
                "WorkerRestart.swift",
                include_str!("../../host/macos/swift/WorkerRestart.swift"),
            ),
            ("Check.swift", include_str!("screen/Restart.swift")),
        ],
        &["-D", "DEVELOPMENT"],
    );
    assert!(result.status.success(), "{result:?}");
}
