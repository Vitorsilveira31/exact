@MainActor class ExactModule {}
struct CallContext {}
struct ExactAppIcon_AppIconArgs {}
struct ExactAppIcon_SetAppIconArgs { let icon: String? }
struct AppIcon {
  let available: Bool
  let icon: String?
  let icons: [String]
}
enum ModuleCallError: Error {
  case invalidArgument(field: String, detail: String)
  case declaredRefusal(reason: String)
  case busy(resource: String)
}

@MainActor final class Bundle {
  static let main = Bundle()
  var names = ["Paper", "Night"]

  func object(forInfoDictionaryKey key: String) -> Any? {
    key == "ExactAlternateIcons" ? names : nil
  }
}

@MainActor final class UIApplication {
  static let shared = UIApplication()
  var supportsAlternateIcons = false
  var alternateIconName: String?
  var requests: [String?] = []
  var onChange: (() async throws -> Void)?

  func setAlternateIconName(_ name: String?) async throws {
    requests.append(name)
    if let change = onChange {
      onChange = nil
      try await change()
    } else {
      alternateIconName = name
    }
  }
}

@main struct Test {
  struct SystemError: Error {}

  @MainActor static func main() async throws {
    let app = UIApplication.shared
    let module = ExactAppIconModule()
    let call = CallContext()
    func set(_ name: String?) async throws -> AppIcon {
      try await module.setAppIcon(context: call, args: .init(icon: name))
    }

    let initial = try await module.appIcon(context: call, args: .init())
    precondition(!initial.available && initial.icons == ["Paper", "Night"])
    do {
      _ = try await set("Paper")
      fatalError("Changed an unsupported icon")
    } catch ModuleCallError.declaredRefusal {}
    app.supportsAlternateIcons = true
    do {
      _ = try await set("Unknown")
      fatalError("Accepted an unknown name")
    } catch ModuleCallError.invalidArgument(field: "icon", detail: _) {}
    precondition(app.requests.isEmpty)

    app.onChange = { throw SystemError() }
    do {
      _ = try await set("Paper")
      fatalError("Lost the system error")
    } catch is SystemError {}
    app.onChange = {
      do {
        _ = try await set("Night")
        fatalError("Accepted an overlapping change")
      } catch ModuleCallError.busy(resource: "app-icon") {}
      app.alternateIconName = "Night"
    }
    let changed = try await set("Paper")
    precondition(changed.available && changed.icon == "Night")
    _ = try await set("Night")
    precondition(app.requests == ["Paper", "Paper"])

    Bundle.main.names = []
    let updated = ExactAppIconModule()
    let reset = try await updated.setAppIcon(context: call, args: .init(icon: nil))
    precondition(reset.icon == nil && !reset.available && reset.icons.isEmpty)
    precondition(app.requests == ["Paper", "Paper", nil])
  }
}
