import ExactBackgroundAdapter
import Foundation

/// Expiration can race the handler's return. Each caller holds the ticket until its call ends.
final class WakeHTTP: @unchecked Sendable {
  private let ticket: UnsafeMutableRawPointer

  init?(
    _ carrier: UnsafeMutableRawPointer, _ context: ExactBackgroundWakeContext, _ handler: String
  ) {
    var name = handler
    let installed = name.withUTF8 {
      exact_wake_http_install(carrier, $0.baseAddress, $0.count, startIbexHTTP, controlIbexHTTP)
    }
    guard let ticket = installed else {
      return nil
    }
    self.ticket = ticket
    context.onExpire { [weak self] in self?.cancel() }
  }

  private func cancel() { exact_wake_http_cancel(ticket) }

  deinit { exact_wake_http_free(ticket) }
}
