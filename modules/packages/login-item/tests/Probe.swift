import AppKit
import ServiceManagement

struct CallContext {}
struct ExactLoginItem_SetLoginItemArgs { let enabled: Bool }
struct ExactLoginItem_OpenLoginItemSettingsArgs {}
struct LoginItem {
  let enabled: Bool
  let status: String
  let launchedAtLogin: Bool
}
struct ExactModuleContext {}
@MainActor class ExactModule {
  required init(context: ExactModuleContext) {}
  func destroy() {}
}

final class Service: LoginService {
  struct Denied: Error {}
  var opens = 0
  func openSettings() { opens += 1 }
  var status = SMAppService.Status.notFound
  func register() throws { status = .requiresApproval }
  func unregister() throws { throw Denied() }
}

@main struct Probe {
  @MainActor static func main() async throws {
    alarm(10)
    let app = NSApplication.shared
    let provider = ExactLoginItemModule(context: .init())
    defer { provider.destroy() }
    let service = Service()
    provider.service = service
    let call = CallContext()
    var reader = provider.loginItem(context: call).makeAsyncIterator()
    let first = await reader.next()!
    precondition(!first.launchedAtLogin && first.status == "notFound" && !first.enabled)
    let answer = try await provider.setLoginItem(context: call, args: .init(enabled: true))
    guard answer.status == "requiresApproval" && !answer.enabled else { exit(42) }
    let pending = await reader.next()!
    precondition(pending.status == answer.status && !pending.enabled)
    _ = try await provider.openLoginItemSettings(context: call, args: .init())
    precondition(service.opens == 1)
    service.status = .enabled
    NotificationCenter.default.post(name: NSApplication.didBecomeActiveNotification, object: nil)
    let approved = await reader.next()!
    precondition(approved.enabled && approved.status == "enabled")
    do {
      _ = try await provider.setLoginItem(context: call, args: .init(enabled: false))
      fatalError("Lost the registration error")
    } catch is Service.Denied {}
    service.status = .notRegistered
    NotificationCenter.default.post(name: NSApplication.didBecomeActiveNotification, object: nil)
    let removed = await reader.next()!
    precondition(!removed.enabled && removed.status == "notRegistered")
    let event = NSAppleEventDescriptor(
      eventClass: AEEventClass(kCoreEventClass), eventID: AEEventID(kAEOpenApplication),
      targetDescriptor: nil, returnID: AEReturnID(kAutoGenerateReturnID), transactionID: 0)
    precondition(!ExactLoginItemModule.atLogin(event))
    event.setParam(.init(boolean: false), forKeyword: AEKeyword(keyAELaunchedAsLogInItem))
    precondition(!ExactLoginItemModule.atLogin(event))
    event.setParam(
      .init(enumCode: OSType(keyAELaunchedAsLogInItem)), forKeyword: AEKeyword(keyAEPropData))
    recordLoginItemLaunch(app, event)
    for _ in 0..<2 {
      let page = ExactLoginItemModule(context: .init())
      defer { page.destroy() }
      var stream = page.loginItem(context: call).makeAsyncIterator()
      let value = await stream.next()!
      precondition(value.launchedAtLogin)
    }
  }
}
