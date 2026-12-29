import ExactAppModules
import ExactModules
import UIKit

final class ExactAppIconModule: ExactModule {
  private var changing = false
  private let names =
    Bundle.main.object(forInfoDictionaryKey: "ExactAlternateIcons") as? [String] ?? []

  private func current() -> AppIcon {
    let app = UIApplication.shared
    let icon = app.alternateIconName
    return AppIcon(
      available: app.supportsAlternateIcons && (!names.isEmpty || icon != nil),
      icon: icon, icons: names)
  }

  func appIcon(context _: CallContext, args _: ExactAppIcon_AppIconArgs) async throws -> AppIcon {
    current()
  }

  func setAppIcon(context _: CallContext, args: ExactAppIcon_SetAppIconArgs) async throws
    -> AppIcon
  {
    guard !changing else { throw ModuleCallError.busy(resource: "app-icon") }
    if let name = args.icon, !names.contains(name) {
      throw ModuleCallError.invalidArgument(
        field: "icon", detail: "app.json has no alternate icon named \(name)")
    }
    let before = current()
    guard before.available else {
      throw ModuleCallError.declaredRefusal(reason: "Alternate icons are unavailable.")
    }
    guard args.icon != before.icon else { return before }
    changing = true
    defer { changing = false }
    try await UIApplication.shared.setAlternateIconName(args.icon)
    return current()
  }
}
