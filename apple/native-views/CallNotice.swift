import Foundation
import ObjectiveC

import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

extension AppModuleHost {
  /// Name the action behind a call that shows its own screen and came without a person's press.
  /// The page only learns that the call failed. Each action is named once.
  @MainActor func noteRefusal(
    _ session: UnsafeMutableRawPointer, _ context: CallContext, _ target: String, _ error: Error,
    live: () -> Bool
  ) {
    guard !context.userActivation, error as? ModuleCallError == .presentationRefused, live()
    else { return }
    var length = 0
    let name = exact_app_modules_issuer(session, context.requestId, &length).map {
      String(decoding: UnsafeBufferPointer(start: $0, count: length), as: UTF8.self)
    }
    let call = name.map { "\(target) (action \($0))" } ?? target
    let key = unsafeBitCast(AppModuleHost.self, to: UnsafeRawPointer.self)
    var noted = objc_getAssociatedObject(self, key) as? Set<String> ?? []
    guard noted.insert(call).inserted else { return }
    objc_setAssociatedObject(self, key, noted, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    NSLog(
      "Exact refused %@: it shows its own screen, so a press, a key or a choice has to start it.",
      call)
  }
}
