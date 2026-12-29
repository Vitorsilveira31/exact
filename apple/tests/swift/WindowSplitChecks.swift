import UIKit

/// Simulator acceptance probe for iPadOS multi-window (`WindowHost`) and Tier-1 adaptive
/// split (`SplitHost`) qualification (`LLP 1212.003` D2). Placed under `apple/tests/swift/`
/// and linked only via `Links.swift` (`--window-split-suite`) so production bundles pay 0 B.
@MainActor
final class WindowSplitChecks {
  private weak var view: SessionView?

  init(_ view: SessionView) {
    self.view = view
  }

  static func checkActivities(_ first: UIWindowScene?, _ second: UIWindowScene?) -> Bool {
    let a = WindowHost()
    let b = WindowHost()
    let reader = UIViewController()
    let other = UIViewController()
    a.webpageOrigin = URL(string: "https://example.org")
    b.webpageOrigin = a.webpageOrigin
    let savedFirst = first?.activationConditions
    let savedSecond = second?.activationConditions
    defer {
      if let savedFirst { first?.activationConditions = savedFirst }
      if let savedSecond { second?.activationConditions = savedSecond }
      a.withdraw()
      b.withdraw()
    }
    a.publish("/articles/1", target: "one", on: reader, scene: first)
    b.publish("/articles/2", target: "two", on: other, scene: second)
    guard let original = reader.userActivity, let independent = other.userActivity,
      original.webpageURL?.path == "/articles/1", independent.webpageURL?.path == "/articles/2"
    else { return false }
    a.publish("/draft/1", target: "draft", eligible: false, on: reader, scene: first)
    guard reader.userActivity == nil, a.committedTargetId == "draft",
      first?.activationConditions.prefersToActivateForTargetContentIdentifierPredicate.evaluate(
        with: "draft") != false,
      other.userActivity === independent
    else { return false }
    a.publish("/articles/1", target: "one", on: reader, scene: first)
    guard reader.userActivity?.isEligibleForHandoff == true else { return false }
    a.publish("exact:///private", target: "private", on: reader, scene: first)
    guard reader.userActivity == nil, a.committedTargetId == "private" else { return false }
    a.publish("/articles/1", target: "one", on: reader, scene: first)
    guard reader.userActivity != nil, reader.userActivity !== original else { return false }
    a.publish("", target: nil, on: reader, scene: first)
    guard reader.userActivity == nil else { return false }
    a.publish("/articles/1", target: "one", on: reader, scene: first)
    let replacement = NSUserActivity(activityType: "local")
    reader.userActivity = replacement
    a.withdraw()
    return reader.userActivity === replacement && other.userActivity === independent
      && b.committedTargetId == "two"
  }

  func verify() -> [String: Any] {
    guard let view else { return ["ok": false, "reason": "deallocated"] }
    let outlet = view.viewportOutlet ?? 0
    let colCount = view.splitColumnCount(outlet)
    let col0Width = view.navigation[outlet]?.view.frame.width ?? 0
    let secondaryWidths = view.splitColumnNavs().map { $0.view.frame.width }
    let poppable = view.entriesForPop(outlet).allSatisfy { $0.visit < (1 << 63) }
    let first = view.window?.windowScene
    let second = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
      .first { $0 !== first }
    let restoration = view.exportWindowRestorationActivity()
    let scenePredicate =
      view.window?.windowScene?.activationConditions.canActivateForTargetContentIdentifierPredicate
      .predicateFormat ?? ""
    return [
      "ok": Self.checkActivities(first, second) && restoration?.isEligibleForHandoff != true
        && poppable
        && (colCount <= 1 || col0Width < view.bounds.width),
      "columns": colCount,
      "col0Width": col0Width,
      "secondaryWidths": secondaryWidths,
      "excludesPlaceholderSentinels": poppable,
      "exportsRestoration": restoration != nil,
      "rejectsNewPrefix": scenePredicate.contains("exact:new:"),
    ]
  }
}
