/// A still mouse sends no samples. Wake once at the gesture arena's next deadline.
@MainActor final class MacHoldClock {
  private var wake: Timer?
  private(set) var deadline: Double = -1
  private var advanced = 0.0

  // Read the system delay at session launch so all holds use the same default.
  private let standard = NSPressGestureRecognizer().minimumPressDuration

  func prepare(_ spec: inout String) {
    guard spec.contains("long-press") else { return }
    spec = spec.replacing(#/long-press(?:\s*\(([^)]*)\))?/#) { match in
      let options = (match.1 ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
      if options.contains(#/(?:^|,)\s*duration\s*=/#) { return String(match.0) }
      let rest = options.isEmpty ? "" : ", " + options
      return "long-press(duration=\(standard)\(rest))"
    }
  }

  // A queued mouse sample can predate a deadline that has already fired.
  func time(_ sample: Double) -> Double { max(sample, advanced) }

  func cancel() {
    wake?.invalidate()
    wake = nil
    deadline = -1
  }

  func update(_ input: MacSwipeInput) {
    guard input.held?.ending == false else { return }
    let next = exact_gesture_next_deadline(input.raw)
    guard next != deadline else { return }
    cancel()
    guard next >= 0 else { return }
    deadline = next
    let delay = max(0, next - ProcessInfo.processInfo.systemUptime)
    let timer = Timer(timeInterval: delay, repeats: false) { [weak input] _ in
      MainActor.assumeIsolated {
        guard let input, let contact = input.held, !contact.ending,
          let host = input.sessionView
        else { return }
        input.holds.advanced = next
        _ = exact_gesture_advance(input.raw, next)
        input.drainHaptics(swipe: true)
        input.commit(host, contact)
        input.holds.update(input)
      }
    }
    wake = timer
    RunLoop.main.add(timer, forMode: .common)
  }
}
