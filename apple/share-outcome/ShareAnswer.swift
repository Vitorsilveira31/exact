import Foundation

/// A share can finish during a scene acknowledgement. Post after the drain returns.
@MainActor final class ShareAnswer {
  private weak var host: SessionView?
  private let session: UnsafeMutableRawPointer?
  private let ticket: UInt64
  private var answered = false

  init(_ host: SessionView, _ ticket: UInt64) {
    self.host = host
    session = host.session
    self.ticket = ticket
  }

  nonisolated func finish(_ result: String) {
    DispatchQueue.main.async {
      guard !self.answered else { return }
      self.answered = true
      self.post(result, delay: 16)
    }
  }

  private func post(_ result: String, delay: Int) {
    guard let host, let session, session == host.session else { return }
    if host.postShareAnswer(ticket, result) { return }
    // A full input queue can drain. A retired receiver can refuse every attempt.
    guard delay <= 256 else {
      NSLog("The session refused the share result. Check the native input queue.")
      return
    }
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(delay)) {
      self.post(result, delay: delay * 2)
    }
  }
}
