import Foundation

import struct ExactModules.CallContext

extension SessionView {
  @MainActor func readerImage(
    _ session: UInt64, _ node: UInt32, _ generation: UInt32, _ operation: String, _ source: String,
    _ parameter: String, _ path: String
  ) async throws -> (String, Data) {
    let modules = AppModuleHost.owned(by: self)
    let sdk = modules.services as? ExactSDKHost ?? ExactSDKHost(anchor: self)
    modules.services = sdk
    let ticket = UInt64.random(in: (1 << 63)...UInt64.max)
    let context = CallContext(
      sessionId: session, generation: UInt64(generation), owner: UInt64(node), requestId: ticket,
      origin: .internal, userActivation: false, foreground: window != nil)
    sdk.begin(context) { [weak self, weak modules] in
      guard let self, let modules else { return false }
      return AppModuleHost.attached(to: self) === modules && !Task.isCancelled
    }
    defer { sdk.retire(ticket) }
    let record = source.utf8.prefix(while: { $0 != 10 })
    let props = try JSONDecoder().decode([String: String].self, from: Data(record))
    guard let text = props.values.first,
      var args = try JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any]
    else { throw URLError(.badURL) }
    args[parameter] = path
    let value = try await invokeAppModule(
      modules, operation, context, JSONSerialization.data(withJSONObject: args))
    guard let end = value.firstIndex(of: 0) else { throw URLError(.badServerResponse) }
    return (String(decoding: value[..<end], as: UTF8.self), value[(end + 1)...])
  }
}
