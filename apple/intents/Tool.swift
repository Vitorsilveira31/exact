import AppIntents
import UIKit

private enum ToolFailure: LocalizedError {
  case unavailable, invalid, missingEntity, failed
  var errorDescription: String? {
    switch self {
    case .unavailable: "Open the app in one window and try the shortcut again."
    case .invalid: "Check the shortcut’s input values and try again."
    case .missingEntity: "This item is no longer available. Choose another item."
    case .failed: "The action failed."
    }
  }
}

@MainActor private func toolHost() -> SessionView? {
  let screens = UIApplication.shared.connectedScenes.compactMap {
    ($0.delegate as? SceneDelegate)?.window?.rootViewController as? ScreenController
  }
  guard screens.count == 1, let host = screens.first?.soleSession, host.session != nil else {
    return nil
  }
  return host
}

private struct ToolArguments {
  var bytes = Data()

  private mutating func word(_ value: UInt64) {
    withUnsafeBytes(of: value.littleEndian) { bytes.append(contentsOf: $0) }
  }

  private mutating func text(_ value: String) {
    word(UInt64(value.utf8.count))
    bytes.append(contentsOf: value.utf8)
  }

  mutating func string(_ value: String) {
    bytes.append(UInt8(ascii: "s"))
    text(value)
  }

  mutating func number(_ value: Double) {
    bytes.append(UInt8(ascii: "n"))
    word(value.bitPattern)
  }

  mutating func integer(_ value: Int) {
    bytes.append(UInt8(ascii: "i"))
    word(UInt64(bitPattern: Int64(value)))
  }

  mutating func entity(_ value: String, rows: String) {
    bytes.append(UInt8(ascii: "e"))
    text(rows)
    text(value)
  }
}

extension ForegroundContinuableIntent {
  @MainActor fileprivate func callTool(
    _ action: UInt32, _ result: UInt32, _ fails: UInt32, _ input: ToolArguments
  )
    async throws -> (Double, Bool)
  {
    if toolHost() == nil {
      if #available(iOS 26.0, *) {
        try await continueInForeground(alwaysConfirm: false)
      } else {
        try await requestToContinueInForeground()
      }
    }
    let deadline = ContinuousClock.now + .seconds(10)
    while toolHost() == nil && ContinuousClock.now < deadline {
      try await Task.sleep(for: .milliseconds(50))
    }
    try Task.checkCancellation()
    guard let host = toolHost() else { throw ToolFailure.unavailable }
    // Queue behind the window's posted input turns and keep the call bound to this window.
    return try await withCheckedThrowingContinuation { reply in
      DispatchQueue.main.async { [weak host] in
        guard let host, host === toolHost(), let session = host.session else {
          return reply.resume(throwing: ToolFailure.unavailable)
        }
        var value = 0.0
        var failed = false
        let status = input.bytes.withUnsafeBytes {
          exact_session_tool(
            session, action, result, fails, $0.bindMemory(to: UInt8.self).baseAddress, $0.count,
            &value, &failed)
        }
        switch status {
        case 1: break
        case 2: return reply.resume(throwing: ToolFailure.missingEntity)
        default: return reply.resume(throwing: ToolFailure.invalid)
        }
        host.take()
        reply.resume(returning: (value, failed))
      }
    }
  }
}
