// The app's half of a widget's values (LLP 1126.000 D8).
import ObjectiveC
import UIKit
import WidgetKit

func widgetFolder() -> URL? {
  Bundle.main.bundleIdentifier.flatMap {
    FileManager.default.containerURL(
      forSecurityApplicationGroupIdentifier: "group.\($0).widgets")
  }
}

/// Saves the values that `refresh` and `rows` name. The Home Screen is behind the app, so they
/// wait until the app leaves the front. Of several windows, the one with the latest turn saves.
@MainActor private final class WidgetValues: NSObject {
  static let key = unsafeBitCast(WidgetValues.self, to: UnsafeRawPointer.self)
  weak var host: SessionView?

  override init() {
    super.init()
    let center = NotificationCenter.default
    for name in [
      UIApplication.willResignActiveNotification, UIApplication.didEnterBackgroundNotification,
    ] {
      center.addObserver(self, selector: #selector(save), name: name, object: nil)
    }
  }

  @objc func save() {
    guard let session = host?.session, let folder = widgetFolder() else { return }
    for (name, kinds, names) in widgetValues {
      let names = Array(names.utf8)
      var (bytes, count) = (nil as UnsafePointer<UInt8>?, 0)
      let read = exact_session_widget_values(session, names, names.count, &bytes, &count)
      if read < 0 {
        NSLog("%@ keeps its last values: it takes 256 KiB, and 100 dated entries.", name)
      }
      guard read > 0, let bytes else { continue }
      let values = Data(bytes: bytes, count: count)
      let file = folder.appendingPathComponent(name)
      if values == (try? Data(contentsOf: file)) { continue }
      do {
        // The Lock Screen shows a widget while the phone is locked.
        try values.write(
          to: file, options: [.atomic, .completeFileProtectionUntilFirstUserAuthentication])
        for kind in kinds { WidgetCenter.shared.reloadTimelines(ofKind: kind) }
      } catch {
        NSLog("%@ was not saved: %@", name, String(describing: error))
      }
    }
  }
}

/// Runs after each turn. A turn behind the Home Screen saves at once.
@MainActor func saveWidgetValues(_ host: SessionView) {
  let app = UIApplication.shared
  let held = objc_getAssociatedObject(app, WidgetValues.key) as? WidgetValues
  let values = held ?? WidgetValues()
  values.host = host
  if held == nil {
    objc_setAssociatedObject(app, WidgetValues.key, values, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  if app.applicationState == .background { values.save() }
}
