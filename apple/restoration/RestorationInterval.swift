import Foundation

@MainActor final class RestorationInterval {
  private final class Pending {
    let ticket: UInt64
    let complete: () -> Void

    init(_ ticket: UInt64, _ complete: @escaping () -> Void) {
      self.ticket = ticket
      self.complete = complete
    }
  }

  private var returning = false
  private var pending: Pending?
  var waiting: Bool { pending != nil }

  func prepareForReturn() {
    finish()
    returning = true
  }

  func enter(_ ticket: UInt64, extend: () -> Void, complete: @escaping () -> Void) {
    guard returning else { return }
    returning = false
    guard ticket != 0 else { return }
    let request = Pending(ticket, complete)
    pending = request
    DispatchQueue.main.asyncAfter(deadline: .now() + 1) { [weak request] in
      guard let request, self.pending === request else { return }
      self.finish()
    }
    extend()
  }

  func applied(_ ticket: UInt64) {
    if pending?.ticket != ticket { finish() }
  }

  private func finish() {
    let request = pending
    pending = nil
    request?.complete()
  }
}
