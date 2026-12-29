import AppKit
import ExactAppModules
import ExactModules
import ServiceManagement

protocol LoginService {
  var status: SMAppService.Status { get }
  func openSettings()
  func register() throws
  func unregister() throws
}

extension SMAppService: LoginService {
  func openSettings() { SMAppService.openSystemSettingsLoginItems() }
}

@MainActor public func recordLoginItemLaunch(_ app: NSApplication, _ event: NSAppleEventDescriptor?)
{
  if ExactLoginItemModule.atLogin(event) {
    objc_setAssociatedObject(
      app, ExactLoginItemModule.key, true, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
}

final class ExactLoginItemModule: ExactModule {
  var service: LoginService = SMAppService.mainApp
  private var readers: [UUID: AsyncStream<LoginItem>.Continuation] = [:]
  // All windows share the opening event, including windows created after launch.
  private static let token = NSObject()
  fileprivate static let key = UnsafeRawPointer(Unmanaged.passUnretained(token).toOpaque())

  private var launchedAtLogin: Bool {
    guard let app = NSApp else { return false }
    return objc_getAssociatedObject(app, Self.key) != nil
  }

  required init(context: ExactModuleContext) {
    super.init(context: context)
    NotificationCenter.default.addObserver(
      self, selector: #selector(refresh), name: NSApplication.didBecomeActiveNotification,
      object: nil)
  }

  static func atLogin(_ event: NSAppleEventDescriptor?) -> Bool {
    guard let event, event.eventID == AEEventID(kAEOpenApplication) else { return false }
    return event.paramDescriptor(forKeyword: AEKeyword(keyAEPropData))?.enumCodeValue
      == AEKeyword(keyAELaunchedAsLogInItem)
  }

  private func snapshot() -> LoginItem {
    let status = service.status
    let name: String
    switch status {
    case .enabled: name = "enabled"
    case .notRegistered: name = "notRegistered"
    case .requiresApproval: name = "requiresApproval"
    case .notFound: name = "notFound"
    @unknown default: name = "notFound"
    }
    return LoginItem(enabled: status == .enabled, status: name, launchedAtLogin: launchedAtLogin)
  }

  @objc private func refresh() {
    publish(snapshot())
  }

  private func publish(_ value: LoginItem) {
    for reader in readers.values { reader.yield(value) }
  }

  func loginItem(context _: CallContext) -> AsyncStream<LoginItem> {
    let id = UUID()
    let (stream, reader) = AsyncStream<LoginItem>.makeStream(bufferingPolicy: .bufferingNewest(1))
    readers[id] = reader
    reader.onTermination = { [weak self] _ in
      Task { @MainActor in self?.readers[id] = nil }
    }
    reader.yield(snapshot())
    return stream
  }

  func setLoginItem(context _: CallContext, args: ExactLoginItem_SetLoginItemArgs) async throws
    -> LoginItem
  {
    do {
      if args.enabled {
        try service.register()
      } else {
        try service.unregister()
      }
    } catch {
      refresh()
      throw error
    }
    let value = snapshot()
    publish(value)
    return value
  }

  func openLoginItemSettings(
    context _: CallContext, args _: ExactLoginItem_OpenLoginItemSettingsArgs
  ) async throws -> Bool {
    service.openSettings()
    return true
  }

  override func destroy() {
    NotificationCenter.default.removeObserver(self)
    for reader in readers.values { reader.finish() }
    readers.removeAll()
  }
}
