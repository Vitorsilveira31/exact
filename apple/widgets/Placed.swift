// The app's half of `placedWidgets(kind=…)` (LLP 1126.000 D15).
import AppIntents
import ObjectiveC
import UIKit
import WidgetKit

@available(iOS 17.0, *)
protocol WidgetChoices: WidgetConfigurationIntent {
  var choices: [(String, String?)] { get }
}

/// A person places, edits and removes widgets on the Home Screen, so the app reads them when it
/// starts and each time that it comes to the front.
@available(iOS 17.0, *)
@MainActor private final class PlacedWidgets: NSObject {
  static let key = unsafeBitCast(PlacedWidgets.self, to: UnsafeRawPointer.self)
  weak var view: SessionView?
  private var accepted: [String: Set<[Data?]>] = [:]
  private var generation = 0

  @objc func read() {
    generation += 1
    let request = generation
    WidgetCenter.shared.getCurrentConfigurations { [weak self] result in
      guard case .success(let widgets) = result else { return }
      let at = (Date.now.timeIntervalSince1970 * 1000).rounded()
      let answers = placedKinds().map { kind, choices in
        // Widget values and row ids compare by UTF-8, even for canonically equivalent text.
        var seen = Set<[Data?]>()
        var placements: [[String: String?]] = []
        for widget in widgets where widget.kind == kind {
          guard let chosen = choices(widget) else { continue }
          let fields = chosen + [("family", widget.family.description)]
          let key = fields.map { $0.1.map { Data($0.utf8) } }
          if seen.insert(key).inserted {
            placements.append(Dictionary(uniqueKeysWithValues: fields))
          }
        }
        let answer = PlacedAnswer(readAt: at, placements: placements)
        return (kind, seen, (try? JSONEncoder().encode(answer)) ?? Data())
      }
      Task { @MainActor in
        guard let self, request == self.generation else { return }
        self.take(answers)
      }
    }
  }

  private func take(_ answers: [(String, Set<[Data?]>, Data)]) {
    for (kind, seen, json) in answers where accepted[kind] != seen {
      guard let view, let session = view.session else { return }
      let (name, bytes) = (Array(kind.utf8), Array(json))
      let status = exact_session_placed_widgets(session, name, name.count, bytes, bytes.count)
      if status < 0 {
        view.refuse(view.sessionError())
        return
      }
      accepted[kind] = seen
      if status > 0 {
        view.take()
      }
    }
  }
}

private struct PlacedAnswer: Encodable {
  let readAt: Double
  let placements: [[String: String?]]
}

@MainActor func followPlacedWidgets(_ view: SessionView) {
  guard #available(iOS 17.0, *) else { return }
  let placed = PlacedWidgets()
  placed.view = view
  objc_setAssociatedObject(view, PlacedWidgets.key, placed, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  NotificationCenter.default.addObserver(
    placed, selector: #selector(PlacedWidgets.read),
    name: UIApplication.didBecomeActiveNotification, object: nil)
  placed.read()
}
