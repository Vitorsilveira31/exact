import CoreGraphics
import Foundation
import ObjectiveC

/// Answers each reveal that names an action with `then=`, once (LLP 1070.000 §1). A platform does
/// not report every way that a scroll can end, so the scroll views are read on each frame until
/// the reveal is over.
@MainActor final class RevealResults {
  struct Glance {
    /// Where the scroll views around the target stand. Nil when one of them is no longer shown.
    var places: [UInt32: CGPoint]?
    /// Where they stand once the target is in its place.
    var aims: [UInt32: CGPoint] = [:]
    /// Whether a person is scrolling one of them.
    var held = false
    /// Whether the host moves one of them itself, frame by frame.
    var driven = false

    /// Those that still have to move. A pixel is a point at most.
    var ahead: Set<UInt32> {
      Set(
        aims.keys.filter { id in
          guard let at = places?[id], let aim = aims[id] else { return false }
          return abs(aim.x - at.x) >= 1 || abs(aim.y - at.y) >= 1
        })
    }
  }

  private struct Reveal {
    let ticket: UInt32
    let moved: Set<UInt32>
    let glance: () -> Glance
    var places: [UInt32: CGPoint]?
    var rest = 0
    var outcome: String?
  }

  private static let key = unsafeBitCast(RevealResults.self, to: UnsafeRawPointer.self)
  private let answer: (UInt32, String) -> Bool
  private var reveals: [Reveal] = []
  private var frames: Timer?

  private init(_ answer: @escaping (UInt32, String) -> Bool) { self.answer = answer }

  /// `answer` returns false while the host cannot deliver it.
  static func of(_ host: AnyObject, _ answer: @escaping (UInt32, String) -> Bool) -> RevealResults {
    if let held = current(host) { return held }
    let results = RevealResults(answer)
    objc_setAssociatedObject(host, key, results, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return results
  }

  static func current(_ host: AnyObject) -> RevealResults? {
    objc_getAssociatedObject(host, key) as? RevealResults
  }

  /// Carry out a reveal. It takes over the scroll views that it moves from the ones before it.
  /// There is nothing to follow if the host cannot reveal the target now, as behind a dialog.
  func follow(
    _ ticket: UInt32?, possible: Bool, _ glance: @escaping () -> Glance, reveal: () -> Void
  ) {
    guard possible else {
      guard let ticket else { return reveal() }
      return missing(ticket)
    }
    let before = glance()
    reveal()
    let after = glance()
    var moved = before.ahead
    if let from = before.places, let to = after.places {
      moved.formUnion(from.keys.filter { from[$0] != to[$0] })
    }
    for i in reveals.indices
    where reveals[i].outcome == nil && !reveals[i].moved.isDisjoint(with: moved) {
      reveals[i].outcome = "superseded"
    }
    guard let ticket else { return }
    var outcome: String?
    if after.places == nil {
      outcome = "removed"
    } else if after.ahead.isEmpty, !after.driven || (before.driven && moved.isEmpty) {
      outcome = moved.isEmpty ? "unchanged" : "arrived"
    }
    add(
      Reveal(
        ticket: ticket, moved: moved, glance: glance, places: after.places, outcome: outcome))
  }

  /// The host could not start this reveal.
  func missing(_ ticket: UInt32) {
    add(Reveal(ticket: ticket, moved: [], glance: { Glance() }, outcome: "removed"))
  }

  private func add(_ reveal: Reveal) {
    reveals.append(reveal)
    guard frames == nil else { return }
    // The command batch that is being applied ends before the first answer.
    let frames = Timer(timeInterval: 1.0 / 60, repeats: true) { [weak self] timer in
      MainActor.assumeIsolated {
        guard let self else { return timer.invalidate() }
        self.advance()
      }
    }
    RunLoop.main.add(frames, forMode: .common)
    self.frames = frames
  }

  func advance() {
    for i in reveals.indices where reveals[i].outcome == nil {
      let now = reveals[i].glance()
      if now.places == nil {
        reveals[i].outcome = "removed"
      } else if now.held {
        reveals[i].outcome = "interrupted"
      } else if now.driven || now.places != reveals[i].places {
        (reveals[i].places, reveals[i].rest) = (now.places, 0)
      } else {
        // An animation can start a few frames late, and its last steps are less than a pixel.
        reveals[i].rest += 1
        if now.ahead.isEmpty, reveals[i].rest >= 2 {
          reveals[i].outcome = "arrived"
        } else if reveals[i].rest >= 15 {
          reveals[i].outcome = "interrupted"
        }
      }
    }
    // An answer can start another reveal.
    while let done = reveals.first(where: { $0.outcome != nil }), let outcome = done.outcome {
      guard answer(done.ticket, outcome) else { return }
      reveals.removeAll { $0.ticket == done.ticket }
    }
    if reveals.isEmpty {
      frames?.invalidate()
      frames = nil
    }
  }
}
